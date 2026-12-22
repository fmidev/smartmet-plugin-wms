#include "PictorialLayer.h"
#include "GridQueryTools.h"
#include "Hash.h"
#include "JsonTools.h"
#include "PictorialPaths.h"
#include "State.h"
#include <ctpp2/CDT.hpp>
#include <engines/grid/Engine.h>
#include <engines/querydata/Q.h>
#include <fmt/format.h>
#include <gis/Box.h>
#include <gis/CoordinateTransformation.h>
#include <gis/OGR.h>
#include <gis/SpatialReference.h>
#include <grid-content/queryServer/definition/ParameterValues.h>
#include <grid-content/queryServer/definition/QueryConfigurator.h>
#include <grid-content/queryServer/definition/QueryParameter.h>
#include <grid-files/common/AttributeList.h>
#include <grid-files/grid/GridValue.h>
#include <grid-files/grid/GridValueList.h>
#include <json/value.h>
#include <macgyver/Cancellation.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <newbase/NFmiGlobals.h>
#include <newbase/NFmiMetTime.h>
#include <newbase/NFmiPoint.h>
#include <spine/Parameter.h>
#include <timeseries/ParameterFactory.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
const double pi = 3.14159265358979323846;
const double missing = std::numeric_limits<double>::quiet_NaN();

// A wind mark follows the wind this far from its place, in pixels
const int wind_reach = 32;

// A land-sea mask tells the fraction of land: land from this on
const double land_fraction = 0.5;

// The longest gap in minutes over which querydata is interpolated in time
const int max_time_gap = 180;

// The drawings of the two subjects stand on lattices of their own
const int wave_spacing = 112;
const int wind_spacing = 56;
const std::vector<std::string> wave_pattern{"x.", ".x"};
const std::vector<std::string> wind_pattern{"..xx", "..x.", "xx..", ".x.."};

// The ink of the engraved maps, used when the layer is not styled
const char* default_stroke = "#382d24";
const char* default_fill = "#392a20";

std::vector<double> parse_classes(const Json::Value& theJson)
{
  // A single limit may be given as a plain number, which a request can also do
  if (theJson.isNumeric())
    return {theJson.asDouble()};
  if (!theJson.isArray())
    throw Fmi::Exception(BCP, "The classes of a pictorial layer must be an array of numbers");
  std::vector<double> ret;
  for (const auto& json : theJson)
  {
    if (!json.isNumeric())
      throw Fmi::Exception(BCP, "The classes of a pictorial layer must be an array of numbers");
    ret.push_back(json.asDouble());
  }
  return ret;
}

std::vector<std::string> parse_pattern(const Json::Value& theJson)
{
  if (!theJson.isArray())
    throw Fmi::Exception(BCP, "The pattern of a pictorial layer must be an array of strings");
  std::vector<std::string> ret;
  for (const auto& json : theJson)
  {
    if (!json.isString())
      throw Fmi::Exception(BCP, "The pattern of a pictorial layer must be an array of strings");
    ret.push_back(json.asString());
  }
  return ret;
}

// The name of a parameter in the results of a grid query: without the .raw suffix that asks
// for the nearest grid value, and without the producer and level parts
std::string query_name(std::string theName)
{
  auto pos = theName.find(".raw");
  if (pos != std::string::npos)
    theName.erase(pos, 4);
  pos = theName.find(':');
  if (pos != std::string::npos)
    theName.erase(pos);
  return theName;
}

// The direction something moves from, when its components towards the east and the north are
// known. The components may also be along the axes of a grid whose north is given.
double direction_from(double theU, double theV, double theGridNorth = 0)
{
  return std::fmod(180 - theGridNorth + 180 / pi * std::atan2(theU, theV), 360);
}

// Select the level, throws if it is not available
void select_level(const Engine::Querydata::Q& theQ, double theLevel)
{
  bool match = false;
  for (theQ->resetLevel(); !match && theQ->nextLevel();)
    match = (theQ->levelValue() == theLevel);
  if (!match)
    throw Fmi::Exception(BCP, "Level value " + Fmi::to_string(theLevel) + " is not available");
}

