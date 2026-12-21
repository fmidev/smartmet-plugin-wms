#include "Properties.h"
#include "Config.h"
#include "Hash.h"
#include "JsonTools.h"
#include "State.h"
#include <engines/geonames/Engine.h>
#include <engines/grid/Engine.h>
#include <gis/Box.h>
#include <grid-files/common/GeneralFunctions.h>
#include <grid-files/common/Typedefs.h>
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <spine/HTTP.h>
#include <cstring>
#include <set>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{

namespace
{

// Margins are used for fetching data for symbols etc slightly outside the image. Since the
// margins can be set from the query string, and they are not included in the image size
// limits, we must limit them separately to prevent excessive work.
const int max_margin = 1000;

// The interval around the valid time selects the observations read from the database, for
// example lightning flashes. It can be set from the query string, hence a limit of 31 days.
const int max_interval_minutes = 31 * 24 * 60;

void check_margins(int xmargin, int ymargin)
{
  if (xmargin < -max_margin || xmargin > max_margin || ymargin < -max_margin ||
      ymargin > max_margin)
    throw Fmi::Exception(BCP, "Margin size must not exceed 1000 pixels")
        .addParameter("xmargin", Fmi::to_string(xmargin))
        .addParameter("ymargin", Fmi::to_string(ymargin));
}

void check_interval(const std::optional<int>& theStart, const std::optional<int>& theEnd)
{
  const auto outside = [](const std::optional<int>& value)
  { return value && (*value < -max_interval_minutes || *value > max_interval_minutes); };

  if (outside(theStart) || outside(theEnd))
    throw Fmi::Exception(BCP, "Time interval must not exceed 31 days (44640 minutes)")
        .addParameter("interval_start", theStart ? Fmi::to_string(*theStart) : "-")
        .addParameter("interval_end", theEnd ? Fmi::to_string(*theEnd) : "-");
}

void getProducersFromParameter(const char* param, std::set<std::string>& producers)
{
  try
  {
    // The parameter may be overridden in the request, hence no fixed size buffer
    std::vector<char> stVec(param, param + strlen(param) + 1);
    char* st = stVec.data();

    char* field[100];
    uint c = 1;
    field[0] = st;
    char* p = st;
    while (*p != '\0' && c < 100)
    {
      if ((*p == ';' || *p == '{' || *p == '}' || *p == '\n'))
      {
        *p = '\0';
        p++;
        field[c] = p;
        c++;
      }
      else
      {
        p++;
      }
    }

    for (uint t = 0; t < c; t++)
    {
      // printf("[%d][%s]\n",t,field[t]);
      std::vector<std::string> partList;
      splitString(field[t], ':', partList);
      if (partList.size() > 1)
      {
        producers.insert(partList[1]);
      }
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}
}  // namespace

// Out of line destructor to avoid vtable copies

Properties::~Properties() = default;

// ----------------------------------------------------------------------
/*!
 * \brief Initialize a JSON attribute
 */
// ----------------------------------------------------------------------

void Properties::init(Json::Value& theJson, const State& theState, const Config& theConfig)
{
  try
  {
    JsonTools::remove_string(language, theJson, "language", theConfig.defaultLanguage());

    JsonTools::remove_time(origintime, theJson, "origintime");
    const auto& zones = theState.getGeoEngine().getTimeZones();
    JsonTools::remove_int(timestep, theJson, "timestep");
    JsonTools::remove_int(contour_threads, theJson, "contour_threads");
    JsonTools::remove_tz(tz, theJson, "tz", zones);
    JsonTools::remove_time(time, theJson, "time", tz);  // after tz handling

    JsonTools::remove_int(time_offset, theJson, "time_offset");
    JsonTools::remove_int(interval_start, theJson, "interval_start");
    JsonTools::remove_int(interval_end, theJson, "interval_end");
    check_interval(interval_start, interval_end);

    // Margin overrides xmargin and ymargin
    JsonTools::remove_int(xmargin, theJson, "xmargin");
    JsonTools::remove_int(ymargin, theJson, "ymargin");

    auto json = JsonTools::remove(theJson, "margin");
    if (!json.isNull())
    {
      xmargin = json.asInt();
      ymargin = xmargin;
    }
    check_margins(xmargin, ymargin);

    JsonTools::remove_bool(clip, theJson, "clip");

    JsonTools::remove_string(paraminfo.parameter, theJson, "parameter");
    JsonTools::remove_string(paraminfo.producer, theJson, "producer", theConfig.defaultModel());
    JsonTools::remove_int(paraminfo.forecastType, theJson, "forecastType");
    JsonTools::remove_int(paraminfo.forecastNumber, theJson, "forecastNumber");
    JsonTools::remove_uint(paraminfo.geometryId, theJson, "geometryId");

    // Use external elevation if given

    JsonTools::remove_double(paraminfo.level, theJson, "level");
    JsonTools::remove_double(paraminfo.level, theJson, "elevation");
    if (theState.getRequest().getParameter("elevation"))
      paraminfo.level = std::stod(*theState.getRequest().getParameter("elevation"));
    else if (theState.getRequest().getParameter("level"))
      paraminfo.level = std::stod(*theState.getRequest().getParameter("level"));

    JsonTools::remove_string(paraminfo.elevation_unit, theJson, "elevation_unit");
    if (theState.getRequest().getParameter("elevation_unit"))
      paraminfo.elevation_unit = *theState.getRequest().getParameter("elevation_unit");

    JsonTools::remove_double(paraminfo.pressure, theJson, "pressure");
    JsonTools::remove_int(paraminfo.levelId, theJson, "levelId");

    JsonTools::remove_string(paraminfo.source, theJson, "source");
    if (!paraminfo.source)
    {
      if (theConfig.primaryForecastSource() == "grid")
        paraminfo.source = "grid";
      else if (theConfig.primaryForecastSource().empty() && paraminfo.producer)
      {
        const auto* gridEngine = theState.getGridEngine();
        if (gridEngine && gridEngine->isEnabled() &&
            gridEngine->isGridProducer(*paraminfo.producer))
          paraminfo.source = "grid";
      }
      else
        paraminfo.source = theConfig.primaryForecastSource();
    }

    json = JsonTools::remove(theJson, "projection");
    projection.init(json, theState, theConfig);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Initialize a JSON attribute
 */
// ----------------------------------------------------------------------

void Properties::init(Json::Value& theJson,
                      const State& theState,
                      const Config& theConfig,
                      const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      return;

    const auto& extinfo = theProperties.paraminfo;

    JsonTools::remove_string(language, theJson, "language", theProperties.language);

    JsonTools::remove_time(origintime, theJson, "origintime", theProperties.origintime);
    const auto& zones = theState.getGeoEngine().getTimeZones();
    JsonTools::remove_tz(tz, theJson, "tz", zones, theProperties.tz);
    JsonTools::remove_time(time, theJson, "time", tz, theProperties.time);  // after tz
    JsonTools::remove_int(timestep, theJson, "timestep", theProperties.timestep);
    JsonTools::remove_int(
        contour_threads, theJson, "contour_threads", theProperties.contour_threads);

    JsonTools::remove_int(time_offset, theJson, "time_offset", theProperties.time_offset);
    JsonTools::remove_int(interval_start, theJson, "interval_start", theProperties.interval_start);
    JsonTools::remove_int(interval_end, theJson, "interval_end", theProperties.interval_end);
    check_interval(interval_start, interval_end);

    JsonTools::remove_string(paraminfo.parameter, theJson, "parameter", extinfo.parameter);
    JsonTools::remove_string(paraminfo.source, theJson, "source", extinfo.source);
    JsonTools::remove_string(paraminfo.producer, theJson, "producer", extinfo.producer);
    JsonTools::remove_int(paraminfo.forecastType, theJson, "forecastType", extinfo.forecastType);
    JsonTools::remove_int(
        paraminfo.forecastNumber, theJson, "forecastNumber", extinfo.forecastNumber);
    JsonTools::remove_uint(paraminfo.geometryId, theJson, "geometryId", extinfo.geometryId);

    paraminfo.level = extinfo.level;

    JsonTools::remove_double(paraminfo.level, theJson, "level");
    JsonTools::remove_double(paraminfo.level, theJson, "elevation");
    if (theState.getRequest().getParameter("elevation"))
      paraminfo.level = std::stod(*theState.getRequest().getParameter("elevation"));
    else if (theState.getRequest().getParameter("level"))
      paraminfo.level = std::stod(*theState.getRequest().getParameter("level"));

    JsonTools::remove_string(paraminfo.elevation_unit, theJson, "elevation_unit");
    if (theState.getRequest().getParameter("elevation_unit"))
      paraminfo.elevation_unit = *theState.getRequest().getParameter("elevation_unit");

    JsonTools::remove_double(paraminfo.pressure, theJson, "pressure", extinfo.pressure);
    JsonTools::remove_int(paraminfo.levelId, theJson, "levelId", extinfo.levelId);

    projection = theProperties.projection;
    auto json = JsonTools::remove(theJson, "projection");
    if (!json.isNull())
      projection.init(json, theState, theConfig);

    // Here a single margin setting overrides xmargin and ymargin.

    JsonTools::remove_int(xmargin, theJson, "xmargin", theProperties.xmargin);
    JsonTools::remove_int(ymargin, theJson, "ymargin", theProperties.ymargin);

    json = JsonTools::remove(theJson, "margin");
    if (!json.isNull())
    {
      xmargin = json.asInt();
      ymargin = xmargin;
    }
    check_margins(xmargin, ymargin);

    JsonTools::remove_bool(clip, theJson, "clip", theProperties.clip);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Test whether a valid time has been set
 */
// ----------------------------------------------------------------------

bool Properties::hasValidTime() const
{
  return !!time;
}

// ----------------------------------------------------------------------
/*!
 * \brief Set the valid time
 */
// ----------------------------------------------------------------------

void Properties::setValidTime(const Fmi::DateTime& theTime)
{
  time = theTime;
}

// ----------------------------------------------------------------------
/*!
 * \brief Establish valid time if not set already
 */
// ----------------------------------------------------------------------

Fmi::DateTime Properties::getValidTime(const Fmi::DateTime& theDefault) const
{
  if (!time)
    return theDefault;
  return getValidTime();
}

// ----------------------------------------------------------------------
/*!
 * \brief Establish the time for the layer
 *
 * This method is not used by layers which require no specific time.
 * The layers which do require one call this and get an exception if
 * no time has been specified.
 */
// ----------------------------------------------------------------------

Fmi::DateTime Properties::getValidTime() const
{
  if (!time)
    throw Fmi::Exception(BCP, "Time has not been set for all layers");

  auto valid_time = *time;
  if (time_offset)
    valid_time += Fmi::Minutes(*time_offset);

  return valid_time;
}

// ----------------------------------------------------------------------
/*!
 * \brief Establish the time period for the layer
 */
// ----------------------------------------------------------------------

Fmi::TimePeriod Properties::getValidTimePeriod() const
{
  auto tstart = getValidTime();
  auto tend = tstart;

  if (interval_start)
    tstart -= Fmi::Minutes(*interval_start);

  if (interval_end)
    tend += Fmi::Minutes(*interval_end);

  return {tstart, tend};
}

// ----------------------------------------------------------------------
/*!
 * \brief Test whether the given pixel coordinate is within pixel box bounds
 */
// ----------------------------------------------------------------------

bool Properties::inside(const Fmi::Box& theBox, double theX, double theY) const
{
  return ((theX >= -xmargin) && (theX <= theBox.width() + xmargin) && (theY >= -ymargin) &&
          (theY <= theBox.height() + ymargin));
}

std::size_t Properties::getProducerHash(const State& theState,
                                        std::optional<std::string> prod) const
{
  try
  {
    if (paraminfo.source && *paraminfo.source == "grid")
    {
      const auto* gridEngine = theState.getGridEngine();
      if (!gridEngine || !gridEngine->isEnabled())
        throw Fmi::Exception(BCP, "The grid-engine is disabled!");

      std::string producerName = gridEngine->getProducerName(*prod);
      auto pHash = gridEngine->getProducerHash(producerName);
      return Fmi::hash_value(pHash);
    }

    return Fmi::hash_value(prod);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to calculate hash value for layer properties!");
  }
}

std::size_t Properties::countParameterHash(const State& theState,
                                           std::optional<std::string> param) const
{
  try
  {
    if (param && paraminfo.source && *paraminfo.source == "grid")
    {
      const auto* gridEngine = theState.getGridEngine();
      if (!gridEngine || !gridEngine->isEnabled())
        throw Fmi::Exception(BCP, "The grid-engine is disabled!");

      std::set<std::string> producers;
      getProducersFromParameter(param->c_str(), producers);

      std::size_t hash = Fmi::hash_value(param);

      for (const auto& producer : producers)
      {
        // std::cout << "* " << *it << "\n";
        std::string producerName = gridEngine->getProducerName(producer);
        auto pHash = gridEngine->getProducerHash(producerName);
        Fmi::hash_combine(hash, pHash);
      }
      return hash;
    }

    return Fmi::hash_value(param);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to calculate hash value for layer properties!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t Properties::hash_value(const State& theState) const
{
  try
  {
    auto hash = Fmi::hash_value(language);
    Fmi::hash_combine(hash, getProducerHash(theState, paraminfo.producer));

    Fmi::hash_combine(hash, paraminfo.hash_value());

    Fmi::hash_combine(hash, Fmi::hash_value(origintime));
    // timezone is irrelevant, time is always in UTC timen
    Fmi::hash_combine(hash, Fmi::hash_value(time));
    Fmi::hash_combine(hash, Fmi::hash_value(time_offset));
    Fmi::hash_combine(hash, Fmi::hash_value(interval_start));
    Fmi::hash_combine(hash, Fmi::hash_value(interval_end));
    Fmi::hash_combine(hash, Fmi::hash_value(xmargin));
    Fmi::hash_combine(hash, Fmi::hash_value(ymargin));
    Fmi::hash_combine(hash, Fmi::hash_value(clip));
    Fmi::hash_combine(hash, Dali::hash_value(projection, theState));

    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to calculate hash value for layer properties!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
