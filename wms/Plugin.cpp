// ======================================================================
/*!
 * \brief SmartMet Dali plugin implementation
 */
// ======================================================================

#include "Plugin.h"
#include "DaliCapabilities.h"
#include "JsonTools.h"
#include "Mime.h"
#include "ParameterInfo.h"
#include "Png.h"
#include "Product.h"
#include "State.h"
#include "Webp.h"
#include "gridding/Gridder.h"
#include "ogc/AxisOrder.h"
#include "ogc/QueryStatus.h"
#include "press/ConverterCache.h"
#include "press/MinStroke.h"
#include "press/PagePdf.h"
#include "press/BlockLayers.h"
#include "press/ViewTime.h"
#ifdef WMS_WITH_PRESS_CMYK
#include "press/PdfCmyk.h"
#endif
#include "tiles/Config.h"
#include "tiles/Handler.h"
#include "wms/Config.h"
#include "wms/Exception.h"
#include "wms/Handler.h"
#include "wmts/Config.h"
#include "wmts/Handler.h"
#ifndef WITHOUT_AUTHENTICATION
#include <engines/authentication/Engine.h>
#endif
#include <boost/algorithm/string.hpp>
#include <boost/timer/timer.hpp>
#include <ctpp2/CDT.hpp>
#include <engines/avi/Engine.h>
#include <engines/contour/Engine.h>
#include <engines/geonames/Engine.h>
#include <engines/gis/Engine.h>
#include <engines/grid/Engine.h>
#include <engines/grid/ProjectedGrid.h>
#include <engines/observation/Engine.h>
#include <engines/osm/Engine.h>
#include <engines/querydata/Engine.h>
#include <engines/satellite/Engine.h>
#include <fmt/format.h>
#include <fmt/printf.h>
#include <gis/EPSGInfo.h>
#include <gis/SpatialReference.h>
#include <giza/Svg.h>
#include <grid-content/dataServer/definition/ServiceResults.h>
#include <json/reader.h>
#include <json/writer.h>
#include <macgyver/AnsiEscapeCodes.h>
#include <macgyver/Cancellation.h>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TemplateFormatter.h>
#include <macgyver/TimeFormatter.h>
#include <spine/Convenience.h>
#include <spine/FmiApiKey.h>
#include <spine/HostInfo.h>
#include <spine/Json.h>
#include <spine/Reactor.h>
#include <spine/SmartMet.h>
#include <trax/Contour.h>
#include <cstdint>
#include <dlfcn.h>
#include <sys/stat.h>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <libconfig.h++>
#include <memory>
#include <optional>
#include <random>
#include <utility>
#include <vector>

using namespace boost::placeholders;

namespace
{
// ----------------------------------------------------------------------
/*!
 * \brief Identify the shared object containing an address by its path, size
 *        and modification time
 */
// ----------------------------------------------------------------------

std::string binary_identity(const void* theAddress)
{
  Dl_info info;
  if (dladdr(theAddress, &info) == 0 || info.dli_fname == nullptr)
    return "unknown";
  std::error_code ec;
  auto path = std::filesystem::weakly_canonical(info.dli_fname, ec).string();
  if (ec)
    path = info.dli_fname;
  struct stat st;
  if (stat(path.c_str(), &st) != 0)
    return path;
  return fmt::format("{}:{}:{}", path, st.st_size, st.st_mtime);
}

void binary_identity_marker() {}

}  // namespace

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
Json::CharReaderBuilder charreaderbuilder;

