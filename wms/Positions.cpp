#include "Positions.h"
#include "AroundGlobe.h"
#include "Hash.h"
#include "Location.h"
#include "Projection.h"
#include "State.h"
#include "Station.h"
#include <engines/geonames/Engine.h>
#include <engines/gis/Engine.h>
#include <engines/querydata/Engine.h>
#include <engines/querydata/ParameterOptions.h>
#include <gis/Box.h>
#include <gis/CoordinateMatrix.h>
#include <gis/CoordinateTransformation.h>
#include <gis/OGR.h>
#include <gis/SpatialReference.h>
#include <grid-files/common/Coordinate.h>
#include <grid-files/identification/GridDef.h>
#include <json/value.h>
#include <locus/QueryOptions.h>
#include <macgyver/Cancellation.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/NearTree.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeFormatter.h>
#include <newbase/NFmiGlobals.h>
#include <newbase/NFmiMetTime.h>
#include <spine/Convenience.h>
#include <spine/Location.h>
#include <spine/Parameter.h>
#include <timeseries/ParameterFactory.h>
#include <timeseries/TimeSeries.h>
#include <timeseries/TimeSeriesInclude.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <locale>
#include <memory>
#include <variant>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{

namespace
{

// For NearTree calculations
class XY
{
 public:
  XY(double theX, double theY) : itsX(theX), itsY(theY) {}
  double x() const { return itsX; }
  double y() const { return itsY; }

