// ======================================================================

#include "Projection.h"
#include "Config.h"
#include "JsonTools.h"
#include "State.h"
#include <boost/algorithm/string.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/math/constants/constants.hpp>
#include <boost/numeric/conversion/cast.hpp>
#include <engines/geonames/Engine.h>
#include <gis/Box.h>
#include <gis/CoordinateTransformation.h>
#include <grid-files/common/GeneralFunctions.h>
#include <grid-files/common/Typedefs.h>
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <newbase/NFmiArea.h>
#include <newbase/NFmiFastQueryInfo.h>
#include <spine/HTTP.h>
#include <spine/Location.h>
#include <cmath>
#include <ogr_spatialref.h>
#include <vector>

namespace
{
// Bounding box settings are checked before they are transformed: GDAL may spend practically
// forever normalizing the longitudes of astronomically large coordinates.
void check_box_setting(const char* theName, double theValue)
{
  if (!std::isfinite(theValue) || std::abs(theValue) > 1e9)  // the user given values
    throw Fmi::Exception(BCP, "Projection bounding box setting is out of range")
        .addParameter(theName, Fmi::to_string(theValue));
}
}  // namespace

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
// ----------------------------------------------------------------------
/*!
 * \brief Initialize the image size from JSON and the request
 */
// ----------------------------------------------------------------------