// True if the resource is the URL or below it, e.g. /tiles or /tiles/collections
bool is_below(const std::string &resource, const std::string &url)
{
  return resource == url ||
         (resource.size() > url.size() && resource.compare(0, url.size(), url) == 0 &&
          resource[url.size()] == '/');
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value of a file: its path, modification time and size
 *
 * The contents are not hashed, since reading and hashing every byte of every
 * style sheet and symbol would be needed for each ETag calculation. The path
 * must be included: two different files may well share a modification time.
 */
// ----------------------------------------------------------------------

std::size_t file_hash(const Spine::FileCache &theFileCache, const std::string &thePath)
{
  if (thePath.empty())
    return 0;

  const auto stamp = theFileCache.stamp(thePath);

  auto hash = Fmi::hash_value(thePath);
  Fmi::hash_combine(hash, Fmi::hash_value(stamp.modification_time));
  Fmi::hash_combine(hash, Fmi::hash_value(stamp.size));
  return hash;
}

// ----------------------------------------------------------------------
/*!
 * \brief Validate name for inclusion
 *
 * A valid name does not lead upwards in a path if inserted into a path. If the name looks valid, we
 * return it so that we do not have to use if statements when this check is done. If the name does
 * not look valid, we throw.
 */
// ----------------------------------------------------------------------

std::string check_attack(std::string theName)
{
  try
  {
    // Reject both "../x" and a bare ".." (e.g. customer=".." climbs one level up
    // when inserted as a path component)
    if (theName.find("./") == std::string::npos && theName.find("..") == std::string::npos)
      return theName;  // cannot take const reference as input due to this line

    throw Fmi::Exception(
        BCP, "Attack IRI detected, relative paths upwards are not safe: '" + theName + "'");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// Keys accepted by Product and Properties classes:

const std::set<std::string, Spine::HTTP::ParamMap::key_compare> allowed_keys = {
    "animation",    "attributes", "clip",     "defs",         "forecastNumber",
    "forecastType", "geometryId", "height",   "interval_end", "interval_start",
    "language",     "level",      "levelId",  "levelid",      "margin",
    "origintime",   "png",        "producer", "projection",   "source",
    "source",       "svg_tmpl",   "time",     "time_offset",  "timestep",
    "title",        "type",       "tz",       "views",        "webp",
    "width",        "xmargin",    "ymargin"};

// Settings which select database contents and are passed to the database as such: the product
// files define them, the query string must not
const std::set<std::string> database_keys = {
    "where", "pgname", "schema", "table", "time_column", "fieldnames", "geometry_column"};

bool is_database_key(const std::string &theName)
{
  auto pos = theName.rfind('.');
  auto key = Fmi::ascii_tolower_copy(pos == std::string::npos ? theName : theName.substr(pos + 1));
  return database_keys.find(key) != database_keys.end();
}

// Recursively test whether a parsed JSON value contains any database-selection key
// as an object member name, at any depth.
bool json_has_database_key(const Json::Value &json)
{
  if (json.isArray())
  {
    for (const auto &item : json)
      if (json_has_database_key(item))
        return true;
  }
  else if (json.isObject())
  {
    for (const auto &name : json.getMemberNames())
    {
      if (database_keys.find(Fmi::ascii_tolower_copy(name)) != database_keys.end())
        return true;
      if (json_has_database_key(json[name]))
        return true;
    }
  }
  return false;
}

// A query-string value that parses as a JSON object or array can replace a whole
// product member and so smuggle database-selection keys (where/schema/table/...)
// past the name-only is_database_key() check. Reject such values; the product
// files, not the query string, define database selection.
bool value_smuggles_database_key(const std::string &value)
{
  if (!boost::algorithm::starts_with(value, "{") && !boost::algorithm::starts_with(value, "["))
    return false;
  Json::Value json;
  Json::Reader reader;
  if (!reader.parse(value, json, false))
    return false;
  return json_has_database_key(json);
}

void check_remaining_dali_json(Json::Value &json, const std::string &name)
{
  std::vector<std::string> deletions{"abstract", "refs", "styles"};

  for (const auto &delete_name : deletions)
    static_cast<void>(JsonTools::remove(json, delete_name));

  if (!json.empty())
  {
    Json::StyledWriter writer;
    std::cout << fmt::format("{} Remaining Dali json for product {}:\n{}\n",
                             Spine::log_time_str(),
                             name,
                             writer.write(json))
              << std::flush;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Inject a style element showing only one time animation frame
 *
 * Layers supporting time animation tag their elements with classes
 * "flashanim flashanim-f<N>". Each animation frame is rendered from the
 * same SVG with a style toggling the visibility of the buckets.
 */
// ----------------------------------------------------------------------

std::string injectFrameStyle(const std::string &theSvg, int theFrame, bool theAccumulate)
{
  std::string style = "<style type=\"text/css\">.flashanim{display:none}";
  if (theAccumulate)
    for (int i = 0; i <= theFrame; i++)
      style += ".flashanim-f" + Fmi::to_string(i) + "{display:inline}";
  else
    style += ".flashanim-f" + Fmi::to_string(theFrame) + "{display:inline}";
  style += "</style>";

  auto svgpos = theSvg.find("<svg");
  auto pos = (svgpos == std::string::npos ? svgpos : theSvg.find('>', svgpos));
  if (pos == std::string::npos)
    throw Fmi::Exception(BCP, "Cannot animate non-SVG content");

  std::string out;
  out.reserve(theSvg.size() + style.size());
  out.append(theSvg, 0, pos + 1);
  out += style;
  out.append(theSvg, pos + 1, std::string::npos);
  return out;
}

// Check the requested image size
void check_image_size(const Spine::HTTP::Request& theRequest, unsigned int maxImageSize)
{
  int width = Spine::optional_int(theRequest.getParameter("width"), 1000);
  int height = Spine::optional_int(theRequest.getParameter("height"), 1000);

  if (static_cast<double>(width) * static_cast<double>(height) > maxImageSize)
  {
    throw Fmi::Exception(BCP, "Too large image requested")
        .addParameter("limit", Fmi::to_string(maxImageSize));
  }

  if (width < 20 || width > 10000)
    throw Fmi::Exception(BCP, "Invalid 'width' value '" + Fmi::to_string(width) + "'!");

  if (height < 20 || height > 10000)
    throw Fmi::Exception(BCP, "Invalid 'height' value '" + Fmi::to_string(height) + "'!");
}

// Test whether the Dali output type is supported (case insensitive)
bool is_valid_dali_type(const std::string& fmt)
{
  for (const char* type : {"xml",
                           "svg",
                           "png",
                           "pdf",
                           "ps",
                           "webp",
                           "geojson",
                           "topojson",
                           "kml",
                           "cnf",
                           "geotiff",
                           "mvt",
                           "datatile"})
  {
    if (boost::iequals(fmt, type))
      return true;
  }
  return false;
}

// Response to an ETag request
void set_etag_response(Spine::HTTP::Response& theResponse,
                       const State& theState,
                       const std::string& theType,
                       std::size_t product_hash)
{
  theResponse.setHeader("Content-Type", mimeType(theType));
  theResponse.setHeader("ETag", fmt::sprintf("\"%x\"", product_hash));
  theResponse.setStatus(Spine::HTTP::Status::no_content);

  // Add updated expiration time if available
  const auto& expires = theState.getExpirationTime();
  if (expires)
  {
    std::shared_ptr<Fmi::TimeFormatter> tformat(Fmi::TimeFormatter::create("http"));
    theResponse.setHeader("Expires", tformat->format(*expires));
  }
}

// The failed grid data requests of the current request are the ones after this count (requests
// are processed in one thread)
thread_local unsigned long long request_data_errors = 0;

// True if a grid data request of the current request failed: the response lacks data that may
// become readable (for example a grid file not mounted yet), and it must not be cached under a
// product hash that does not change when the data becomes readable.
bool data_errors_in_request()
{
  return SmartMet::DataServer::getDataErrorCount() != request_data_errors;
}

// Set the Last-Modified and Expires headers
void set_cache_headers(Spine::HTTP::Response& theResponse, const State& state)
{
  std::shared_ptr<Fmi::TimeFormatter> tformat(Fmi::TimeFormatter::create("http"));

  const Fmi::DateTime t_now = Fmi::SecondClock::universal_time();
  const auto& modification_time = state.getModificationTime();
  if (!modification_time)
    theResponse.setHeader("Last-Modified", tformat->format(t_now));
  else
    theResponse.setHeader("Last-Modified", tformat->format(*modification_time));

  // Send expiration header only if there was no error. Note: 304 Not Modified must pass!

  bool is_error = (static_cast<int>(theResponse.getStatus()) >= 400);

  if (data_errors_in_request())
  {
    // Neither the frontend nor the clients may keep the response: without an ETag the frontend
    // does not cache it, and the clients must ask again. The ETag of the product hash set before
    // the product was generated would let the clients keep it as the valid product.
    theResponse.removeHeader("ETag");
    theResponse.setHeader("Cache-Control", "no-cache");
  }
  else if (!is_error)
  {
    const auto& expires = state.getExpirationTime();
    if (!expires)
      theResponse.setHeader("Expires", tformat->format(t_now + Fmi::Hours(1)));
    else
      theResponse.setHeader("Expires", tformat->format(*expires));
  }
}

// Move the product time by the day shift in the press time zone (UTC without a press block).
// The time is parsed as Properties::init does, so a product without a time stays without one.
void shift_product_time(Json::Value& theJson, const State& theState, int theDays)
{
  try
  {
    if (!theJson.isMember("time"))
      return;

    Json::Value tmp(Json::objectValue);
    tmp["time"] = theJson["time"];
    if (theJson.isMember("tz"))
      tmp["tz"] = theJson["tz"];

    Fmi::TimeZonePtr tz;
    JsonTools::remove_tz(tz, tmp, "tz", theState.getGeoEngine().getTimeZones());
    std::optional<Fmi::DateTime> time;
    JsonTools::remove_time(time, tmp, "time", tz);
    if (!time)
      return;

    std::string press_tz = "UTC";
    if (theJson.isMember("press"))
    {
      const auto& press = theJson["press"];
      if (press.isObject() && press.isMember("tz") && press["tz"].isString())
        press_tz = press["tz"].asString();
    }

    theJson["time"] = Fmi::to_iso_string(Press::shiftDays(*time, theDays, press_tz));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Applying dayshift to the product time failed!");
  }
}

}  // namespace

// Keep only acceptable querystring replacements (allowed keys or names with dots, but not
// settings passed to the database)

Spine::HTTP::ParamMap Dali::Plugin::extractValidParameters(const Spine::HTTP::ParamMap &theParams)
{
  Spine::HTTP::ParamMap ret;

  for (const auto &name_value : theParams)
  {
    const auto &name = name_value.first;
    bool has_dot = (name.find('.') != std::string::npos);
    if ((has_dot || allowed_keys.find(name) != allowed_keys.end()) && !is_database_key(name) &&
        !value_smuggles_database_key(name_value.second))
      ret.insert(name_value);
  }

  return ret;
}

// Any value except 0 or false silences the error log. Called from exception handlers,
// hence the value is not validated.

bool Dali::Plugin::isQuiet(const Spine::HTTP::Request &theRequest)
{
  auto quiet = theRequest.getParameter("quiet");
  return (quiet && *quiet != "0" && *quiet != "false");
}

// ----------------------------------------------------------------------
/*!
 * \print Information on product parameters
 */
// ----------------------------------------------------------------------

void Dali::Plugin::print(const ParameterInfos &infos)
{
  if (infos.empty())
  {
    std::cout << "No grid parameters used in the product\n";
  }
  else
  {
    const std::string missing = "?";
    std::cout << "Parameter information:\n";
    for (const auto &info : infos)
    {
      std::cout << fmt::format("Parameter={} Producer={} Level={}\n",
                               info.parameter,
                               (info.producer ? *info.producer : missing),
                               (info.level ? Fmi::to_string(*info.level) : missing));
    }
  }
  std::cout << std::flush;
}

// ----------------------------------------------------------------------
/*!
 * \brief Perform a Dali query
 */
// ----------------------------------------------------------------------

void Dali::Plugin::daliQuery(Spine::Reactor & /* theReactor */,
                             State &theState,
                             const Spine::HTTP::Request &theRequest,
                             Spine::HTTP::Response &theResponse)
{
  try
  {
    // Catalog endpoint: enumerate Dali products across customers.
    // Matches the standard OGC spelling but takes JSON for leaflet-fmi-style browsers.
    auto request_param = theRequest.getParameter("request");
    if (request_param && boost::iequals(*request_param, "GetCapabilities"))
    {
      DaliCapabilities catalog(*this);
      theResponse.setHeader("Content-Type", "application/json");
      theResponse.setContent(catalog.generate(theRequest, theState));
      return;
    }

    check_image_size(theRequest, itsConfig.maxImageSize());

    // Establish debugging related variables

    const bool print_hash = Spine::optional_bool(theRequest.getParameter("printhash"), false);

    const bool print_json = Spine::optional_bool(theRequest.getParameter("printjson"), false);

    const int json_stage = Spine::optional_int(theRequest.getParameter("stage"), 0);

    const bool print_params = Spine::optional_bool(theRequest.getParameter("printparams"), false);

    const bool usetimer = Spine::optional_bool(theRequest.getParameter("timer"), false);

    // Define the customer and image format

    theState.setCustomer(
        Spine::optional_string(theRequest.getParameter("customer"), itsConfig.defaultCustomer()));

    if (theState.getCustomer().empty())
      throw Fmi::Exception(BCP, "Customer setting is empty");

    // Get the product configuration

    std::string product_name = Spine::required_string(
        theRequest.getParameter("product"), "Product configuration option 'product' not given");

    theState.setName(theState.getCustomer() + "/" + product_name);

    auto json = getProductJson(theRequest, theState, product_name, json_stage);

    // Debugging

    if (print_json)
    {
      Json::StyledWriter writer;
      std::cout << fmt::format("Expanded {} Spine::Json:\n{}\n", product_name, writer.write(json));
    }

    // Special product for reading configuration files

    auto fmt = Spine::optional_string(theRequest.getParameter("type"), "svg");
    theState.setType(fmt);

    // Trivial error checks done first for speed

    if (!is_valid_dali_type(fmt))
    {
      throw Fmi::Exception(BCP, "Invalid 'type' value '" + fmt + "'!");
    }

    if (fmt == "cnf")
    {
      theResponse.setHeader("Content-Type", mimeType("cnf"));
      Json::StyledWriter writer;
      theResponse.setContent(writer.write(json));
      return;
    }

    // And initialize the product specs from the JSON

    // A press product without a time gets the run hour, so that previews need no time
    if (json.isObject() && json.isMember("press") && !json.isMember("time"))
      json["time"] = Fmi::to_iso_string(Press::defaultProductTime(theState.runTime()));

    // The day shift (qdpress -s) moves the whole page of a press product: the product valid time
    // is shifted once here, so all layers and the product hash see the shifted time. Other
    // products ignore the request parameter, it is not even validated.
    if (json.isObject() && json.isMember("press"))
    {
      if (const int dayshift = theState.dayShift(); dayshift != 0)
        shift_product_time(json, theState, dayshift);
    }

    // A view 'at' of a press product becomes the absolute view time (after the day shift)
    Press::resolveViewTimes(json, theState);

    Product product;
    product.init(json, theState, itsConfig);
    if (product.type.empty())
      product.type = theState.getType();

    if (print_params)
      print(product.getGridParameterInfo(theState));

    check_remaining_dali_json(json, theState.getName());

    product.check_errors(theRequest.getURI(), itsWarnedURLs);

    // Layer and view hashes may depend on the press settings (conditions)
    theState.setPressSettings(product.press ? &*product.press : nullptr);

    // Calculate hash for the product

    auto product_hash = product.hash_value(theState);

    // Press paths are relative to the customer directory. Reject bad ones for any output type,
    // and make changes to the palette or profile files change the hash of CMYK PDFs so that
    // stale cached results are never served.
    std::string customer_root = itsConfig.rootDirectory(theState.useWms()) + "/customers/" +
                                check_attack(theState.getCustomer());
    const bool press_cmyk_pdf = (product.press && product.type == "pdf" &&
                                 product.press->colour_mode == Press::ColourMode::Cmyk);
    if (product.press)
    {
      auto paths = Press::resolvePaths(customer_root, *product.press);
#ifndef WMS_WITH_PRESS_CMYK
      if (press_cmyk_pdf)
        throw Fmi::Exception(BCP, "This server was built without CMYK PDF support");
#endif
      if (press_cmyk_pdf && product_hash != Fmi::bad_hash)
        Fmi::hash_combine(product_hash, Press::filesHash(paths));
      // A press.names file changes the texts of every output type
      if (!paths.names.empty() && product_hash != Fmi::bad_hash)
        Fmi::hash_combine(product_hash, Press::namesFileHash(paths));
    }

    // If request was ETag request, respond accordingly
    if (product_hash != Fmi::bad_hash && theRequest.getHeader("X-Request-ETag"))
    {
      set_etag_response(theResponse, theState, product.type, product_hash);
      return;
    }

    // With a valid hash we can serve conditional requests: advertise the ETag
    // for every response path below and, when running standalone (no frontend
    // probe), honour If-None-Match / If-Match with 304 / 412 before generating
    // or returning any body.
    if (product_hash != Fmi::bad_hash)
    {
      auto etag = fmt::sprintf("\"%x\"", product_hash);
      theResponse.setHeader("ETag", etag);
      if (auto status = Spine::HTTP::conditionalResponseStatus(theRequest, etag))
      {
        theResponse.setStatus(*status);
        return;
      }
    }

    // Fmi::bad_hash marks an uncacheable product, it is never a cache key
    auto obj = findInImageCache(product_hash);

    if (obj)
    {
      theResponse.setHeader("Content-Type", mimeType(product.type));
      theResponse.setHeader("X-Backend-Cache", "1");
      theResponse.setContent(obj);
      return;
    }

    // GeoTiff: bypass CTPP/SVG pipeline entirely and return raw grid data
    if (product.type == "geotiff")
    {
      auto bytes = product.generateGeoTiff(theState);
      auto buffer = std::make_shared<std::string>(std::move(bytes));
      insertInImageCache(product_hash, buffer);
      theResponse.setHeader("Content-Type", mimeType("geotiff"));
      theResponse.setContent(buffer);
      return;
    }

    // MVT: bypass CTPP/SVG pipeline and return protobuf-encoded vector tile
    if (product.type == "mvt")
    {
      auto bytes = product.generateMVT(theState);
      auto buffer = std::make_shared<std::string>(std::move(bytes));
      insertInImageCache(product_hash, buffer);
      theResponse.setHeader("Content-Type", mimeType("mvt"));
      theResponse.setContent(buffer);
      return;
    }

    // DataTile: bypass CTPP/SVG pipeline and return RGBA-encoded float data PNG
    if (product.type == "datatile")
    {
      auto bytes = product.generateDataTile(theState);
      auto buffer = std::make_shared<std::string>(std::move(bytes));
      insertInImageCache(product_hash, buffer);
      theResponse.setHeader("Content-Type", mimeType("datatile"));
      theResponse.setContent(buffer);
      return;
    }

    // Get the product template

    if (!product.svg_tmpl)
      product.svg_tmpl = itsConfig.defaultTemplate(product.type);

    auto tmpl = getTemplate(*product.svg_tmpl);

    // Build the response CDT
    CTPP::CDT hash(CTPP::CDT::HASH_VAL);
    {
      std::unique_ptr<boost::timer::auto_cpu_timer> mytimer;
      if (theState.useTimer())
      {
        std::string report = "Product::generate finished in %t sec CPU, %w sec real\n";
        mytimer = std::make_unique<boost::timer::auto_cpu_timer>(2, report);
      }
      product.generate(hash, theState);
    }

    if (print_hash)
    {
      std::cout << fmt::format("Generated CDT for {} {}\n{}\n",
                               theState.getCustomer(),
                               product_name,
                               hash.RecursiveDump());
    }

    Fmi::check_cancelled();

    std::string output;
    std::string log;
    try
    {
      std::unique_ptr<boost::timer::auto_cpu_timer> mytimer;
      if (theState.useTimer())
      {
        std::string report = "Template processing finished in %t sec CPU, %w sec real\n";
        mytimer = std::make_unique<boost::timer::auto_cpu_timer>(2, report);
      }
      tmpl->process(hash, output, log);
    }
    catch (const CTPP::CTPPException &)
    {
      throw Fmi::Exception::Trace(BCP, "Template processing error!")
          .addParameter("Template", *product.svg_tmpl)
          .addParameter("Product", product_name);
    }
    catch (...)
    {
      throw Fmi::Exception::Trace(BCP, "Template processing error!")
          .addParameter("Template", *product.svg_tmpl)
          .addParameter("Product", product_name);
    }

    // Set the response content and mime type

    formatResponse(output,
                   product.type,
                   theRequest,
                   theResponse,
                   usetimer,
                   product,
                   product_hash,
                   press_cmyk_pdf ? customer_root : std::string());

    // boost auto_cpu_timer does not flush, we need to do it separately
    if (usetimer)
      std::cout << "Timed query finished\n";
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Query failed!");
  }
}

namespace
{
// Convert the SVG to the requested binary image format
std::string convertSvg(const std::string &theSvg,
                       const std::string &theType,
                       const Product &theProduct,
                       const Config &theConfig,
                       const std::string &theCustomerRoot,
                       Press::ConverterCache &theConverters)
{
  if (theType == "png")
    return Giza::Svg::topng(theSvg, theProduct.png.options);

  if (theType == "webp")
  {
    if (!theProduct.webp.frames)
      return Giza::Svg::towebp(theSvg, theProduct.png.options, theProduct.webp.options);

    // Animated WebP: render one frame per time animation bucket
    const int nframes = *theProduct.webp.frames;
    // Keep the original SVG and one frame-styled copy per animation frame.
    theProduct.checkAnimationMemory(theConfig,
                                    nframes,
                                    theSvg.size(),
                                    static_cast<std::size_t>(nframes) + 1);
    std::vector<std::string> svgs;
    svgs.reserve(nframes);
    for (int i = 0; i < nframes; i++)
      svgs.push_back(injectFrameStyle(theSvg, i, theProduct.webp.accumulate));
    std::vector<int> durations(nframes, theProduct.webp.frame_duration);
    return Giza::Svg::towebpanim(
        svgs, durations, theProduct.webp.loop, theProduct.png.options, theProduct.webp.options);
  }

  if (theType == "pdf")
  {
    // A press page is rendered at its exact size, topdf rounds to whole points
    auto pdf = (theProduct.press && theProduct.press->page)
                   ? Press::pageSvgToPdf(theSvg, *theProduct.press->page)
                   : Giza::Svg::topdf(theSvg);
    if (theProduct.press && theProduct.press->colour_mode == Press::ColourMode::Cmyk)
    {
      if (theCustomerRoot.empty())
        throw Fmi::Exception(BCP, "Press products are only available through the Dali interface");
#ifdef WMS_WITH_PRESS_CMYK
      const auto paths = Press::resolvePaths(theCustomerRoot, *theProduct.press);
      const auto converter = theConverters.get(paths);
      return Press::pdfToCmyk(pdf, *converter);
#else
      (void)theConverters;
      throw Fmi::Exception(BCP, "This server was built without CMYK PDF support");
#endif
    }
    return pdf;
  }

  if (theType == "ps")
    return Giza::Svg::tops(theSvg);

  throw Fmi::Exception(BCP, "Cannot convert SVG to unknown format '" + theType + "'");
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Convert the SVG to the response object
 */
// ----------------------------------------------------------------------

void Plugin::formatResponse(const std::string &theSvg,
                            const std::string &theType,
                            const Spine::HTTP::Request &theRequest,
                            Spine::HTTP::Response &theResponse,
                            bool usetimer,
                            const Product &theProduct,
                            std::size_t theHash,
                            const std::string &theCustomerRoot)
{
  try
  {
    std::set<std::string> text_formats{"xml",
                                       "svg",
                                       "image/svg+xml",
                                       "geojson",
                                       "topojson",
                                       "kml",
                                       "json",
                                       "html",
                                       "application/json",
                                       "cnf"};

    theResponse.setHeader("Content-Type", mimeType(theType));

    // Screen previews of a press product: hairlines raised to the minimum stroke width. Print
    // outputs (pdf, ps) are never changed.
    std::string previewSvg;
    const bool raiseStrokes = (theProduct.press && theProduct.press->preview_min_stroke_width &&
                               (theType == "svg" || theType == "image/svg+xml" || theType == "png"));
    if (raiseStrokes)
      previewSvg = Press::raiseStrokeWidths(theSvg, *theProduct.press->preview_min_stroke_width);
    const std::string& svg = (raiseStrokes ? previewSvg : theSvg);

    if (text_formats.find(theType) != text_formats.end())
    {
      // Set string content as-is
      if (svg.empty())
      {
        std::cerr << fmt::format("Warning: Empty input for request {} from {}\n",
                                 theRequest.getQueryString(),
                                 theRequest.getClientIP());
      }
      else
      {
        theResponse.setContent(svg);
        auto etag = (theHash != Fmi::bad_hash) ? theHash : Fmi::hash_value(svg);
        theResponse.setHeader("ETag", fmt::sprintf("\"%x\"", etag));
      }
    }
    else
    {
      // Convert buffer content
      Fmi::check_cancelled();
      std::unique_ptr<boost::timer::auto_cpu_timer> mytimer;
      if (usetimer)
      {
        std::string report = "svg_to_" + theType + " finished in %t sec CPU, %w sec real\n";
        mytimer = std::make_unique<boost::timer::auto_cpu_timer>(2, report);
      }

      auto buffer = std::make_shared<std::string>(
          convertSvg(svg, theType, theProduct, itsConfig, theCustomerRoot, itsPressConverters));

      auto etag = (theHash != Fmi::bad_hash) ? theHash : Fmi::hash_value(*buffer);
      if (!data_errors_in_request())
        itsImageCache->insert(etag, buffer);

      // For frontend caching
      theResponse.setHeader("ETag", fmt::sprintf("\"%x\"", etag));

      theResponse.setContent(buffer);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Response format failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Perform a WMS query and translate WMS exceptions to HTTP status codes
 */
// ----------------------------------------------------------------------

void Plugin::wmsQuery(Spine::Reactor& theReactor,
                      State& state,
                      const Spine::HTTP::Request& theRequest,
                      Spine::HTTP::Response& theResponse)
{
  try
  {
    OGC::QueryStatus status = itsWMSHandler->query(theReactor, state, theRequest, theResponse);

    switch (status)
    {
      case OGC::QueryStatus::FORBIDDEN:
      {
        theResponse.setStatus(Spine::HTTP::Status::forbidden, true);
        break;
      }
      case OGC::QueryStatus::OK:
      default:
        break;
    }
  }

  catch (const Fmi::Exception& wmsException)
  {
    Fmi::rethrow_if_cancelled();

    if (!isQuiet(theRequest))
      wmsException.printError();

    // The default for most responses, unless a service such as a database is unavailable:
    theResponse.setStatus(wmsException.isServiceUnavailable()
                              ? Spine::HTTP::Status::service_unavailable
                              : Spine::HTTP::Status::bad_request);

    const Fmi::Exception* e = wmsException.getExceptionByParameterName(WMS_EXCEPTION_CODE);

    if (e != nullptr)
    {
      // Status codes used by OGC and their HTTP response codes:
      // OperationNotSupported 501 Not Implemented
      // MissingParameterValue 400 Bad request
      // InvalidParameterValue 400 Bad request
      // VersionNegotiationFailed 400 Bad request
      // InvalidUpdateSequence 400 Bad request
      // OptionNotSupported 501 Not Implemented
      // NoApplicableCode 3xx, 4xx, 5xx Internal Server Error

      std::string exceptionCode = e->getParameterValue(WMS_EXCEPTION_CODE);

      theResponse.setHeader("X-WMS-Exception", exceptionCode);

      // The details of an unavailable service, such as database addresses, stay in the log
      std::string firstMessage =
          (wmsException.isServiceUnavailable() ? "Service temporarily unavailable"
                                               : wmsException.what());
      boost::algorithm::replace_all(firstMessage, "\n", " ");
      if (firstMessage.size() > 300)
        firstMessage.resize(300);
      theResponse.setHeader("X-WMS-Error", firstMessage);

      if (exceptionCode == WMS_LAYER_NOT_QUERYABLE || exceptionCode == WMS_OPERATION_NOT_SUPPORTED)
      {
        theResponse.setStatus(Spine::HTTP::Status::not_implemented);
      }
    }
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Main content handler
 */
// ----------------------------------------------------------------------

void Plugin::requestHandler(Spine::Reactor &theReactor,
                            const Spine::HTTP::Request &theRequest,
                            Spine::HTTP::Response &theResponse)
{
  try
  {
    const bool isdebug = Spine::optional_bool(theRequest.getParameter("debug"), false);

    theResponse.setHeader("Access-Control-Allow-Origin", "*");

    // WMS: if WMS exception is thrown or capabilities requested, the format must be xml in response
    // no matter what format-option was given in request
    try
    {
      request_data_errors = DataServer::getDataErrorCount();

      State state(*this, theRequest);
      state.useTimer(Spine::optional_bool(theRequest.getParameter("timer"), false));

      using Fmi::DateTime;

      const std::string &resource = theRequest.getResource();

      if (resource == itsConfig.wmsUrl())
      {
        state.useWms(true);

        theResponse.setStatus(Spine::HTTP::Status::ok);

        // may modify HTTP status set above
        wmsQuery(theReactor, state, theRequest, theResponse);
      }
      else if (is_below(resource, itsConfig.wmtsUrl()))
      {
        // WMTS REST interface — uses same product file tree as WMS
        state.useWms(true);
        theResponse.setStatus(Spine::HTTP::Status::ok);
        itsWMTSHandler->query(theReactor, state, theRequest, theResponse);
      }
      else if (is_below(resource, itsConfig.tilesUrl()))
      {
        // OGC API - Tiles interface — uses same product file tree as WMS
        state.useWms(true);
        theResponse.setStatus(Spine::HTTP::Status::ok);
        itsTilesHandler->query(theReactor, state, theRequest, theResponse);
      }
      else
      {
        state.useWms(false);

        theResponse.setStatus(Spine::HTTP::Status::ok);
        daliQuery(theReactor, state, theRequest, theResponse);
      }

      // Adding headers

      set_cache_headers(theResponse, state);
    }
    catch (...)
    {
      Fmi::rethrow_if_cancelled();

      // Catching all exceptions

      Fmi::Exception exception(BCP, "Request processing exception!", nullptr);
      exception.addParameter("URI", theRequest.getURI());
      exception.addParameter("ClientIP", theRequest.getClientIP());
      exception.addParameter("HostName", Spine::HostInfo::getHostName(theRequest.getClientIP()));

      const bool check_token = true;
      auto apikey = Spine::FmiApiKey::getFmiApiKey(theRequest, check_token);
      exception.addParameter("Apikey", (apikey ? *apikey : std::string("-")));

      if (!isQuiet(theRequest))
        exception.printError();

      if (isdebug)
      {
        // Delivering the exception information as HTTP content
        std::string fullMessage = exception.getHtmlStackTrace();
        // The stack trace includes the request URI and the Apikey parameter, either of
        // which can carry the caller's fmi-apikey. Redact the apikey value from the
        // client-facing debug content (the full value stays in the server log via
        // printError above) so debug=1 cannot be used to read back an apikey.
        if (apikey && !apikey->empty())
          boost::algorithm::replace_all(fullMessage, *apikey, "<redacted>");
        theResponse.setContent(fullMessage);
        theResponse.setStatus(Spine::HTTP::Status::ok);
      }
      else
      {
        theResponse.setStatus(exception.isServiceUnavailable()
                                  ? Spine::HTTP::Status::service_unavailable
                                  : Spine::HTTP::Status::bad_request);
      }

      // Adding the first exception information into the response header

      // The details of an unavailable service, such as database addresses, stay in the log
      std::string firstMessage =
          (exception.isServiceUnavailable() ? "Service temporarily unavailable" : exception.what());
      boost::algorithm::replace_all(firstMessage, "\n", " ");
      if (firstMessage.size() > 300)
        firstMessage.resize(300);
      theResponse.setHeader("X-Dali-Error", firstMessage);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Plugin constructor
 */
// ----------------------------------------------------------------------

Plugin::Plugin(Spine::Reactor *theReactor, const char *theConfig)
    : itsModuleName("WMS"),
      itsConfig(theConfig),
      itsReactor(theReactor),
      itsGridEngine(nullptr),
      itsQEngine(nullptr),
      itsContourEngine(nullptr),
      itsGisEngine(nullptr),
#ifdef WITHOUT_OBSERVATION
      itsGeoEngine(nullptr)
#else
      itsGeoEngine(nullptr),
      itsObsEngine(nullptr)
#endif

{
  try
  {
    if (theReactor->getRequiredAPIVersion() != SMARTMET_API_VERSION)
    {
      std::cerr << fmt::format(
          "{}{} * **Dali Plugin and Server SmartMet API version mismatch ** *{} {}\n ",
          ANSI_BOLD_ON,
          ANSI_FG_RED,
          ANSI_FG_DEFAULT,
          ANSI_BOLD_OFF);
      return;
    }

    // Size the process-wide Trax contouring worker pool once at startup. Without this the
    // band-parallel engine stays dormant; n == 0 (the default) keeps contouring single-threaded.
    Trax::Contour::set_worker_threads(itsConfig.contourWorkerThreads());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Initialize in a separate thread due to PostGIS slowness
 */
// ----------------------------------------------------------------------

void Plugin::init()
{
  try
  {
    // Imagecache

    itsImageCache = std::make_unique<ImageCache>(itsConfig.maxMemoryCacheSize(),
                                                 itsConfig.maxFilesystemCacheSize(),
                                                 itsConfig.filesystemCacheDirectory());

    // StyleSheet cache
    itsStyleSheetCache.resize(itsConfig.styleSheetCacheSize());

    // Contouring usage statistics

    const auto& precontour = itsConfig.precontour();
    if (precontour.statistics)
    {
      itsContourUsage =
          std::make_unique<ContourUsage>(precontour.max_recipes, precontour.half_life);

      using AdminRequestAccess = Spine::ContentHandlerMap::AdminRequestAccess;
      const double coverage = precontour.leadtime_coverage;
      itsReactor->addAdminTableRequestHandler(
          this,
          "wms:precontour",
          AdminRequestAccess::Private,
          [this, coverage](Spine::Reactor& /* theReactor */,
                           const Spine::HTTP::Request& /* theRequest */)
          { return itsContourUsage->table(coverage); },
          "WMS contouring usage statistics for precontouring");
    }

    // CONTOUR

    if (Spine::Reactor::isShuttingDown())
      return;

    itsContourEngine = itsReactor->getEngine<Engine::Contour::Engine>("Contour", nullptr);
    if (Spine::Reactor::isShuttingDown())
      return;

    // GIS

    itsGisEngine = itsReactor->getEngine<Engine::Gis::Engine>("Gis", nullptr);
    if (Spine::Reactor::isShuttingDown())
      return;

#ifndef WITHOUT_OSM
    // OSM (optional — only loaded when the engine is configured). A static
    // cast avoids referencing the type information of the engine, so that
    // the plugin can be loaded without the engine even without lazy linking.
    try
    {
      itsOSMEngine =
          std::static_pointer_cast<Engine::OSM::Engine>(itsReactor->getSingleton("OSM", nullptr));
    }
    catch (...)
    {
      itsOSMEngine = nullptr;
    }
    if (Spine::Reactor::isShuttingDown())
      return;
#endif

    // Satellite (optional — only loaded when the engine is configured)
    try
    {
      itsSatelliteEngine = itsReactor->getEngine<Engine::Satellite::Engine>("Satellite", nullptr);
    }
    catch (...)
    {
      itsSatelliteEngine = nullptr;
    }
    if (Spine::Reactor::isShuttingDown())
      return;

    // QUERYDATA

    itsQEngine = itsReactor->getEngine<Engine::Querydata::Engine>("Querydata", nullptr);
    if (Spine::Reactor::isShuttingDown())
      return;

    // GEONAMES

    itsGeoEngine = itsReactor->getEngine<Engine::Geonames::Engine>("Geonames", nullptr);
    if (Spine::Reactor::isShuttingDown())
      return;

    // GRID ENGINE
    if (!itsConfig.gridEngineDisabled())
    {
      itsGridEngine = itsReactor->getEngine<Engine::Grid::Engine>("grid", nullptr);
      itsGridEngine->setDem(itsGeoEngine->dem());
      itsGridEngine->setLandCover(itsGeoEngine->landCover());

      // Both engines are ready. Share only explicitly preloaded coordinate grids.
      for (const auto& grid : Engine::Grid::preloadedGrids())
      {
        if (Spine::Reactor::isShuttingDown())
          return;
        if (auto coordinates = grid.coordinates.lock())
        {
          try
          {
            itsContourEngine->preloadAnalysis(*coordinates, *grid.crs);
          }
          catch (const std::exception& e)
          {
            std::cerr << "Warning: Grid coordinate analysis preload failed: " << e.what() << '\n';
          }
        }
      }
    }

    // OBSERVATION

    if (Spine::Reactor::isShuttingDown())
      return;

#ifndef WITHOUT_OBSERVATION
    if (!itsConfig.obsEngineDisabled())
    {
      itsObsEngine = itsReactor->getEngine<Engine::Observation::Engine>("Observation", nullptr);
    }
#endif

#ifndef WITHOUT_AVI
    // AVI (optional — only needed by METAR layers)
    try
    {
      itsAviEngine = itsReactor->getEngine<Engine::Avi::Engine>("Avi", nullptr);
    }
    catch (...)
    {
      itsAviEngine = nullptr;
    }
    if (Spine::Reactor::isShuttingDown())
      return;
#endif

    // Gridded observations (optional: only when the configuration has a gridding group)
    if (itsConfig.getConfig().exists("gridding"))
    {
      Engine::Observation::Engine* obsengine = nullptr;
#ifndef WITHOUT_OBSERVATION
      obsengine = itsObsEngine.get();
#endif
      itsGridder = std::make_shared<Gridding::Gridder>(
          itsConfig.getConfig().lookup("gridding"), itsQEngine.get(), obsengine);
    }

    if (Spine::Reactor::isShuttingDown())
      return;

#ifndef WITHOUT_AUTHENTICATION

    // AUTHENTICATION
    std::unique_ptr<WMS::Config> wmsConfig;
    if (itsConfig.authenticate())
    {
      authEngine = itsReactor->getEngine<Engine::Authentication::Engine>("Authentication", nullptr);

// WMS configurations
#ifndef WITHOUT_OBSERVATION
      wmsConfig = std::make_unique<WMS::Config>(itsConfig,
                                                itsJsonCache,
                                                itsQEngine.get(),
                                                authEngine.get(),
                                                itsObsEngine.get(),
                                                itsGisEngine.get(),
                                                itsGridEngine.get());
#else
      wmsConfig = std::make_unique<WMS::Config>(
          itsConfig, itsJsonCache, itsQEngine.get(), authEngine.get(), itsGisEngine.get());
#endif
    }
    else
    {
#ifndef WITHOUT_OBSERVATION
      wmsConfig = std::make_unique<WMS::Config>(itsConfig,
                                                itsJsonCache,
                                                itsQEngine.get(),
                                                nullptr,
                                                itsObsEngine.get(),
                                                itsGisEngine.get(),
                                                itsGridEngine.get());
#else
      wmsConfig =
          std::make_unique<WMS::Config>(itsConfig, itsJsonCache, itsQEngine, nullptr, itsGisEngine);
#endif
    }

#else
#ifndef WITHOUT_OBSERVATION
    std::unique_ptr<WMS::Config> wmsConfig = std::make_unique<WMS::Config>(itsConfig,
                                                                           itsJsonCache,
                                                                           itsQEngine.get(),
                                                                           itsObsEngine.get(),
                                                                           itsGisEngine.get(),
                                                                           itsGridEngine.get());
#else
    std::unique_ptr<WMS::Config> wmsConfig = std::make_unique<WMS::Config>(
        itsConfig, itsJsonCache, itsQEngine.get(), itsGisEngine.get(), itsGridEngine.get());
#endif
#endif

    if (Spine::Reactor::isShuttingDown())
      wmsConfig->shutdown();

    wmsConfig->setSatelliteEngine(itsSatelliteEngine.get());
    wmsConfig->setGridder(itsGridder.get());

    wmsConfig->init();  // heavy initializations

    if (Spine::Reactor::isShuttingDown())
      wmsConfig->shutdown();

    // Save raw pointer before transferring ownership to WMS::Handler
    itsWMSConfig = wmsConfig.get();

    itsWMSHandler = std::make_unique<WMS::Handler>(itsConfig, itsJsonCache);
    itsWMSHandler->init(std::move(wmsConfig));

    // Initialize WMTS handler — shares layer registry with WMS via itsWMSConfig
    auto wmtsConfig = std::make_unique<WMTS::Config>(itsConfig, *itsWMSConfig);
    itsWMTSHandler = std::make_unique<WMTS::Handler>(itsConfig);
    itsWMTSHandler->init(std::move(wmtsConfig));
    // WMTS GetFeatureInfo is translated into WMS vocabulary and delegated to
    // the WMS handler, so both services share one feature-info implementation.
    itsWMTSHandler->setWMSHandler(itsWMSHandler.get());

    // Initialize OGC API - Tiles handler — shares layer registry with WMS via itsWMSConfig
    auto tilesConfig = std::make_unique<Tiles::Config>(itsConfig, *itsWMSConfig);
    itsTilesHandler = std::make_unique<Tiles::Handler>(itsConfig);
    itsTilesHandler->init(std::move(tilesConfig));
    // Feature info is translated into WMS vocabulary and delegated to the WMS
    // handler, like the WMTS FeatureInfo resource.
    itsTilesHandler->setWMSHandler(itsWMSHandler.get());

    // Register dali content handler

    if (!itsReactor->addContentHandler(
            this,
            Spine::Reactor::HandlerOptions(itsConfig.defaultUrl()),
            [this](Spine::Reactor &theReactor,
                   const Spine::HTTP::Request &theRequest,
                   Spine::HTTP::Response &theResponse)
            { callRequestHandler(theReactor, theRequest, theResponse); }))

      throw Fmi::Exception(BCP, "Failed to register Dali content handler");

    // Register WMS content handler

    if (!itsReactor->addContentHandler(
            this,
            Spine::Reactor::HandlerOptions(itsConfig.wmsUrl()),
            [this](Spine::Reactor &theReactor,
                   const Spine::HTTP::Request &theRequest,
                   Spine::HTTP::Response &theResponse)
            { callRequestHandler(theReactor, theRequest, theResponse); }))
      throw Fmi::Exception(BCP, "Failed to register WMS content handler");

    // Register WMTS content handler (prefix match: /wmts/... matches all REST paths)

    if (!itsReactor->addContentHandler(
            this,
            Spine::Reactor::HandlerOptions(itsConfig.wmtsUrl()).IsPrefix(),
            [this](Spine::Reactor &theReactor,
                   const Spine::HTTP::Request &theRequest,
                   Spine::HTTP::Response &theResponse)
            { callRequestHandler(theReactor, theRequest, theResponse); }))
      throw Fmi::Exception(BCP, "Failed to register WMTS content handler");

    // Register OGC API - Tiles content handler (prefix match: /tiles/... matches all REST paths)

    if (!itsReactor->addContentHandler(
            this,
            Spine::Reactor::HandlerOptions(itsConfig.tilesUrl()).IsPrefix(),
            [this](Spine::Reactor &theReactor,
                   const Spine::HTTP::Request &theRequest,
                   Spine::HTTP::Response &theResponse)
            { callRequestHandler(theReactor, theRequest, theResponse); }))
      throw Fmi::Exception(BCP, "Failed to register OGC API - Tiles content handler");

    initPrecontouring();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Init failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Start precontouring if enabled, see docs/precontouring.md
 */
// ----------------------------------------------------------------------

void Plugin::initPrecontouring()
{
  try
  {
    if (itsQEngine)
      itsProducerAliases = std::make_unique<ProducerAliases>(itsQEngine.get());

    const auto& precontour = itsConfig.precontour();
    if (!precontour.anyEnabled() || Spine::Reactor::isShuttingDown())
      return;

    // Recipes are selected from the statistics, also those of forced layers. Request
    // triggered contouring works without them.
    if (!itsContourUsage && (precontour.enabled || !precontour.force.empty()))
      std::cerr << "Warning: WMS precontouring of usage selected recipes and forced layers is "
                   "disabled since precontour.statistics is false\n";
    if (!itsQEngine || !itsContourEngine)
    {
      std::cerr << "Warning: WMS precontouring is disabled since the querydata or contour "
                   "engine is not available\n";
      return;
    }

    // A random token marks the internal requests for forced layers, so that
    // clients cannot force precontouring
    std::random_device rd;
    itsPrecontourToken = fmt::format("{:016x}{:016x}",
                                     (static_cast<std::uint64_t>(rd()) << 32) | rd(),
                                     (static_cast<std::uint64_t>(rd()) << 32) | rd());

    PrecontourHooks hooks;
    hooks.resolveCRS = [this](const std::string& name) { return precontourCRS(name); };
    hooks.requestForced = [this](const std::string& layer, const std::string& crs)
    { return requestPrecontour(layer, crs); };

    // Stored contours are reused after a restart only if the binaries producing them
    // are the same. The contour engine is identified by its virtual table.
    hooks.diskVersion = fmt::format(
        "1 {} {} {}",
        binary_identity(reinterpret_cast<const void*>(&binary_identity_marker)),
        binary_identity(*reinterpret_cast<const void* const*>(itsContourEngine.get())),
        binary_identity(reinterpret_cast<const void*>(&Trax::Contour::set_worker_threads)));

    auto* gridEngine =
        (itsGridEngine && itsGridEngine->isEnabled() ? itsGridEngine.get() : nullptr);
    auto worker = std::make_unique<PrecontourWorker>(
        precontour, *itsQEngine, *itsContourEngine, itsContourUsage.get(), std::move(hooks), gridEngine);
    worker->start();
    itsPrecontourWorker = std::move(worker);
    itsPrecontourStore = &itsPrecontourWorker->store();
    itsPrecontourWorkerPtr = itsPrecontourWorker.get();

    using AdminRequestAccess = Spine::ContentHandlerMap::AdminRequestAccess;
    itsReactor->addAdminTableRequestHandler(
        this,
        "wms:precontour-status",
        AdminRequestAccess::Private,
        [this](Spine::Reactor& /* theReactor */, const Spine::HTTP::Request& /* theRequest */)
        { return itsPrecontourWorker->table(); },
        "WMS precontouring status");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to start precontouring");
  }
}

bool Plugin::isPrecontourRequest(const Spine::HTTP::Request& theRequest) const
{
  if (itsPrecontourToken.empty())
    return false;
  const auto token = theRequest.getParameter("precontour");
  return (token && *token == itsPrecontourToken);
}

// ----------------------------------------------------------------------
/*!
 * \brief The definition of a WMS spatial reference name and its hash
 *
 * GetMap requests contour in the spatial reference created from the
 * definition, hence the hash equals that of the recipes of WMS requests.
 */
// ----------------------------------------------------------------------

std::optional<CrsVariant> Plugin::precontourCRS(const std::string& theName) const
{
  if (itsWMSConfig == nullptr)
    return {};
  CrsVariant variant;
  variant.crs = itsWMSConfig->getCRSDefinition(theName);
  variant.hash = Fmi::SpatialReference(variant.crs).hashValue();
  return variant;
}

// ----------------------------------------------------------------------
/*!
 * \brief Record the recipes of a forced layer with an internal GetMap request
 *
 * The request covers the whole valid area of the spatial reference so that
 * any data area is included. Only the contouring options of the layer are
 * needed, but the layer is contoured fully once, as when precontouring.
 * The spatial reference must be an EPSG code for the valid area.
 */
// ----------------------------------------------------------------------

bool Plugin::requestPrecontour(const std::string& theLayer, const std::string& theCRS)
{
  try
  {
    if (itsReactor == nullptr || itsWMSConfig == nullptr)
      return false;

    if (!boost::algorithm::starts_with(theCRS, "EPSG:"))
      throw Fmi::Exception(BCP, "Forced precontouring needs an EPSG spatial reference");
    const auto info = Fmi::EPSGInfo::getInfo(Fmi::stoi(theCRS.substr(5)));
    if (!info)
      throw Fmi::Exception(BCP, "Unknown EPSG spatial reference");

    // WMS 1.3.0 uses the axis order of the EPSG definition
    const auto& b = info->bounds;
    const auto bbox = (OGC::is_north_first(theCRS)
                           ? fmt::format("{},{},{},{}", b.south, b.west, b.north, b.east)
                           : fmt::format("{},{},{},{}", b.west, b.south, b.east, b.north));

    Spine::HTTP::Request request;
    request.setMethod(Spine::HTTP::RequestMethod::GET);
    request.setResource(itsConfig.wmsUrl());
    request.setClientIP("127.0.0.1");
    request.setParameter("service", "WMS");
    request.setParameter("request", "GetMap");
    request.setParameter("version", "1.3.0");
    request.setParameter("layers", theLayer);
    request.setParameter("styles", "");
    request.setParameter("crs", theCRS);
    request.setParameter("bbox", bbox);
    request.setParameter("width", "16");
    request.setParameter("height", "16");
    request.setParameter("format", "image/png");
    request.setParameter("quiet", "1");
    request.setParameter("precontour", itsPrecontourToken);

    Spine::HTTP::Response response;
    requestHandler(*itsReactor, request, response);

    if (response.getStatus() == Spine::HTTP::Status::ok)
      return true;

    std::cerr << fmt::format(
        "Warning: the precontouring request for the forced layer {} in {} failed: {}\n",
        theLayer,
        theCRS,
        response.getHeader("X-WMS-Error").value_or(
            response.getHeader("X-Dali-Error").value_or(response.getStatusString())));
    return false;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to request a forced layer for precontouring")
        .addParameter("Layer", theLayer)
        .addParameter("CRS", theCRS);
  }
}

std::string Plugin::resolveProducer(const std::string& theProducer) const
{
  if (!itsProducerAliases)
    return theProducer;
  return itsProducerAliases->resolve(theProducer);
}

// ----------------------------------------------------------------------
/*!
 * \brief Shutdown the plugin
 */
// ----------------------------------------------------------------------

void Plugin::shutdown()
{
  try
  {
    std::cout << "  -- Shutdown requested (dali)\n" << std::flush;

    // Stop precontouring first, requests will no longer find stored contours
    itsPrecontourStore = nullptr;
    itsPrecontourWorkerPtr = nullptr;
    if (itsPrecontourWorker)
      itsPrecontourWorker->stop();

    if (itsImageCache != nullptr)
      itsImageCache->shutdown();

    // Shut down WMTS and Tiles before WMS since they hold raw pointers into WMS::Config
    if (itsTilesHandler != nullptr)
      itsTilesHandler->shutdown();

    if (itsWMTSHandler != nullptr)
      itsWMTSHandler->shutdown();

    if (itsWMSHandler != nullptr)
      itsWMSHandler->shutdown();  // will wait for threads to finish
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Server thread pool determination
 */
// ----------------------------------------------------------------------

bool Plugin::queryIsFast(const Spine::HTTP::Request &theRequest) const
{
  try
  {
    // WMS/WMTS/Tiles requests should be handled ASAP, others, not so much
    const std::string &res = theRequest.getResource();
    return (res == itsConfig.wmsUrl() || is_below(res, itsConfig.wmtsUrl()) ||
            is_below(res, itsConfig.tilesUrl()));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Destructor
 */
// ----------------------------------------------------------------------

Plugin::~Plugin()
{
  if (itsImageCache != nullptr)
    itsImageCache->shutdown();

  if (itsWMSHandler != nullptr)
    itsWMSHandler->shutdown();
}

// ----------------------------------------------------------------------
/*!
 * \brief Cache lookup for binary image formats
 */
// ----------------------------------------------------------------------

std::shared_ptr<std::string> Plugin::findInImageCache(std::size_t hash) const
{
  if (!itsImageCache || hash == Fmi::bad_hash)
    return {};
  return itsImageCache->find(hash);
}

void Plugin::insertInImageCache(std::size_t hash, const std::shared_ptr<std::string>& data)
{
  // A product lacking data that may still become readable is not cached
  if (itsImageCache && hash != Fmi::bad_hash && !data_errors_in_request())
    itsImageCache->insert(hash, data);
}

// ----------------------------------------------------------------------
/*!
 * \brief Return the plugin name
 */
// ----------------------------------------------------------------------

const std::string &Plugin::getPluginName() const
{
  return itsModuleName;
}
// ----------------------------------------------------------------------
/*!
 * \brief Return the required version
 */
// ----------------------------------------------------------------------

int Plugin::getRequiredAPIVersion() const
{
  return SMARTMET_API_VERSION;
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the product JSON
 */
// ----------------------------------------------------------------------

Json::Value Plugin::getProductJson(const Spine::HTTP::Request &theRequest,
                                   const State &theState,
                                   const std::string &theName,
                                   int stage) const
{
  try
  {
    // Establish the path to the JSON file.

    // Reject relative paths leading upwards ("../") and absolute paths in the
    // customer and product names to prevent cross-tenant path traversal.

    std::string customer_root = (itsConfig.rootDirectory(theState.useWms()) + "/customers/" +
                                 check_attack(theState.getCustomer()));

    std::string product_path = customer_root + "/products/" + check_attack(theName) + ".json";

    if (!std::filesystem::exists(product_path))
    {
      throw Fmi::Exception(BCP, "Product file not found!").addParameter("File", product_path);
    }

    // Read the JSON

    std::string json_text = itsFileCache.get(product_path);

    Json::Value json;
    std::unique_ptr<Json::CharReader> reader(charreaderbuilder.newCharReader());
    std::string errors;
    if (!reader->parse(json_text.c_str(), json_text.c_str() + json_text.size(), &json, &errors))
      throw Fmi::Exception(BCP, "Legend template file parsing failed!")
          .addParameter("Product", product_path)
          .addParameter("Message", errors);

    if (stage == 1)
      return json;

    // Replace references (json: and ref:) from query string options

    auto params = extractValidParameters(theRequest.getParameterMap());

    // Prevent local file inclusion: query string "json:" and "ref:" includes must
    // not escape the configuration root via relative upward paths.

    for (const auto &name_value : params)
    {
      // The traversal check must inspect the value that replaceReferences will
      // actually use. A value written as a JSON string ("json:../..") is decoded by
      // parse_substitutions before the include is resolved, so a raw-prefix-only
      // check was bypassable; decode a quoted value first.
      std::string value = name_value.second;
      if (boost::algorithm::starts_with(value, "\""))
      {
        Json::Value decoded;
        Json::Reader reader;
        if (reader.parse(value, decoded, false) && decoded.isString())
          value = decoded.asString();
      }
      if (boost::algorithm::starts_with(value, "json:") ||
          boost::algorithm::starts_with(value, "ref:"))
      {
        if (value.find("..") != std::string::npos)
          throw Fmi::Exception(BCP, "Relative upward paths are not allowed in includes")
              .addParameter("Parameter", name_value.first);
      }
    }

    Spine::JSON::replaceReferences(json, params);

    if (stage == 2)
      return json;

    // Expand the JSON

    std::string layers_root = customer_root + "/layers/";

    Press::defaultContourCss(json, itsConfig.rootDirectory(theState.useWms()), layers_root);

    Spine::JSON::preprocess(
        json, itsConfig.rootDirectory(theState.useWms()), layers_root, itsJsonCache);

    if (stage == 3)
      return json;

    // Expand paths

    Spine::JSON::dereference(json);

    if (stage == 4)
      return json;

    // Modify variables as requested (not reference substitutions)

    Spine::JSON::expand(json, params, "", false);

    return json;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Resolve a resource path, caching the result
 *
 * Probing the candidate locations takes up to four filesystem::exists calls,
 * and the ETag hash value of a product resolves the path of every style sheet
 * and symbol it refers to. The result is therefore cached and revalidated at
 * the same interval as the contents of the files.
 *
 * Note that the list of tested paths is filled only when the path is actually
 * resolved. It is used for error messages only, and the callers report the
 * missing file even without it.
 */
// ----------------------------------------------------------------------

std::string Plugin::resolveFilePath(const std::string &theCustomer,
                                    const std::string &theSubDir,
                                    const std::string &theFileName,
                                    bool theWmsFlag,
                                    std::list<std::string> &theTestedPaths) const
{
  if (theCustomer.empty() || theFileName.empty())
    return "";

  try
  {
    const auto key = fmt::format("{}|{}|{}|{}", theWmsFlag, theCustomer, theSubDir, theFileName);
    const auto now = std::chrono::steady_clock::now();

    {
      Spine::ReadLock lock(itsPathCacheMutex);
      auto pos = itsPathCache.find(key);
      if (pos != itsPathCache.end() && now - pos->second.checked < itsPathCacheMaxAge)
        return pos->second.path;
    }

    auto file_path = searchFilePath(theCustomer, theSubDir, theFileName, theWmsFlag, theTestedPaths);

    {
      // The names may come from the query string, hence the size must be bounded.
      // The cache refills quickly, there is no need for anything fancier than a reset.
      Spine::WriteLock lock(itsPathCacheMutex);
      if (itsPathCache.size() >= itsPathCacheMaxSize)
        itsPathCache.clear();
      itsPathCache[key] = CachedPath{file_path, now};
    }

    return file_path;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Resolving file name failed: " + theFileName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Search the candidate locations for the given resource
 */
// ----------------------------------------------------------------------

std::string Plugin::searchFilePath(const std::string &theCustomer,
                                   const std::string &theSubDir,
                                   const std::string &theFileName,
                                   bool theWmsFlag,
                                   std::list<std::string> &theTestedPaths) const
{
  if (theCustomer.empty() || theFileName.empty())
    return "";

  try
  {
    std::string file_path;
    std::string filename = theFileName;

    // clang-format off
    /*
     * 1) If file name starts with '/' search from wms-root
     * 2) else check existence of file first from customer-path then from wms-root
     * 3) In wms-root check in the following order
     * 3.1) wms-root
     * 3.2) wms-root/resources/layers/<theSubDir> except for filters check wms-root/resources/filters
     * 3.3) wms-root/resources/<theSubDir>
     * 3.4) wms-root/resources
     */
    // clang-format on

    if (filename[0] != '/')
    {
      file_path = (itsConfig.rootDirectory(theWmsFlag) + "/customers/" + check_attack(theCustomer) +
                   theSubDir + check_attack(theFileName));
      theTestedPaths.push_back(file_path);
      if (!std::filesystem::exists(file_path))
        filename.insert(filename.begin(), '/');
    }
    if (filename[0] == '/')
    {
      file_path = itsConfig.rootDirectory(theWmsFlag) + check_attack(filename);
      theTestedPaths.push_back(file_path);
      if (!std::filesystem::exists(file_path))
      {
        if (theSubDir == "/filters/")
        {
          file_path =
              itsConfig.rootDirectory(theWmsFlag) + "/resources/filters" + check_attack(filename);
          theTestedPaths.push_back(file_path);
        }
        else
        {
          file_path = itsConfig.rootDirectory(theWmsFlag) + "/resources/layers" + theSubDir +
                      check_attack(filename);
          theTestedPaths.push_back(file_path);
          if (!std::filesystem::exists(file_path))
            file_path = itsConfig.rootDirectory(theWmsFlag) + "/resources" + theSubDir +
                        check_attack(filename);
          theTestedPaths.push_back(file_path);
          if (!std::filesystem::exists(file_path))
            file_path = itsConfig.rootDirectory(theWmsFlag) + "/resources" + check_attack(filename);
          theTestedPaths.push_back(file_path);
        }
      }
    }

    return file_path;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Resolving file name failed: " + theFileName);
  }
}

std::string Plugin::resolveSvgPath(const std::string &theCustomer,
                                   const std::string &theSubDir,
                                   const std::string &theFileName,
                                   bool theWmsFlag) const
{
  if (theCustomer.empty() || theFileName.empty())
    return {};

  std::list<std::string> tested_paths;

  auto file =
      resolveFilePath(theCustomer, theSubDir, theFileName + ".svg", theWmsFlag, tested_paths);
  if (std::filesystem::exists(file))
    return file;

  file = resolveFilePath(theCustomer, theSubDir, theFileName, theWmsFlag, tested_paths);
  if (std::filesystem::exists(file))
    return file;

  return file;

#if 0
  // Occasionally useful for debugging. We cannot require the file to exist though,
  // a "filter(#url)" may be an internal link instead of a reference to an external file
  
  throw Fmi::Exception(BCP, "File does not exist")
      .addParameter("Customer", theCustomer)
      .addParameter("Subdirectory", theSubDir)
      .addParameter("Name", theFileName)
      .addDetails(tested_paths);
#endif
}

// ----------------------------------------------------------------------
/*!
 * \brief Get CSS contents from the internal cache
 */
// ----------------------------------------------------------------------

std::string Plugin::getStyle(const std::string &theCustomer,
                             const std::string &theCSS,
                             bool theWmsFlag) const
{
  try
  {
    if (theCustomer.empty() || theCSS.empty())
      return "";

    // The name may come from the query string and the contents are printed into the
    // SVG as such, hence only style sheets may be read
    if (!boost::algorithm::ends_with(theCSS, ".css"))
      throw Fmi::Exception(BCP, "Style sheet names must end with '.css'");

    std::list<std::string> tested_files;
    std::string css_path =
        resolveFilePath(theCustomer, "/layers/", theCSS, theWmsFlag, tested_files);

    if (std::filesystem::exists(css_path))
      return itsFileCache.get(css_path);

    throw Fmi::Exception(BCP, "Failed to find CSS file").addDetails(tested_files);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to find style")
        .addParameter("Customer", theCustomer)
        .addParameter("CSS", theCSS);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the hash value of a style sheet
 *
 * The identity of a style sheet is described by its path, modification time and
 * size. Hashing the contents would require reading the whole file and hashing
 * every byte of it on every request. The other resource types (symbols, markers,
 * patterns, gradients, colormaps and filters) are hashed the same way.
 */
// ----------------------------------------------------------------------

std::size_t Plugin::getStyleHash(const std::string &theCustomer,
                                 const std::string &theCSS,
                                 bool theWmsFlag) const
{
  try
  {
    if (theCustomer.empty() || theCSS.empty())
      return 0;

    std::list<std::string> tested_files;
    std::string css_path =
        resolveFilePath(theCustomer, "/layers/", theCSS, theWmsFlag, tested_files);

    return file_hash(itsFileCache, css_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to find the hash value of a style")
        .addParameter("Customer", theCustomer)
        .addParameter("CSS", theCSS);
  }
}

std::map<std::string, std::string> Plugin::getStyle(const std::string &theCustomer,
                                                    const std::string &theCSS,
                                                    bool theWmsFlag,
                                                    const std::string &theSelector)
{
  try
  {
    auto css = getStyle(theCustomer, theCSS, theWmsFlag);

    if (!css.empty())
    {
      // The key is the content: the same file name may be used by several customers and by
      // both the Dali and the WMS root, and the file may change
      const auto hash = Fmi::hash_value(css);
      auto style = itsStyleSheetCache.find(hash);
      if (style)
        return style->declarations(theSelector);

      StyleSheet ss;
      ss.add(css);
      itsStyleSheetCache.insert(hash, ss);
      return ss.declarations(theSelector);
    }

    return {};
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to find style")
        .addParameter("Customer", theCustomer)
        .addParameter("CSS", theCSS)
        .addParameter("Selector", theSelector);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get template from the plugin cache
 */
// ----------------------------------------------------------------------

Fmi::SharedFormatter Plugin::getTemplate(const std::string &theName) const
{
  try
  {
    std::string tmpl_path = (itsConfig.templateDirectory() + "/" + check_attack(theName) + ".c2t");

    return itsTemplateFactory.get(tmpl_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to find template").addParameter("Template", theName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get Filter contents from the internal cache
 */
// ----------------------------------------------------------------------

std::string Plugin::getFilter(const std::string &theCustomer,
                              const std::string &theName,
                              bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return "";

    std::string filter_path = resolveSvgPath(theCustomer, "/filters/", theName, theWmsFlag);

    return itsFileCache.get(filter_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to find filter")
        .addParameter("Customer", theCustomer)
        .addParameter("Filter", theName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get Filter hash
 */
// ----------------------------------------------------------------------

std::size_t Plugin::getFilterHash(const std::string &theCustomer,
                                  const std::string &theName,
                                  bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return 0;

    std::string filter_path = resolveSvgPath(theCustomer, "/filters/", theName, theWmsFlag);

    return file_hash(itsFileCache, filter_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get marker contents from the internal cache
 */
// ----------------------------------------------------------------------

std::string Plugin::getMarker(const std::string &theCustomer,
                              const std::string &theName,
                              bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return "";

    std::string marker_path = resolveSvgPath(theCustomer, "/markers/", theName, theWmsFlag);

    return itsFileCache.get(marker_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to find marker")
        .addParameter("Customer", theCustomer)
        .addParameter("Marker", theName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get marker hash
 */
// ----------------------------------------------------------------------

std::size_t Plugin::getMarkerHash(const std::string &theCustomer,
                                  const std::string &theName,
                                  bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return 0;

    std::string marker_path = resolveSvgPath(theCustomer, "/markers/", theName, theWmsFlag);

    return file_hash(itsFileCache, marker_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to find marker hash")
        .addParameter("Customer", theCustomer)
        .addParameter("Marker", theName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get Symbol contents from the internal cache
 */
// ----------------------------------------------------------------------

std::string Plugin::getSymbol(const std::string &theCustomer,
                              const std::string &theName,
                              bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return "";

    std::string symbol_path = resolveSvgPath(theCustomer, "/symbols/", theName, theWmsFlag);

    return itsFileCache.get(symbol_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to find symbol!")
        .addParameter("Customer", theCustomer)
        .addParameter("Symbol", theName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get Symbol hash
 */
// ----------------------------------------------------------------------

std::size_t Plugin::getSymbolHash(const std::string &theCustomer,
                                  const std::string &theName,
                                  bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return 0;

    std::string symbol_path = resolveSvgPath(theCustomer, "/symbols/", theName, theWmsFlag);

    return file_hash(itsFileCache, symbol_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get Pattern contents from the internal cache
 */
// ----------------------------------------------------------------------

std::string Plugin::getPattern(const std::string &theCustomer,
                               const std::string &theName,
                               bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return "";

    std::string pattern_path = resolveSvgPath(theCustomer, "/patterns/", theName, theWmsFlag);

    return itsFileCache.get(pattern_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to find pattern")
        .addParameter("Customer", theCustomer)
        .addParameter("Pattern", theName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get Pattern hash
 */
// ----------------------------------------------------------------------

std::size_t Plugin::getPatternHash(const std::string &theCustomer,
                                   const std::string &theName,
                                   bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return 0;

    std::string pattern_path = resolveSvgPath(theCustomer, "/patterns/", theName, theWmsFlag);

    return file_hash(itsFileCache, pattern_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get Gradient contents from the internal cache
 */
// ----------------------------------------------------------------------

std::string Plugin::getGradient(const std::string &theCustomer,
                                const std::string &theName,
                                bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return "";

    std::string gradient_path = resolveSvgPath(theCustomer, "/gradients/", theName, theWmsFlag);

    return itsFileCache.get(gradient_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to find gradient")
        .addParameter("Customer", theCustomer)
        .addParameter("Gradient", theName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get Gradient hash
 */
// ----------------------------------------------------------------------

std::size_t Plugin::getGradientHash(const std::string &theCustomer,
                                    const std::string &theName,
                                    bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return 0;

    std::string gradient_path = resolveSvgPath(theCustomer, "/gradients/", theName, theWmsFlag);

    return file_hash(itsFileCache, gradient_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get ColorMap contents from the internal cache
 */
// ----------------------------------------------------------------------

std::string Plugin::getColorMap(const std::string &theCustomer,
                                const std::string &theName,
                                bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return "";

    std::list<std::string> tested_files;
    std::string colormap_path =
        resolveFilePath(theCustomer, "/colormaps/", theName + ".csv", theWmsFlag, tested_files);

    if (std::filesystem::exists(colormap_path))
      return itsFileCache.get(colormap_path);

    throw Fmi::Exception(BCP, "Failed to find ColorMap file").addDetails(tested_files);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to find colormap")
        .addParameter("Customer", theCustomer)
        .addParameter("ColorMap", theName);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get ColorMap hash
 */
// ----------------------------------------------------------------------

std::size_t Plugin::getColorMapHash(const std::string &theCustomer,
                                    const std::string &theName,
                                    bool theWmsFlag) const
{
  try
  {
    if (theName.empty())
      return 0;

    std::string colormap_path = resolveSvgPath(theCustomer, "/colormaps/", theName, theWmsFlag);

    return file_hash(itsFileCache, colormap_path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the configuration object - layers need to know defaults
 */
// ----------------------------------------------------------------------

const Config &Plugin::getConfig() const
{
  return itsConfig;
}

Fmi::Cache::CacheStatistics Plugin::getCacheStats() const
{
  Fmi::Cache::CacheStatistics ret;

  ret["Wms::image_cache::memory_cache [B]"] = itsImageCache->getMemoryCacheStats();
  ret["Wms::image_cache::file_cache [B]"] = itsImageCache->getFileCacheStats();
  ret["Wms::css_cache"] = itsStyleSheetCache.statistics();
  if (itsWMSHandler)
    ret["Wms::capabilities_cache"] = itsWMSHandler->getCapabilitiesCacheStats();
  if (itsGridder)
    for (const auto& item : itsGridder->getCacheStats())
      ret[item.first] = item.second;
  // TextUtility.cpp uses LRUCache which is not yet comparible
  // ret["Wms::text_extent_cache"] = getTextCacheStats();

  return ret;
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet

/*
 * Server knows us through the 'SmartMetPlugin' virtual interface, which
 * the 'Plugin' class implements.
 */

extern "C" SmartMetPlugin *create(SmartMet::Spine::Reactor *them, const char *config)
{
  return new SmartMet::Plugin::Dali::Plugin(them, config);
}

extern "C" void destroy(SmartMetPlugin *us)
{
  // This will call 'Plugin::~Plugin()' since the destructor is virtual
  delete us;  // NOLINT(cppcoreguidelines-owning-memory)
}
