//======================================================================

#include "Intersection.h"
#include "Config.h"
#include "GridQueryTools.h"
#include "Projection.h"
#include "State.h"
#include <engines/contour/Engine.h>
#include <engines/contour/Options.h>
#include <engines/grid/Engine.h>
#include <engines/querydata/Engine.h>
#include <engines/querydata/Q.h>
#include <fmt/format.h>
#include <gis/BBox.h>
#include <gis/OGR.h>
#include <gis/SpatialReference.h>
#include <grid-content/queryServer/definition/ParameterValues.h>
#include <grid-content/queryServer/definition/Query.h>
#include <grid-content/queryServer/definition/QueryConfigurator.h>
#include <grid-content/queryServer/definition/QueryParameter.h>
#include <grid-files/common/AttributeList.h>
#include <grid-files/common/Typedefs.h>
#include <grid-files/grid/Typedefs.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <newbase/NFmiPoint.h>
#include <spine/Parameter.h>
#include <timeseries/ParameterFactory.h>
#include <timeseries/TimeSeriesInclude.h>
#include <trax/InterpolationType.h>
#include <trax/SmoothOptions.h>
#include <limits>
#include <memory>
#include <ogr_geometry.h>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
// Parse the interpolation method name
std::optional<Trax::InterpolationType> parse_interpolation(const std::string& interpolation)
{
  if (interpolation == "linear")
    return Trax::InterpolationType::Linear;
  if (interpolation == "nearest" || interpolation == "discrete" || interpolation == "midpoint")
    return Trax::InterpolationType::Midpoint;
  if (interpolation == "logarithmic")
    return Trax::InterpolationType::Logarithmic;
  return std::nullopt;
}

// Convert the WKB isobands returned by the grid query into OGRGeometry objects
std::vector<OGRGeometryPtr> wkb_geometries(const QueryServer::Query& query)
{
  std::vector<OGRGeometryPtr> isobands;
  for (const auto& p : query.mQueryParameterList)
  {
    for (const auto& val : p.mValueList)
    {
      if (!val->mValueData.empty())
      {
        for (const auto& wkb : val->mValueData)
        {
          const auto* cwkb = reinterpret_cast<const unsigned char*>(wkb.data());
          OGRGeometry* geom = nullptr;
          OGRGeometryFactory::createFromWkb(cwkb, nullptr, &geom, wkb.size());
          auto geomPtr = OGRGeometryPtr(geom);
          isobands.push_back(geomPtr);
        }
      }
    }
  }
  return isobands;
}