 private:
  double itsX;
  double itsY;
};

// ----------------------------------------------------------------------
/*!
 * \brief Length of a segment
 */
// ----------------------------------------------------------------------

double length(double x1, double y1, double x2, double y2)
{
  return sqrt((x1 - x2) * (x1 - x2) + (y1 - y2) * (y1 - y2));
}

// ----------------------------------------------------------------------
/*!
 * \brief Test if the given graticule cell overlaps the bounding box
 */
// ----------------------------------------------------------------------

bool overlaps(const Fmi::Box& theBox,
              double x1,
              double y1,
              double x2,
              double y2,
              double x3,
              double y3,
              double x4,
              double y4)
{
  try
  {
    // extent of the grid cell
    double xmin = std::min(std::min(x1, x3), std::min(x2, x4));
    double xmax = std::max(std::max(x1, x3), std::max(x2, x4));
    double ymin = std::min(std::min(y1, y3), std::min(y2, y4));
    double ymax = std::max(std::max(y1, y3), std::max(y2, y4));

    // intersection with the box
    xmin = std::max(xmin, 0.0);
    xmax = std::min(xmax, static_cast<double>(theBox.width()));
    ymin = std::max(ymin, 0.0);
    ymax = std::min(ymax, static_cast<double>(theBox.height()));

    // is the intersection non-empty?
    return (xmax > xmin && ymax > ymin);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Apply direction based adjustments to the selected positions
 *
 * We know that only direction or u- and v-components are set
 */
// ----------------------------------------------------------------------

void apply_direction_offsets(Positions::Points& thePoints,
                             const Engine::Querydata::Q& theQ,
                             const Fmi::DateTime& theTime,
                             int theOffset,
                             int theRotation,
                             const std::string& theDirection,
                             const std::string& theU,
                             const std::string& theV)
{
  try
  {
    if (theOffset == 0 || !theQ)
      return;

    auto& q = *theQ;

    const double pi = 3.141592658979323;

    if (!theDirection.empty())
    {
      auto param = TS::ParameterFactory::instance().parse(theDirection);
      if (!q.param(param.number()))
        throw Fmi::Exception(
            BCP, "Parameter '" + theDirection + "' is not available for position selection!");

      std::size_t counter = 0;
      for (auto& point : thePoints)
      {
        if ((++counter & 63) == 0)
          Fmi::check_cancelled();

        double dir = q.interpolate(point.latlon, theTime, 180);
        if (dir != kFloatMissing)
        {
          point.x += lround(theOffset * cos((dir + 90 + theRotation) * pi / 180.0));
          point.y += lround(theOffset * sin((dir + 90 + theRotation) * pi / 180.0));
        }
      }
    }
    else
    {
      auto uparam = TS::ParameterFactory::instance().parse(theU);
      auto vparam = TS::ParameterFactory::instance().parse(theV);

      // Q API SUCKS
      std::shared_ptr<Fmi::TimeFormatter> timeformatter(Fmi::TimeFormatter::create("iso"));
      Fmi::LocalDateTime localdatetime(theTime, Fmi::TimeZonePtr::utc);
      std::string tmp;
      const auto& mylocale = std::locale::classic();
      NFmiPoint dummy;

      std::size_t counter = 0;
      for (auto& point : thePoints)
      {
        if ((++counter & 63) == 0)
          Fmi::check_cancelled();

        // Q API SUCKS

        Spine::Location loc(point.latlon.X(), point.latlon.Y());

        auto up = Engine::Querydata::ParameterOptions(
            uparam, tmp, loc, tmp, tmp, *timeformatter, tmp, tmp, mylocale, tmp, false, 0, dummy);
        auto uresult = q.value(up, localdatetime);

        auto vp = Engine::Querydata::ParameterOptions(
            vparam, tmp, loc, tmp, tmp, *timeformatter, tmp, tmp, mylocale, tmp, false, 0, dummy);
        auto vresult = q.value(vp, localdatetime);

        const double* u_ptr = std::get_if<double>(&uresult);
        const double* v_ptr = std::get_if<double>(&vresult);
        if (u_ptr && v_ptr)
        {
          auto uspd = *u_ptr;
          auto vspd = *v_ptr;

          if (uspd != kFloatMissing && vspd != kFloatMissing && (uspd != 0 || vspd != 0))
          {
            double dir = fmod(180 + 180 / pi * atan2(uspd, vspd), 360);
            point.x += lround(theOffset * cos((dir + 90 + theRotation) * pi / 180.0));
            point.y += lround(theOffset * sin((dir + 90 + theRotation) * pi / 180.0));
          }
        }
      }
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// Search the station from geonames, reporting stations which are not found
Spine::LocationList search_station(const Engine::Geonames::Engine& geonames,
                                   Locus::QueryOptions& options,
                                   const Station& station)
{
  Spine::LocationList places;

  if (station.fmisid)
  {
    options.SetLanguage("fmisid");
    places = geonames.nameSearch(options, Fmi::to_string(*station.fmisid));
    if (places.empty())
      std::cerr << Spine::log_time_str() << " WMS could not find fmisid " << *station.fmisid
                << '\n';
  }
  else if (station.wmo)
  {
    options.SetLanguage("wmo");
    places = geonames.nameSearch(options, Fmi::to_string(*station.wmo));
    if (places.empty())
      std::cerr << Spine::log_time_str() << " WMS could not find wmo " << *station.wmo << '\n';
  }
  else if (station.lpnn)
  {
    options.SetLanguage("lpnn");
    places = geonames.nameSearch(options, Fmi::to_string(*station.lpnn));
    if (places.empty())
      std::cerr << Spine::log_time_str() << " WMS could not find lpnn " << *station.lpnn << '\n';
  }
  else if (station.geoid)
  {
    places = geonames.idSearch(options, *station.geoid);
    if (places.empty())
      std::cerr << Spine::log_time_str() << " WMS could not find geoid " << *station.geoid << '\n';
  }
  else if (station.longitude || station.latitude)
  {
    throw Fmi::Exception(
        BCP, "Use latlon instead of station layout for forecast data when listing coordinates");
  }
  else
    throw Fmi::Exception(BCP, "Station ID not set in the configuration");

  return places;
}

// Parse the name of a positions layout
Positions::Layout parse_layout(const std::string& tmp)
{
  if (tmp == "grid")
    return Positions::Layout::Grid;
  if (tmp == "data")
    return Positions::Layout::Data;
  if (tmp == "graticule")
    return Positions::Layout::Graticule;
  if (tmp == "graticulefill")
    return Positions::Layout::GraticuleFill;
  if (tmp == "keyword")
    return Positions::Layout::Keyword;
  if (tmp == "latlon")
    return Positions::Layout::LatLon;
  if (tmp == "station")
    return Positions::Layout::Station;
  throw Fmi::Exception(BCP, "Unknown layout type for positions: '" + tmp + "'!");
}

// Collects graticule fill points rejecting points too close to the ones already selected
struct FillPointCollector
{
  const Positions& positions;
  const Fmi::CoordinateTransformation& transformation;
  const Fmi::Box& box;
  bool forecastMode;
  double mindistance;
  int deltax;
  int deltay;
  Positions::Points& points;
  Fmi::NearTree<XY> selected_coordinates;

  // Add a point in pixel coordinates unless it is too close to an earlier one
  void addProjected(double newx, double newy, double newlon, double newlat)
  {
    XY xy(newx, newy);
    auto match = selected_coordinates.nearest(xy, mindistance);
    if (!match)
    {
      points.emplace_back(newx, newy, NFmiPoint(newlon, newlat), deltax, deltay);
      selected_coordinates.insert(xy);
    }
  }

  // Add a geographic point if it is inside the desired areas. Returns false if the
  // point could not be projected.
  bool add(double newlon, double newlat)
  {
    double newx = newlon;
    double newy = newlat;

    if (!transformation.transform(newx, newy))
      return false;

    // Skip if not inside desired areas. The shapes and isobands are in world coordinates.
    const bool ok = positions.inside(newx, newy, forecastMode);
    box.transform(newx, newy);
    if (ok)
      addProjected(newx, newy, newlon, newlat);
    return true;
  }
};

// Project the corners of a graticule cell to pixel coordinates
bool project_cell_corners(const Fmi::CoordinateTransformation& transformation,
                          const Fmi::Box& box,
                          double& x1,
                          double& y1,
                          double& x2,
                          double& y2,
                          double& x3,
                          double& y3,
                          double& x4,
                          double& y4)
{
  // to projection coordinates
  if (!transformation.transform(x1, y1))
    return false;
  if (!transformation.transform(x2, y2))
    return false;
  if (!transformation.transform(x3, y3))
    return false;
  if (!transformation.transform(x4, y4))
    return false;

  // to pixel coordinates
  box.transform(x1, y1);
  box.transform(x2, y2);
  box.transform(x3, y3);
  box.transform(x4, y4);
  return true;
}

// Generate the points of a graticule cell. We output only the bottom and left edges and
// the inner points.
void add_graticule_cell_points(FillPointCollector& collector, int lon, int lat, int size)
{
  double x1 = lon;         // p3---p4
  double y1 = lat;         // |    |
  double x2 = lon + size;  // p1---p2
  double y2 = lat;
  double x3 = lon;
  double y3 = lat + size;
  double x4 = lon + size;
  double y4 = lat + size;

  if (!project_cell_corners(
          collector.transformation, collector.box, x1, y1, x2, y2, x3, y3, x4, y4))
    return;

  // We make the assumption that the bounding box very closely
  // matches the bounding box formed by the graticule cell.
  // One could use a margin-setting to allow positions slightly
  // outside the box to fix that.

  if (!overlaps(collector.box, x1, y1, x2, y2, x3, y3, x4, y4))
    return;

  const double mindistance = collector.mindistance;

  double bottom = length(x1, y1, x2, y2);
  double left = length(x1, y1, x3, y3);
  double top = length(x3, y3, x4, y4);
  double right = length(x2, y2, x4, y4);

  int nbottom = std::floor(bottom / mindistance);
  int nleft = std::floor(left / mindistance);
  int ntop = std::floor(top / mindistance);
  int nright = std::floor(right / mindistance);

  int nparallel = std::min(nbottom, ntop);
  int nmeridian = std::min(nleft, nright);

  // Left edge

  for (int j = 0; j < nleft; j++)
    collector.add(lon, lat + 1.0 * j / nleft * size);

  // Bottom edge
  for (int i = 1; i < nbottom; i++)
  {
    double newlat = lat;
    if (!collector.add(lon + 1.0 * i / nbottom * size, newlat))
      continue;

    // Handle the south pole only once
    if (newlat == -90)
      break;
  }

  // Inner points

  for (int i = 1; i < nparallel; i++)
    for (int j = 1; j < nmeridian; j++)
      collector.add(lon + 1.0 * i / nparallel * size, lat + 1.0 * j / nmeridian * size);
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize a single setting from JSON
 */
// ----------------------------------------------------------------------

void Positions::initSetting(const std::string& name, Json::Value& json, const Config& theConfig)
{
  if (name == "layout")
    layout = parse_layout(json.asString());

  else if (name == "x")
    x = json.asInt();
  else if (name == "y")
    y = json.asInt();
  else if (name == "dx")
    dx = json.asInt();
  else if (name == "dy")
    dy = json.asInt();
  else if (name == "ddx")
    ddx = json.asInt();

  else if (name == "xmargin")
    xmargin = json.asInt();
  else if (name == "ymargin")
    ymargin = json.asInt();
  else if (name == "margin")
  {
    xmargin = json.asInt();
    ymargin = xmargin;
  }

  else if (name == "directionoffset")
    directionoffset = json.asInt();
  else if (name == "rotate")
    rotate = json.asInt();
  else if (name == "direction")
    direction = json.asString();
  else if (name == "u")
    u = json.asString();
  else if (name == "v")
    v = json.asString();

  else if (name == "size")
    size = json.asUInt();
  else if (name == "step")
    step = json.asUInt();

  else if (name == "mindistance")
    mindistance = json.asDouble();

  else if (name == "keyword")
    keyword = json.asString();

  else if (name == "locations")
    locations.init(json, theConfig);

  else if (name == "stations")
    stations.init(json, theConfig);

  else if (name == "outside")
  {
    outsidemap = Map();
    outsidemap->init(json, theConfig);
  }
  else if (name == "inside")
  {
    insidemap = Map();
    insidemap->init(json, theConfig);
  }
  else if (name == "intersect")
    intersections.init(json, theConfig);

  else
    throw Fmi::Exception(BCP, "Positions does not have a setting named '" + name + "'!");
}

// ----------------------------------------------------------------------
/*!
 * \brief Validate the settings
 */
// ----------------------------------------------------------------------

void Positions::validate() const
{
  if (size <= 0)
    throw Fmi::Exception(BCP, "Positions size-setting must be nonnegative!");

  if (step <= 0)
    throw Fmi::Exception(BCP, "Positions step-setting must be nonnegative!");

  if (step > size)
    throw Fmi::Exception(BCP, "Positions step-setting must be smaller than the size-setting!");

  if (180 % step != 0)
    throw Fmi::Exception(BCP, "Positions step-size must divide 180 degrees evenly");

  // The grid layouts cover the margins too, so a huge margin would generate a huge number of
  // points. The layer margins have the same limit.
  if (std::abs(xmargin) > 1000 || std::abs(ymargin) > 1000)
    throw Fmi::Exception(BCP, "Positions margins must not exceed 1000 pixels");

  // we cannot allow stuff like 1e-6, that'll generate a huge amounts of points
  if (mindistance < 2)
    throw Fmi::Exception(BCP, "Minimum distance between positions must be at least 2 pixels!");

  if (!direction.empty() && (!u.empty() || !v.empty()))
    throw Fmi::Exception(
        BCP, "Cannot specify position offsets using both direction and the u- and v-components!");

  if ((!u.empty() && v.empty()) || (!v.empty() && u.empty()))
    throw Fmi::Exception(BCP,
                         "Cannot specify only one of u- and v-components for position offsets!");

  if (directionoffset != 0 && direction.empty() && u.empty() && v.empty())
    throw Fmi::Exception(BCP,
                         "Must specify direction parameter for direction offset of positions!");
}

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void Positions::init(Json::Value& theJson, const Config& theConfig)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Positions JSON is not a JSON object!");

    // Iterate through all the members

    const auto members = theJson.getMemberNames();
    for (const auto& name : members)
    {
      initSetting(name, theJson[name], theConfig);
    }

    validate();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Initialize the geometries to be used for intersections
 */
// ----------------------------------------------------------------------

void Positions::init(const std::optional<std::string>& theProducer,
                     const Projection& theProjection,
                     const Fmi::DateTime& theTime,
                     const State& theState,
                     bool theGridSource)
{
  try
  {
    // For applying directional corrections to positions
    time = theTime;

    // Needed engines
    geonames = &theState.getGeoEngine();
    gisengine = &theState.getGisEngine();

    // Initialize clipping shapes

    if (insidemap)
    {
      inshape = gisengine->getShape(&theProjection.getCRS(),
                                    insidemap->optionsFor(theProjection.getBox()));
      if (!inshape)
        throw Fmi::Exception(BCP, "Positions received empty inside-shape from database!");

      // Around the globe like the data in maps beyond the antimeridian
      inshape = copy_around_globe(inshape, theProjection.getCRS(), theProjection.getBox());

      // This does not obey layer margins, hence we disable this speed optimization
      // inshape.reset(Fmi::OGR::polyclip(*inshape, theProjection.getBox()));
    }

    if (outsidemap)
    {
      outshape = gisengine->getShape(&theProjection.getCRS(),
                                     outsidemap->optionsFor(theProjection.getBox()));
      outshape = copy_around_globe(outshape, theProjection.getCRS(), theProjection.getBox());

      // This does not obey layer margins, hence we disable this speed optimization
      // if (outshape)
      // outshape.reset(Fmi::OGR::polyclip(*outshape, theProjection.getBox()));
    }

    if (theGridSource)
      intersections.init(theProducer, theState.getGridEngine(), theProjection, theTime, theState);
    else
      intersections.init(theProducer, theProjection, theTime, theState);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Add layer margins to position margins
 */
// ----------------------------------------------------------------------

void Positions::addMargins(int theXMargin, int theYMargin)
{
  xmargin = std::max(xmargin, theXMargin);
  ymargin = std::max(ymargin, theYMargin);
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the locations to be rendered
 */
// ----------------------------------------------------------------------

Positions::Points Positions::getPoints(const Engine::Querydata::Q& theQ,
                                       const Fmi::SpatialReference& theCRS,
                                       const Fmi::Box& theBox,
                                       bool forecastMode,
                                       const State& theState) const
{
  try
  {
    switch (layout)
    {
      case Layout::Grid:
        return getGridPoints(theQ, theCRS, theBox, forecastMode);
      case Layout::Data:
        return getDataPoints(theQ, theCRS, theBox, forecastMode, theState);
      case Layout::Graticule:
        return getGraticulePoints(theQ, theCRS, theBox, forecastMode);
      case Layout::GraticuleFill:
        return getGraticuleFillPoints(theQ, theCRS, theBox, forecastMode);
      case Layout::Keyword:
        return getKeywordPoints(theQ, theCRS, theBox, forecastMode);
      case Layout::LatLon:
        return getLatLonPoints(theQ, theCRS, theBox, forecastMode);
      case Layout::Station:
        return getStationPoints(theQ, theCRS, theBox, forecastMode);
    }
    // Dummy to prevent g++ from complaining
    return {};
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the locations to be rendered
 */
// ----------------------------------------------------------------------

Positions::Points Positions::getPoints(const char* originalCrs,
                                       int originalWidth,
                                       int originalHeight,
                                       uint originalGeometryId,
                                       const Fmi::SpatialReference& theCRS,
                                       const Fmi::Box& theBox) const
{
  try
  {
    switch (layout)
    {
      case Layout::Grid:
        return getGridPoints(nullptr, theCRS, theBox, true);
      case Layout::Data:
        return getDataPoints(
            originalCrs, originalWidth, originalHeight, originalGeometryId, theCRS, theBox);
      case Layout::Graticule:
        return getGraticulePoints(nullptr, theCRS, theBox, true);
      case Layout::GraticuleFill:
        return getGraticuleFillPoints(nullptr, theCRS, theBox, true);
      case Layout::Keyword:
        return getKeywordPoints(nullptr, theCRS, theBox, true);
      case Layout::LatLon:
        return getLatLonPoints(nullptr, theCRS, theBox, true);
      case Layout::Station:
        return getStationPoints(nullptr, theCRS, theBox, true);
    }
    // Dummy to prevent g++ from complaining
    return {};
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate a grid of locations
 */
// ----------------------------------------------------------------------

Positions::Points Positions::getGridPoints(const Engine::Querydata::Q& theQ,
                                           const Fmi::SpatialReference& theCRS,
                                           const Fmi::Box& theBox,
                                           bool forecastMode) const
{
  try
  {
    // Get the data projection

    Fmi::CoordinateTransformation transformation(theCRS, "WGS84");

    // Use defaults for this layout if nothing is specified

    if (!!dx && *dx <= 0)
      throw Fmi::Exception(BCP, "Positions dx-setting must be nonnegative for grid-layouts!");

    if (!!dy && *dy <= 0)
      throw Fmi::Exception(BCP, "Positions dy-setting must be nonnegative for grid-layouts!");

    int xstart = (!!x ? *x : 5);
    int ystart = (!!y ? *y : 5);
    int deltax = (!!dx ? *dx : 20);
    int deltay = (!!dy ? *dy : 20);
    int deltaxx = (!!ddx ? *ddx : 0);

    // Sanity check
    if (deltaxx >= deltax)
      throw Fmi::Exception(BCP, "ddx must be smaller than dx when generating a grid layout!");

    // Generate the grid coordinates

    Points points;

    // Cover margins too
    while (xstart - deltax >= -xmargin)
      xstart -= deltax;
    while (ystart - deltay >= -ymargin)
      ystart -= deltay;

    int row = 0;

    // TODO(mheiskan): Must alter these if there is a margin
    const int height = theBox.height();
    const int width = theBox.width();

    // This is for backwards compatibility - original code which did not handle
    // the margins had a logic error
    xstart -= deltaxx;

    for (int ypos = ystart; ypos <= (height + ymargin); ypos += deltay)
    {
      // Stagger every other row
      if (row++ % 2 == 0)
        xstart += deltaxx;
      else
        xstart -= deltaxx;

      for (int xpos = xstart; xpos <= (width + xmargin); xpos += deltax)
      {
        // Convert pixel coordinate to world coordinate (or latlon for geographic spatial
        // references)
        auto xcoord = static_cast<double>(xpos);
        auto ycoord = static_cast<double>(ypos);

        theBox.itransform(xcoord, ycoord);

        // Skip if the coordinate is outside the desired shapes

        if (!inside(xcoord, ycoord, forecastMode))
          continue;

        // Convert world coordinate to latlon, skipping points which cannot be handled

        if (!transformation.transform(xcoord, ycoord))
          continue;

        points.emplace_back(xpos, ypos, NFmiPoint(xcoord, ycoord));
      }
    }

    apply_direction_offsets(points, theQ, time, directionoffset, rotate, direction, u, v);

    return points;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate querydata locations
 */
// ----------------------------------------------------------------------

Positions::Points Positions::getDataPoints(const Engine::Querydata::Q& theQ,
                                           const Fmi::SpatialReference& theCRS,
                                           const Fmi::Box& theBox,
                                           bool forecastMode,
                                           const State& theState) const
{
  // Cannot generate any points without any querydata. If layout=data,
  // the layers will handle stations and flashes by themselves.

  if (!theQ)
    return {};

  try
  {
    // We need querydata coordinates in image world coordinates (theCRS). The engine caches the
    // result.

    const auto& qengine = theState.getQEngine();

    const auto latlons_ptr = qengine.getWorldCoordinates(theQ, "WGS84");
    if (!latlons_ptr)
      throw Fmi::Exception(BCP, "Latlon coordinates not available for the chosen data");
    const auto& latlons = *latlons_ptr;

    const auto coords_ptr = qengine.getWorldCoordinates(theQ, theCRS);
    if (!coords_ptr)
      throw Fmi::Exception(BCP, "Failed to get data coordinates in the chosen spatial reference");
    const auto& coords = *coords_ptr;

    // Generate the image coordinates

    Points points;

    for (auto j = 0UL; j < latlons.height(); j++)
    {
      Fmi::check_cancelled();
      for (auto i = 0UL; i < latlons.width(); i++)
      {
        double xcoord = coords.x(i, j);
        double ycoord = coords.y(i, j);

        if (std::isnan(xcoord) || std::isnan(ycoord))
          continue;

        // The shapes and isobands are in image world coordinates
        const bool ok = inside(xcoord, ycoord, forecastMode);

        // Image world coordinate to pixel coordinate
        theBox.transform(xcoord, ycoord);

        int deltax = 0;
        if (dx)
          deltax += *dx;
        int deltay = 0;
        if (dy)
          deltay += *dy;

        // Skip if not inside desired shapes

        NFmiPoint latlon(latlons.x(i, j), latlons.y(i, j));
        if (ok)
          points.emplace_back(xcoord, ycoord, latlon, deltax, deltay);
      }
    }

    apply_direction_offsets(points, theQ, time, directionoffset, rotate, direction, u, v);

    return points;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

Positions::Points Positions::getDataPoints(const char* /* originalCrs */,
                                           int originalWidth,
                                           int originalHeight,
                                           uint originalGeometryId,
                                           const Fmi::SpatialReference& theCRS,
                                           const Fmi::Box& theBox) const
{
  try
  {
    // Create the coordinate transformation from image world coordinates
    // to querydata world coordinates

    Fmi::CoordinateTransformation transformation("WGS84", theCRS);
    Fmi::CoordinateTransformation transformation2(theCRS, "WGS84");

    int deltax = (!!dx ? *dx : 10);
    int deltay = (!!dy ? *dy : 10);

    T::Coordinate_svec originalCoordinates;
    if (originalGeometryId > 0)
      originalCoordinates =
          Identification::gridDef.getGridLatLonCoordinatesByGeometryId(originalGeometryId);

    Points points;
    if (originalCoordinates)
    {
      // TODO: This should be optimized for speed like get above getDataPoints method
      // by doing all the projections with one call, and preferably using an engine which
      // could cache the results.

      uint pos = 0;
      uint sz = originalCoordinates->size();
      for (int y = 0; y < originalHeight; y = y + deltay)
      {
        Fmi::check_cancelled();
        for (int x = 0; x < originalWidth; x = x + deltax)
        {
          pos = y * originalWidth + x;
          if (pos < sz)
          {
            auto cc = (*originalCoordinates)[pos];

            // The shapes are in image world coordinates
            double xx = cc.x();
            double yy = cc.y();
            if (transformation.transform(xx, yy) && inside(xx, yy, false))
            {
              double xp = xx;
              double yp = yy;

              theBox.transform(xp, yp);

              NFmiPoint coordinate(cc.x(), cc.y());
              points.emplace_back(xp, yp, coordinate, deltax, deltay);
            }
          }
        }
      }
    }
    return points;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate graticule locations
 */
// ----------------------------------------------------------------------

Positions::Points Positions::getGraticulePoints(const Engine::Querydata::Q& theQ,
                                                const Fmi::SpatialReference& theCRS,
                                                const Fmi::Box& theBox,
                                                bool forecastMode) const
{
  try
  {
    // First generate the candidates so we can project them all at once for speed

    std::vector<double> longitudes;
    std::vector<double> latitudes;
    longitudes.reserve(360 / step);
    latitudes.reserve(180 / step);

    // This loop order makes it easier to handle the poles only once
    for (int lat = -90; lat <= 90; lat += step)
      for (int lon = -180; lon < 180; lon += step)
      {
        if (lon % size == 0 || lat % size == 0)
        {
          longitudes.push_back(lon);
          latitudes.push_back(lat);
        }
        // Handle the poles only once
        if (lat == -90 || lat == 90)
          break;
      }

    // Create the coordinate transformation from WGS84 to projection coordinates

    Fmi::CoordinateTransformation transformation("WGS84", theCRS);

    auto xcoord = longitudes;
    auto ycoord = latitudes;
    transformation.transform(xcoord, ycoord);

    // Generate the graticule coordinates.

    Points points;

    // This loop order makes it easier to handle the poles only once
    for (auto i = 0UL; i < xcoord.size(); i++)
    {
      // Skip if not inside desired areas. The shapes and isobands are in world coordinates.
      const bool ok = inside(xcoord[i], ycoord[i], forecastMode);

      // world coordinate to pixel coordinate

      theBox.transform(xcoord[i], ycoord[i]);

      int deltax = 0;
      if (dx)
        deltax += *dx;

      int deltay = 0;
      if (dy)
        deltay += *dy;

      if (ok)
        points.emplace_back(
            xcoord[i], ycoord[i], NFmiPoint(longitudes[i], latitudes[i]), deltax, deltay);
    }

    apply_direction_offsets(points, theQ, time, directionoffset, rotate, direction, u, v);

    return points;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate graticule fill locations
 *
 */
// ----------------------------------------------------------------------

Positions::Points Positions::getGraticuleFillPoints(const Engine::Querydata::Q& theQ,
                                                    const Fmi::SpatialReference& theCRS,
                                                    const Fmi::Box& theBox,
                                                    bool forecastMode) const
{
  try
  {
    // Create the coordinate transformation from WGS84 to projection coordinates

    Fmi::CoordinateTransformation transformation("WGS84", theCRS);

    // Generate the graticule coordinates. Algorithm:
    //
    // 1. Loop over all graticule cells
    // 2. Project the 4 corner coordinates
    // 3. If the cell overlaps the output
    //    a) calculate how many points would fit onto each edge
    //    b) generate the points for the edges
    //    c) choose the minimum of the number of points generated for the top & bottom edges
    //    d) choose the minimum of the number of points generated for the left & right edges
    //    e) generate the points inside the cell using dimensions determined in c) and d)
    //
    // Details: - we start from bottom left, and output only bottom & left edges.
    //          - the poles are handled separately

    Points points;

    int deltax = 0;
    if (dx)
      deltax += *dx;
    int deltay = 0;
    if (dy)
      deltay += *dy;

    // Do not allow too close pixels
    FillPointCollector collector{
        *this, transformation, theBox, forecastMode, mindistance, deltax, deltay, points, {}};

    for (int lat = -90; lat < 90; lat += size)
      for (int lon = -180; lon < 180; lon += size)
        add_graticule_cell_points(collector, lon, lat, size);

    // All that remains is the north pole
    collector.add(0, 90);

    apply_direction_offsets(points, theQ, time, directionoffset, rotate, direction, u, v);

    return points;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate keyword locations
 */
// ----------------------------------------------------------------------

Positions::Points Positions::getKeywordPoints(const Engine::Querydata::Q& theQ,
                                              const Fmi::SpatialReference& theCRS,
                                              const Fmi::Box& theBox,
                                              bool forecastMode) const
{
  try
  {
    // Read the keyword

    if (keyword.empty())
      throw Fmi::Exception(
          BCP, "No keyword given when trying to use a keyword for location definitions!");

    Locus::QueryOptions options;
    auto locations = geonames->keywordSearch(options, keyword);

    // Project the coordinates just once

    std::vector<double> longitudes;
    std::vector<double> latitudes;
    longitudes.reserve(locations.size());
    latitudes.reserve(locations.size());

    for (const auto& location : locations)
    {
      longitudes.push_back(location->longitude);
      latitudes.push_back(location->latitude);
    }

    // Keyword locations are in WGS84

    Fmi::CoordinateTransformation transformation("WGS84", theCRS);

    auto xcoord = longitudes;
    auto ycoord = latitudes;
    transformation.transform(xcoord, ycoord);

    Points points;

    auto i = 0UL;

    for (const auto& location : locations)
    {
      // keyword location latlon
      double lon = location->longitude;
      double lat = location->latitude;

      // Skip if not inside desired areas. The shapes and isobands are in world coordinates.
      const bool ok = inside(xcoord[i], ycoord[i], forecastMode);

      // To pixel coordinate
      theBox.transform(xcoord[i], ycoord[i]);

      int deltax = 0;
      if (dx)
        deltax += *dx;
      int deltay = 0;
      if (dy)
        deltay += *dy;

      if (ok)
        points.emplace_back(xcoord[i], ycoord[i], NFmiPoint(lon, lat), deltax, deltay);

      i++;
    }

    apply_direction_offsets(points, theQ, time, directionoffset, rotate, direction, u, v);

    return points;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate explicit locations
 */
// ----------------------------------------------------------------------

Positions::Points Positions::getLatLonPoints(const Engine::Querydata::Q& theQ,
                                             const Fmi::SpatialReference& theCRS,
                                             const Fmi::Box& theBox,
                                             bool forecastMode) const
{
  try
  {
    Points points;

    if (locations.locations.empty())
      return points;

    // Project the coordinates just once

    std::vector<double> longitudes;
    std::vector<double> latitudes;
    longitudes.reserve(locations.locations.size());
    latitudes.reserve(locations.locations.size());

    for (const auto& location : locations.locations)
    {
      if (!location.longitude || !location.latitude)
        throw Fmi::Exception(BCP, "Incomplete location in the locations list!");

      longitudes.push_back(*location.longitude);
      latitudes.push_back(*location.latitude);
    }

    Fmi::CoordinateTransformation transformation("WGS84", theCRS);
    auto xcoord = longitudes;
    auto ycoord = latitudes;
    transformation.transform(xcoord, ycoord);

    for (auto i = 0UL; i < locations.locations.size(); i++)
    {
      double lon = longitudes[i];
      double lat = latitudes[i];

      // The shapes and isobands are in world coordinates
      const bool ok = inside(xcoord[i], ycoord[i], forecastMode);

      // To pixel coordinate
      theBox.transform(xcoord[i], ycoord[i]);

      // Global position adjustment
      int deltax = 0;
      if (dx)
        deltax += *dx;

      int deltay = 0;
      if (dy)
        deltay = *dy;

      // Individual adjustments
      const auto& location = locations.locations[i];
      if (location.dx)
        deltax += *location.dx;

      if (location.dy)
        deltay += *location.dy;

      // Skip if not inside desired areas
      if (ok)
        points.emplace_back(xcoord[i], ycoord[i], NFmiPoint(lon, lat), deltax, deltay);
    }

    apply_direction_offsets(points, theQ, time, directionoffset, rotate, direction, u, v);

    return points;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate station locations
 */
// ----------------------------------------------------------------------

Positions::Points Positions::getStationPoints(const Engine::Querydata::Q& theQ,
                                              const Fmi::SpatialReference& theCRS,
                                              const Fmi::Box& theBox,
                                              bool forecastMode) const
{
  try
  {
    Points points;

    // We pass the station numbers directly to obsengine

    if (!forecastMode)
      return points;

    if (stations.empty())
      return points;

    // Create the coordinate transformation from WGS84 to projection coordinates

    Fmi::CoordinateTransformation transformation("WGS84", theCRS);

    Locus::QueryOptions options;
    auto locations = geonames->keywordSearch(options, keyword);

    // This loop order makes it easier to handle the poles only once
    for (const auto& station : stations.stations)
    {
      Fmi::check_cancelled();
      options.SetFeatures("SYNOP");
      Spine::LocationList places = search_station(*geonames, options, station);

      if (places.empty())
        continue;

      // We'll just use the first station instead of checking for duplicates,
      // which should never exist anyway

      auto location = *places.front();

      double lon = location.longitude;
      double lat = location.latitude;

      // To world coordinate
      double xcoord = lon;
      double ycoord = lat;
      if (!transformation.transform(xcoord, ycoord))
        continue;

      // The shapes and isobands are in world coordinates
      const bool ok = inside(xcoord, ycoord, forecastMode);

      // to pixel coordinate
      theBox.transform(xcoord, ycoord);

      // Global position adjustment
      int deltax = 0;

      if (dx)
        deltax += *dx;

      int deltay = 0;
      if (dy)
        deltay += *dy;

      // Individual adjustments
      if (station.dx)
        deltax += *station.dx;

      if (station.dy)
        deltay += *station.dy;

      // Skip if not inside desired areas
      if (ok)
        points.emplace_back(xcoord, ycoord, NFmiPoint(lon, lat), deltax, deltay);
    }

    apply_direction_offsets(points, theQ, time, directionoffset, rotate, direction, u, v);

    return points;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Test if the given point is to be rendered
 */
// ----------------------------------------------------------------------

bool Positions::insideShapes(double theX, double theY) const
{
  try
  {
    if (outshape && Fmi::OGR::inside(*outshape, theX, theY))
      return false;

    if (inshape && !Fmi::OGR::inside(*inshape, theX, theY))
      return false;

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Test if the given point is to be rendered
 */
// ----------------------------------------------------------------------

bool Positions::inside(double theX, double theY, bool forecastMode) const
{
  try
  {
    if (!insideShapes(theX, theY))
      return false;

    if (!forecastMode)
      return true;

    return intersections.inside(theX, theY);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Test if the given point is to be rendered or filtered out
 */
// ----------------------------------------------------------------------

bool Positions::inside(double theX,
                       double theY,
                       const Intersections::IntersectValues& theValues) const
{
  try
  {
    if (outshape && Fmi::OGR::inside(*outshape, theX, theY))
      return false;

    if (inshape && !Fmi::OGR::inside(*inshape, theX, theY))
      return false;

    return intersections.inside(theValues);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t Positions::hash_value(const State& theState) const
{
  try
  {
    auto hash = Fmi::hash_value(static_cast<int>(layout));

    Fmi::hash_combine(hash, Fmi::hash_value(x));
    Fmi::hash_combine(hash, Fmi::hash_value(y));
    Fmi::hash_combine(hash, Fmi::hash_value(dx));
    Fmi::hash_combine(hash, Fmi::hash_value(dy));
    Fmi::hash_combine(hash, Fmi::hash_value(ddx));

    Fmi::hash_combine(hash, Fmi::hash_value(size));

    Fmi::hash_combine(hash, Fmi::hash_value(step));

    Fmi::hash_combine(hash, Fmi::hash_value(mindistance));

    Fmi::hash_combine(hash, Fmi::hash_value(keyword));

    Fmi::hash_combine(hash, Dali::hash_value(locations, theState));
    Fmi::hash_combine(hash, Dali::hash_value(stations, theState));

    Fmi::hash_combine(hash, Fmi::hash_value(directionoffset));
    Fmi::hash_combine(hash, Fmi::hash_value(rotate));
    Fmi::hash_combine(hash, Fmi::hash_value(direction));
    Fmi::hash_combine(hash, Fmi::hash_value(u));
    Fmi::hash_combine(hash, Fmi::hash_value(v));

    Fmi::hash_combine(hash, Dali::hash_value(outsidemap, theState));
    Fmi::hash_combine(hash, Dali::hash_value(insidemap, theState));
    Fmi::hash_combine(hash, Dali::hash_value(intersections, theState));

    Fmi::hash_combine(hash, Fmi::hash_value(xmargin));
    Fmi::hash_combine(hash, Fmi::hash_value(ymargin));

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
