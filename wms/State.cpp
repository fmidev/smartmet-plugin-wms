// ======================================================================

#include "State.h"
#include "Attributes.h"
#include "Config.h"
#include "JsonTools.h"
#include "Plugin.h"
#include "StyleSheet.h"
#include "gridding/Gridder.h"
#include "press/PointThinning.h"
#include <ctpp2/CDT.hpp>
#include <engines/observation/Engine.h>
#include <engines/querydata/Engine.h>
#include <engines/querydata/Model.h>
#include <grid-files/common/GeneralFunctions.h>
#include <macgyver/Cancellation.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeParser.h>
#include <algorithm>
#include <utility>
#include <vector>

namespace SmartMet::Engine::Geonames
{
class Engine;
}  // namespace SmartMet::Engine::Geonames

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
// ----------------------------------------------------------------------
/*!
 * \brief Set the state of the plugin
 *
 * The alternative would be to have queries which would always have
 * as input both the State object and the plugin object, which means
 * we would have to either make QEngine a public member of the plugin,
 * provide an accessor for it, or provide an accessor for a model.
 * Initializing the state with the QEngine clarifies usage - you
 * use only one variable with a state, and you cannot bypass it.
 * We MUST use the same Q object throughout the generation of
 * the product, even if the latest Q for the chosen model is updated
 * during the generation of the product.
 */
// ----------------------------------------------------------------------