// Select the level, throws if it is not available
void select_level(const Engine::Querydata::Q& q, double level)
{
  bool match = false;
  for (q->resetLevel(); !match && q->nextLevel();)
    match = (q->levelValue() == level);
  if (!match)
    throw Fmi::Exception(BCP, "Level value " + Fmi::to_string(level) + " is not available");
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void Intersection::init(const Json::Value& theJson, const Config& theConfig)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Intersection JSON is not a JSON map");

    // Extract member values

    Json::Value nulljson;

    auto json = theJson.get("lolimit", nulljson);
    if (!json.isNull())
      lolimit = json.asDouble();

    json = theJson.get("hilimit", nulljson);
    if (!json.isNull())
      hilimit = json.asDouble();

    json = theJson.get("value", nulljson);
    if (!json.isNull())
      value = json.asDouble();

    json = theJson.get("level", nulljson);
    if (!json.isNull())
      level = json.asDouble();

    json = theJson.get("producer", nulljson);
    if (!json.isNull())
      producer = json.asString();

    json = theJson.get("parameter", nulljson);
    if (!json.isNull())
      parameter = json.asString();

    json = theJson.get("interpolation", nulljson);
    if (!json.isNull())
      interpolation = json.asString();

    json = theJson.get("smoother", nulljson);
    if (!json.isNull())
      smoother.init(json, theConfig);

    json = theJson.get("unit_conversion", nulljson);
    if (!json.isNull())
      unit_conversion = json.asString();

    json = theJson.get("multiplier", nulljson);
    if (!json.isNull())
      multiplier = json.asDouble();

    json = theJson.get("offset", nulljson);
    if (!json.isNull())
      offset = json.asDouble();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Intersect the given polygon
 */
// ----------------------------------------------------------------------

OGRGeometryPtr Intersection::intersect(OGRGeometryPtr theGeometry) const
{
  try
  {
    // If no parameter is set, there is nothing to intersect
    if (!parameter)
      return theGeometry;

    // Otherwise if the input is null, return null
    if (!theGeometry || theGeometry->IsEmpty() != 0)
      return {};

    // Do the intersection

    if (!isoband || isoband->IsEmpty() != 0)
      return {};

    return OGRGeometryPtr(theGeometry->Intersection(isoband.get()));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Test whether the given point is inside the polygon
 *
 * The coordinate CRS is assumed to be the same as in the isoband
 */
// ----------------------------------------------------------------------

bool Intersection::inside(double theX, double theY) const
{
  try
  {
    // If no parameter is set, everything is in
    if (!parameter)
      return true;

    if (!isoband || isoband->IsEmpty() != 0)
      return false;

    return Fmi::OGR::inside(*isoband, theX, theY);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Initialize the intersecting polygon
 */
// ----------------------------------------------------------------------

void Intersection::init(const std::optional<std::string>& theProducer,
                        const Engine::Grid::Engine* gridEngine,
                        const Projection& theProjection,
                        const Fmi::DateTime& theTime,
                        const State& theState)
{
  try
  {
    if (!gridEngine || !gridEngine->isEnabled())
      throw Fmi::Exception(BCP, "The grid-engine is disabled!");

    std::shared_ptr<QueryServer::Query> originalGridQuery(new QueryServer::Query());
    QueryServer::QueryConfigurator queryConfigurator;
    T::AttributeList attributeList;

    // Already initialized
    if (isoband)
      return;

    // If no parameter is set, no intersections will be calculated
    if (!parameter)
      return;

    // The intersection may have a producer of its own, as with querydata
    if (!producer && !theProducer)
      throw Fmi::Exception(BCP, "Producer not set for intersection");

    std::string producerName = gridEngine->getProducerName(producer ? *producer : *theProducer);

    std::string wkt = *theProjection.crs;

    if (wkt != "data")
    {
      // Getting WKT and the bounding box of the requested projection.

      const auto& crs = theProjection.getCRS();
      wkt = crs.WKT();

      // std::cout << wkt << "\n";

      auto bl = theProjection.bottomLeftLatLon();
      auto tr = theProjection.topRightLatLon();

      auto bbox = fmt::format("{},{},{},{}", bl.X(), bl.Y(), tr.X(), tr.Y());

      // Adding the bounding box information into the query.
      originalGridQuery->mAttributeList.addAttribute("grid.llbox", bbox);
    }

    // Adding parameter information into the query.

    std::string pName = *parameter;
    auto pos = pName.find(".raw");
    if (pos != std::string::npos)
    {
      attributeList.addAttribute("grid.areaInterpolationMethod",
                                 Fmi::to_string(T::AreaInterpolationMethod::Nearest));
      pName.erase(pos, 4);
    }

    std::string param = gridEngine->getParameterString(producerName, pName);

    if (param == pName && originalGridQuery->mProducerNameList.empty())
    {
      gridEngine->getProducerNameList(producerName, originalGridQuery->mProducerNameList);
      if (originalGridQuery->mProducerNameList.empty())
        originalGridQuery->mProducerNameList.push_back(producerName);
    }

    // The limits are in the converted units, as with querydata: convert the values with the
    // grid engine's functions (unit_conversion, multiplier and offset were ignored here)
    if (!unit_conversion.empty())
    {
      auto conv = theState.getConfig().unitConversion(unit_conversion);
      multiplier = conv.multiplier;
      offset = conv.offset;
    }
    if (multiplier && *multiplier != 1.0)
      param = "MUL{" + param + ";" + fmt::format("{}", *multiplier) + "}";
    if (offset && *offset != 0.0)
      param = "SUM{" + param + ";" + fmt::format("{}", *offset) + "}";

    attributeList.addAttribute("param", param);

    std::string forecastTime = Fmi::to_iso_string(theTime);
    attributeList.addAttribute("startTime", forecastTime);
    attributeList.addAttribute("endTime", forecastTime);
    attributeList.addAttribute("timelist", forecastTime);
    attributeList.addAttribute("timezone", "UTC");

    // Transforming information from the attribute list into the query object.
    queryConfigurator.configure(*originalGridQuery, attributeList);

    // Fulfilling information into the query object.

    // A missing limit is replaced by a huge value. Without any limits the intersection is
    // the area of missing values (NaN...NaN for Trax), as with querydata.
    auto hlimit = C_FLOAT(hilimit ? *hilimit : 1000000000);
    auto llimit = C_FLOAT(lolimit ? *lolimit : -1000000000);
    if (!lolimit && !hilimit)
    {
      hlimit = std::numeric_limits<float>::quiet_NaN();
      llimit = std::numeric_limits<float>::quiet_NaN();
    }

    for (auto& p : originalGridQuery->mQueryParameterList)
    {
      p.mLocationType = QueryServer::QueryParameter::LocationType::Geometry;
      p.mType = QueryServer::QueryParameter::Type::Isoband;
      p.mContourLowValues.push_back(llimit);
      p.mContourHighValues.push_back(hlimit);
    }

    originalGridQuery->mSearchType = QueryServer::Query::SearchType::TimeSteps;
    originalGridQuery->mAttributeList.addAttribute("grid.crs", wkt);

    if (theProjection.xsize)
      originalGridQuery->mAttributeList.addAttribute("grid.width",
                                                     Fmi::to_string(*theProjection.xsize));

    if (theProjection.ysize)
      originalGridQuery->mAttributeList.addAttribute("grid.height",
                                                     Fmi::to_string(*theProjection.ysize));

    if (wkt == "data" && theProjection.x1 && theProjection.y1 && theProjection.x2 &&
        theProjection.y2)
    {
      auto bbox = fmt::format("{},{},{},{}",
                              *theProjection.x1,
                              *theProjection.y1,
                              *theProjection.x2,
                              *theProjection.y2);
      originalGridQuery->mAttributeList.addAttribute("grid.bbox", bbox);
    }

    if (smoother.size)
      originalGridQuery->mAttributeList.addAttribute("contour.smooth.size",
                                                     Fmi::to_string(*smoother.size));

    if (smoother.degree)
      originalGridQuery->mAttributeList.addAttribute("contour.smooth.degree",
                                                     Fmi::to_string(*smoother.degree));

    // Opt-in Trax grid smoother: forward as contour.smooth.* attributes that
    // grid-content parses back into Trax::SmoothOptions. Independent of the
    // legacy size/degree above.
    if (smoother.trax_options)
      add_trax_smoother_attributes(originalGridQuery->mAttributeList, *smoother.trax_options);

    auto interpolation_type = parse_interpolation(interpolation);
    if (!interpolation_type)
      throw Fmi::Exception(BCP, "Unknown isoband interpolation method '" + interpolation + "'!");
    originalGridQuery->mAttributeList.addAttribute("contour.interpolation.type",
                                                   Fmi::to_string((int)*interpolation_type));

    // The isoband includes hilimit, as with querydata (Engine::Contour::Options::closed_range)
    originalGridQuery->mAttributeList.addAttribute("contour.closedRange", "1");

    originalGridQuery->mAttributeList.setAttribute(
        "contour.coordinateType",
        Fmi::to_string(static_cast<int>(T::CoordinateTypeValue::ORIGINAL_COORDINATES)));
    // query.mAttributeList.setAttribute("contour.coordinateType",Fmi::to_string(T::CoordinateTypeValue::LATLON_COORDINATES));
    // query.mAttributeList.setAttribute("contour.coordinateType",Fmi::to_string(T::CoordinateTypeValue::GRID_COORDINATES));

    // The Query object before the query execution.
    // query.print(std::cout,0,0);

    // Executing the query.
    std::shared_ptr<QueryServer::Query> query = gridEngine->executeQuery(originalGridQuery);

    // The Query object after the query execution.
    // query.print(std::cout,0,0);

    // Converting the returned WKB-isolines into OGRGeometry objects.

    std::vector<OGRGeometryPtr> isobands = wkb_geometries(*query);
    if (!isobands.empty())
      isoband = isobands[0];

    if (!isoband || isoband->IsEmpty() != 0)
      return;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Intersection::init(const std::optional<std::string>& theProducer,
                        const Projection& theProjection,
                        const Fmi::DateTime& theTime,
                        const State& theState)
{
  try
  {
    // Quick exit if done already
    if (isoband)
      return;

    // If no parameter is set, no intersections will be calculated
    if (!parameter)
      return;

    // No polygons for observations

    if (theState.isObservation(theProducer))
      return;

    // Establish the data

    if (!producer && !theProducer)
      throw Fmi::Exception(BCP, "Producer not set for intersection");

    auto q = theState.getModel(producer ? *producer : *theProducer);

    // This can happen when we use observations
    if (!q)
      return;

    // Now that we know the parameter is not for observations, parse it

    auto param = TS::ParameterFactory::instance().parse(*parameter);

    // Establish the level

    if (level)
      select_level(q, *level);

    // Establish the projection from the geometry to be clipped

    const auto& crs = theProjection.getCRS();

    // Calculate the isoband

    const auto& contourer = theState.getContourEngine();

    std::vector<Engine::Contour::Range> limits;
    Engine::Contour::Range range(lolimit, hilimit);
    limits.push_back(range);
    Engine::Contour::Options options(param, theTime, limits);

    // Without this the level selected above was reset to the first one below
    options.level = level;

    // The map box decides how global data is turned around the globe, as for the isobands
    // being intersected
    options.bbox = Fmi::BBox(theProjection.getBox());

    if (!unit_conversion.empty())
    {
      auto conv = theState.getConfig().unitConversion(unit_conversion);
      multiplier = conv.multiplier;
      offset = conv.offset;
    }

    if (multiplier || offset)
      options.transformation(multiplier ? *multiplier : 1.0, offset ? *offset : 0.0);

    options.filter_size = smoother.size;
    options.filter_degree = smoother.degree;
    options.smoother = smoother.trax_options;

    auto interpolation_type = parse_interpolation(interpolation);
    if (!interpolation_type)
      throw Fmi::Exception(BCP, "Unknown isoband interpolation method '" + interpolation + "'");
    options.interpolation = *interpolation_type;

    std::size_t qhash = Engine::Querydata::hash_value(q);
    auto valueshash = qhash;
    Fmi::hash_combine(valueshash, options.data_hash_value());

    // Select the data

    if (!q->param(options.parameter.number()))
      throw Fmi::Exception(BCP, "Parameter '" + options.parameter.name() + "' unavailable.");

    if (!q->firstLevel())
      throw Fmi::Exception(BCP, "Unable to set first level in querydata.");

    // Select the level.
    if (options.level)
    {
      if (!q->selectLevel(*options.level))
      {
        throw Fmi::Exception(
            BCP, "Level value " + Fmi::to_string(*options.level) + " is not available.");
      }
    }

    const auto& qEngine = theState.getQEngine();
    auto matrix = qEngine.getValues(q, valueshash, options.time);
    CoordinatesPtr coords = qEngine.getWorldCoordinates(q, crs);

    std::vector<OGRGeometryPtr> isobands = contourer.contour(qhash, crs, *matrix, *coords, options);

    if (isobands.empty())
      return;

    isoband = *(isobands.begin());

    if (!isoband || isoband->IsEmpty() != 0)
      return;

    // This does not obey layer margin settings, hence this is disabled:

    // Clip the contour with the bounding box for extra speed later on.
    // const auto& box = theProjection.getBox();
    // isoband.reset(Fmi::OGR::polyclip(*isoband, box));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value for the object
 */
// ----------------------------------------------------------------------

std::size_t Intersection::hash_value(const State& theState) const
{
  try
  {
    std::size_t hash = 0;

    // The producer of the intersection may be a querydata or a grid engine producer. The
    // producer of the layer is hashed by the layer.
    if (producer)
    {
      const auto* gridEngine = theState.getGridEngine();
      if (gridEngine && gridEngine->isEnabled() && gridEngine->isGridProducer(*producer))
        Fmi::hash_combine(hash,
                          gridEngine->getProducerHash(gridEngine->getProducerName(*producer)));
      if (theState.getQEngine().hasProducer(*producer))
        Fmi::hash_combine(hash, Engine::Querydata::hash_value(theState.getModel(*producer)));
    }

    Fmi::hash_combine(hash, Fmi::hash_value(lolimit));
    Fmi::hash_combine(hash, Fmi::hash_value(hilimit));
    Fmi::hash_combine(hash, Fmi::hash_value(value));
    Fmi::hash_combine(hash, Fmi::hash_value(level));
    Fmi::hash_combine(hash, Fmi::hash_value(producer));
    Fmi::hash_combine(hash, Fmi::hash_value(parameter));
    Fmi::hash_combine(hash, Fmi::hash_value(interpolation));
    Fmi::hash_combine(hash, Fmi::hash_value(unit_conversion));
    Fmi::hash_combine(hash, Fmi::hash_value(multiplier));
    Fmi::hash_combine(hash, Fmi::hash_value(offset));
    Fmi::hash_combine(hash, smoother.hash_value(theState));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
