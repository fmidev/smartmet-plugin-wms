#include "GetMap.h"
#include "../CaseInsensitiveComparator.h"
#include "../Colour.h"
#include "../Config.h"
#include "../Mime.h"
#include "../ogc/Layer.h"
#include "Config.h"
#include "Exception.h"
#include <boost/algorithm/string.hpp>
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeParser.h>
#include <spine/Convenience.h>
#include <spine/HTTP.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <map>
#include <ogr_spatialref.h>

namespace SmartMet::Engine::Querydata
{
class Engine;
}  // namespace SmartMet::Engine::Querydata

namespace SmartMet
{
namespace Plugin
{
namespace WMS
{
namespace
{
// Fmi::stoul returns an unsigned long, a larger number must not be truncated to 32 bits
unsigned int to_unsigned(const std::string& str)
{
  const auto value = Fmi::stoul(str);
  if (value > std::numeric_limits<unsigned int>::max())
    throw Fmi::Exception(BCP, "Number is too large").addParameter("Value", str);
  return static_cast<unsigned int>(value);
}

bool is_number(const std::string& str)
{
  auto it = str.begin();
  if (*it == '-' || *it == '+')
    it++;
  while (it != str.end() && std::isdigit(*it))
  {
    it++;
  }
  return !str.empty() && it == str.end();
}

std::string layer_name(const std::string& name)
{
  std::string ret = name;

  auto pos = ret.find(":origintime_");
  if (pos != std::string::npos)
    ret.resize(pos);

  return ret;
}

std::string get_crs(const Spine::HTTP::Request& request)
{
  auto tmp = request.getParameter("CRS");  // WMS 1.3
  if (tmp)
    return *tmp;
  tmp = request.getParameter("SRS");  // WMS 1.1
  if (tmp)
    return *tmp;

  throw Fmi::Exception(BCP, "CRS-option has not been defined")
      .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE)
      .disableLogging();
}

// ----------------------------------------------------------------------
/*!
 * \brief Reorder a WMS bounding box for the projection code
 *
 * WMS 1.3.0 gives the BBOX in the axis order of the CRS. The projection code
 * reads it latitude first if the GDAL definition of the reference is a
 * latitude,longitude system such as EPSG:4326, and otherwise easting first.
 * The coordinates are hence swapped
 *
 *  - for CRS:84, CRS:83 and CRS:27, which WMS 1.3.0 Annex B defines to use
 *    longitude,latitude axis order, but whose definition is for example
 *    EPSG:4326, and
 *  - for projected references which EPSG defines northing first, such as
 *    EPSG:3035.
 */
// ----------------------------------------------------------------------

std::string bbox_in_definition_axis_order(const std::string& theBBox,
                                          const std::string& theCRS,
                                          const std::string& theDefinition,
                                          bool theNorthingFirst)
{
  if (!theNorthingFirst)
  {
    if (!boost::algorithm::iequals(theCRS, "CRS:84") &&
        !boost::algorithm::iequals(theCRS, "CRS:83") &&
        !boost::algorithm::iequals(theCRS, "CRS:27"))
      return theBBox;

    // SetFromUserInput wants 'EPSGA' - code in order to understand axis ordering
    std::string definition = theDefinition;
    if (boost::algorithm::starts_with(definition, "EPSG:"))
      boost::algorithm::replace_first(definition, "EPSG:", "EPSGA:");

    OGRSpatialReference spatref;
    if (spatref.SetFromUserInput(definition.c_str(),
                                 OGRSpatialReference::SET_FROM_USER_INPUT_LIMITATIONS_get()) !=
            OGRERR_NONE ||
        spatref.EPSGTreatsAsLatLong() == 0)
      return theBBox;
  }

  std::vector<std::string> parts;
  boost::algorithm::split(parts, theBBox, boost::algorithm::is_any_of(","));
  if (parts.size() != 4)
    return theBBox;

  return parts[1] + "," + parts[0] + "," + parts[3] + "," + parts[2];
}

// True if WMS 1.3.0 gives the BBOX of a projected reference northing first, as EPSG defines for
// example EPSG:3035
bool projected_north_first(const Config& theConfig, const std::string& theCRS)
{
  const auto& refs = theConfig.supportedWMSReferences();
  const auto pos = refs.find(theCRS);
  return (pos != refs.end() && pos->second.north_first && !pos->second.geographic);
}

void check_getmap_request_options(const Spine::HTTP::Request& theHTTPRequest)
{
  try
  {
    // check that all mandatory options has been defined

    if (!theHTTPRequest.getParameter("VERSION"))
    {
      throw Fmi::Exception(BCP, "Version not defined")
          .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE)
          .disableLogging();
    }

    if (!theHTTPRequest.getParameter("LAYERS"))
    {
      throw Fmi::Exception(BCP, "At least one layer must be defined in GetMap request")
          .addParameter(WMS_EXCEPTION_CODE, WMS_LAYER_NOT_DEFINED)
          .disableLogging();
    }

    if (!theHTTPRequest.getParameter("STYLES"))
    {
      throw Fmi::Exception(BCP, "STYLES-option must be defined, even if it is empty")
          .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE)
          .disableLogging();
    }