void Projection::initSize(Json::Value& theJson, const Spine::HTTP::Request& request)
{
  std::optional<std::string> v;

  if (crs && *crs == "data")
  {
    JsonTools::remove_double(size, theJson, "size");

    v = request.getParameter("size");
    if (v)
      size = toDouble(*v);

    if (size && !(*size <= max_size_multiplier))
      throw Fmi::Exception(BCP, "Projection size multiplier is too large")
          .addParameter("size", Fmi::to_string(*size))
          .addParameter("limit", Fmi::to_string(max_size_multiplier));
  }

  if (!size || *size <= 0)
  {
    JsonTools::remove_int(xsize, theJson, "xsize");
    JsonTools::remove_int(ysize, theJson, "ysize");

    v = request.getParameter("xsize");
    if (v)
      xsize = toInt32(*v);

    v = request.getParameter("ysize");
    if (v)
      ysize = toInt32(*v);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Initialize the center from a geoid or a place name
 */
// ----------------------------------------------------------------------

void Projection::initCenter(Json::Value& theJson, const State& theState)
{
  auto json = JsonTools::remove(theJson, "geoid");
  if (!json.isNull())
  {
    const auto& engine = theState.getGeoEngine();
    // TODO(mheiskan): Make the language configurable
    int id = json.asInt();
    auto loc = engine.idSearch(id, "fi");
    if (!loc)
      throw Fmi::Exception(BCP,
                           "Unable to find coordinates for geoid '" + Fmi::to_string(id) + "'");
    latlon_center = true;
    cx = loc->longitude;
    cy = loc->latitude;
  }

  json = JsonTools::remove(theJson, "place");
  if (!json.isNull())
  {
    const auto& engine = theState.getGeoEngine();
    // TODO(mheiskan): Make the language configurable
    std::string name = json.asString();
    auto loc = engine.nameSearch(name, "fi");
    if (!loc)
      throw Fmi::Exception(BCP, "Unable to find coordinates for location '" + name + "'");

    latlon_center = true;
    cx = loc->longitude;
    cy = loc->latitude;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Parse the bounding box, the axis order depends on the CRS
 */
// ----------------------------------------------------------------------

void Projection::parseBBox(const std::string& bbox)
{
  std::vector<std::string> parts;
  boost::algorithm::split(parts, bbox, boost::algorithm::is_any_of(","));
  if (parts.size() != 4)
    throw Fmi::Exception(BCP, "bbox should contain 4 comma separated doubles");

  // for example in EPSG:4326 order of coordinates is changed in WMS
  // for more info: https://trac.osgeo.org/gdal/wiki/rfc20_srs_axes

  OGRSpatialReference spatref;
  if (bboxcrs)
  {
    // SetFromUserInput wants 'EPSGA' - code in order to understand axis ordering
    if (boost::algorithm::starts_with(*bboxcrs, "EPSG:"))
      boost::algorithm::replace_first(*bboxcrs, "EPSG:", "EPSGA:");

    spatref.SetFromUserInput(bboxcrs->c_str(),
                             OGRSpatialReference::SET_FROM_USER_INPUT_LIMITATIONS_get());
    spatref.SetAxisMappingStrategy(OAMS_TRADITIONAL_GIS_ORDER);
  }
  else if (crs)  // may be missing in a product which does not need a projection
  {
    // SetFromUserInput wants 'EPSGA' - code in order to understand axis ordering
    if (boost::algorithm::starts_with(*crs, "EPSG:"))
      boost::algorithm::replace_first(*crs, "EPSG:", "EPSGA:");

    spatref.SetFromUserInput(crs->c_str(),
                             OGRSpatialReference::SET_FROM_USER_INPUT_LIMITATIONS_get());
  }

  bool latLonOrder = spatref.EPSGTreatsAsLatLong() != 0;

  if (latLonOrder)
  {
    y1 = Fmi::stod(parts[0]);
    x1 = Fmi::stod(parts[1]);
    y2 = Fmi::stod(parts[2]);
    x2 = Fmi::stod(parts[3]);
  }
  else
  {
    x1 = Fmi::stod(parts[0]);
    y1 = Fmi::stod(parts[1]);
    x2 = Fmi::stod(parts[2]);
    y2 = Fmi::stod(parts[3]);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Initialize the projection from JSON
 */
// ----------------------------------------------------------------------

void Projection::init(Json::Value& theJson, const State& theState, const Config& theConfig)
{
  try
  {
    maxImageSize = theConfig.maxImageSize();

    if (theJson.isNull())
      return;

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Projection JSON is not a JSON object (name-value pairs)");

    // For later use
    gisengine = &theState.getGisEngine();

    // Extract all the members

    const auto& request = theState.getRequest();

    // No longer needed here, querystring has been processed
    std::string qid;
    JsonTools::remove_string(qid, theJson, "qid");

    JsonTools::remove_string(crs, theJson, "crs");
    JsonTools::remove_string(bboxcrs, theJson, "bboxcrs");

    initSize(theJson, request);

    // Bound the projection image size. These are separate from the width/height
    // request parameters (which the plugin already caps), so without an upper limit
    // here a request such as projection.xsize=100000&projection.ysize=100000 would
    // force a multi-gigabyte allocation. Use the same 10000-pixel hard limit per
    // dimension that the plugin enforces for width/height.
    if ((xsize && (*xsize < 2 || *xsize > max_image_side)) ||
        (ysize && (*ysize < 2 || *ysize > max_image_side)))
      throw Fmi::Exception(BCP, "Projection image size must be between 2x2 and 10000x10000");
    checkSize();

    JsonTools::remove_double(x1, theJson, "x1");
    JsonTools::remove_double(y1, theJson, "y1");
    JsonTools::remove_double(x2, theJson, "x2");
    JsonTools::remove_double(y2, theJson, "y2");
    JsonTools::remove_double(cx, theJson, "cx");
    JsonTools::remove_double(cy, theJson, "cy");
    JsonTools::remove_length_km(resolution, theJson, "resolution");

    // Note: intentionally after cx,cy parsing to enable name overrides

    initCenter(theJson, theState);

    // Note: this must be handled after the CRS variables!

    auto json = JsonTools::remove(theJson, "bbox");
    if (!json.isNull())
      parseBBox(json.asString());

    if (!theJson.empty())
    {
      auto names = theJson.getMemberNames();
      auto namelist = boost::algorithm::join(names, ",");
      throw Fmi::Exception(BCP, "Unknown projection settings: " + namelist);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Validate an image size against the per-side and total pixel limits
 *
 * Doubles are used so that sizes computed from multipliers or aspect
 * ratios can be checked before they are converted to integers.
 */
// ----------------------------------------------------------------------

void Projection::checkSize(double width, double height, unsigned int maxPixels)
{
  if (!(width <= max_image_side) || !(height <= max_image_side))
    throw Fmi::Exception(BCP, "Image size must not exceed 10000x10000")
        .addParameter("width", Fmi::to_string(width))
        .addParameter("height", Fmi::to_string(height));

  if (width * height > maxPixels)
    throw Fmi::Exception(BCP, "Too large image requested")
        .addParameter("width", Fmi::to_string(width))
        .addParameter("height", Fmi::to_string(height))
        .addParameter("limit", Fmi::to_string(maxPixels));
}

void Projection::checkSize() const
{
  checkSize(xsize ? *xsize : 0, ysize ? *ysize : 0, maxImageSize);
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t Projection::hash_value(const State& /* theState */) const
{
  try
  {
    auto hash = Fmi::hash_value(crs);
    Fmi::hash_combine(hash, Fmi::hash_value(size));
    Fmi::hash_combine(hash, Fmi::hash_value(xsize));
    Fmi::hash_combine(hash, Fmi::hash_value(ysize));
    Fmi::hash_combine(hash, Fmi::hash_value(x1));
    Fmi::hash_combine(hash, Fmi::hash_value(y1));
    Fmi::hash_combine(hash, Fmi::hash_value(x2));
    Fmi::hash_combine(hash, Fmi::hash_value(y2));
    Fmi::hash_combine(hash, Fmi::hash_value(cx));
    Fmi::hash_combine(hash, Fmi::hash_value(cy));
    Fmi::hash_combine(hash, Fmi::hash_value(resolution));
    Fmi::hash_combine(hash, Fmi::hash_value(bboxcrs));
    Fmi::hash_combine(hash, Fmi::hash_value(size));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Update area with querydata if necessary
 */
// ----------------------------------------------------------------------

void Projection::update(const Engine::Querydata::Q& theQ)
{
  if (!theQ)
    return;

  try
  {
    if (crs && *crs == "data")
    {
      crs = theQ->SpatialReference().projStr();
      bool no_bbox = (!x1 && !y1 && !x2 && !y2 && !cx && !cy && !resolution && !bboxcrs);

      if (no_bbox)
      {
        auto world1 = theQ->area().XYToWorldXY(theQ->area().BottomLeft());
        auto world2 = theQ->area().XYToWorldXY(theQ->area().TopRight());
        x1 = world1.X();
        y1 = world1.Y();
        x2 = world2.X();
        y2 = world2.Y();
      }

      if (size)
      {
        const double w = C_DOUBLE(theQ->info()->GridXNumber()) * (*size);
        const double h = C_DOUBLE(theQ->info()->GridYNumber()) * (*size);
        checkSize(w, h, maxImageSize);
        xsize = C_INT(w);
        ysize = C_INT(h);
      }

      ogr_crs.reset();
      box.reset();
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Return the spatial reference
 */
// ----------------------------------------------------------------------

const Fmi::SpatialReference& Projection::getCRS() const
{
  try
  {
    prepareCRS();
    if (!ogr_crs)
      throw Fmi::Exception(BCP,
                           "Projection CRS has not been established yet: the image size is "
                           "still to be taken from the data (projection.size is set, but "
                           "xsize/ysize are not, and update() has not been called)");
    return *ogr_crs;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Return the spatial area
 */
// ----------------------------------------------------------------------

const Fmi::Box& Projection::getBox() const
{
  try
  {
    prepareCRS();
    if (!box)
      throw Fmi::Exception(BCP,
                           "Projection bounding box has not been established yet: the image "
                           "size is still to be taken from the data (projection.size is set, "
                           "but xsize/ysize are not, and update() has not been called)");
    return *box;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Validate the bounding box settings, returns true for a full rectangle definition
 */
// ----------------------------------------------------------------------

bool Projection::validateBBox() const
{
  // Are subdefinitions complete?
  bool full_rect_bbox = (x1 && y1 && x2 && y2);
  bool full_center_bbox = (cx && cy && resolution);

  // Are they partial?
  bool partial_rect_bbox = !full_rect_bbox && (x1 || y1 || x2 || y2);
  bool partial_center_bbox = !full_center_bbox && (cx || cy || resolution);

  // Disallow partial definitions
  if (partial_rect_bbox)
    throw Fmi::Exception(BCP, "Partial CRS bounding box given: x1,y1,x2,y2 are needed");
  if (partial_center_bbox)
    throw Fmi::Exception(BCP, "Partial CRS bounding box given: cx,cy,resolution are needed");

  // bbox definition missing completely?
  if (!full_rect_bbox && !full_center_bbox)
    throw Fmi::Exception(BCP,
                         "CRS bounding box missing: x1,y2,x2,y2 or cx,cy,resolution are needed");

// two conflicting definitions is OK, since we create the corners from centered bbox
#if 0
      if(full_rect_bbox && full_center_bbox)
    throw Fmi::Exception(BCP,"CRS bounding box overdefined: use only x1,y2,x2,y2 or cx,cy,resolution");
#endif

  // must give both width and height if centered bbox is given
  if (!full_rect_bbox && full_center_bbox && (!xsize || !ysize))
    throw Fmi::Exception(BCP,
                         "CRS xsize and ysize are required when a centered bounding box is used");

  return full_rect_bbox;
}

// ----------------------------------------------------------------------
/*!
 * \brief Create the box for a rectangular bounding box, and set the resolution
 */
// ----------------------------------------------------------------------

std::shared_ptr<Fmi::Box> Projection::rectBox(
    const Fmi::SpatialReference& srs, double& XMIN, double& YMIN, double& XMAX, double& YMAX) const
{
  std::shared_ptr<Fmi::Box> new_box;

  // rect bounding box

  check_box_setting("x1", *x1);
  check_box_setting("y1", *y1);
  check_box_setting("x2", *x2);
  check_box_setting("y2", *y2);

  XMIN = *x1;
  YMIN = *y1;
  XMAX = *x2;
  YMAX = *y2;

  if (bboxcrs)
  {
    // Reproject corners coordinates from bboxcrs to crs
    Fmi::CoordinateTransformation transformation(*bboxcrs, srs);
    transformation.transform(XMIN, YMIN);
    transformation.transform(XMAX, YMAX);

    // Projecting some longitudes is not safe with PROJ since we cannot express the intent of
    // the BBOX when projecting multiple coordinates. For example -180...180 or 0...360 may
    // lead to xmin==xmax.

    if (XMIN == XMAX && *x1 != *x2)
    {
      XMIN = *x1;
      YMIN = *y1;
      XMAX = *x2;
      YMAX = *y2;
      // kludge to avoid wraparounds with hopefully unnoticeable effects
      XMAX *= 0.99999;

      transformation.transform(XMIN, YMIN);
      transformation.transform(XMAX, YMAX);
    }
  }

  if (XMIN == XMAX || YMIN == YMAX)
    throw Fmi::Exception(BCP, "Bounding box size is zero!")
        .addParameter("bbox x1", Fmi::to_string(*x1))
        .addParameter("bbox x2", Fmi::to_string(*x2))
        .addParameter("bbox y1", Fmi::to_string(*y1))
        .addParameter("bbox y2", Fmi::to_string(*y2))
        .addParameter("projected x1", Fmi::to_string(XMIN))
        .addParameter("projected x2", Fmi::to_string(XMAX))
        .addParameter("projected y1", Fmi::to_string(YMIN))
        .addParameter("projected y2", Fmi::to_string(YMAX));

  if (!xsize)
  {
    // Preserve aspect by calculating xsize
    const double dw = (*ysize) * (XMAX - XMIN) / (YMAX - YMIN);
    checkSize(std::abs(dw), *ysize, maxImageSize);
    int w = boost::numeric_cast<int>(dw);
    new_box = std::make_shared<Fmi::Box>(XMIN, YMIN, XMAX, YMAX, w, *ysize);
  }
  else if (!ysize)
  {
    // Preserve aspect by calculating ysize
    const double dh = (*xsize) * (YMAX - YMIN) / (XMAX - XMIN);
    checkSize(*xsize, std::abs(dh), maxImageSize);
    int h = boost::numeric_cast<int>(dh);
    new_box = std::make_shared<Fmi::Box>(XMIN, YMIN, XMAX, YMAX, *xsize, h);
  }
  else
  {
    new_box = std::make_shared<Fmi::Box>(XMIN, YMIN, XMAX, YMAX, *xsize, *ysize);
  }

  if (srs.isGeographic() != 0)
  {
    // Subtract equations 5 and 4, substitute equation 3 and solve resolution
    double pi = boost::math::constants::pi<double>();
    double circumference = 2 * pi * 6371.220;
    // Note: the size is taken from the box, since one of xsize and ysize may be missing
    resolution = (YMAX - YMIN) * circumference / (360.0 * new_box->height());
  }
  else
  {
    // Subtract equations 1 and 2 to eliminate and solve resolution
    resolution = (XMAX - XMIN) / (new_box->width() * 1000.0);
  }

  return new_box;
}

// ----------------------------------------------------------------------
/*!
 * \brief Create the box for a centered bounding box
 */
// ----------------------------------------------------------------------

std::shared_ptr<Fmi::Box> Projection::centeredBox(
    const Fmi::SpatialReference& srs, double& XMIN, double& YMIN, double& XMAX, double& YMAX) const
{
  std::shared_ptr<Fmi::Box> new_box;

  // centered bounding box
  if (!xsize || !ysize)
    throw Fmi::Exception(BCP, "xsize and ysize are required when a centered bounding box is used");

  check_box_setting("cx", *cx);
  check_box_setting("cy", *cy);
  check_box_setting("resolution", *resolution);
  if (*resolution <= 0)
    throw Fmi::Exception(BCP, "Projection resolution must be positive")
        .addParameter("resolution", Fmi::to_string(*resolution));

  double CX = *cx;
  double CY = *cy;

  if (latlon_center || (bboxcrs && *crs != *bboxcrs))
  {
    // Reproject center coordinates from latlon/bboxcrs to crs
    Fmi::CoordinateTransformation transformation(latlon_center ? "WGS84" : bboxcrs->c_str(), srs);
    transformation.transform(CX, CY);
  }

  if (srs.isGeographic() != 0)
  {
    double pi = boost::math::constants::pi<double>();
    double circumference = 2 * pi * 6371.220;

    // This will work well, since we move along an isocircle
    double dy = 360 * (*ysize) / 2.0 * (*resolution) / circumference;  // Equation 3.
    YMIN = CY - dy;                                                    // Equation 4.
    YMAX = CY + dy;                                                    // Equation 5

    // Distances will become distorted the further away we are from the equator
    double dx = 360 * (*xsize) / 2.0 * (*resolution) / circumference / cos(CY * pi / 180.0);
    XMIN = CX - dx;
    XMAX = CX + dx;

    new_box = std::make_shared<Fmi::Box>(XMIN, YMIN, XMAX, YMAX, *xsize, *ysize);
  }
  else
  {
    XMIN = CX - (*xsize) / 2.0 * (*resolution) * 1000;  // Equation 1.
    XMAX = CX + (*xsize) / 2.0 * (*resolution) * 1000;  // Equation 2.
    YMIN = CY - (*ysize) / 2.0 * (*resolution) * 1000;
    YMAX = CY + (*ysize) / 2.0 * (*resolution) * 1000;
    new_box = std::make_shared<Fmi::Box>(XMIN, YMIN, XMAX, YMAX, *xsize, *ysize);
  }

  return new_box;
}

// ----------------------------------------------------------------------
/*!
 * \brief Create OGR spatial reference from the settings
 */
// ----------------------------------------------------------------------

void Projection::prepareCRS() const
{
  try
  {
    // Done already? Note that ogr_crs and box are published together at the end of this
    // function, so a non-null ogr_crs implies a non-null box. Publishing them as they are
    // built would let a throw in between leave ogr_crs set and box null, and this guard
    // would then hide that state from every later call - getBox() would dereference null.
    if (ogr_crs)
      return;

    if (!crs)
      throw Fmi::Exception(BCP, "CRS not set, unable to create projection");

    if (!xsize && !ysize)
    {
      if (size)
        return;

      throw Fmi::Exception(BCP, "CRS xsize and ysize are both missing");
    }

    // Validate the bounding box settings
    const bool full_rect_bbox = validateBBox();

    // Create the CRS and the box into locals; they are published only once both exist
    auto new_ogr_crs = std::make_shared<Fmi::SpatialReference>(*crs);
    std::shared_ptr<Fmi::Box> new_box;

    if (xsize && *xsize <= 0)
      throw Fmi::Exception(BCP, "Projection xsize must be positive");

    if (ysize && *ysize <= 0)
      throw Fmi::Exception(BCP, "Projection ysize must be positive");

    // World XY bounding box will be calculated during the process

    double XMIN = 0;
    double YMIN = 0;
    double XMAX = 0;
    double YMAX = 0;

    // Create the Contour::Area object

    if (full_rect_bbox)
      new_box = rectBox(*new_ogr_crs, XMIN, YMIN, XMAX, YMAX);
    else
      new_box = centeredBox(*new_ogr_crs, XMIN, YMIN, XMAX, YMAX);

#if 0
    if (*crs == "EPSG:3857" || *crs == "epsg:3857" || *crs == "EPSGA:3857" || *crs == "epsga:3857")
    {
      // EPSG:3857 (WebMercator) bbox according to https://epsg.io/3857 uses value 20037508.34
      // but PROJ produces a slightly larger value, hence we add 0.01
      auto epsg_max = 20037508.35;
      auto epsg_min = -epsg_max;
      auto lon_0 = 0;  // default central longitude

      // No support for multiple wraps at least yet
      if (XMIN < epsg_min)
        lon_0 = -180;
      else if (XMAX > epsg_max)
        lon_0 = +180;

      if (lon_0 != 0)
      {
        auto new_crs = fmt::format("+init={} +lon_0={}", *crs, lon_0);
        ogr_crs = std::make_shared<Fmi::SpatialReference>(new_crs);

        std::cout << "PROJ = " << ogr_crs->projStr() << '\n';
        std::cout << "WKT = " << ogr_crs->WKT() << '\n';
      }
    }
#endif

    // Reject absurd bounding boxes before transforming them: GDAL may spend practically
    // forever normalizing longitudes of astronomically large coordinates. The limits are far
    // beyond any real map extent.
    {
      const double limit = (new_ogr_crs->isGeographic() ? 1e4 : 1e9);
      for (double value : {XMIN, YMIN, XMAX, YMAX})
        if (std::isinf(value) || std::abs(value) > limit)  // NaN is handled later
          throw Fmi::Exception(BCP, "Projection bounding box is out of range")
              .addParameter("xmin", Fmi::to_string(XMIN))
              .addParameter("ymin", Fmi::to_string(YMIN))
              .addParameter("xmax", Fmi::to_string(XMAX))
              .addParameter("ymax", Fmi::to_string(YMAX));
    }

    // WGS84 latlon corners calculated from world xy coordinates

    Fmi::CoordinateTransformation transformation(*new_ogr_crs, "WGS84");

    // Calculate bottom left and top right coordinates

    transformation.transform(XMIN, YMIN);
    itsBottomLeft = NFmiPoint(XMIN, YMIN);

    transformation.transform(XMAX, YMAX);
    itsTopRight = NFmiPoint(XMAX, YMAX);

    // Every branch above assigns new_box; check it anyway so that the invariant relied upon
    // by the guard at the top of this function cannot be broken by a later edit.
    if (!new_box)
      throw Fmi::Exception(BCP, "Failed to establish the projection bounding box");

    // Everything succeeded: publish the fully built state. Callers observe either the
    // unprepared state or a complete one, never a half-initialized projection.
    ogr_crs = new_ogr_crs;
    box = new_box;

#if 0
    std::cerr << fmt::format(
                     "\nProjection:\n\n\nxsize={}\nysize={}\nx1={}\ny1={}\nx2={}\ny2={}\ncx={}\ncy="
                     "{}\nres={}\nbl={},{}\ntr={},{}\nxmin={}\nxmax={}\nymin={}\nymax={}\nwidth={}"
                     "\nheight={}\n\n",
                     xsize ? *xsize : -1,
                     ysize ? *ysize : -1,
                     x1 ? *x1 : -1,
                     y1 ? *y1 : -1,
                     x2 ? *x2 : -1,
                     y2 ? *y2 : -1,
                     cx ? *cx : -1,
                     cy ? *cy : -1,
                     resolution ? *resolution : -1,
                     itsBottomLeft.X(),
                     itsBottomLeft.Y(),
                     itsTopRight.X(),
                     itsTopRight.Y(),
                     box->xmin(),
                     box->xmax(),
                     box->ymin(),
                     box->ymax(),
                     box->width(),
                     box->height())
              << std::flush;
#endif
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