State::State(Plugin& thePlugin, const Spine::HTTP::Request& theRequest)
    : itsPlugin(thePlugin), itsRequest(theRequest)
{
  auto prec = theRequest.getParameter("precision");
  if (prec)
  {
    precision = Fmi::stod(*prec);
    JsonTools::check_precision(*precision, "precision");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief True if layer output should carry data-qid attributes
 *
 * Enabled by the request parameter qidattributes=1 or true (0 or false or absent
 * disables it, anything else is an error), for Dali products and WMS GetMap alike.
 * Parsed once on first use. The editor preview uses the attributes to map clicks
 * back to the product JSON. The product hash includes the flag, so cached images
 * with and without the attributes stay apart.
 */
// ----------------------------------------------------------------------

bool State::qidAttributes() const
{
  if (!itsQidAttributes)
  {
    auto value = itsRequest.getParameter("qidattributes");
    if (!value || *value == "0" || *value == "false")
      itsQidAttributes = false;
    else if (*value == "1" || *value == "true")
      itsQidAttributes = true;
    else
      throw Fmi::Exception(BCP, "Invalid value for request parameter qidattributes")
          .addParameter("qidattributes", *value)
          .addDetail("Allowed values are 1, true, 0 and false");
  }
  return *itsQidAttributes;
}

// ----------------------------------------------------------------------
/*!
 * \brief Press product day shift
 *
 * Dali request parameter dayshift (qdpress Ennakko / -s), an integer number of days.
 * WMS, WMTS and tile requests never shift the day.
 */
// ----------------------------------------------------------------------

int State::dayShift() const
{
  if (!itsDayShift)
  {
    itsDayShift = 0;
    auto value = (itUsesWms ? std::optional<std::string>() : itsRequest.getParameter("dayshift"));
    if (value)
    {
      try
      {
        std::size_t pos = 0;
        const int shift = std::stoi(*value, &pos);
        if (pos != value->size() || shift < -366 || shift > 366)
          throw std::invalid_argument("dayshift");
        itsDayShift = shift;
      }
      catch (...)
      {
        itsDayShift.reset();
        throw Fmi::Exception(BCP, "Invalid value for request parameter dayshift")
            .addParameter("dayshift", *value)
            .addDetail("The value must be an integer number of days");
      }
    }
  }
  return *itsDayShift;
}

// ----------------------------------------------------------------------
/*!
 * \brief Press run time
 *
 * Dali request parameter runtime (an ISO time, used by tests and reruns), else the wall clock
 * at first use so that the hash and the generated output agree.
 */
// ----------------------------------------------------------------------

Fmi::DateTime State::runTime() const
{
  if (!itsRunTime)
  {
    auto value = (itUsesWms ? std::optional<std::string>() : itsRequest.getParameter("runtime"));
    if (!value)
      itsRunTime = Fmi::SecondClock::universal_time();
    else
    {
      Fmi::DateTime t;
      try
      {
        t = Fmi::TimeParser::parse_iso(*value);
      }
      catch (...)
      {
      }
      if (t.is_not_a_date_time())
        throw Fmi::Exception(BCP, "Invalid value for request parameter runtime")
            .addParameter("runtime", *value)
            .addDetail("The value must be an ISO time such as 20261122T1200");
      itsRunTime = t;
    }
  }
  return *itsRunTime;
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the contour engine
 */
// ----------------------------------------------------------------------

const Engine::Contour::Engine& State::getContourEngine() const
{
  try
  {
    return itsPlugin.getContourEngine();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the grid engine
 */
// ----------------------------------------------------------------------

const Engine::Grid::Engine* State::getGridEngine() const
{
  try
  {
    return itsPlugin.getGridEngine();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the querydata engine
 */
// ----------------------------------------------------------------------

const Engine::Querydata::Engine& State::getQEngine() const
{
  try
  {
    return itsPlugin.getQEngine();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the GIS engine
 */
// ----------------------------------------------------------------------

const Engine::Gis::Engine& State::getGisEngine() const
{
  try
  {
    return itsPlugin.getGisEngine();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

#ifndef WITHOUT_OSM
// ----------------------------------------------------------------------
/*!
 * \brief Get the OSM engine (optional, returns nullptr if not loaded)
 */
// ----------------------------------------------------------------------

Engine::OSM::Engine* State::getOSMEngine() const
{
  return itsPlugin.getOSMEngine();
}
#endif

// ----------------------------------------------------------------------

const Engine::Satellite::Engine* State::getSatelliteEngine() const
{
  return itsPlugin.getSatelliteEngine();
}

// ----------------------------------------------------------------------

const Gridding::Gridder* State::getGridder() const
{
  return itsPlugin.getGridder();
}

bool State::isObsGrid(const std::string& theProducer) const
{
  const auto* engine = itsPlugin.getGridder();
  return engine != nullptr && engine->hasProducer(theProducer);
}

// ----------------------------------------------------------------------
/*!
 * \brief Select the observation time to grid
 */
// ----------------------------------------------------------------------

Fmi::DateTime State::obsGridTime(const std::string& theProducer,
                                 const std::optional<Fmi::TimePeriod>& thePeriod) const
{
  // An exact time is gridded as requested, any observation time can be gridded
  if (thePeriod && !thePeriod->begin().is_not_a_date_time() &&
      thePeriod->begin() == thePeriod->end())
    return thePeriod->begin();

  // Otherwise the latest time available in the period
  const auto times = getGridder()->validTimes(theProducer);
  for (auto it = times.rbegin(); it != times.rend(); ++it)
  {
    if (!thePeriod || (*it >= thePeriod->begin() && *it <= thePeriod->end()))
      return *it;
    if (*it < thePeriod->begin())
      break;
  }
  if (!thePeriod)
    throw Fmi::Exception(BCP, "No gridded observations available")
        .addParameter("Producer", theProducer);
  throw Fmi::Exception(BCP, "No gridded observations available for the requested time")
      .addParameter("Producer", theProducer)
      .addParameter("Time", Fmi::to_iso_string(thePeriod->end()));
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the GEO engine
 */
// ----------------------------------------------------------------------

const Engine::Geonames::Engine& State::getGeoEngine() const
{
  try
  {
    return itsPlugin.getGeoEngine();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the OBS engine
 */
// ----------------------------------------------------------------------

#ifndef WITHOUT_OBSERVATION
Engine::Observation::Engine& State::getObsEngine() const
{
  try
  {
    auto* engine = itsPlugin.getObsEngine();
    if (engine == nullptr)
      throw Fmi::Exception(BCP, "Observation engine is not available");
    return *engine;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Flash data fingerprint for a time window and lon/lat box
 *
 * The flash layers of one product, and one layer hashed twice, ask the engine
 * only once per request.
 */
// ----------------------------------------------------------------------

std::optional<std::uint64_t> State::getFlashGeneration(
    const Fmi::TimePeriod& thePeriod, const std::map<std::string, double>& theBBox) const
{
  try
  {
    const double minlon = theBBox.at("minx");
    const double minlat = theBBox.at("miny");
    const double maxlon = theBBox.at("maxx");
    const double maxlat = theBBox.at("maxy");

    auto key = Fmi::hash_value(thePeriod.begin());
    Fmi::hash_combine(key, Fmi::hash_value(thePeriod.end()));
    Fmi::hash_combine(key, Fmi::hash_value(minlon));
    Fmi::hash_combine(key, Fmi::hash_value(minlat));
    Fmi::hash_combine(key, Fmi::hash_value(maxlon));
    Fmi::hash_combine(key, Fmi::hash_value(maxlat));

    auto pos = itsFlashGenerations.find(key);
    if (pos != itsFlashGenerations.end())
      return pos->second;

    auto generation = getObsEngine().getFlashGeneration(
        thePeriod.begin(), thePeriod.end(), minlon, minlat, maxlon, maxlat);
    itsFlashGenerations.emplace(key, generation);
    return generation;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fingerprint of the observations of a producer in a time window
 *
 * A layer drawn before all the observations of its time window have arrived (late reports,
 * an observation cache still filling, a database outage) must not be cached under a hash that
 * stays the same when they arrive. Until the window is closed the hash gets the latest data
 * update time of the producer, which changes when any of its observations change. Without one
 * (a database driver which does not know it) the layer is not cached.
 */
// ----------------------------------------------------------------------

std::optional<std::size_t> State::getObservationFingerprint(const std::string& theProducer,
                                                            const Fmi::TimePeriod& thePeriod) const
{
  try
  {
    if (!isOpenObservationWindow(thePeriod))
      return 0;

    auto key = Fmi::hash_value(theProducer);
    Fmi::hash_combine(key, Fmi::hash_value(thePeriod.begin()));

    auto pos = itsObservationFingerprints.find(key);
    if (pos != itsObservationFingerprints.end())
      return pos->second;

    std::optional<std::size_t> fingerprint;
    try
    {
      auto t = getObsEngine().getLatestDataUpdateTime(theProducer, thePeriod.begin());
      if (!t.is_not_a_date_time())
        fingerprint = Fmi::hash_value(t);
    }
    catch (...)
    {
      Fmi::rethrow_if_cancelled();
      // For example a producer the engine cannot answer for: not cacheable
    }

    itsObservationFingerprints.emplace(key, fingerprint);
    return fingerprint;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}
#endif

// ----------------------------------------------------------------------
/*!
 * \brief True if late observations may still arrive for the time window
 */
// ----------------------------------------------------------------------

bool State::isOpenObservationWindow(const Fmi::TimePeriod& thePeriod) const
{
  try
  {
    const auto& config = getConfig();
    const auto now = Fmi::SecondClock::universal_time();
    if (thePeriod.end() + Fmi::Seconds(config.observationDataLatencySeconds()) <= now)
      return false;

    updateExpirationTime(now + Fmi::Seconds(config.observationExpirationSeconds()));
    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

#ifndef WITHOUT_AVI
Engine::Avi::Engine& State::getAviEngine() const
{
  try
  {
    auto* engine = itsPlugin.getAviEngine();
    if (engine == nullptr)
      throw Fmi::Exception(BCP, "AVI engine is not available");
    return *engine;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}
#endif

// ----------------------------------------------------------------------
/*!
 * \brief Get the configuration object
 */
// ----------------------------------------------------------------------

const Config& State::getConfig() const
{
  try
  {
    return itsPlugin.getConfig();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The native grid values of this request
 *
 * The cache is request specific, no need for mutexes here.
 */
// ----------------------------------------------------------------------

std::optional<GridNative::Values> State::getGridValues(const GridNative::Spec& theSpec,
                                                       const Fmi::DateTime& theTime) const
{
  try
  {
    auto key = theSpec.hash();
    Fmi::hash_combine(key, Fmi::hash_value(theTime));

    auto pos = itsGridValues.find(key);
    if (pos != itsGridValues.end())
      return pos->second;

    const auto* gridEngine = getGridEngine();
    std::optional<GridNative::Values> values;
    if (gridEngine != nullptr)
      values = GridNative::lookup(*gridEngine, theSpec, theTime);
    itsGridValues.emplace(key, values);
    return values;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to get native grid values");
  }
}

std::optional<GridNative::Values> State::getGridValuesWithData(const GridNative::Spec& theSpec,
                                                               const Fmi::DateTime& theTime) const
{
  try
  {
    auto key = theSpec.hash();
    Fmi::hash_combine(key, Fmi::hash_value(theTime));

    auto pos = itsGridValues.find(key);
    if (pos != itsGridValues.end() && (!pos->second || pos->second->data))
      return pos->second;

    const auto* gridEngine = getGridEngine();
    std::optional<GridNative::Values> values;
    if (gridEngine != nullptr)
      values = GridNative::fetch(*gridEngine, theSpec, theTime);
    itsGridValues[key] = values;
    return values;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to get native grid values");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get cached Q
 *
 * We want to use the same Q in all layers even though a newer one
 * might become available while the product is being generated.
 * Hence we cache all Q requests to the QEngine to make sure
 * we use the same data all the time.
 *
 * If a specific origin time is requested, there is no need to
 * use a cache, but expiration time estimation would have to
 * be updated.
 */
// ----------------------------------------------------------------------

Engine::Querydata::Q State::getModel(const Engine::Querydata::Producer& theProducer) const
{
  try
  {
    // Use cached Q if there is one
    auto key = theProducer;

    auto res = itsQCache.find(key);
    if (res != itsQCache.end())
      return res->second;

    // Gridded observations of the latest time
    if (isObsGrid(theProducer))
    {
      // Not checked during the gridding, others may be waiting for the result
      Fmi::check_cancelled();
      auto q = getGridder()->get(theProducer, obsGridTime(theProducer, std::nullopt));
      itsQCache.insert(std::make_pair(key, q));
      return q;
    }

    // Get the data from the engine
    auto q = itsPlugin.getQEngine().get(theProducer);

    // Update estimated expiration time for the product
    updateExpirationTime(q->expirationTime());

    // Cache the obtained data and return it. The cache is
    // request specific, no need for mutexes here.
    itsQCache.insert(std::make_pair(key, q));
    return q;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get Q with origintime
 */
// ----------------------------------------------------------------------

Engine::Querydata::Q State::getModel(const Engine::Querydata::Producer& theProducer,
                                     const Fmi::DateTime& theOriginTime) const
{
  try
  {
    // We cache the data so that QEngine cannot delete it while we still need it for further layers
    auto key = theProducer + " @ " + Fmi::to_iso_string(theOriginTime);

    auto res = itsQCache.find(key);
    if (res != itsQCache.end())
      return res->second;

    // Gridded observations have no origin times, the time is the observation time
    if (isObsGrid(theProducer))
    {
      Fmi::check_cancelled();
      auto q = getGridder()->get(
          theProducer, obsGridTime(theProducer, Fmi::TimePeriod(theOriginTime, theOriginTime)));
      itsQCache.insert(std::make_pair(key, q));
      return q;
    }

    // Get the data from the engine
    auto q = itsPlugin.getQEngine().get(theProducer, theOriginTime);

    // Update estimated expiration time for the product
    updateExpirationTime(q->expirationTime());

    // Cache the obtained data and return it. The cache is
    // request specific, no need for mutexes here.
    itsQCache.insert(std::make_pair(key, q));
    return q;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the hash value of the model without constructing a Q
 *
 * These mirror the getModel methods above: the same producer and time selection,
 * and the estimated expiration time of the product is updated in the same way.
 * The engine does not need to construct a Q, which matters when a request only
 * calculates the ETag hash value of a product and no data is needed at all.
 */
// ----------------------------------------------------------------------

std::size_t State::getModelHashValue(const Engine::Querydata::Producer& theProducer) const
{
  try
  {
    auto key = theProducer;

    auto res = itsModelHashCache.find(key);
    if (res != itsModelHashCache.end())
      return res->second;

    if (isObsGrid(theProducer))
    {
      auto hash = getGridder()->hashValue(theProducer, obsGridTime(theProducer, std::nullopt));
      itsModelHashCache.insert(std::make_pair(key, hash));
      return hash;
    }

    auto value = itsPlugin.getQEngine().getModelHashValue(theProducer);

    updateExpirationTime(value.expirationTime);

    itsModelHashCache.insert(std::make_pair(key, value.hash));
    return value.hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t State::getModelHashValue(const Engine::Querydata::Producer& theProducer,
                                     const Fmi::DateTime& theOriginTime) const
{
  try
  {
    auto key = theProducer + " @ " + Fmi::to_iso_string(theOriginTime);

    auto res = itsModelHashCache.find(key);
    if (res != itsModelHashCache.end())
      return res->second;

    if (isObsGrid(theProducer))
    {
      auto hash = getGridder()->hashValue(
          theProducer, obsGridTime(theProducer, Fmi::TimePeriod(theOriginTime, theOriginTime)));
      itsModelHashCache.insert(std::make_pair(key, hash));
      return hash;
    }

    auto value = itsPlugin.getQEngine().getModelHashValue(theProducer, theOriginTime);

    updateExpirationTime(value.expirationTime);

    itsModelHashCache.insert(std::make_pair(key, value.hash));
    return value.hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t State::getModelHashValue(const Engine::Querydata::Producer& theProducer,
                                     const Fmi::TimePeriod& theTimePeriod) const
{
  try
  {
    auto key = theProducer + " from " + Fmi::to_iso_string(theTimePeriod.begin()) + " to " +
               Fmi::to_iso_string(theTimePeriod.end());

    auto res = itsModelHashCache.find(key);
    if (res != itsModelHashCache.end())
      return res->second;

    if (isObsGrid(theProducer))
    {
      auto hash = getGridder()->hashValue(theProducer, obsGridTime(theProducer, theTimePeriod));
      itsModelHashCache.insert(std::make_pair(key, hash));
      return hash;
    }

    auto value = itsPlugin.getQEngine().getModelHashValue(theProducer, theTimePeriod);

    updateExpirationTime(value.expirationTime);

    itsModelHashCache.insert(std::make_pair(key, value.hash));
    return value.hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get Q for a valid time period
 */
// ----------------------------------------------------------------------

Engine::Querydata::Q State::getModel(const Engine::Querydata::Producer& theProducer,
                                     const Fmi::TimePeriod& theTimePeriod) const
{
  try
  {
    // Use cached Q if there is one
    auto key = theProducer + " from " + Fmi::to_iso_string(theTimePeriod.begin()) + " to " +
               Fmi::to_iso_string(theTimePeriod.end());

    auto res = itsQCache.find(key);
    if (res != itsQCache.end())
      return res->second;

    // Gridded observations of the latest time in the period
    if (isObsGrid(theProducer))
    {
      Fmi::check_cancelled();
      auto q = getGridder()->get(theProducer, obsGridTime(theProducer, theTimePeriod));
      itsQCache.insert(std::make_pair(key, q));
      return q;
    }

    // Get the data from the engine
    auto q = itsPlugin.getQEngine().get(theProducer, theTimePeriod);

    // Update estimated expiration time for the product
    updateExpirationTime(q->expirationTime());

    // Cache the obtained data and return it. The cache is
    // request specific, no need for mutexes here.
    itsQCache.insert(std::make_pair(key, q));
    return q;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to obtain data for the requested time period!")
        .addParameter("starttime", Fmi::to_iso_string(theTimePeriod.begin()))
        .addParameter("endtime", Fmi::to_iso_string(theTimePeriod.end()));
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Require the given ID to be free
 */
// ----------------------------------------------------------------------

void State::requireId(const std::string& theID) const
{
  try
  {
    if (!addId(theID) && !animation_enabled)
      throw Fmi::Exception(BCP, ("ID '" + theID + "' is defined more than once"));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Validate an ID used in SVG id attributes and IRI references
 *
 * Product configurations use qids with spaces and non-ASCII characters
 * ("wind speed", "WildFire_5×10−5"), so only characters which are
 * significant in XML markup or are control characters are rejected.
 */
// ----------------------------------------------------------------------

void State::validateId(const std::string& theID)
{
  for (const char ch : theID)
  {
    const auto c = static_cast<unsigned char>(ch);
    if (c < 0x20 || c == 0x7f || ch == '"' || ch == '\'' || ch == '<' || ch == '>' || ch == '&')
      throw Fmi::Exception(BCP, "Invalid character in qid or id").addParameter("id", theID);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Add ID to registry of used names
 */
// ----------------------------------------------------------------------

bool State::addId(const std::string& theID) const
{
  try
  {
    validateId(theID);

    if (itsUsedIds.find(theID) != itsUsedIds.end())
      return false;

    itsUsedIds.insert(theID);
    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Add attributes to the generated CDT at the global level
 */
// ----------------------------------------------------------------------

void State::addAttributes(CTPP::CDT& theGlobals, const Attributes& theAttributes) const
{
  try
  {
    addAttributes(theGlobals, theGlobals, theAttributes);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Add attributes to the generated CDT
 *
 * Adding attributes involves:
 *
 *   - Adding attribute names and values to the local CDT
 *   - Including necessary definitions from url(#id) references to globals
 *
 * Section "17.1.4 Processing of IRI references" list multiple tags
 * which can reference external data. The ones which may cause
 * an include into the defs section are:
 *
 *	  filters   : filter
 *    markers   : marker, marker-start, marker-mid, marker-end
 *    patterns  : pattern
 *    gradients : linearGradient, radialGradient
 *
 * The include is done if the value of the attribute is of the form
 * "url(#elementID) *AND* elementID has not been defined so far.
 * This allows the user to define a component in the defs section
 * instead of including if from an external file.
 *
 * The reference may in SVG be also be an xpointer, but we do not
 * support that form in generating SVG from JSON configs.
 */
// ----------------------------------------------------------------------

void State::addAttributes(CTPP::CDT& theGlobals,
                          CTPP::CDT& theLocals,
                          const Attributes& theAttributes) const
{
  try
  {
    // The locals are easily handled by inserting them to the CDT
    theAttributes.generate(theLocals, *this);

    // See also Attributes::hash_value!

    // Now process the globals

    std::string localIri;
    std::map<std::string, std::string> parameters;

    if (theAttributes.getLocalIriAndParameters("filter", localIri, parameters) && addId(localIri))
    {
      theGlobals["includes"][localIri] =
          replaceVariables(itsPlugin.getFilter(itsCustomer, localIri, itUsesWms), parameters);
    }

    if (theAttributes.getLocalIriAndParameters("marker", localIri, parameters) && addId(localIri))
    {
      theGlobals["includes"][localIri] =
          replaceVariables(itsPlugin.getMarker(itsCustomer, localIri, itUsesWms), parameters);
    }

    if (theAttributes.getLocalIriAndParameters("marker-start", localIri, parameters) &&
        addId(localIri))
    {
      theGlobals["includes"][localIri] =
          replaceVariables(itsPlugin.getMarker(itsCustomer, localIri, itUsesWms), parameters);
    }

    if (theAttributes.getLocalIriAndParameters("marker-mid", localIri, parameters) &&
        addId(localIri))
    {
      theGlobals["includes"][localIri] =
          replaceVariables(itsPlugin.getMarker(itsCustomer, localIri, itUsesWms), parameters);
    }

    if (theAttributes.getLocalIriAndParameters("marker-end", localIri, parameters) &&
        addId(localIri))
    {
      theGlobals["includes"][localIri] =
          replaceVariables(itsPlugin.getMarker(itsCustomer, localIri, itUsesWms), parameters);
    }

    if (theAttributes.getLocalIriAndParameters("fill", localIri, parameters) && addId(localIri))
    {
      theGlobals["includes"][localIri] =
          replaceVariables(itsPlugin.getPattern(itsCustomer, localIri, itUsesWms), parameters);
    }

    if (theAttributes.getLocalIriAndParameters("linearGradient", localIri, parameters) &&
        addId(localIri))
    {
      theGlobals["includes"][localIri] =
          replaceVariables(itsPlugin.getGradient(itsCustomer, localIri, itUsesWms), parameters);
    }

    if (theAttributes.getLocalIriAndParameters("radialGradient", localIri, parameters) &&
        addId(localIri))
    {
      theGlobals["includes"][localIri] =
          replaceVariables(itsPlugin.getGradient(itsCustomer, localIri, itUsesWms), parameters);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Add presentation attributes to the CDT
 */
// ----------------------------------------------------------------------

void State::addPresentationAttributes(CTPP::CDT& theLayer,
                                      const std::optional<std::string>& theCSS,
                                      const Attributes& theAttributes) const
{
  try
  {
    if (theCSS)
      theAttributes.generatePresentation(
          theLayer, *this, getStyle(*theCSS, theAttributes.getSelector()));
    else
      theAttributes.generatePresentation(theLayer, *this);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Add presentation attributes to the CDT
 */
// ----------------------------------------------------------------------

void State::addPresentationAttributes(CTPP::CDT& theLayer,
                                      const std::optional<std::string>& theCSS,
                                      const Attributes& theLayerAttributes,
                                      const Attributes& theObjectAttributes) const
{
  try
  {
    // Note: Object attributes override layer attributes
    if (theCSS)
    {
      const auto css1 = getStyle(*theCSS, theLayerAttributes.getSelector());
      theLayerAttributes.generatePresentation(theLayer, *this, css1);

      const auto css2 = getStyle(*theCSS, theObjectAttributes.getSelector());
      theObjectAttributes.generatePresentation(theLayer, *this, css2);

      // Adding presentation attributes defined in the CSS class

      if (getType() == "topojson")
      {
        StyleSheet styleSheet;
        styleSheet.add(this->getStyle(*theCSS));

        std::string selector = theLayerAttributes.getSelector();
        if (selector.empty())
          selector = theObjectAttributes.getSelector();

        if (!selector.empty())
        {
          auto decl = styleSheet.declarations(selector);
          for (const auto& name_style : decl)
            theLayer["presentation"][name_style.first] = name_style.second;
        }
      }
    }
    else
    {
      theLayerAttributes.generatePresentation(theLayer, *this);
      theObjectAttributes.generatePresentation(theLayer, *this);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch CSS from the cache
 */
// ----------------------------------------------------------------------
std::string State::getStyle(const std::string& theCSS) const
{
  try
  {
    return itsPlugin.getStyle(itsCustomer, theCSS, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch the hash value of a CSS file
 */
// ----------------------------------------------------------------------
std::size_t State::getStyleHash(const std::string& theCSS) const
{
  try
  {
    return itsPlugin.getStyleHash(itsCustomer, theCSS, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch parsed CSS from the cache
 */
// ----------------------------------------------------------------------
std::map<std::string, std::string> State::getStyle(const std::string& theCSS,
                                                   const std::string& theSelector) const
{
  try
  {
    return itsPlugin.getStyle(itsCustomer, theCSS, itUsesWms, theSelector);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Store symbol SVG to state object, overriding any lower layer data
 */
// ----------------------------------------------------------------------
bool State::setSymbol(const std::string& theName, const std::string& theValue) const
{
  try
  {
    auto ret = itsSymbols.insert({theName, theValue});
    return ret.second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Store filter SVG to state object, overriding any lower layer data
 */
// ----------------------------------------------------------------------
bool State::setFilter(const std::string& theName, const std::string& theValue) const
{
  try
  {
    auto ret = itsFilters.insert({theName, theValue});
    return ret.second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Store marker SVG to state object, overriding any lower layer data
 */
// ----------------------------------------------------------------------
bool State::setMarker(const std::string& theName, const std::string& theValue) const
{
  try
  {
    auto ret = itsMarkers.insert({theName, theValue});
    return ret.second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Store pattern SVG to state object, overriding any lower layer data
 */
// ----------------------------------------------------------------------
bool State::setPattern(const std::string& theName, const std::string& theValue) const
{
  try
  {
    auto ret = itsPatterns.insert({theName, theValue});
    return ret.second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Store gradient SVG to state object, overriding any lower layer data
 */
// ----------------------------------------------------------------------
bool State::setGradient(const std::string& theName, const std::string& theValue) const
{
  try
  {
    auto ret = itsGradients.insert({theName, theValue});
    return ret.second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch symbol SVG from the cache
 */
// ----------------------------------------------------------------------

std::string State::getSymbol(const std::string& theName) const
{
  try
  {
    if (itsSymbols.count(theName) > 0)
      return itsSymbols[theName];
    return itsPlugin.getSymbol(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch symbol hash value
 */
// ----------------------------------------------------------------------

std::size_t State::getSymbolHash(const std::string& theName) const
{
  try
  {
    if (itsSymbols.count(theName) > 0)
      return Fmi::hash_value(itsSymbols[theName]);
    return itsPlugin.getSymbolHash(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch filter SVG from the cache
 */
// ----------------------------------------------------------------------

std::string State::getFilter(const std::string& theName) const
{
  try
  {
    if (itsFilters.count(theName) > 0)
      return itsFilters[theName];
    return itsPlugin.getFilter(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch filter hash value
 */
// ----------------------------------------------------------------------

std::size_t State::getFilterHash(const std::string& theName) const
{
  try
  {
    if (itsFilters.count(theName) > 0)
      return Fmi::hash_value(itsFilters[theName]);

    return itsPlugin.getFilterHash(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch pattern SVG from the cache
 */
// ----------------------------------------------------------------------

std::string State::getPattern(const std::string& theName) const
{
  try
  {
    if (itsPatterns.count(theName) > 0)
      return itsPatterns[theName];
    return itsPlugin.getPattern(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch pattern hash from the cache
 */
// ----------------------------------------------------------------------

std::size_t State::getPatternHash(const std::string& theName) const
{
  try
  {
    if (itsPatterns.count(theName) > 0)
      return Fmi::hash_value(itsPatterns[theName]);
    return itsPlugin.getPatternHash(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch marker SVG from the cache
 */
// ----------------------------------------------------------------------

std::string State::getMarker(const std::string& theName) const
{
  try
  {
    if (itsMarkers.count(theName) > 0)
      return itsMarkers[theName];
    return itsPlugin.getMarker(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch marker hash
 */
// ----------------------------------------------------------------------

std::size_t State::getMarkerHash(const std::string& theName) const
{
  try
  {
    if (itsMarkers.count(theName) > 0)
      return Fmi::hash_value(itsMarkers[theName]);
    return itsPlugin.getMarkerHash(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch gradient SVG from the cache
 */
// ----------------------------------------------------------------------

std::string State::getGradient(const std::string& theName) const
{
  try
  {
    if (itsGradients.count(theName) > 0)
      return itsGradients[theName];
    return itsPlugin.getGradient(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch gradient hash value
 */
// ----------------------------------------------------------------------

std::size_t State::getGradientHash(const std::string& theName) const
{
  try
  {
    if (itsGradients.count(theName) > 0)
      return Fmi::hash_value(itsGradients[theName]);
    return itsPlugin.getGradientHash(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch ColorMap from the cache
 */
// ----------------------------------------------------------------------

std::string State::getColorMap(const std::string& theName) const
{
  try
  {
    if (itsColorMaps.count(theName) > 0)
      return itsColorMaps[theName];
    return itsPlugin.getColorMap(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch gradient hash value
 */
// ----------------------------------------------------------------------

std::size_t State::getColorMapHash(const std::string& theName) const
{
  try
  {
    if (itsColorMaps.count(theName) > 0)
      return Fmi::hash_value(itsColorMaps[theName]);
    return itsPlugin.getColorMapHash(itsCustomer, theName, itUsesWms);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Store ColorMap to state object, overriding any lower layer data
 */
// ----------------------------------------------------------------------
bool State::setColorMap(const std::string& theName, const std::string& theValue) const
{
  try
  {
    auto ret = itsColorMaps.insert({theName, theValue});
    return ret.second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Establish precision for coordinates
 */
// ----------------------------------------------------------------------

double State::getPrecision(const std::string& theName) const
{
  if (precision)
    return *precision;

  return getConfig().defaultPrecision(getType(), theName);
}

// ----------------------------------------------------------------------
/*!
 * \brief The accepted points of a press pointgrid thin.group, created on first use
 */
// ----------------------------------------------------------------------

Press::ThinMemory& State::thinGroup(const std::string& theGroup) const
{
  auto& memory = itsThinGroups[theGroup];
  if (!memory)
    memory = std::make_shared<Press::ThinMemory>();
  return *memory;
}

// ----------------------------------------------------------------------
/*!
 * \brief The translation of the enclosing group layers
 */
// ----------------------------------------------------------------------

void State::pushTranslation(double theX, double theY)
{
  const auto old = translation();
  itsTranslations.emplace_back(old.first + theX, old.second + theY);
}

void State::popTranslation()
{
  if (!itsTranslations.empty())
    itsTranslations.pop_back();
}

std::pair<double, double> State::translation() const
{
  return itsTranslations.empty() ? std::make_pair(0.0, 0.0) : itsTranslations.back();
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate a new unique ID valid for SVG
 */
//----------------------------------------------------------------------

std::string State::generateUniqueId() const
{
  std::string ret = "generated_id_";
  ret += Fmi::to_string(itsNextId++);
  return ret;
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the estimated expiration time
 */
// ----------------------------------------------------------------------

const std::optional<Fmi::DateTime>& State::getExpirationTime() const
{
  return itsExpirationTime;
}

// ----------------------------------------------------------------------
/*!
 * \brief Update the estimated expiration time if necessary
 *
 * The final expiration time is the one estimated to be first in the
 * future out of all the data used in the layers of the product.
 */
// ----------------------------------------------------------------------

void State::updateExpirationTime(const Fmi::DateTime& theTime) const
{
  if (!itsExpirationTime)
    itsExpirationTime = theTime;
  else
    itsExpirationTime = std::min(*itsExpirationTime, theTime);
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the last modification time
 */
// ----------------------------------------------------------------------

const std::optional<Fmi::DateTime>& State::getModificationTime() const
{
  return itsModificationTime;
}

// ----------------------------------------------------------------------
/*!
 * \brief Update the estimated expiration time if necessary
 *
 * The final expiration time is the one estimated to be first in the
 * future out of all the data used in the layers of the product.
 */
// ----------------------------------------------------------------------

void State::updateModificationTime(const Fmi::DateTime& theTime) const
{
  if (!itsModificationTime)
    itsModificationTime = theTime;
  else
    itsModificationTime = std::max(*itsModificationTime, theTime);
}

// ----------------------------------------------------------------------
/*!
 * \brief Merge the expiration and modification times of another State
 *
 * Used when a product is rendered with a separate State, for example one
 * bound to a request augmented with dimension parameters, while the response
 * headers are set from the original State.
 */
// ----------------------------------------------------------------------

void State::mergeCacheTimes(const State& theOther) const
{
  if (const auto& expires = theOther.getExpirationTime())
    updateExpirationTime(*expires);
  if (const auto& modified = theOther.getModificationTime())
    updateModificationTime(*modified);
}

// ----------------------------------------------------------------------
/*!
 * \brief Return a generated QID for the given prefix
 *
 * We simply count the number of times each prefix has been used and
 * appends the counter to the prefix.
 */
// ----------------------------------------------------------------------

std::string State::makeQid(const std::string& thePrefix) const
{
  auto num = ++itsQids[thePrefix];
  return thePrefix + Fmi::to_string(num);
}

// ----------------------------------------------------------------------
/*!
 * \brief Return true if the producer is for observations
 */
// ----------------------------------------------------------------------

bool State::isObservation(const std::optional<std::string>& theProducer) const
{
  std::string model = (theProducer ? *theProducer : getConfig().defaultModel());
  return isObservation(model);
}

// ----------------------------------------------------------------------
/*!
 * \brief Return true if the producer is for observations
 */
// ----------------------------------------------------------------------

bool State::isObservation(const std::string& theProducer) const
{
#ifdef WITHOUT_OBSERVATION
  return false;
#else
  if (getConfig().obsEngineDisabled())
    return false;

  return getObsEngine().isValidStationType(theProducer);
#endif
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