    if (!theHTTPRequest.getParameter("CRS") && !theHTTPRequest.getParameter("SRS"))
    {
      throw Fmi::Exception(BCP, "CRS-option has not been defined")
          .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE)
          .disableLogging();
    }

    if (!theHTTPRequest.getParameter("BBOX"))
    {
      throw Fmi::Exception(BCP, "BBOX-option has not been defined")
          .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE)
          .disableLogging();
    }

    if (!theHTTPRequest.getParameter("WIDTH"))
    {
      throw Fmi::Exception(BCP, "WIDTH-option has not been defined")
          .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE)
          .disableLogging();
    }

    if (!theHTTPRequest.getParameter("HEIGHT"))
    {
      throw Fmi::Exception(BCP, "HEIGHT-option has not been defined")
          .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE)
          .disableLogging();
    }

    if (!theHTTPRequest.getParameter("FORMAT"))
    {
      throw Fmi::Exception(BCP, "FORMAT-option has not been defined")
          .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE)
          .disableLogging();
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "GetMap request options did not validate!");
  }
}

// Check that the requested reference time, times and elevation are valid for the layer
void validate_dimensions(const tag_get_map_request_options& options,
                         const OGC::Layer& theLayer,
                         const std::string& layer)
{
  // check reference time
  if (options.reference_time)
  {
    if (!theLayer.isValidReferenceTime(*options.reference_time))
    {
      throw Fmi::Exception(BCP, "Invalid reference time requested!")
          .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_DIMENSION_VALUE)
          .addParameter("Requested reference time", Fmi::to_iso_string(*options.reference_time))
          .addParameter("Requested layer", layer)
          .disableLogging();
    }
  }

  // check that the given time is valid
  if (options.time)
  {
    if (!theLayer.isValidTime(*options.time, options.reference_time))
    {
      // TODO: enable when FMI app is working properly
      throw Fmi::Exception(BCP, "Invalid time requested!")
          .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_DIMENSION_VALUE)
          .addParameter("Requested time", Fmi::to_iso_string(*options.time))
          .addParameter("Requested layer", layer)
          .disableLogging();
    }
  }

  // check that given elevation is valid
  if (options.elevation)
  {
    if (!theLayer.isValidElevation(*options.elevation))
    {
      throw Fmi::Exception(BCP, "Invalid elevation requested!")
          .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_DIMENSION_VALUE)
          .addParameter("Requested elevation", Fmi::to_string(*options.elevation))
          .addParameter("Requested layer", layer)
          .disableLogging();
    }
  }
}

void validate_format(const tag_get_map_request_options& options, const Config& itsConfig)
{
  if (!itsConfig.isValidMapFormat(options.format))
  {
    throw Fmi::Exception(BCP, "The requested map format is not supported!")
        .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_FORMAT)
        .addParameter("Requested map format", options.format)
        .addParameter("Supported map formats",
                      boost::algorithm::join(itsConfig.supportedMapFormats(), "','"));
  }
}