// Select a parameter of querydata, throws if it is not available
void select_parameter(const Engine::Querydata::Q& theQ, const std::string& theName)
{
  const auto param = TS::ParameterFactory::instance().parse(theName);
  if (!theQ->param(param.number()))
    throw Fmi::Exception(
        BCP, "Parameter " + theName + " is not available in the querydata of the pictorial layer");
}

// The values of one querydata parameter at the nodes
std::vector<double> read_parameter(const Engine::Querydata::Q& theQ,
                                   const std::string& theName,
                                   const NFmiMetTime& theTime,
                                   const PictorialLayer::Nodes& theNodes)
{
  select_parameter(theQ, theName);
  std::vector<double> ret(theNodes.size(), missing);
  for (std::size_t k = 0; k < theNodes.size(); k++)
  {
    if ((k & 1023) == 1023)
      Fmi::check_cancelled();
    const double value =
        theQ->interpolate(NFmiPoint(theNodes.lon[k], theNodes.lat[k]), theTime, max_time_gap);
    if (value != kFloatMissing)
      ret[k] = value;
  }
  return ret;
}

// The values of one parameter in the results of a grid query
std::vector<double> query_values(const QueryServer::Query& theQuery,
                                 const std::string& theName,
                                 std::size_t theSize)
{
  const auto name = query_name(theName);
  for (const auto& param : theQuery.mQueryParameterList)
  {
    if (param.mParam != name)
      continue;
    for (const auto& values : param.mValueList)
    {
      if (values->mValueList.getLength() != theSize)
        continue;
      std::vector<double> ret(theSize, missing);
      for (std::size_t k = 0; k < theSize; k++)
      {
        const auto* rec = values->mValueList.getGridValuePtrByIndex(k);
        if (rec && rec->mValue != ParamValueMissing)
          ret[k] = rec->mValue;
      }
      return ret;
    }
  }
  return std::vector<double>(theSize, missing);
}

// Transformation for turning wind components along the axes of the grid to true north,
// if the components of the query results are such
std::shared_ptr<Fmi::CoordinateTransformation> query_uv_transformation(
    const QueryServer::Query& theQuery)
{
  const char* relative = theQuery.mAttributeList.getAttributeValue("grid.original.relativeUV");
  const char* crs = theQuery.mAttributeList.getAttributeValue("grid.original.crs");
  if (relative && crs && Fmi::stoi(relative) != 0)
    return std::make_shared<Fmi::CoordinateTransformation>("WGS84", crs);
  return {};
}

// Speed and direction from the wind components
void set_wind(PictorialLayer::Nodes& theNodes,
              const std::vector<double>& theU,
              const std::vector<double>& theV,
              const std::shared_ptr<Fmi::CoordinateTransformation>& theUVTransformation)
{
  for (std::size_t k = 0; k < theNodes.size(); k++)
  {
    if ((k & 1023) == 1023)
      Fmi::check_cancelled();
    const double u = theU[k];
    const double v = theV[k];
    if (std::isnan(u) || std::isnan(v))
      continue;
    double north = 0;
    if (theUVTransformation)
    {
      const auto rot = Fmi::OGR::gridNorth(*theUVTransformation, theNodes.lon[k], theNodes.lat[k]);
      if (!rot)
        continue;
      north = *rot;
    }
    theNodes.value[k] = std::hypot(u, v);
    if (u != 0 || v != 0)
      theNodes.direction[k] = direction_from(u, v, north);
  }
}