void validate_options(const tag_get_map_request_options& options,
                      const Config& itsConfig,
                      const Engine::Querydata::Engine& /* querydata */)
{
  try
  {
    // check the requested version number
    if (!itsConfig.isValidVersion(options.version))
    {
      throw Fmi::Exception(BCP, "The requested version is not supported!")
          .addParameter(WMS_EXCEPTION_CODE, WMS_OPERATION_NOT_SUPPORTED)
          .addParameter("Requested version", options.version)
          .addParameter("Supported versions",
                        boost::algorithm::join(itsConfig.supportedWMSVersions(), "','"))
          .disableLogging();
    }

    // check whether the requested layers, styles, CRS are valid
    for (unsigned int i = 0; i < options.map_info_vector.size(); i++)
    {
      std::string layer = options.map_info_vector[i].name;
      std::string style = options.map_info_vector[i].style;

      // check that layer is valid (as defined in GetCapabilities response)
      if (!itsConfig.isValidLayer(layer))
      {
        throw Fmi::Exception(BCP, "The requested layer is not supported!")
            .addParameter(WMS_EXCEPTION_CODE, WMS_LAYER_NOT_DEFINED)
            .addParameter("Requested layer", layer);
      }

      // check that style is valid (as defined in GetCapabilities response)
      if (!itsConfig.isValidStyle(layer, style))
      {
        throw Fmi::Exception(BCP, "The style is not supported by the requested layer!")
            .addParameter(WMS_EXCEPTION_CODE, WMS_STYLE_NOT_DEFINED)
            .addParameter("Requested style", style)
            .addParameter("Requested layer", layer);
      }

      // check that CRS is valid (as defined in GetCapabilities response)
      if (!itsConfig.isValidCRS(layer, options.bbox.crs))
      {
        throw Fmi::Exception(BCP, "The CRS is not supported by the requested layer!")
            .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_CRS)
            .addParameter("Requested CRS", options.bbox.crs)
            .addParameter("Requested layer", layer);
      }
    }

    // The format is checked after the dimensions in validateDimensions to keep the
    // precedence of the errors

    // check bbox
    if (options.bbox.xMin >= options.bbox.xMax || options.bbox.yMin >= options.bbox.yMax)
    {
      throw Fmi::Exception(BCP, "Invalid BBOX definition!")
          .addDetail("'xMin' must be smaller than 'xMax' and 'yMin' must be smaller than 'yMax'.")
          .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE)
          .addParameter("xMin", Fmi::to_string(options.bbox.xMin))
          .addParameter("yMin", Fmi::to_string(options.bbox.yMin))
          .addParameter("xMax", Fmi::to_string(options.bbox.xMax))
          .addParameter("yMax", Fmi::to_string(options.bbox.yMax));
    }

    // check interval dimension
    if (options.interval_start || options.interval_end)
    {
      int interval_start = abs(options.interval_start ? *options.interval_start : 0);
      int interval_end = abs(options.interval_end ? *options.interval_end : 0);

      for (const auto& map_info : options.map_info_vector)
      {
        const auto& layer = map_info.name;
        if (!itsConfig.isValidInterval(layer, interval_start, interval_end))
        {
          std::string interval =
              (Fmi::to_string(interval_start) + ", " + Fmi::to_string(interval_end));
          throw Fmi::Exception(BCP,
                               "Invalid interval requested for layer " + layer +
                                   "! interval_start, interval_end: " + interval)
              .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_DIMENSION_VALUE)
              .disableLogging();
        }
      }
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "GetMap options did not validate!");
  }
}

// if iso-string contains fractions of seconds remove them
// so that Fmi::TimeParser knows how to parse
Fmi::DateTime parse_time(const std::string& time)
{
  try
  {
    std::string t(time);
    // remove second fractions
    if (t.find('Z') != std::string::npos && t.find('.') != std::string::npos &&
        t.find('Z') > t.find('.'))  // iso string with fractions of second
    {
      size_t len(t.find('Z') - t.find('.'));
      t.erase(t.find('.'), len);
    }

    return Fmi::TimeParser::parse(t);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Parsing GetMap time failed!")
        .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_DIMENSION_VALUE)
        .addParameter("Time value", time);
  }
}

// The elevations are integers, but the client may give the value with decimals
int parse_elevation(const std::string& elevation)
{
  try
  {
    const auto value = Fmi::stod(elevation);
    if (!(std::abs(value) <= std::numeric_limits<int>::max()) || value != std::floor(value))
      throw Fmi::Exception(BCP, "Elevation is not an integer");
    return static_cast<int>(value);
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Invalid ELEVATION option value!")
        .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_DIMENSION_VALUE)
        .addParameter("Elevation value", elevation)
        .disableLogging();
  }
}

}  // anonymous namespace

GetMap::GetMap(const Config& theConfig) : itsConfig(theConfig) {}

// ----------------------------------------------------------------------
/*!
 * \brief Validate the requested layers, returns the origintime given in a layer name
 */
// ----------------------------------------------------------------------