void set_land(PictorialLayer::Nodes& theNodes, const std::vector<double>& theMask)
{
  for (std::size_t k = 0; k < theNodes.size(); k++)
    theNodes.land[k] = (theMask[k] >= land_fraction ? 1 : 0);
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void PictorialLayer::init(Json::Value& theJson,
                          const State& theState,
                          const Config& theConfig,
                          const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Pictorial-layer JSON is not an object");

    Layer::init(theJson, theState, theConfig, theProperties);

    std::string name;
    JsonTools::remove_string(name, theJson, "subject");
    if (name == "waves")
      subject = Subject::Waves;
    else if (name == "wind")
      subject = Subject::Wind;
    else
      throw Fmi::Exception(
          BCP,
          fmt::format("Unknown subject '{}' in a pictorial layer: the subjects are 'waves' "
                      "and 'wind'",
                      name));

    JsonTools::remove_string(direction, theJson, "direction");

    auto json = JsonTools::remove(theJson, "classes");
    std::optional<std::vector<double>> classes;
    if (!json.isNull())
      classes = parse_classes(json);

    if (subject == Subject::Waves)
    {
      if (paraminfo.parameter.empty())
        throw Fmi::Exception(BCP,
                             "A pictorial layer of waves needs the wave height as its parameter");
      for (const char* setting : {"speed", "u", "v", "land"})
        if (theJson.isMember(setting))
          throw Fmi::Exception(
              BCP, fmt::format("A pictorial layer of waves has no setting '{}'", setting));

      lattice.spacing = wave_spacing;
      lattice.pattern = wave_pattern;
      if (classes)
        waves.classes = *classes;
      JsonTools::remove_double(waves.scale, theJson, "scale");
      JsonTools::remove_double(waves.minheight, theJson, "minheight");
      JsonTools::remove_double(waves.maxheight, theJson, "maxheight");
      JsonTools::remove_double(waves.skew, theJson, "skew");
    }
    else
    {
      JsonTools::remove_string(speed, theJson, "speed");
      JsonTools::remove_string(u, theJson, "u");
      JsonTools::remove_string(v, theJson, "v");

      if ((u || v) && (speed || direction))
        throw Fmi::Exception(BCP,
                             "A pictorial layer of wind cannot have both the speed and direction "
                             "and the U- and V-components of the wind");
      if (static_cast<bool>(u) != static_cast<bool>(v))
        throw Fmi::Exception(BCP, "A pictorial layer of wind needs both the U- and V-components");
      if (!u && !(speed && direction))
        throw Fmi::Exception(BCP,
                             "A pictorial layer of wind needs the speed and direction or the U- "
                             "and V-components of the wind");
      for (const char* setting : {"scale", "minheight", "maxheight", "skew"})
        if (theJson.isMember(setting))
          throw Fmi::Exception(
              BCP, fmt::format("A pictorial layer of wind has no setting '{}'", setting));

      lattice.spacing = wind_spacing;
      lattice.pattern = wind_pattern;
      if (classes)
        wind.classes = *classes;

      // Small marks for lighter winds on land need a land-sea mask
      json = JsonTools::remove(theJson, "land");
      if (!json.isNull())
      {
        if (!json.isObject())
          throw Fmi::Exception(BCP, "The land setting of a pictorial layer must be a group");
        JsonTools::remove_string(landparameter, json, "parameter");
        if (!landparameter || landparameter->empty())
          throw Fmi::Exception(
              BCP, "The land setting of a pictorial layer needs the parameter of a land-sea mask");
        JsonTools::remove_double(wind.landLimit, json, "limit");
        JsonTools::remove_double(wind.landScale, json, "scale");
        if (!json.empty())
          throw Fmi::Exception(BCP,
                               fmt::format("The land setting of a pictorial layer has no "
                                           "setting '{}'",
                                           json.getMemberNames().front()));
        wind.land = true;
      }
    }

    JsonTools::remove_int(lattice.spacing, theJson, "spacing");
    json = JsonTools::remove(theJson, "pattern");
    if (!json.isNull())
      lattice.pattern = parse_pattern(json);

    lattice.validate();
    if (subject == Subject::Waves)
      waves.validate();
    else
      wind.validate();

    // The ink of the engraved maps unless the layer is styled
    if (!css && attributes.value("class").empty())
    {
      if (attributes.value("stroke").empty())
        attributes.add("stroke", default_stroke);
      if (attributes.value("fill").empty())
        attributes.add("fill", default_fill);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Pictorial layer init failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Is the data read from the grid engine?
 */
// ----------------------------------------------------------------------

bool PictorialLayer::useGrid() const
{
  return paraminfo.source && *paraminfo.source == "grid";
}

// ----------------------------------------------------------------------
/*!
 * \brief The parameters of the layer
 */
// ----------------------------------------------------------------------

std::vector<std::string> PictorialLayer::parameterNames() const
{
  std::vector<std::string> names;
  if (subject == Subject::Waves)
    names.push_back(paraminfo.parameter);
  for (const auto* name : {&speed, &direction, &u, &v, &landparameter})
    if (*name)
      names.push_back(**name);
  return names;
}

// ----------------------------------------------------------------------
/*!
 * \brief Read the node values from querydata
 */
// ----------------------------------------------------------------------

void PictorialLayer::readQuerydata(Nodes& theNodes, const Engine::Querydata::Q& q) const
{
  try
  {
    if (paraminfo.level)
      select_level(q, *paraminfo.level);

    const NFmiMetTime time = getValidTime();

    if (subject == Subject::Waves)
    {
      theNodes.value = read_parameter(q, paraminfo.parameter, time, theNodes);
      if (direction)
        theNodes.direction = read_parameter(q, *direction, time, theNodes);
    }
    else if (u && v)
    {
      // The components may be along the axes of the grid instead of true north
      std::shared_ptr<Fmi::CoordinateTransformation> uvtransformation;
      if (q->isRelativeUV())
        uvtransformation =
            std::make_shared<Fmi::CoordinateTransformation>("WGS84", q->SpatialReference());
      const auto uvalues = read_parameter(q, *u, time, theNodes);
      const auto vvalues = read_parameter(q, *v, time, theNodes);
      set_wind(theNodes, uvalues, vvalues, uvtransformation);
    }
    else
    {
      theNodes.value = read_parameter(q, *speed, time, theNodes);
      theNodes.direction = read_parameter(q, *direction, time, theNodes);
    }

    if (landparameter)
      set_land(theNodes, read_parameter(q, *landparameter, time, theNodes));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Pictorial layer failed to read querydata");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Point query to the grid engine for the given parameters
 */
// ----------------------------------------------------------------------

std::shared_ptr<QueryServer::Query> PictorialLayer::gridQuery(
    const std::vector<std::string>& theNames,
    const T::Coordinate_vec& theCoordinates,
    const State& theState)
{
  const auto* gridEngine = theState.getGridEngine();
  if (!gridEngine || !gridEngine->isEnabled())
    throw Fmi::Exception(BCP, "The grid-engine is disabled!");
  if (!paraminfo.producer)
    throw Fmi::Exception(BCP, "The pictorial layer has no producer");

  auto query = std::make_shared<QueryServer::Query>();
  QueryServer::QueryConfigurator configurator;
  T::AttributeList attributeList;

  const std::string producerName = gridEngine->getProducerName(*paraminfo.producer);

  // Bounding box
  const auto& box = projection.getBox();
  const auto bl = projection.bottomLeftLatLon();
  const auto tr = projection.topRightLatLon();
  query->mAttributeList.addAttribute("grid.llbox",
                                     fmt::format("{},{},{},{}", bl.X(), bl.Y(), tr.X(), tr.Y()));
  query->mAttributeList.addAttribute(
      "grid.bbox", fmt::format("{},{},{},{}", box.xmin(), box.ymin(), box.xmax(), box.ymax()));

  // CRS
  std::string wkt = *projection.crs;
  if (strstr(wkt.c_str(), "+proj") != wkt.c_str())
    wkt = projection.getCRS().WKT();

  // Parameters
  std::string params;
  for (auto name : theNames)
  {
    const auto pos = name.find(".raw");
    if (pos != std::string::npos)
    {
      attributeList.addAttribute("grid.areaInterpolationMethod",
                                 Fmi::to_string(T::AreaInterpolationMethod::Nearest));
      name.erase(pos, 4);
    }

    const std::string param = gridEngine->getParameterString(producerName, name);

    if (!projection.projectionParameter)
      projection.projectionParameter = param;

    if (param == name && query->mProducerNameList.empty())
    {
      gridEngine->getProducerNameList(producerName, query->mProducerNameList);
      if (query->mProducerNameList.empty())
        query->mProducerNameList.push_back(producerName);
    }

    if (!params.empty())
      params += ',';
    params += param;
  }
  attributeList.addAttribute("param", params);

  // Time
  validateGridOrigintime(theState);
  add_time_attributes(attributeList, getValidTime(), origintime);

  configurator.configure(*query, attributeList);

  // Coordinates
  query->mAreaCoordinates.push_back(theCoordinates);
  query->mFlags |= QueryServer::Query::Flags::GeometryHitNotRequired;

  for (auto& param : query->mQueryParameterList)
  {
    param.mLocationType = QueryServer::QueryParameter::LocationType::Point;
    param.mType = QueryServer::QueryParameter::Type::PointValues;
    set_query_parameter_selections(param, paraminfo);
  }

  query->mSearchType = QueryServer::Query::SearchType::TimeSteps;
  query->mAttributeList.addAttribute("grid.crs", wkt);
  add_grid_size_attributes(*query, projection);

  return gridEngine->executeQuery(query);
}

// ----------------------------------------------------------------------
/*!
 * \brief Read the node values from the grid engine
 */
// ----------------------------------------------------------------------

void PictorialLayer::readGrid(Nodes& theNodes, const State& theState)
{
  try
  {
    T::Coordinate_vec coordinates;
    coordinates.reserve(theNodes.size());
    for (std::size_t k = 0; k < theNodes.size(); k++)
      coordinates.emplace_back(theNodes.lon[k], theNodes.lat[k]);

    const auto query = gridQuery(parameterNames(), coordinates, theState);
    const auto size = theNodes.size();

    if (subject == Subject::Waves)
    {
      theNodes.value = query_values(*query, paraminfo.parameter, size);
      if (direction)
        theNodes.direction = query_values(*query, *direction, size);
    }
    else if (u && v)
    {
      set_wind(theNodes,
               query_values(*query, *u, size),
               query_values(*query, *v, size),
               query_uv_transformation(*query));
    }
    else
    {
      theNodes.value = query_values(*query, *speed, size);
      theNodes.direction = query_values(*query, *direction, size);
    }

    if (landparameter)
      set_land(theNodes, query_values(*query, *landparameter, size));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Pictorial layer failed to read grid data");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void PictorialLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    // Establish the projection
    Engine::Querydata::Q q;
    if (useGrid())
    {
      if (!projection.crs || *projection.crs == "data")
        throw Fmi::Exception(
            BCP, "A pictorial layer of grid data cannot be drawn in the projection of the data");
    }
    else
    {
      if (theState.isObservation(paraminfo.producer))
        throw Fmi::Exception(BCP, "A pictorial layer cannot be drawn from observations");
      q = getModel(theState);
      if (!q)
        throw Fmi::Exception(BCP, "The pictorial layer has no querydata to draw");
      if (!q->isGrid())
        throw Fmi::Exception(BCP, "A pictorial layer needs gridded data, not point data");
      projection.update(q);
    }

    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();

    // The image in world pixels: the pixel grid of the image continued to the origin of the
    // coordinate system. Everything is placed in them, so that adjoining images agree.
    const auto width = static_cast<long>(box.width());
    const auto height = static_cast<long>(box.height());
    if (width <= 0 || height <= 0)
      return;
    const double xres = (box.xmax() - box.xmin()) / width;
    const double yres = (box.ymax() - box.ymin()) / height;
    const double xorigin = box.xmin() / xres;
    const double yorigin = -box.ymax() / yres;
    // Too far from the origin for whole pixels to be told apart
    const double limit = 1e15;
    if (!(xres > 0 && yres > 0 && std::abs(xorigin) < limit && std::abs(yorigin) < limit))
      throw Fmi::Exception(BCP, "The pictorial layer cannot be drawn in this image area");
    const long ox = std::lround(xorigin);
    const long oy = std::lround(yorigin);

    const auto cells = lattice.cells(ox, oy, ox + width, oy + height);
    if (cells.empty())
      return;

    // The nodes of the cells in use, widened by the reach of the drawings
    const int reach = (subject == Subject::Wind ? wind_reach : 0);
    const long spacing = lattice.spacing;
    long imin = cells.front().i;
    long imax = imin;
    long jmin = cells.front().j;
    long jmax = jmin;
    for (const auto& cell : cells)
    {
      imin = std::min(imin, cell.i);
      imax = std::max(imax, cell.i);
      jmin = std::min(jmin, cell.j);
      jmax = std::max(jmax, cell.j);
    }
    Pictorial::NodeGrid grid(
        imin * spacing, jmin * spacing, (imax + 1) * spacing, (jmax + 1) * spacing, reach);

    // The grid begins at or before every cell, so the distances below are not negative
    const auto columns = static_cast<std::size_t>(grid.width());
    std::vector<char> wanted(columns * grid.height(), 0);
    const long step = Pictorial::nodeStep;
    for (const auto& cell : cells)
    {
      const long x1 = cell.i * spacing - reach - grid.x(0);
      const long x2 = (cell.i + 1) * spacing + reach - grid.x(0);
      const long y1 = cell.j * spacing - reach - grid.y(0);
      const long y2 = (cell.j + 1) * spacing + reach - grid.y(0);
      const long ix1 = std::max(0L, (x1 + step - 1) / step);
      const long ix2 = std::min<long>(x2 / step, grid.width() - 1);
      const long iy1 = std::max(0L, (y1 + step - 1) / step);
      const long iy2 = std::min<long>(y2 / step, grid.height() - 1);
      for (long iy = iy1; iy <= iy2; iy++)
        for (long ix = ix1; ix <= ix2; ix++)
          wanted[iy * columns + ix] = 1;
    }
    Fmi::check_cancelled();

    // Their coordinates
    std::vector<std::size_t> positions;
    std::vector<double> xcoords;
    std::vector<double> ycoords;
    for (int iy = 0; iy < grid.height(); iy++)
      for (int ix = 0; ix < grid.width(); ix++)
      {
        if (wanted[iy * columns + ix] == 0)
          continue;
        auto x = static_cast<double>(grid.x(ix) - ox);
        auto y = static_cast<double>(grid.y(iy) - oy);
        box.itransform(x, y);
        positions.push_back(iy * columns + ix);
        xcoords.push_back(x);
        ycoords.push_back(y);
      }
    if (positions.empty())
      return;

    const Fmi::CoordinateTransformation to_latlon(crs, "WGS84");
    to_latlon.transform(xcoords, ycoords);

    Nodes nodes;
    for (std::size_t k = 0; k < positions.size(); k++)
    {
      // Nodes off the globe get no data
      if (std::isnan(xcoords[k]) || std::isnan(ycoords[k]))
        continue;
      nodes.position.push_back(positions[k]);
      nodes.lon.push_back(xcoords[k]);
      nodes.lat.push_back(ycoords[k]);
    }
    if (nodes.size() == 0)
      return;
    nodes.value.assign(nodes.size(), missing);
    nodes.direction.assign(nodes.size(), missing);
    nodes.land.assign(nodes.size(), 0);
    Fmi::check_cancelled();

    if (useGrid())
      readGrid(nodes, theState);
    else
      readQuerydata(nodes, q);

    // The values in the units of the classes, and the directions as vectors on the screen
    const double xmultiplier = multiplier.value_or(1.0);
    const double xoffset = offset.value_or(0.0);
    const Fmi::CoordinateTransformation from_latlon("WGS84", crs);

    for (std::size_t k = 0; k < nodes.size(); k++)
    {
      if ((k & 1023) == 1023)
        Fmi::check_cancelled();
      if (std::isnan(nodes.value[k]))
        continue;
      // Rounded so that noise in the last bits cannot make adjoining images differ
      const double value = std::round(1000 * (xmultiplier * nodes.value[k] + xoffset)) / 1000;

      double dx = 0;
      double dy = 0;
      if (!std::isnan(nodes.direction[k]))
      {
        // The azimuth of true north on the map turns compass directions to the screen
        const auto north = Fmi::OGR::gridNorth(from_latlon, nodes.lon[k], nodes.lat[k]);
        if (north)
        {
          const double azimuth = (nodes.direction[k] + 180 + *north) * pi / 180;
          dx = std::sin(azimuth);
          dy = -std::cos(azimuth);
        }
      }

      const auto ix = static_cast<int>(nodes.position[k] % columns);
      const auto iy = static_cast<int>(nodes.position[k] / columns);
      grid.set(ix, iy, value, dx, dy);
      grid.setLand(ix, iy, nodes.land[k] != 0);
    }

    // The drawings
    Pictorial::Ink ink(ox, oy);
    if (subject == Subject::Waves)
      Pictorial::drawWaves(ink, grid, lattice, cells, waves);
    else
      Pictorial::drawWind(ink, grid, lattice, cells, wind);

    // A calm sea or a light wind draws nothing
    if (ink.empty())
      return;

    addCss(theGlobals, theState);
    addClipRect(theLayersCdt, theGlobals, box, theState);

    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";
    group_cdt["end"] = "</g>";
    theState.addAttributes(theGlobals, group_cdt, attributes);
    group_cdt["cdata"] = ink.svg();
    theLayersCdt.PushBack(group_cdt);
  }
  catch (...)
  {
    Fmi::rethrow_if_cancelled();
    throw Fmi::Exception::Trace(BCP, "Pictorial layer generation failed!")
        .addParameter("qid", qid)
        .addParameter("Producer", paraminfo.producer.value_or(""));
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The drawings have no features to tell about
 */
// ----------------------------------------------------------------------

void PictorialLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */) {}

// ----------------------------------------------------------------------
/*!
 * \brief Extract information on used parameters
 */
// ----------------------------------------------------------------------

void PictorialLayer::addGridParameterInfo(ParameterInfos& infos, const State& /* theState */) const
{
  for (const auto& name : parameterNames())
  {
    ParameterInfo info(name);
    info.producer = paraminfo.producer;
    info.level = paraminfo.level;
    add(infos, info);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value for the layer
 */
// ----------------------------------------------------------------------

std::size_t PictorialLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);

    if (!useGrid())
    {
      auto model_hash = getModelHashValue(theState);
      if (model_hash)
        Fmi::hash_combine(hash, *model_hash);
    }

    Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(subject)));
    if (subject == Subject::Waves)
      Fmi::hash_combine(hash, countParameterHash(theState, paraminfo.parameter));
    Fmi::hash_combine(hash, countParameterHash(theState, direction));
    Fmi::hash_combine(hash, countParameterHash(theState, speed));
    Fmi::hash_combine(hash, countParameterHash(theState, u));
    Fmi::hash_combine(hash, countParameterHash(theState, v));
    Fmi::hash_combine(hash, countParameterHash(theState, landparameter));

    Fmi::hash_combine(hash, Fmi::hash_value(lattice.spacing));
    Fmi::hash_combine(hash, Fmi::hash_value(lattice.pattern));

    if (subject == Subject::Waves)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(waves.classes));
      Fmi::hash_combine(hash, Fmi::hash_value(waves.scale));
      Fmi::hash_combine(hash, Fmi::hash_value(waves.minheight));
      Fmi::hash_combine(hash, Fmi::hash_value(waves.maxheight));
      Fmi::hash_combine(hash, Fmi::hash_value(waves.skew));
    }
    else
    {
      Fmi::hash_combine(hash, Fmi::hash_value(wind.classes));
      Fmi::hash_combine(hash, Fmi::hash_value(wind.land));
      Fmi::hash_combine(hash, Fmi::hash_value(wind.landLimit));
      Fmi::hash_combine(hash, Fmi::hash_value(wind.landScale));
    }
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