std::string GetMap::validateLayers(const std::vector<std::string>& layers) const
{
  std::string layer_origintime;
  for (const auto& layername : layers)
  {
    if (!itsConfig.isValidLayer(layer_name(layername)))
    {
      Fmi::Exception exception(BCP, "The requested layer is not supported!");
      exception.addParameter(WMS_EXCEPTION_CODE, WMS_LAYER_NOT_DEFINED);
      exception.addParameter("Layer", layername);
      throw exception;
    }

    if (layername.find(":origintime_") != std::string::npos)
      layer_origintime = layername.substr(layername.find(":origintime_") + 12);
  }
  return layer_origintime;
}

// ----------------------------------------------------------------------
/*!
 * \brief Parse the styles and check there is one for each layer
 */
// ----------------------------------------------------------------------

void GetMap::validateStyles(const std::vector<std::string>& layers,
                            std::vector<std::string>& styles,
                            const std::string& styles_opt) const
{
  if (!styles_opt.empty())
    boost::algorithm::split(styles, styles_opt, boost::algorithm::is_any_of(","));

  // if empty STYLES definition, fill the vector with default style names
  if (styles_opt.empty())
    styles.insert(styles.begin(), layers.size(), "");

  // there must be one-to-one relationship between layers and styles
  // so if styles has been defined there must be equal amount of layers
  if (styles.size() != layers.size())
  {
    Fmi::Exception exception(BCP, "LAYERS and STYLES amount mismatch");
    exception.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
    exception.addParameter("Layers", Fmi::to_string(layers.size()));
    exception.addParameter("Styles", Fmi::to_string(styles.size()));
    throw exception;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Parse and validate the image size
 */
// ----------------------------------------------------------------------

void GetMap::parseImageSize(const Spine::HTTP::Request& theRequest)
{
  try
  {
    itsParameters.width = to_unsigned(*theRequest.getParameter("width"));
    itsParameters.height = to_unsigned(*theRequest.getParameter("height"));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Invalid width / height value!")
        .addDetail("The WIDTH and HEIGHT options must be valid integer numbers!")
        .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
  }

  if (itsParameters.width < 2 || itsParameters.height < 2)
    throw Fmi::Exception(BCP, "Image size must be at least 2x2")
        .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);

  if (static_cast<double>(itsParameters.width) * static_cast<double>(itsParameters.height) >
      itsConfig.getDaliConfig().maxImageSize())
  {
    Fmi::Exception exception(BCP, "Too large width*height value");
    exception.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
    throw exception;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Parse the TRANSPARENT and BGCOLOR options
 */
// ----------------------------------------------------------------------

void GetMap::parseColors(const Spine::HTTP::Request& theRequest)
{
  CaseInsensitiveComparator cicomp;

  // The default is FALSE in the standard, but the clients which do not use the option have always
  // been given transparent images. The background is filled only if explicitly requested.
  const auto transparent = theRequest.getParameter("TRANSPARENT");
  std::string transparent_str = Spine::optional_string(transparent, "TRUE");
  if (!cicomp(transparent_str, "true") && !cicomp(transparent_str, "false"))
  {
    Fmi::Exception exception(BCP, "Invalid value for the TRANSPARENT option!");
    exception.addDetail("The TRANSPARENT option must have value 'TRUE' or 'FALSE'");
    exception.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
    throw exception;
  }

  itsParameters.transparent = cicomp(transparent_str, "true");

  // store  BGCOLOR option
  std::string bgcolor_str = Spine::optional_string(theRequest.getParameter("BGCOLOR"), "");
  if (!bgcolor_str.empty())
  {
    rgb_color bgcol = hex_string_to_rgb(bgcolor_str);
    itsParameters.bgcolor.red = bgcol.red;
    itsParameters.bgcolor.green = bgcol.green;
    itsParameters.bgcolor.blue = bgcol.blue;
  }
  else
  {
    itsParameters.bgcolor.red = 0xFF;
    itsParameters.bgcolor.green = 0xFF;
    itsParameters.bgcolor.blue = 0xFF;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Parse the reference time from the request or the layer name
 */
// ----------------------------------------------------------------------

void GetMap::parseReferenceTime(Spine::HTTP::Request& theRequest,
                                const std::string& layer_origintime)
{
  if (theRequest.getParameter("DIM_REFERENCE_TIME") || theRequest.getParameter("ORIGINTIME") ||
      !layer_origintime.empty())
  {
    std::string reference_time =
        Spine::optional_string(theRequest.getParameter("DIM_REFERENCE_TIME"), "");
    std::string origintime = Spine::optional_string(theRequest.getParameter("ORIGINTIME"), "");
    if (reference_time.empty() && !origintime.empty())
      reference_time = origintime;

    if (reference_time.empty())
    {
      // Use origintime from layer name
      reference_time = layer_origintime;
    }

    if (!reference_time.empty())
      itsParameters.reference_time = parse_time(reference_time);

    // reference_time and origintime are the same thing, dali understands origintime-parameter
    if (origintime.empty() && !reference_time.empty())
      theRequest.addParameter("origintime", reference_time);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Parse the TIME option
 */
// ----------------------------------------------------------------------

void GetMap::parseTimes(const Spine::HTTP::Request& theRequest)
{
  CaseInsensitiveComparator cicomp;

  // If the time is not given the current time is used, resolved for each layer just before the
  // request is passed to dali. The current time means the most current data available, for example
  // the current icemap can be up to 24 hours old.
  const auto time_str = Spine::optional_string(theRequest.getParameter("TIME"), "");
  if (time_str.empty() || cicomp(time_str, "current"))
    return;

  // The capabilities say multipleValues="0": lists and intervals are errors (WMS 1.3.0 C.3.4)
  if (time_str.find_first_of(",/") != std::string::npos)
    throw Fmi::Exception(BCP, "Invalid TIME option value, only a single time can be requested!")
        .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_DIMENSION_VALUE)
        .addParameter("Time value", time_str)
        .disableLogging();

  itsParameters.time = parse_time(time_str);
}

// ----------------------------------------------------------------------
/*!
 * \brief Parse the DIM_INTERVAL_START and DIM_INTERVAL_END options
 */
// ----------------------------------------------------------------------

void GetMap::parseIntervals(const Spine::HTTP::Request& theRequest)
{
  std::string dim_interval_start =
      Spine::optional_string(theRequest.getParameter("DIM_INTERVAL_START"), "");
  std::string dim_interval_end =
      Spine::optional_string(theRequest.getParameter("DIM_INTERVAL_END"), "");
  boost::algorithm::trim(dim_interval_start);
  boost::algorithm::trim(dim_interval_end);
  boost::replace_all(dim_interval_start, " ", "");
  boost::replace_all(dim_interval_end, " ", "");

  if (!dim_interval_start.empty())
  {
    if (!is_number(dim_interval_start))
    {
      Fmi::Exception exception(BCP, "Invalid DIM_INTERVAL_START option value, must be integer!");
      exception.addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_DIMENSION_VALUE);
      exception.addParameter("Interval value", dim_interval_start);
      throw exception;
    }
    itsParameters.interval_start = Fmi::stoi(dim_interval_start);
  }
  if (!dim_interval_end.empty())
  {
    if (!is_number(dim_interval_end))
    {
      Fmi::Exception exception(BCP, "Invalid DIM_INTERVAL_END option value, must be integer!");
      exception.addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_DIMENSION_VALUE);
      exception.addParameter("Interval value", dim_interval_end);
      throw exception;
    }
    itsParameters.interval_end = Fmi::stoi(dim_interval_end);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Add the requested or the default interval of the layer to the request
 */
// ----------------------------------------------------------------------

void GetMap::addIntervalParameters(Spine::HTTP::Request& theRequest,
                                   const std::string& layerName) const
{
  if (itsParameters.interval_start || itsParameters.interval_end)
  {
    int interval_start = (itsParameters.interval_start ? *itsParameters.interval_start : 0);
    int interval_end = (itsParameters.interval_end ? *itsParameters.interval_end : 0);

    theRequest.removeParameter("DIM_INTERVAL_START");
    theRequest.removeParameter("DIM_INTERVAL_END");
    theRequest.addParameter("interval_start", Fmi::to_string(abs(interval_start)));
    theRequest.addParameter("interval_end", Fmi::to_string(abs(interval_end)));
  }
  else if (itsParameters.map_info_vector.size() == 1)
  {
    // Else check if layer has default interval configured. In multi-layer requests
    // each layer gets its own default in Handler::wmsPreprocessLayers.
    auto default_interval = itsConfig.getDefaultInterval(layerName);
    auto interval_start = default_interval.first;
    auto interval_end = default_interval.second;
    if (!interval_start.empty() || !interval_end.empty())
    {
      if (interval_start.empty())
        interval_start = "0";
      if (interval_end.empty())
        interval_end = "0";
      theRequest.addParameter("interval_start", interval_start);
      theRequest.addParameter("interval_end", interval_end);
    }
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The time to be used for the layer, empty if the layer has no times
 */
// ----------------------------------------------------------------------

std::string GetMap::resolveTime(const OGC::Layer& theLayer, const std::string& theLayerName) const
{
  if (itsParameters.time)
    return Fmi::to_iso_string(*itsParameters.time);

  if (!theLayer.isTemporal())
    return {};

  if (!theLayer.currentValue())
    throw Fmi::Exception(BCP, "Invalid TIME option value for the current layer!")
        .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_DIMENSION_VALUE)
        .addParameter("Time value", "current")
        .addParameter("Layer", theLayerName);

  const auto current_time = theLayer.mostCurrentTime(itsParameters.reference_time);
  return current_time.is_not_a_date_time() ? std::string() : Fmi::to_iso_string(current_time);
}

// ----------------------------------------------------------------------
/*!
 * \brief Add a warning for each dimension of the layer whose default value is used
 *
 * WMS 1.3.0 C.4.2 defines the form of the warnings.
 */
// ----------------------------------------------------------------------

void GetMap::addDefaultValueWarnings(const Spine::HTTP::Request& theRequest,
                                     const OGC::Layer& theLayer,
                                     const std::string& theTime,
                                     std::vector<std::string>& theWarnings) const
{
  auto add =
      [&theWarnings](const std::string& name, const std::string& value, const std::string& units)
  {
    auto warning = "99 Default value used: " + name + "=" + value;
    if (!units.empty())
      warning += " " + units;
    if (std::find(theWarnings.begin(), theWarnings.end(), warning) == theWarnings.end())
      theWarnings.push_back(warning);
  };

  if (!theTime.empty() && Spine::optional_string(theRequest.getParameter("TIME"), "").empty())
    add("TIME",
        Fmi::to_iso_extended_string(Fmi::DateTime::from_iso_string(theTime)) + "Z",
        "ISO8601");

  for (const auto& dimension : theLayer.defaultDimensionValues())
  {
    const bool requested =
        (dimension.name == "elevation"        ? itsParameters.elevation.has_value()
         : dimension.name == "reference_time" ? itsParameters.reference_time.has_value()
         : dimension.name == "member"         ? itsParameters.member.has_value()
                                              : hasRequestedInterval());
    if (!requested)
      add((dimension.name == "elevation" ? "" : "DIM_") +
              boost::algorithm::to_upper_copy(dimension.name),
          dimension.value,
          dimension.units);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Remove the LAYERS and STYLES not listed in QUERY_LAYERS from a GetFeatureInfo request
 */
// ----------------------------------------------------------------------

void GetMap::selectQueryLayers(Spine::HTTP::Request& theRequest) const
{
  const auto layers_opt = Spine::optional_string(theRequest.getParameter("LAYERS"), "");
  const auto styles_opt = Spine::optional_string(theRequest.getParameter("STYLES"), "");
  const auto query_opt = Spine::optional_string(theRequest.getParameter("QUERY_LAYERS"), "");

  std::vector<std::string> layers;
  std::vector<std::string> styles;
  std::vector<std::string> query_layers;
  boost::algorithm::split(layers, layers_opt, boost::algorithm::is_any_of(","));
  boost::algorithm::split(query_layers, query_opt, boost::algorithm::is_any_of(","));
  if (!styles_opt.empty())
    boost::algorithm::split(styles, styles_opt, boost::algorithm::is_any_of(","));

  // Missing and mismatching options are reported when the request is parsed
  if (layers_opt.empty() || (!styles.empty() && styles.size() != layers.size()))
    return;

  validateLayers(layers);
  validateLayers(query_layers);

  for (const auto& query_layer : query_layers)
  {
    if (std::find(layers.begin(), layers.end(), query_layer) == layers.end())
      throw Fmi::Exception(BCP, "The QUERY_LAYERS must be listed in LAYERS")
          .addParameter(WMS_EXCEPTION_CODE, WMS_LAYER_NOT_DEFINED)
          .addParameter("Layer", query_layer)
          .disableLogging();

    const auto layer = itsConfig.getLayer(layer_name(query_layer));
    if (layer && !layer->isQueryable())
      throw Fmi::Exception(BCP, "The requested layer is not queryable")
          .addParameter(WMS_EXCEPTION_CODE, WMS_LAYER_NOT_QUERYABLE)
          .addParameter("Layer", query_layer)
          .disableLogging();
  }

  std::vector<std::string> selected_layers;
  std::vector<std::string> selected_styles;
  for (std::size_t i = 0; i < layers.size(); i++)
  {
    if (std::find(query_layers.begin(), query_layers.end(), layers[i]) == query_layers.end())
      continue;
    selected_layers.push_back(layers[i]);
    if (!styles.empty())
      selected_styles.push_back(styles[i]);
  }
  theRequest.setParameter("LAYERS", boost::algorithm::join(selected_layers, ","));
  theRequest.setParameter("STYLES", boost::algorithm::join(selected_styles, ","));
}

void GetMap::parseHTTPRequest(const Engine::Querydata::Engine& theQEngine,
                              Spine::HTTP::Request& theRequest)
{
  try
  {
    itsParameters.debug = Spine::optional_bool(theRequest.getParameter("debug"), false);

    // check all mandatory options
    check_getmap_request_options(theRequest);

    // parse the request
    std::vector<std::string> styles;
    std::vector<std::string> layers;
    std::string layers_opt = *(theRequest.getParameter("LAYERS"));
    std::string styles_opt = *(theRequest.getParameter("STYLES"));

    if (!layers_opt.empty())
      boost::algorithm::split(layers, layers_opt, boost::algorithm::is_any_of(","));

    // Must define at least one layer
    if (layers.empty())
      throw Fmi::Exception(BCP, "LAYERS option not set")
          .addParameter(WMS_EXCEPTION_CODE, WMS_LAYER_NOT_DEFINED);

    std::string layer_origintime = validateLayers(layers);

    validateStyles(layers, styles, styles_opt);

    // Prevent DDOS attacks by layering the same thing thousands of times

    const auto layer_limit = itsConfig.getDaliConfig().maxWMSLayers();
    if (layers.size() > layer_limit)
      throw Fmi::Exception(BCP, "Too many layers requested")
          .addParameter("Requested layers", Fmi::to_string(layers.size()))
          .addParameter("Limit", Fmi::to_string(layer_limit));

    // width and height
    parseImageSize(theRequest);

    for (unsigned int i = 0; i < layers.size(); i++)
    {
      std::string layerName = layer_name(layers[i]);

      std::string layerStyle = styles[i];

      itsParameters.map_info_vector.emplace_back(layerName, layerStyle);
    }

    std::string crs = get_crs(theRequest);

    std::string bbox = *(theRequest.getParameter("BBOX"));

    itsParameters.bbox = Spine::BoundingBox(bbox + "," + crs);

    itsParameters.format = *(theRequest.getParameter("FORMAT"));

    parseColors(theRequest);

    itsParameters.version = *(theRequest.getParameter("VERSION"));

    const auto elevation = Spine::optional_string(theRequest.getParameter("ELEVATION"), "");
    theRequest.removeParameter("ELEVATION");
    if (!elevation.empty())
    {
      // The product gets the elevation as an integer
      itsParameters.elevation = parse_elevation(elevation);
      theRequest.addParameter("elevation", Fmi::to_string(*itsParameters.elevation));
    }

    if (theRequest.getParameter("DIM_MEMBER"))
      itsParameters.member = *theRequest.getParameter("DIM_MEMBER");

    parseReferenceTime(theRequest, layer_origintime);

    parseTimes(theRequest);

    // Check DIM_INTERVAL_START and DIM_INTERVAL_END
    parseIntervals(theRequest);

    // validate the given options
    validate_options(itsParameters, itsConfig, theQEngine);

    std::string layerName(!layers.empty() ? layer_name(layers.back()) : "");

    // Valite authorization for the layers
    // Convert format to image type
    // An invalid format is reported by validateDimensions after the dimensions
    theRequest.removeParameter("format");
    if (itsConfig.isValidMapFormat(itsParameters.format))
      theRequest.addParameter("type", Dali::demimetype(itsParameters.format));

    // Convert WMS width & height to projection xsize & ysize
    theRequest.removeParameter("width");
    theRequest.removeParameter("height");
    // This must be done after the validate_options call or we will not get the
    // correct exception as output

    std::string crs_decl = itsConfig.getCRSDefinition(crs);  // Pass GDAL string to renderer
    theRequest.addParameter(
        "projection.bbox",
        bbox_in_definition_axis_order(bbox, crs, crs_decl, projected_north_first(itsConfig, crs)));
    theRequest.addParameter("projection.xsize", Fmi::to_string(itsParameters.width));
    theRequest.addParameter("projection.ysize", Fmi::to_string(itsParameters.height));

    // Add interval if exists
    addIntervalParameters(theRequest, layerName);

    theRequest.addParameter("projection.crs", crs_decl);

    // Bounding box should always be defined using the main crs

    theRequest.addParameter("customer", itsConfig.layerCustomer(layerName));

    // The dimensions are validated and the current time is resolved by validateDimensions
    // once query string substitutions have been made
  }
  catch (...)
  {
    bool quiet = itsConfig.getDaliConfig().quiet();
    Fmi::Exception ex(BCP, "Invalid GetMap input parameters", nullptr);
    if (!itsParameters.debug)
      ex.disableStackTrace();  // full stack trace not useful for user input errors unless debugging
    if (quiet)
      ex.disableLogging();  // no journaling of user errors in release servers
    throw ex;
  }
}

std::string GetMap::background() const
{
  if (itsParameters.transparent)
    return {};
  const auto& color = itsParameters.bgcolor;
  return fmt::format("#{:02X}{:02X}{:02X}", color.red, color.green, color.blue);
}

std::vector<std::string> GetMap::layerNames() const
{
  std::vector<std::string> names;
  names.reserve(itsParameters.map_info_vector.size());
  for (const auto& map_info : itsParameters.map_info_vector)
    names.push_back(map_info.name);
  return names;
}

// ----------------------------------------------------------------------
/*!
 * \brief Validate the dimensions against the layers of the expanded products
 */
// ----------------------------------------------------------------------

GetMap::ResolvedDimensions GetMap::validateDimensions(
    Spine::HTTP::Request& theRequest, const std::vector<OGC::SharedLayer>& theLayers) const
{
  try
  {
    const auto& map_info = itsParameters.map_info_vector;
    if (theLayers.size() != map_info.size())
      throw Fmi::Exception(BCP, "Internal error: layer count mismatch in GetMap validation")
          .addParameter("Layers", Fmi::to_string(map_info.size()))
          .addParameter("Validated layers", Fmi::to_string(theLayers.size()));

    for (std::size_t i = 0; i < map_info.size(); i++)
    {
      if (!theLayers[i])
        throw Fmi::Exception(BCP, "The requested layer is not supported!")
            .addParameter(WMS_EXCEPTION_CODE, WMS_LAYER_NOT_DEFINED)
            .addParameter("Requested layer", map_info[i].name);
      validate_dimensions(itsParameters, *theLayers[i], map_info[i].name);
    }

    validate_format(itsParameters, itsConfig);

    // Each layer has a current time of its own. The time of the last layer with times is used for
    // the request and the layers without times.
    ResolvedDimensions ret;
    std::string request_time;
    for (std::size_t i = 0; i < map_info.size(); i++)
    {
      auto time = resolveTime(*theLayers[i], map_info[i].name);
      addDefaultValueWarnings(theRequest, *theLayers[i], time, ret.warnings);
      if (!time.empty())
        request_time = time;
      ret.times.push_back(std::move(time));
    }

    theRequest.removeParameter("time");
    if (!request_time.empty())
      theRequest.addParameter("time", request_time);
    return ret;
  }
  catch (...)
  {
    bool quiet = itsConfig.getDaliConfig().quiet();
    Fmi::Exception ex(BCP, "Invalid GetMap input parameters", nullptr);
    if (!itsParameters.debug)
      ex.disableStackTrace();
    if (quiet)
      ex.disableLogging();
    throw ex;
  }
}

std::vector<Json::Value> GetMap::jsons() const
{
  try
  {
    std::vector<Json::Value> jsonlayers;
    for (const auto& map_info : itsParameters.map_info_vector)
    {
      Json::Value json = itsConfig.json(map_info.name);
      itsConfig.applyMember(map_info.name, itsParameters.member, json);
      jsonlayers.push_back(json);
    }
    return jsonlayers;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Extracting GetMap JSON failed!");
  }
}

std::vector<std::string> GetMap::styles() const
{
  try
  {
    std::vector<std::string> ret;
    ret.reserve(itsParameters.map_info_vector.size());
    for (const auto& map_info : itsParameters.map_info_vector)
      ret.push_back(map_info.style);
    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Extracting GetMap styles failed!");
  }
}

}  // namespace WMS
}  // namespace Plugin
}  // namespace SmartMet
