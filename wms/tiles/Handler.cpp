// ======================================================================
/*!
 * \brief OGC API - Tiles handler implementation
 */
// ======================================================================

#include "Handler.h"
#include "../Config.h"
#include "../JsonTools.h"
#include "../MapboxStyle.h"
#include "../Mime.h"
#include "../Plugin.h"
#include "../Product.h"
#include "../State.h"
#include "../ogc/BaseURL.h"
#include "../ogc/Layer.h"
#include "../ogc/LayerHierarchy.h"
#include "../ogc/OpenApiLayers.h"
#include "../ogc/QueryStatus.h"
#include "../ogc/StyleSelection.h"
#include "../wms/Config.h"
#include "../wms/Handler.h"
#include "../wmts/TileMatrix.h"
#include "ApiDefinition.h"
#include "Config.h"
#include <boost/algorithm/string.hpp>
#include <boost/algorithm/string/classification.hpp>
#include <boost/algorithm/string/split.hpp>
#include <ctpp2/CDT.hpp>
#include <engines/osm/Engine.h>
#include <engines/osm/Style.h>
#include <engines/osm/TileStore.h>
#include <fmt/printf.h>
#include <json/json.h>
#include <macgyver/Cancellation.h>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TemplateFormatter.h>
#include <macgyver/TimeParser.h>
#include <spine/Convenience.h>
#include <spine/FmiApiKey.h>
#include <spine/HTTP.h>
#include <spine/Json.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <set>
#include <utility>

namespace SmartMet
{
namespace Plugin
{
namespace Tiles
{

using Dali::demimetype;
using Dali::mimeType;
using OGC::useStyle;

namespace
{
// The query string of a listing restricted to a namespace, for its self link
std::string namespaceQuery(const std::optional<std::string>& wms_namespace)
{
  if (!wms_namespace)
    return {};
  return "?namespace=" + Spine::HTTP::urlencode(*wms_namespace);
}
// Fmi::stoul returns an unsigned long, a larger number must not be truncated to 32 bits
unsigned int to_unsigned(const std::string& str)
{
  const auto value = Fmi::stoul(str);
  if (value > std::numeric_limits<unsigned int>::max())
    throw Fmi::Exception(BCP, "Number is too large").addParameter("Value", str);
  return static_cast<unsigned int>(value);
}

// -----------------------------------------------------------------------
// Path utilities
// -----------------------------------------------------------------------

// Split the resource path after the base /tiles prefix.
// Returns segments as a vector; empty vector means the landing page.
// Example: "/tiles/collections/rain/tiles/EPSG:3857/10/512/256"
//   → ["collections", "rain", "tiles", "EPSG:3857", "10", "512", "256"]
std::vector<std::string> splitTilesPath(const std::string& resource, const std::string& base_url)
{
  // Strip base_url prefix (e.g. "/tiles")
  if (resource.size() < base_url.size())
    return {};
  if (resource == base_url || resource == base_url + "/")
    return {};

  std::string rest = resource.substr(base_url.size());
  if (!rest.empty() && rest[0] == '/')
    rest = rest.substr(1);

  std::vector<std::string> parts;
  boost::algorithm::split(parts, rest, boost::is_any_of("/"));

  // Remove empty segments
  parts.erase(
      std::remove_if(parts.begin(), parts.end(), [](const std::string& s) { return s.empty(); }),
      parts.end());
  return parts;
}

// -----------------------------------------------------------------------
// JSON helpers
// -----------------------------------------------------------------------

Json::Value makeLink(const std::string& href,
                     const std::string& rel,
                     const std::string& type,
                     const std::string& title = {},
                     bool templated = false)
{
  Json::Value link;
  link["href"] = href;
  link["rel"] = rel;
  if (!type.empty())
    link["type"] = type;
  if (!title.empty())
    link["title"] = title;
  if (templated)
    link["templated"] = true;
  return link;
}

// The link of a tileset to the definition of its tile matrix set, required even when the set
// has a registered URI
Json::Value tilingSchemeLink(const std::string& base, const std::string& tmsId)
{
  return makeLink(base + "/tileMatrixSets/" + tmsId,
                  "http://www.opengis.net/def/rel/ogc/1.0/tiling-scheme",
                  "application/json",
                  tmsId + " tile matrix set");
}

std::string toJson(const Json::Value& val)
{
  Json::StreamWriterBuilder builder;
  builder["indentation"] = "";
  return Json::writeString(builder, val);
}

// -----------------------------------------------------------------------
// Format negotiation
// -----------------------------------------------------------------------

std::string extensionOrParamToMime(const std::string& f)
{
  if (f == "png" || f == "image/png")
    return "image/png";
  if (f == "webp" || f == "image/webp")
    return "image/webp";
  if (f == "svg" || f == "image/svg+xml")
    return "image/svg+xml";
  if (f == "tiff" || f == "geotiff" || f == "image/tiff")
    return "image/tiff";
  if (f == "mvt" || f == "pbf" || f == "application/vnd.mapbox-vector-tile")
    return "application/vnd.mapbox-vector-tile";
  if (f == "datatile" || f == "application/x-datatile+png")
    return "application/x-datatile+png";
  return {};
}

// The formats of the Accept header in the order of preference when their weights are equal
const std::vector<std::string> negotiated_formats{"image/webp",
                                                  "image/svg+xml",
                                                  "image/png",
                                                  "application/vnd.mapbox-vector-tile",
                                                  "image/tiff",
                                                  "application/x-datatile+png"};

// The weight of a media range of the Accept header, 1 by default
double accept_weight(const std::vector<std::string>& params)
{
  for (std::size_t i = 1; i < params.size(); i++)
  {
    const auto param = boost::algorithm::to_lower_copy(boost::algorithm::trim_copy(params[i]));
    if (!boost::algorithm::starts_with(param, "q="))
      continue;
    try
    {
      return Fmi::stod(param.substr(2));
    }
    catch (...)
    {
      return 0;
    }
  }
  return 1;
}

// The format preferred by the Accept header, empty if none of the formats is acceptable
std::string accepted_format(const std::string& accept)
{
  std::map<std::string, double> weights;
  std::vector<std::string> ranges;
  boost::algorithm::split(ranges, accept, boost::algorithm::is_any_of(","));
  for (const auto& range : ranges)
  {
    std::vector<std::string> params;
    boost::algorithm::split(params, range, boost::algorithm::is_any_of(";"));
    const auto type = boost::algorithm::to_lower_copy(boost::algorithm::trim_copy(params[0]));
    weights[type] = accept_weight(params);
  }

  std::string best;
  double best_weight = 0;
  for (const auto& format : negotiated_formats)
  {
    const auto pos = weights.find(format);
    if (pos != weights.end() && pos->second > best_weight)
    {
      best = format;
      best_weight = pos->second;
    }
  }

  // PNG is the default format for the wildcards, unless it is explicitly refused
  if (weights.find("image/png") == weights.end())
    for (const char* wildcard : {"image/*", "*/*"})
    {
      const auto pos = weights.find(wildcard);
      if (pos != weights.end() && pos->second > best_weight)
      {
        best = "image/png";
        best_weight = pos->second;
      }
    }
  return best;
}

// Describe the first invalid dimension value of the request, empty if there are none
std::string invalid_dimension(const Spine::HTTP::Request& theRequest)
{
  for (const char* name : {"datetime", "TIME", "reference_time"})
  {
    const auto value = Spine::optional_string(theRequest.getParameter(name), "");
    if (value.empty() || boost::algorithm::iequals(value, "current"))
      continue;
    if (value.find('/') != std::string::npos)
      return std::string("Intervals are not supported in ") + name +
             ", a tile is available for a single time only: " + value;
    try
    {
      Fmi::TimeParser::parse(value);
    }
    catch (...)
    {
      return std::string("Invalid ") + name + ": " + value;
    }
  }

  const auto elevation = Spine::optional_string(theRequest.getParameter("elevation"), "");
  try
  {
    if (!elevation.empty())
      Fmi::stod(elevation);
  }
  catch (...)
  {
    return "Invalid elevation: " + elevation;
  }
  return {};
}

// -----------------------------------------------------------------------
/*!
 * \brief Round a bounding box corner outwards to 0.00001 degrees
 *
 * The extents of projected data are computed with GDAL/PROJ, whose last
 * bits differ between versions, and they would be printed with 17
 * significant digits. The data and the station coordinates are accurate
 * to about one meter, hence the corners are rounded outwards to about a
 * meter. The tolerance keeps a value within rounding noise of a step on
 * that step, so that the result does not depend on the platform.
 */
// -----------------------------------------------------------------------

double roundCorner(double value, bool up, double limit)
{
  const double steps = 1e5;       // per degree
  const double tolerance = 1e-6;  // steps
  if (up)
    return std::min(limit, std::ceil(value * steps - tolerance) / steps);
  return std::max(limit, std::floor(value * steps + tolerance) / steps);
}

// Split a comma separated list
std::vector<std::string> split_csv(const std::string& s)
{
  std::vector<std::string> out;
  boost::algorithm::split(out, s, boost::is_any_of(","));
  return out;
}

// Split an ISO 8601 "start/end/period" range into its parts
std::vector<std::string> slash_parts(const std::string& item)
{
  std::vector<std::string> parts;
  boost::algorithm::split(parts, item, boost::is_any_of("/"));
  return parts;
}

// Spatial extent from the geographic bounding box
void add_spatial_extent(Json::Value& doc, CTPP::CDT& bb)
{
  Json::Value spatial;
  Json::Value bboxArr(Json::arrayValue);
  // The schema requires numbers, not the strings CTPP would render.
  auto corner = [&](const char* key, double dflt)
  { return bb.Exists(key) ? bb.At(key).GetFloat() : dflt; };
  Json::Value corners(Json::arrayValue);
  corners.append(roundCorner(corner("west_bound_longitude", -180), false, -180));
  corners.append(roundCorner(corner("south_bound_latitude", -90), false, -90));
  corners.append(roundCorner(corner("east_bound_longitude", 180), true, 180));
  corners.append(roundCorner(corner("north_bound_latitude", 90), true, 90));
  bboxArr.append(corners);
  spatial["bbox"] = bboxArr;
  spatial["crs"] = "http://www.opengis.net/def/crs/OGC/1.3/CRS84";
  doc["extent"]["spatial"] = spatial;
}

// Temporal extent of one time dimension entry
void add_temporal_extent(Json::Value& doc, CTPP::CDT& e)
{
  if (!e.Exists("name") || e.At("name").GetString() != "time" || !e.Exists("value"))
    return;

  auto items = split_csv(e.At("value").GetString());
  if (items.empty())
    return;

  std::vector<std::string> instants;
  std::string resolution;
  bool has_range = false;

  for (const auto& item : items)
  {
    auto parts = slash_parts(item);
    if (parts.size() >= 2)
    {
      has_range = true;
      if (parts.size() >= 3 && resolution.empty())
        resolution = parts[2];
    }
    else
      instants.push_back(item);
  }

  const auto first_parts = slash_parts(items.front());
  const auto last_parts = slash_parts(items.back());

  Json::Value pair(Json::arrayValue);
  pair.append(first_parts.front());
  pair.append(last_parts.size() >= 2 ? last_parts[1] : last_parts.front());
  Json::Value interval(Json::arrayValue);
  interval.append(pair);
  doc["extent"]["temporal"]["interval"] = interval;
  doc["extent"]["temporal"]["trs"] = "http://www.opengis.net/def/uom/ISO-8601/0/Gregorian";

  // Only a pure list of instants can be enumerated exactly; a range is
  // described by its period instead.
  if (!has_range && !instants.empty())
  {
    Json::Value values(Json::arrayValue);
    for (const auto& v : instants)
      values.append(v);
    doc["extent"]["temporal"]["values"] = values;
  }
  if (!resolution.empty())
    doc["extent"]["temporal"]["resolution"] = resolution;
}

// True for a single level 0, which surface-level data carries
bool is_trivial_levels(const std::vector<std::string>& vals)
{
  if (vals.size() != 1)
    return false;
  try
  {
    return Fmi::stod(vals.front()) == 0.0;
  }
  catch (...)
  {
    return false;
  }
}

// Vertical extent of one elevation dimension entry
void add_vertical_extent(Json::Value& doc, CTPP::CDT& e)
{
  if (!e.Exists("value"))
    return;
  auto vals = split_csv(e.At("value").GetString());
  if (vals.empty() || is_trivial_levels(vals))
    return;
  Json::Value values(Json::arrayValue);
  for (const auto& v : vals)
    values.append(v);
  Json::Value pair(Json::arrayValue);
  pair.append(vals.front());
  pair.append(vals.back());
  Json::Value interval(Json::arrayValue);
  interval.append(pair);
  doc["extent"]["vertical"]["interval"] = interval;
  doc["extent"]["vertical"]["values"] = values;
  // The schema requires a vrs for every additional dimension. Levels
  // without a unit symbol (hybrid, sounding, ...) are named by type.
  std::string vrs;
  if (e.Exists("units"))
    vrs = e.At("units").GetString();
  if (vrs.empty() && e.Exists("level_name"))
    vrs = e.At("level_name").GetString();
  if (!vrs.empty())
    doc["extent"]["vertical"]["vrs"] = vrs;
}

// Ensemble member extent of a member dimension entry
void add_member_extent(Json::Value& doc, CTPP::CDT& e)
{
  if (!e.Exists("value"))
    return;
  auto vals = split_csv(e.At("value").GetString());
  if (vals.empty())
    return;
  Json::Value values(Json::arrayValue);
  for (const auto& v : vals)
    values.append(Fmi::stoi(v));
  Json::Value pair(Json::arrayValue);
  pair.append(values[0]);
  pair.append(values[values.size() - 1]);
  Json::Value interval(Json::arrayValue);
  interval.append(pair);
  auto& member = doc["extent"]["member"];
  member["interval"] = interval;
  member["values"] = values;
  // GRIB2 product definition template 4.1: individual ensemble forecast
  member["definition"] = "http://codes.wmo.int/grib2/codeflag/4.0/1";
  member["variableType"] = "numericalNominal";
}

// Apply the function to each element of an array, or to a hash
void for_each_entry(CTPP::CDT& node, const std::function<void(CTPP::CDT&)>& fun)
{
  if (node.GetType() == CTPP::CDT::ARRAY_VAL)
    for (std::size_t i = 0; i < node.Size(); ++i)
      fun(node[i]);
  else if (node.GetType() == CTPP::CDT::HASH_VAL)
    fun(node);
}

// -----------------------------------------------------------------------
/*!
 * \brief Add the OGC API - Common Part 2 extent (spatial, temporal, vertical)
 *        of a capabilities layer entry to a collection description.
 *
 * Used both for the /collections list and the /collections/{id} description,
 * which the spec requires to carry identical extents.
 */
// -----------------------------------------------------------------------

void addCollectionExtent(Json::Value& doc, CTPP::CDT& wl)
{
  // Spatial extent
  if (wl.Exists("ex_geographic_bounding_box"))
    add_spatial_extent(doc, wl.At("ex_geographic_bounding_box"));

  // Temporal extent (OGC API - Common Part 2): interval [[start, end]].
  //
  // A WMS time dimension is a comma separated list whose items are either
  // instants or ISO 8601 "start/end/period" ranges. Taking the first and
  // last item verbatim only works for a list of instants: for a single
  // range it published interval [[range, range]], which no client can
  // parse. Split the endpoints out of the range, and additionally report
  // the discrete instants (as "vertical" already does) and the period --
  // the interval alone gives a client no cadence to step a time slider by.
  if (wl.Exists("time_dimension"))
    for_each_entry(wl.At("time_dimension"), [&](CTPP::CDT& e) { add_temporal_extent(doc, e); });

  // Vertical (elevation) extent — discrete levels the layer offers.
  //
  // Surface-level data carries a single level 0 with no units. That is not a
  // vertical extent a client could select anything from, so it is not emitted.
  if (wl.Exists("elevation_dimension"))
    for_each_entry(wl.At("elevation_dimension"),
                   [&](CTPP::CDT& e) { add_vertical_extent(doc, e); });

  // Perturbed ensemble members (Uniform Additional Dimensions)
  if (wl.Exists("member_dimension"))
    for_each_entry(wl.At("member_dimension"), [&](CTPP::CDT& e) { add_member_extent(doc, e); });
}

}  // namespace

// -----------------------------------------------------------------------

Handler::Handler(const Dali::Config& daliConfig) : itsDaliConfig(daliConfig) {}

void Handler::init(std::unique_ptr<Config> tilesConfig)
{
  itsTilesConfig = std::move(tilesConfig);

  auto settings = Spine::OpenAPI::Settings::parse(itsDaliConfig.getConfig());
  if (settings.enabled)
  {
    itsApi = std::make_unique<Spine::OpenAPI::Publisher>(std::move(settings));
    itsApi->addToCatalog(itsDaliConfig.tilesUrl(), API_TITLE, API_DESCRIPTION, "tiles");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/api, /tiles/api/docs and the documentation files
 *
 * The definition lists the layers, styles and levels the apikey of the
 * client has access to. It is regenerated on demand when the capabilities
 * have changed since it was generated.
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleApi(const Spine::HTTP::Request& theRequest,
                               Spine::HTTP::Response& theResponse)
{
  try
  {
    const auto& root = itsDaliConfig.tilesUrl();
    if (!itsApi || !Spine::OpenAPI::Publisher::isApiResource(theRequest.getResource(), root))
    {
      sendError(404, "Not Found", "Resource not found: " + theRequest.getResource(), theResponse);
      return QueryStatus::OK;
    }

    // The documentation files do not need the definition. The definition lists the layers
    // the apikey of the client has access to, like the capabilities.
    std::shared_ptr<const Spine::OpenAPI::Definition> definition;
    if (theRequest.getResource().find("/api/docs/") == std::string::npos)
    {
      auto apikey = Spine::FmiApiKey::getFmiApiKey(theRequest, true);
      definition =
          itsApiCache.get(itsTilesConfig->wmsConfig(),
                          itsDaliConfig,
                          apikey,
                          [this](const std::vector<OGC::OpenApiLayer>& layers)
                          { return apiDefinition(*itsTilesConfig, layers, itsApi->settings()); });
    }

    itsApi->handle(
        theRequest, theResponse, root, Spine::OpenAPI::serverUrl(theRequest, root), definition);
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles API definition failed!");
  }
}

void Handler::shutdown()
{
  // Stateless per request — nothing to tear down.
}

// -----------------------------------------------------------------------
/*!
 * \brief Main OGC API - Tiles entry point
 */
// -----------------------------------------------------------------------
QueryStatus Handler::query(const Spine::Reactor& theReactor,
                           Dali::State& theState,
                           const Spine::HTTP::Request& theRequest,
                           Spine::HTTP::Response& theResponse)
{
  try
  {
    const std::string& resource = theRequest.getResource();
    const std::string base = computeBaseUrl(theRequest);

    auto parts = splitTilesPath(resource, itsDaliConfig.tilesUrl());

    // --- Landing page ---
    if (parts.empty())
      return handleLandingPage(base, theResponse);

    // --- /conformance ---
    if (parts.size() == 1 && parts[0] == "conformance")
      return handleConformance(base, theResponse);

    // --- /api, /api/docs and the documentation files ---
    if (parts[0] == "api")
      return handleApi(theRequest, theResponse);

    // --- /tileMatrixSets ---
    if (parts[0] == "tileMatrixSets")
    {
      if (parts.size() == 1)
        return handleTileMatrixSets(base, theResponse);
      if (parts.size() == 2)
        return handleTileMatrixSet(base, parts[1], theResponse);
    }

    // --- /styles (OGC API - Styles style set list) ---
    if (parts[0] == "styles" && parts.size() == 1)
    {
      setMetadataCacheTimes(theState, std::nullopt, theRequest.getParameter("namespace"));
      return handleStyles(base, theState, theRequest, theResponse);
    }

    // --- /collections ---
    if (parts[0] == "collections")
    {
      auto status = routeCollections(theReactor, base, parts, theState, theRequest, theResponse);
      if (status)
        return *status;
    }

    sendError(
        404, "Not Found", "No matching OGC API - Tiles endpoint for: " + resource, theResponse);
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC API - Tiles query failed!");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief Set the expiration and modification times of a metadata response
 *
 * The response describes a single collection if one is given, otherwise all of
 * them, or those in the requested namespace.
 */
// -----------------------------------------------------------------------
void Handler::setMetadataCacheTimes(const Dali::State& theState,
                                    const std::optional<std::string>& theCollection,
                                    const std::optional<std::string>& theNamespace) const
{
  const auto& wmsConfig = itsTilesConfig->wmsConfig();
  if (theCollection)
    theState.updateExpirationTime(wmsConfig.getLayerCapabilitiesExpirationTime(*theCollection));
  else
    theState.updateExpirationTime(wmsConfig.getCapabilitiesExpirationTime(theNamespace));
  theState.updateModificationTime(wmsConfig.getCapabilitiesModificationTime());
}

// -----------------------------------------------------------------------
/*!
 * \brief Route the /collections requests, returns nothing if the path is not recognized
 */
// -----------------------------------------------------------------------
std::optional<QueryStatus> Handler::routeCollections(const Spine::Reactor& theReactor,
                                                     const std::string& base,
                                                     const std::vector<std::string>& parts,
                                                     Dali::State& theState,
                                                     const Spine::HTTP::Request& theRequest,
                                                     Spine::HTTP::Response& theResponse)
{
  // The collection metadata contains the temporal extent of the data, so it
  // expires when new data is expected like the WMS GetCapabilities response
  // does. Tiles and feature info (7 or more path segments) estimate their
  // expiration time from the data they use.
  if (parts.size() == 1)
    setMetadataCacheTimes(theState, std::nullopt, theRequest.getParameter("namespace"));
  else if (parts.size() < 7)
    setMetadataCacheTimes(theState, parts[1]);

  if (parts.size() == 1)
    return handleCollections(base, theState, theRequest, theResponse);

  const std::string& collId = parts[1];

  if (parts.size() == 2)
    return handleCollection(base, collId, theState, theRequest, theResponse);

  if (parts.size() == 3 && parts[2] == "tiles")
    return handleCollectionTilesets(base, collId, theResponse);

  if (parts.size() == 4 && parts[2] == "tiles")
    return handleTilesetMetadata(base, collId, parts[3], theResponse);

  // --- /collections/{id}/styles (OGC API - Styles) ---
  if (parts.size() == 3 && parts[2] == "styles")
    return handleCollectionStyles(base, collId, theRequest, theResponse);

  if (parts.size() == 4 && parts[2] == "styles")
    return handleStyle(base, collId, parts[3], theState, theRequest, theResponse);

  // /collections/{id}/tiles/{tmsId}/{tm}/{row}/{col}
  if (parts.size() == 7 && parts[2] == "tiles")
    return routeGetTile(theState, theRequest, theResponse, parts);

  // /collections/{id}/tiles/{tmsId}/{tm}/{row}/{col}/{j}/{i} — feature info
  // (non-standard extension mirroring the WMTS FeatureInfo resource)
  if (parts.size() == 9 && parts[2] == "tiles")
    return routeGetFeatureInfo(theReactor, theState, theRequest, theResponse, parts);
  return std::nullopt;
}

// -----------------------------------------------------------------------
/*!
 * \brief Parse /collections/{id}/tiles/{tmsId}/{tm}/{row}/{col} and get the tile
 */
// -----------------------------------------------------------------------
QueryStatus Handler::routeGetTile(Dali::State& theState,
                                  const Spine::HTTP::Request& theRequest,
                                  Spine::HTTP::Response& theResponse,
                                  const std::vector<std::string>& parts)
{
  const std::string& collId = parts[1];
  const std::string& tmsId = parts[3];
  const std::string& tmId = parts[4];

  unsigned row = 0;
  unsigned col = 0;
  try
  {
    row = to_unsigned(parts[5]);
    col = to_unsigned(parts[6]);
  }
  catch (...)
  {
    sendError(400,
              "Bad Request",
              "Invalid tile row or column: " + parts[5] + "/" + parts[6],
              theResponse);
    return QueryStatus::OK;
  }

  const auto dimension_error = invalid_dimension(theRequest);
  if (!dimension_error.empty())
  {
    sendError(400, "Bad Request", dimension_error, theResponse);
    return QueryStatus::OK;
  }

  std::string format = negotiateFormat(theRequest);
  if (format.empty())
  {
    if (auto requested = theRequest.getParameter("f"))
      sendError(400, "Bad Request", "Unsupported tile format: " + *requested, theResponse);
    else
      sendError(406,
                "Not Acceptable",
                "None of the formats in the Accept header is available",
                theResponse);
    return QueryStatus::OK;
  }
  if (!itsTilesConfig->isValidFormat(format))
  {
    sendError(400, "Bad Request", "Unsupported tile format: " + format, theResponse);
    return QueryStatus::OK;
  }

  return handleGetTile(theState, theRequest, theResponse, collId, tmsId, tmId, row, col, format);
}

// -----------------------------------------------------------------------
/*!
 * \brief Parse /collections/{id}/tiles/{tmsId}/{tm}/{row}/{col}/{j}/{i} and get feature info
 */
// -----------------------------------------------------------------------
QueryStatus Handler::routeGetFeatureInfo(const Spine::Reactor& theReactor,
                                         Dali::State& theState,
                                         const Spine::HTTP::Request& theRequest,
                                         Spine::HTTP::Response& theResponse,
                                         const std::vector<std::string>& parts)
{
  const std::string& collId = parts[1];
  const std::string& tmsId = parts[3];
  const std::string& tmId = parts[4];

  unsigned row = 0;
  unsigned col = 0;
  unsigned pixel_j = 0;
  unsigned pixel_i = 0;
  try
  {
    row = to_unsigned(parts[5]);
    col = to_unsigned(parts[6]);
    pixel_j = to_unsigned(parts[7]);
    pixel_i = to_unsigned(parts[8]);
  }
  catch (...)
  {
    sendError(400,
              "Bad Request",
              "Invalid tile row/column or pixel J/I in feature info request",
              theResponse);
    return QueryStatus::OK;
  }

  const auto dimension_error = invalid_dimension(theRequest);
  if (!dimension_error.empty())
  {
    sendError(400, "Bad Request", dimension_error, theResponse);
    return QueryStatus::OK;
  }

  return handleGetFeatureInfo(theReactor,
                              theState,
                              theRequest,
                              theResponse,
                              collId,
                              tmsId,
                              tmId,
                              row,
                              col,
                              pixel_j,
                              pixel_i);
}

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles  — Landing page
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleLandingPage(const std::string& base, Spine::HTTP::Response& resp)
{
  try
  {
    Json::Value doc;
    doc["title"] = "OGC API - Tiles";
    doc["description"] = "Access map tiles via OGC API - Tiles 1.0";

    Json::Value links(Json::arrayValue);
    links.append(makeLink(base, "self", "application/json", "This document"));
    links.append(makeLink(base + "/conformance",
                          "http://www.opengis.net/def/rel/ogc/1.0/conformance",
                          "application/json",
                          "Conformance classes"));
    // OGC API - Common has the URIs of the relation types, other OGC API standards the short names
    links.append(
        makeLink(base + "/conformance", "conformance", "application/json", "Conformance classes"));
    links.append(makeLink(base + "/collections", "data", "application/json", "Collections"));
    links.append(makeLink(base + "/collections",
                          "http://www.opengis.net/def/rel/ogc/1.0/data",
                          "application/json",
                          "Collections"));
    links.append(makeLink(base + "/tileMatrixSets",
                          "http://www.opengis.net/def/rel/ogc/1.0/tiling-schemes",
                          "application/json",
                          "Tile Matrix Sets"));
    links.append(makeLink(base + "/styles",
                          "http://www.opengis.net/def/rel/ogc/1.0/styles",
                          "application/json",
                          "Styles"));
    if (itsApi)
    {
      links.append(Spine::OpenAPI::serviceDescLink(base));
      if (itsApi->settings().ui)
        links.append(Spine::OpenAPI::serviceDocLink(base));
    }
    doc["links"] = links;

    setJsonResponse(resp, toJson(doc));
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles landing page failed!");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/conformance  — Conformance classes
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleConformance(const std::string& /* base */, Spine::HTTP::Response& resp)
{
  try
  {
    Json::Value doc;
    Json::Value uris(Json::arrayValue);
    for (const auto& uri : conformanceClasses())
      uris.append(uri);
    doc["conformsTo"] = uris;

    setJsonResponse(resp, toJson(doc));
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles conformance failed!");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/tileMatrixSets  — List all TileMatrixSets
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleTileMatrixSets(const std::string& base, Spine::HTTP::Response& resp)
{
  try
  {
    Json::Value doc;
    Json::Value list(Json::arrayValue);

    for (const auto& tms : itsTilesConfig->tileMatrixSets())
    {
      Json::Value entry;
      entry["id"] = tms.identifier;
      entry["crs"] = Config::crsUri(tms.crs);

      const std::string uri = Config::tmsDefinitionUri(tms.identifier);
      if (!uri.empty())
        entry["uri"] = uri;

      if (!tms.well_known_scale_set.empty())
        entry["wellKnownScaleSet"] = Config::wellKnownScaleSetUri(tms.well_known_scale_set);

      Json::Value links(Json::arrayValue);
      links.append(makeLink(
          base + "/tileMatrixSets/" + tms.identifier, "self", "application/json", tms.identifier));
      entry["links"] = links;
      list.append(entry);
    }

    doc["tileMatrixSets"] = list;
    setJsonResponse(resp, toJson(doc));
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles tileMatrixSets failed!");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/tileMatrixSets/{tmsId}  — Single TileMatrixSet definition
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleTileMatrixSet(const std::string& base,
                                         const std::string& tmsId,
                                         Spine::HTTP::Response& resp)
{
  try
  {
    const auto* tms = itsTilesConfig->findTileMatrixSet(tmsId);
    if (tms == nullptr)
    {
      sendError(404, "Not Found", "TileMatrixSet not found: " + tmsId, resp);
      return QueryStatus::OK;
    }

    Json::Value doc;
    doc["id"] = tms->identifier;
    doc["crs"] = Config::crsUri(tms->crs);

    // The axis order of the CRS, in which the points of origin are given
    Json::Value axes(Json::arrayValue);
    if (tms->is_geographic)
    {
      axes.append(tms->north_first ? "Lat" : "Lon");
      axes.append(tms->north_first ? "Lon" : "Lat");
    }
    else
    {
      axes.append(tms->north_first ? "N" : "E");
      axes.append(tms->north_first ? "E" : "N");
    }
    doc["orderedAxes"] = axes;

    const std::string uri = Config::tmsDefinitionUri(tms->identifier);
    if (!uri.empty())
      doc["uri"] = uri;

    if (!tms->well_known_scale_set.empty())
      doc["wellKnownScaleSet"] = Config::wellKnownScaleSetUri(tms->well_known_scale_set);

    // Bounding box
    Json::Value bbox(Json::arrayValue);
    bbox.append(tms->bbox_min_x);
    bbox.append(tms->bbox_min_y);
    bbox.append(tms->bbox_max_x);
    bbox.append(tms->bbox_max_y);
    doc["boundingBox"]["type"] = "BoundingBoxType";
    doc["boundingBox"]["lowerLeft"] = Json::Value(Json::arrayValue);
    doc["boundingBox"]["lowerLeft"].append(tms->bbox_min_x);
    doc["boundingBox"]["lowerLeft"].append(tms->bbox_min_y);
    doc["boundingBox"]["upperRight"] = Json::Value(Json::arrayValue);
    doc["boundingBox"]["upperRight"].append(tms->bbox_max_x);
    doc["boundingBox"]["upperRight"].append(tms->bbox_max_y);
    doc["boundingBox"]["crs"] = "http://www.opengis.net/def/crs/OGC/1.3/CRS84";

    // TileMatrix entries
    Json::Value matrices(Json::arrayValue);
    for (const auto& tm : tms->tile_matrices)
    {
      Json::Value entry;
      entry["id"] = tm.identifier;
      entry["scaleDenominator"] = tm.scale_denominator;
      // In the units of the CRS
      entry["cellSize"] = tm.scale_denominator * WMTS::OGC_PIXEL_SIZE /
                          (tms->is_geographic ? WMTS::METERS_PER_DEGREE : 1.0);
      entry["cornerOfOrigin"] = "topLeft";
      // pointOfOrigin in the CRS in the axis order of the CRS
      Json::Value point(Json::arrayValue);
      point.append(tms->north_first ? tm.top_left_corner_y : tm.top_left_corner_x);
      point.append(tms->north_first ? tm.top_left_corner_x : tm.top_left_corner_y);
      entry["pointOfOrigin"] = point;
      entry["tileWidth"] = tm.tile_width;
      entry["tileHeight"] = tm.tile_height;
      entry["matrixWidth"] = tm.matrix_width;
      entry["matrixHeight"] = tm.matrix_height;
      matrices.append(entry);
    }
    doc["tileMatrices"] = matrices;

    Json::Value links(Json::arrayValue);
    links.append(makeLink(base + "/tileMatrixSets/" + tms->identifier, "self", "application/json"));
    doc["links"] = links;

    setJsonResponse(resp, toJson(doc));
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles tileMatrixSet detail failed!");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/collections  — List available collections
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleCollections(const std::string& base,
                                       Dali::State& /*theState*/,
                                       const Spine::HTTP::Request& theRequest,
                                       Spine::HTTP::Response& resp)
{
  try
  {
    const auto& wmsConfig = itsTilesConfig->wmsConfig();
    const auto& dali = itsTilesConfig->getDaliConfig();

    auto language = dali.defaultLanguage();
    auto query_lang = theRequest.getParameter("LANGUAGE");
    if (query_lang)
      language = *query_lang;

    const bool check_token = true;
    auto apikey = Spine::FmiApiKey::getFmiApiKey(theRequest, check_token);

    // NAMESPACE restricts the listing like in WMS GetCapabilities
    const auto wms_namespace = theRequest.getParameter("namespace");
    CTPP::CDT layer_list = wmsConfig.getCapabilities(apikey,
                                                     language,
                                                     {},
                                                     {},
                                                     {},
                                                     wms_namespace,
                                                     OGC::LayerHierarchy::HierarchyType::flat,
                                                     false,
                                                     false);

    Json::Value doc;
    Json::Value collections(Json::arrayValue);

    for (std::size_t i = 0; i < layer_list.Size(); ++i)
    {
      CTPP::CDT& wl = layer_list[i];
      if (!wl.Exists("name"))
        continue;

      const std::string id = wl.At("name").GetString();
      const std::string coll_base = base + "/collections/" + id;

      Json::Value entry;
      entry["id"] = id;

      if (wl.Exists("title"))
        entry["title"] = wl.At("title").GetString();

      if (wl.Exists("abstract"))
        entry["description"] = wl.At("abstract").GetString();

      addCollectionExtent(entry, wl);

      Json::Value links(Json::arrayValue);
      links.append(makeLink(coll_base, "self", "application/json", id));
      links.append(makeLink(coll_base + "/tiles",
                            "http://www.opengis.net/def/rel/ogc/1.0/tilesets-map",
                            "application/json",
                            "Available tile sets"));
      entry["links"] = links;
      collections.append(entry);
    }

    doc["collections"] = collections;

    Json::Value links(Json::arrayValue);
    links.append(makeLink(base + "/collections" + namespaceQuery(wms_namespace),
                          "self",
                          "application/json",
                          "Collections"));
    doc["links"] = links;

    setJsonResponse(resp, toJson(doc));
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles collections list failed!");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/collections/{id}  — Single collection description
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleCollection(const std::string& base,
                                      const std::string& collId,
                                      Dali::State& /*theState*/,
                                      const Spine::HTTP::Request& theRequest,
                                      Spine::HTTP::Response& resp)
{
  try
  {
    if (!itsTilesConfig->isValidCollection(collId))
    {
      sendError(404, "Not Found", "Collection not found: " + collId, resp);
      return QueryStatus::OK;
    }

    const auto& wmsConfig = itsTilesConfig->wmsConfig();
    const auto& dali = itsTilesConfig->getDaliConfig();

    auto language = dali.defaultLanguage();
    auto query_lang = theRequest.getParameter("LANGUAGE");
    if (query_lang)
      language = *query_lang;

    const bool check_token = true;
    auto apikey = Spine::FmiApiKey::getFmiApiKey(theRequest, check_token);

    // Find layer entry in capabilities CDT
    CTPP::CDT layer_list = wmsConfig.getCapabilities(
        apikey, language, {}, {}, {}, {}, OGC::LayerHierarchy::HierarchyType::flat, false, false);

    const std::string coll_base = base + "/collections/" + collId;
    Json::Value doc;
    doc["id"] = collId;

    for (std::size_t i = 0; i < layer_list.Size(); ++i)
    {
      CTPP::CDT& wl = layer_list[i];
      if (!wl.Exists("name") || wl.At("name").GetString() != collId)
        continue;

      if (wl.Exists("title"))
        doc["title"] = wl.At("title").GetString();
      if (wl.Exists("abstract"))
        doc["description"] = wl.At("abstract").GetString();

      addCollectionExtent(doc, wl);

      break;
    }

    Json::Value links(Json::arrayValue);
    links.append(makeLink(coll_base, "self", "application/json", collId));
    links.append(makeLink(coll_base + "/tiles",
                          "http://www.opengis.net/def/rel/ogc/1.0/tilesets-map",
                          "application/json",
                          "Available tile sets"));
    doc["links"] = links;

    setJsonResponse(resp, toJson(doc));
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles collection detail failed!");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/collections/{id}/tiles  — Available tile sets for collection
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleCollectionTilesets(const std::string& base,
                                              const std::string& collId,
                                              Spine::HTTP::Response& resp)
{
  try
  {
    if (!itsTilesConfig->isValidCollection(collId))
    {
      sendError(404, "Not Found", "Collection not found: " + collId, resp);
      return QueryStatus::OK;
    }

    const std::string coll_base = base + "/collections/" + collId;

    Json::Value doc;
    Json::Value tilesets(Json::arrayValue);

    for (const auto& tms : itsTilesConfig->tileMatrixSets())
    {
      Json::Value ts;
      ts["tileMatrixSetId"] = tms.identifier;
      ts["dataType"] = "map";
      ts["crs"] = Config::crsUri(tms.crs);

      const std::string uri = Config::tmsDefinitionUri(tms.identifier);
      if (!uri.empty())
        ts["tileMatrixSetURI"] = uri;

      Json::Value links(Json::arrayValue);
      links.append(makeLink(coll_base + "/tiles/" + tms.identifier,
                            "self",
                            "application/json",
                            tms.identifier + " tile set"));
      links.append(tilingSchemeLink(base, tms.identifier));
      ts["links"] = links;
      tilesets.append(ts);
    }

    doc["tilesets"] = tilesets;

    Json::Value links(Json::arrayValue);
    links.append(makeLink(coll_base + "/tiles", "self", "application/json"));
    doc["links"] = links;

    setJsonResponse(resp, toJson(doc));
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles collection tilesets failed!");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/collections/{id}/tiles/{tmsId}  — Tileset metadata
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleTilesetMetadata(const std::string& base,
                                           const std::string& collId,
                                           const std::string& tmsId,
                                           Spine::HTTP::Response& resp)
{
  try
  {
    if (!itsTilesConfig->isValidCollection(collId))
    {
      sendError(404, "Not Found", "Collection not found: " + collId, resp);
      return QueryStatus::OK;
    }

    const auto* tms = itsTilesConfig->findTileMatrixSet(tmsId);
    if (tms == nullptr)
    {
      sendError(404, "Not Found", "TileMatrixSet not found: " + tmsId, resp);
      return QueryStatus::OK;
    }

    const std::string ts_base = base + "/collections/" + collId + "/tiles/" + tmsId;
    // RFC 6570 URI template for tile access
    const std::string tile_template = ts_base + "/{tileMatrix}/{tileRow}/{tileCol}";

    Json::Value doc;
    doc["tileMatrixSetId"] = tmsId;
    doc["dataType"] = "map";
    doc["crs"] = Config::crsUri(tms->crs);

    const std::string uri = Config::tmsDefinitionUri(tmsId);
    if (!uri.empty())
      doc["tileMatrixSetURI"] = uri;

    // BoundingBox in CRS84
    doc["boundingBox"]["type"] = "BoundingBoxType";
    doc["boundingBox"]["lowerLeft"] = Json::Value(Json::arrayValue);
    doc["boundingBox"]["lowerLeft"].append(tms->bbox_min_x);
    doc["boundingBox"]["lowerLeft"].append(tms->bbox_min_y);
    doc["boundingBox"]["upperRight"] = Json::Value(Json::arrayValue);
    doc["boundingBox"]["upperRight"].append(tms->bbox_max_x);
    doc["boundingBox"]["upperRight"].append(tms->bbox_max_y);
    doc["boundingBox"]["crs"] = "http://www.opengis.net/def/crs/OGC/1.3/CRS84";

    // Links: self + one templated link per supported image format
    Json::Value links(Json::arrayValue);
    links.append(makeLink(ts_base, "self", "application/json", tmsId + " tileset metadata"));
    links.append(tilingSchemeLink(base, tms->identifier));

    for (const auto& fmt : itsTilesConfig->supportedFormats())
    {
      links.append(
          makeLink(tile_template + "?f=" + fmt, "item", fmt, collId + " tiles as " + fmt, true));
    }
    doc["links"] = links;

    setJsonResponse(resp, toJson(doc));
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles tileset metadata failed!");
  }
}

// -----------------------------------------------------------------------
// OGC API - Styles (Mapbox style encoding)
//
// The MVT output tags every isoband/isoline feature with a "class" attribute;
// the wms-conf CSS maps that class to fill / stroke / stroke-width. mapboxStyle()
// assembles the two into a Mapbox GL style whose fill-color / line-color are
// ["match", ["get","class"], …] expressions — the same colours the raster
// renderer bakes, with the CSS remaining the single source of truth.
// -----------------------------------------------------------------------

namespace
{
// Collect every styleable (isoband/isoline) Dali layer in the resolved product,
// depth-first in document order, into MapboxStyleLayer specs. The MVT source-
// layer is the Dali layer qid (falling back to the parameter, then "l").
// Style layer specification of an isoband or isoline layer
Dali::MapboxStyleLayer style_layer(const Json::Value& node, bool isoband, Dali::State& theState)
{
  Dali::MapboxStyleLayer spec;
  spec.geometry = isoband ? Dali::MapboxStyleLayer::Geometry::Isoband
                          : Dali::MapboxStyleLayer::Geometry::Isoline;
  spec.levels = isoband ? node["isobands"] : node["isolines"];
  if (node.isMember("parameter") && node["parameter"].isString())
    spec.parameter = node["parameter"].asString();
  if (node.isMember("qid") && node["qid"].isString() && !node["qid"].asString().empty())
    spec.sourceLayer = node["qid"].asString();
  else if (!spec.parameter.empty())
    spec.sourceLayer = spec.parameter;
  else
    spec.sourceLayer = "l";
  if (node.isMember("css") && node["css"].isString())
    spec.css = theState.getStyle(node["css"].asString());
  return spec;
}

void collectStyleLayers(const Json::Value& node,
                        Dali::State& theState,
                        std::vector<Dali::MapboxStyleLayer>& out)
{
  if (node.isObject())
  {
    const std::string type = node.isMember("layer_type") && node["layer_type"].isString()
                                 ? node["layer_type"].asString()
                                 : "";
    const bool isoband =
        (type == "isoband" && node.isMember("isobands") && node["isobands"].isArray());
    const bool isoline =
        (type == "isoline" && node.isMember("isolines") && node["isolines"].isArray());
    if (isoband || isoline)
    {
      out.push_back(style_layer(node, isoband, theState));
      // An isoband/isoline layer has no styleable children — don't recurse into it.
      return;
    }
    for (const auto& key : node.getMemberNames())
      collectStyleLayers(node[key], theState, out);
  }
  else if (node.isArray())
  {
    for (const auto& elem : node)
      collectStyleLayers(elem, theState, out);
  }
}
}  // namespace

Json::Value Handler::resolveProductJson(const std::string& collId,
                                        const std::string& styleId,
                                        Dali::State& theState,
                                        const Spine::HTTP::Request& theRequest)
{
  const auto& wmsConfig = itsTilesConfig->wmsConfig();
  const std::string customer = wmsConfig.layerCustomer(collId);

  // Resolve the product JSON exactly as the tile renderer does, so the "json:"
  // level includes are inlined into arrays and any style variant is applied.
  Json::Value json = wmsConfig.json(collId);
  const std::string root = itsDaliConfig.rootDirectory(true);
  const std::string layers_root = root + "/customers/" + customer + "/layers/";
  Dali::JsonTools::apply_variant_references(json, collId);
  Spine::JSON::preprocess(json, root, layers_root, wmsConfig.getJsonCache());
  Spine::JSON::dereference(json);
  Dali::JsonTools::apply_variant(json, collId);
  auto params = Dali::Plugin::extractValidParameters(theRequest.getParameterMap());
  Spine::JSON::expand(json, params, "", false);
  useStyle(json, styleId);

  // CSS is loaded via the same customer lookup the raster tile path uses.
  theState.setName(collId);
  theState.setCustomer(customer);
  return json;
}

std::vector<Dali::MapboxStyleLayer> Handler::resolveStyleLayers(
    const std::string& collId,
    const std::string& styleId,
    Dali::State& theState,
    const Spine::HTTP::Request& theRequest)
{
  const Json::Value json = resolveProductJson(collId, styleId, theState, theRequest);

  // Style only the active render tree ("views"); the product's top-level "styles"
  // array holds selectable variants (inactive alternatives) that useStyle() folds
  // into "views" for a named style, and "defs" holds reusable definitions — neither
  // is rendered, so neither should be collected.
  std::vector<Dali::MapboxStyleLayer> layers;
  const Json::Value& renderRoot = json.isMember("views") ? json["views"] : json;
  collectStyleLayers(renderRoot, theState, layers);
  return layers;
}

#ifndef WITHOUT_OSM
namespace
{
// The first OSM dataset layer of a render tree in document order
const Json::Value* findOSMLayer(const Json::Value& theJson)
{
  if (theJson.isObject())
  {
    if (theJson.get("layer_type", "").asString() == "osm" && theJson.isMember("dataset") &&
        theJson.isMember("style"))
      return &theJson;
    for (const auto& name : theJson.getMemberNames())
      if (const auto* found = findOSMLayer(theJson[name]))
        return found;
  }
  else if (theJson.isArray())
  {
    for (const auto& item : theJson)
      if (const auto* found = findOSMLayer(item))
        return found;
  }
  return nullptr;
}

// A vector source of a style pointing at the tiles of a collection
Json::Value collectionSource(const Json::Value& theSource,
                             const std::string& theTileUrlTemplate,
                             int theMinZoom,
                             int theMaxZoom)
{
  Json::Value source(Json::objectValue);
  source["type"] = "vector";
  source["tiles"].append(theTileUrlTemplate);
  source["minzoom"] = theMinZoom;
  source["maxzoom"] = theMaxZoom;
  source["attribution"] = theSource.get("attribution", "© OpenStreetMap contributors");
  return source;
}
}  // namespace

// -----------------------------------------------------------------------
/*!
 * \brief The MapLibre style of a collection made of an OSM dataset layer
 *
 * Returns the style of the first OSM layer with a dataset in the product,
 * with its vector sources pointing at the tiles of the collection, or an
 * empty optional if the product has no such layer.
 */
// -----------------------------------------------------------------------
std::optional<std::string> Handler::osmStyle(const Json::Value& theProduct,
                                             const Dali::State& theState,
                                             const std::string& theTileUrlTemplate) const
{
  const auto* layer = findOSMLayer(theProduct.isMember("views") ? theProduct["views"] : theProduct);
  if (layer == nullptr)
    return {};

  auto* osm = theState.getOSMEngine();
  if (osm == nullptr)
    throw Fmi::Exception(BCP, "OSM engine is not available");

  const auto dataset = (*layer)["dataset"].asString();
  auto info = osm->getDatasetInfo(dataset);
  if (!info)
    throw Fmi::Exception(BCP, "OSM dataset is not available").addParameter("dataset", dataset);

  Json::Value style = osm->getStyle((*layer)["style"].asString())->json();

  // Point the vector sources at the tiles of this collection
  auto& sources = style["sources"];
  for (const auto& name : sources.getMemberNames())
  {
    auto& source = sources[name];
    if (source.get("type", "").asString() == "vector")
      source = collectionSource(source, theTileUrlTemplate, info->minzoom, info->maxzoom);
  }

  Json::StreamWriterBuilder builder;
  builder["indentation"] = "";
  return Json::writeString(builder, style);
}
#endif

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/collections/{id}/styles/{styleId}  — Mapbox GL style
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleStyle(const std::string& base,
                                 const std::string& collId,
                                 const std::string& styleId,
                                 Dali::State& theState,
                                 const Spine::HTTP::Request& theRequest,
                                 Spine::HTTP::Response& resp)
{
  try
  {
    if (!itsTilesConfig->isValidCollection(collId))
    {
      sendError(404, "Not Found", "Collection not found: " + collId, resp);
      return QueryStatus::OK;
    }

    // "default" is always valid — it is the product as configured, and a layer
    // with no explicit style list still renders it. Named variants must exist.
    if (styleId != "default" && !itsTilesConfig->isValidStyle(collId, styleId))
    {
      sendError(
          404, "Not Found", "Style '" + styleId + "' not found for collection: " + collId, resp);
      return QueryStatus::OK;
    }

    // MVT tile template the style's vector source points at. The style specification
    // knows only {z}/{x}/{y}, not the OGC {tileMatrix}/{tileRow}/{tileCol}. Clients
    // that manage their own (time-parameterised) source may instead lift just the paint.
    const std::string tms = "EPSG:3857";
    const std::string tileUrlTemplate = base + "/collections/" + collId + "/tiles/" + tms +
                                        "/{z}/{y}/{x}"
                                        "?f=application/vnd.mapbox-vector-tile";

#ifndef WITHOUT_OSM
    // An OSM dataset collection is styled by its MapLibre style
    auto osmstyle = osmStyle(
        resolveProductJson(collId, styleId, theState, theRequest), theState, tileUrlTemplate);
    if (osmstyle)
    {
      resp.setHeader("Content-Type", "application/vnd.mapbox.style+json; charset=UTF-8");
      resp.setStatus(Spine::HTTP::Status::ok);
      resp.setContent(std::move(*osmstyle));
      return QueryStatus::OK;
    }
#endif

    auto layers = resolveStyleLayers(collId, styleId, theState, theRequest);
    if (layers.empty())
    {
      sendError(404,
                "Not Found",
                "No vector (isoband/isoline) style available for collection: " + collId,
                resp);
      return QueryStatus::OK;
    }

    std::string style = Dali::mapboxStyle(collId, tileUrlTemplate, layers);

    resp.setHeader("Content-Type", "application/vnd.mapbox.style+json; charset=UTF-8");
    resp.setStatus(Spine::HTTP::Status::ok);
    resp.setContent(std::move(style));
    return QueryStatus::OK;
  }
  catch (...)
  {
    Fmi::Exception ex(BCP, "OGC Tiles style failed!", nullptr);
    sendError(500, "Internal Server Error", ex.what(), resp);
    return QueryStatus::OK;
  }
}

namespace
{
// A style of a collection
struct StyleEntry
{
  std::string id;
  std::string title;
};

// The named styles in the capabilities style list
std::vector<StyleEntry> style_entries(CTPP::CDT& style_list)
{
  std::vector<StyleEntry> entries;
  if (style_list.GetType() == CTPP::CDT::ARRAY_VAL)
  {
    for (std::size_t i = 0; i < style_list.Size(); ++i)
    {
      if (!style_list[i].Exists("name"))
        continue;
      StyleEntry e;
      e.id = style_list[i].At("name").GetString();
      if (style_list[i].Exists("title"))
        e.title = style_list[i].At("title").GetString();
      entries.push_back(std::move(e));
    }
  }
  return entries;
}
// Copy the dimension query parameters (OGC API - Common Part 2) to the Dali request:
//   datetime  — time instant (OGC-standard spelling; TIME accepted for parity)
//   elevation — vertical level (already present in thisRequest as a copied
//               query parameter; Dali reads it directly by that name)
//   reference_time — model analysis/origin time
// Returns true if the request carried dimension parameters.
// The most current time is added later by add_current_time, once the query string
// substitutions which may change the available times have been made.
bool add_dimension_parameters(const Spine::HTTP::Request& theRequest,
                              Spine::HTTP::Request& thisRequest)
{
  auto datetime_param = theRequest.getParameter("datetime");
  auto time_param = theRequest.getParameter("TIME");
  auto elevation_param = theRequest.getParameter("elevation");
  auto reftime_param = theRequest.getParameter("reference_time");
  const bool has_dimension = (datetime_param && !datetime_param->empty()) ||
                             (elevation_param && !elevation_param->empty()) ||
                             (reftime_param && !reftime_param->empty());

  if (datetime_param && !datetime_param->empty())
    thisRequest.setParameter("time", *datetime_param);
  else if (time_param && !time_param->empty())
    thisRequest.setParameter("time", *time_param);
  if (reftime_param && !reftime_param->empty())
    thisRequest.addParameter("origintime", *reftime_param);
  return has_dimension;
}

// Use the most current time of the layer if no time was requested
void add_current_time(Spine::HTTP::Request& thisRequest, const OGC::Layer& layer)
{
  if (thisRequest.getParameter("time") || !layer.isTemporal())
    return;
  Fmi::DateTime current_time = layer.mostCurrentTime({});
  if (!current_time.is_not_a_date_time())
    thisRequest.addParameter("time", Fmi::to_iso_string(current_time));
}
}  // namespace

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/collections/{id}/styles  — Styles for a collection
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleCollectionStyles(const std::string& base,
                                            const std::string& collId,
                                            const Spine::HTTP::Request& theRequest,
                                            Spine::HTTP::Response& resp)
{
  try
  {
    if (!itsTilesConfig->isValidCollection(collId))
    {
      sendError(404, "Not Found", "Collection not found: " + collId, resp);
      return QueryStatus::OK;
    }

    const std::string coll_base = base + "/collections/" + collId;

    const auto& dali = itsTilesConfig->getDaliConfig();
    auto language = dali.defaultLanguage();
    auto query_lang = theRequest.getParameter("LANGUAGE");
    if (query_lang)
      language = *query_lang;

    // Enumerate the layer's real styles — the same list WMS/WMTS capabilities
    // publish — instead of just the implicit default. Every style name here is
    // accepted by /styles/{styleId} (resolveStyleLayers folds the named variant
    // into the render tree with useStyle()).
    std::vector<StyleEntry> entries;

    const auto& wmsConfig = itsTilesConfig->wmsConfig();
    auto layer_obj = wmsConfig.getLayer(collId);
    if (layer_obj)
    {
      auto style_info = layer_obj->getStyleInfo(language, dali.defaultLanguage());
      if (style_info && style_info->Exists("style"))
        entries = style_entries((*style_info)["style"]);
    }

    // The default style is always available even when the capabilities list is
    // empty or lists only named variants; keep it first, variants in
    // capabilities order after it.
    const bool has_default = std::any_of(
        entries.begin(), entries.end(), [](const StyleEntry& e) { return e.id == "default"; });
    if (!has_default)
      entries.insert(entries.begin(), StyleEntry{"default", ""});
    std::stable_partition(
        entries.begin(), entries.end(), [](const StyleEntry& e) { return e.id == "default"; });

    Json::Value styles(Json::arrayValue);
    for (const auto& e : entries)
    {
      Json::Value entry;
      entry["id"] = e.id;
      if (!e.title.empty())
        entry["title"] = e.title;
      Json::Value styleLinks(Json::arrayValue);
      styleLinks.append(makeLink(coll_base + "/styles/" + e.id + "?f=mapbox",
                                 "stylesheet",
                                 "application/vnd.mapbox.style+json",
                                 "Mapbox GL style"));
      entry["links"] = styleLinks;
      styles.append(entry);
    }

    Json::Value doc;
    doc["styles"] = styles;
    Json::Value links(Json::arrayValue);
    links.append(makeLink(coll_base + "/styles", "self", "application/json", "Styles"));
    doc["links"] = links;

    setJsonResponse(resp, toJson(doc));
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles collection styles failed!");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/styles  — Style set list (a default style per collection)
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleStyles(const std::string& base,
                                  Dali::State& /* theState */,
                                  const Spine::HTTP::Request& theRequest,
                                  Spine::HTTP::Response& resp)
{
  try
  {
    const auto& wmsConfig = itsTilesConfig->wmsConfig();
    const auto& dali = itsTilesConfig->getDaliConfig();

    auto language = dali.defaultLanguage();
    auto query_lang = theRequest.getParameter("LANGUAGE");
    if (query_lang)
      language = *query_lang;

    const bool check_token = true;
    auto apikey = Spine::FmiApiKey::getFmiApiKey(theRequest, check_token);

    // NAMESPACE restricts the listing like in WMS GetCapabilities
    const auto wms_namespace = theRequest.getParameter("namespace");
    CTPP::CDT layer_list = wmsConfig.getCapabilities(apikey,
                                                     language,
                                                     {},
                                                     {},
                                                     {},
                                                     wms_namespace,
                                                     OGC::LayerHierarchy::HierarchyType::flat,
                                                     false,
                                                     false);

    Json::Value styles(Json::arrayValue);
    for (std::size_t i = 0; i < layer_list.Size(); ++i)
    {
      CTPP::CDT& wl = layer_list[i];
      if (!wl.Exists("name"))
        continue;
      const std::string id = wl.At("name").GetString();
      const std::string coll_base = base + "/collections/" + id;

      Json::Value entry;
      entry["id"] = id;
      if (wl.Exists("title"))
        entry["title"] = wl.At("title").GetString();
      Json::Value links(Json::arrayValue);
      links.append(makeLink(coll_base + "/styles/default?f=mapbox",
                            "stylesheet",
                            "application/vnd.mapbox.style+json",
                            "Mapbox GL style"));
      entry["links"] = links;
      styles.append(entry);
    }

    Json::Value doc;
    doc["styles"] = styles;
    Json::Value links(Json::arrayValue);
    links.append(makeLink(
        base + "/styles" + namespaceQuery(wms_namespace), "self", "application/json", "Styles"));
    doc["links"] = links;

    setJsonResponse(resp, toJson(doc));
    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles styles list failed!");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief GET /tiles/collections/{id}/tiles/{tmsId}/{tm}/{row}/{col}  — Tile image
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleGetTile(Dali::State& theState,
                                   const Spine::HTTP::Request& theRequest,
                                   Spine::HTTP::Response& theResponse,
                                   const std::string& collId,
                                   const std::string& tmsId,
                                   const std::string& tmId,
                                   unsigned row,
                                   unsigned col,
                                   const std::string& format)
{
  try
  {
    if (!itsTilesConfig->isValidCollection(collId))
    {
      sendError(404, "Not Found", "Collection not found: " + collId, theResponse);
      return QueryStatus::OK;
    }

    const auto* tms = itsTilesConfig->findTileMatrixSet(tmsId);
    if (tms == nullptr)
    {
      sendError(404, "Not Found", "TileMatrixSet not found: " + tmsId, theResponse);
      return QueryStatus::OK;
    }

    const auto* tm = itsTilesConfig->findTileMatrix(*tms, tmId);
    if (tm == nullptr)
    {
      sendError(404, "Not Found", "TileMatrix '" + tmId + "' not found in: " + tmsId, theResponse);
      return QueryStatus::OK;
    }

    if (row >= tm->matrix_height || col >= tm->matrix_width)
    {
      sendError(
          400,
          "Bad Request",
          fmt::format(
              "Tile ({},{}) out of range ({}x{})", col, row, tm->matrix_width, tm->matrix_height),
          theResponse);
      return QueryStatus::OK;
    }

    // Compute tile bounding box
    WMTS::TileBBox bbox = WMTS::computeTileBBox(*tms, *tm, row, col);

    const auto& wmsConfig = itsTilesConfig->wmsConfig();

    // Build request with Dali projection parameters
    auto thisRequest = theRequest;
    theState.setType(demimetype(format));

    // For geographic CRS (EPSG:4326), Projection::init() expects bbox in lat,lon order
    // (EPSGTreatsAsLatLong() returns true, so it reads parts as y1,x1,y2,x2).
    // computeTileBBox() always returns min_x=longitude, min_y=latitude, so we must swap.
    std::string bbox_str =
        tms->is_geographic
            ? fmt::format("{},{},{},{}", bbox.min_y, bbox.min_x, bbox.max_y, bbox.max_x)
            : fmt::format("{},{},{},{}", bbox.min_x, bbox.min_y, bbox.max_x, bbox.max_y);
    thisRequest.addParameter("projection.bbox", bbox_str);
    // Honor a client-requested output size (WIDTH/HEIGHT); the projection size
    // must equal the output size, or the data is rendered against the wrong grid
    // and ends up displaced (worst at low zoom). Fall back to the TileMatrix's
    // native tile dimensions when the client does not specify a size.
    auto req_width = theRequest.getParameter("WIDTH");
    auto req_height = theRequest.getParameter("HEIGHT");
    thisRequest.addParameter(
        "projection.xsize",
        (req_width && !req_width->empty()) ? *req_width : Fmi::to_string(tm->tile_width));
    thisRequest.addParameter(
        "projection.ysize",
        (req_height && !req_height->empty()) ? *req_height : Fmi::to_string(tm->tile_height));
    thisRequest.addParameter("projection.crs", wmsConfig.getCRSDefinition(tms->crs));
    thisRequest.addParameter("type", demimetype(format));
    thisRequest.addParameter("customer", wmsConfig.layerCustomer(collId));

    const bool has_dimension = add_dimension_parameters(theRequest, thisRequest);

    // Use default style (OGC API Tiles does not require a style in the URL)
    const std::string style = Spine::optional_string(theRequest.getParameter("style"), "default");

    Json::Value json = wmsConfig.json(collId);
    {
      const std::string customer = wmsConfig.layerCustomer(collId);
      const std::string root = itsDaliConfig.rootDirectory(true);
      const std::string layers_root = root + "/customers/" + customer + "/layers/";
      Dali::JsonTools::apply_variant_references(json, collId);
      Spine::JSON::preprocess(json, root, layers_root, wmsConfig.getJsonCache());
      Spine::JSON::dereference(json);
      Dali::JsonTools::apply_variant(json, collId);

      // The default time depends on query string substitutions such as a different producer
      OGC::SharedLayer requested_layer;
      try
      {
        requested_layer = wmsConfig.expandProduct(collId, json, thisRequest);
      }
      catch (...)
      {
        sendError(400, "Bad Request", "Invalid layer settings requested", theResponse);
        return QueryStatus::OK;
      }
      if (requested_layer)
        add_current_time(thisRequest, *requested_layer);
      WMS::Config::expandTime(json, thisRequest);
    }
    useStyle(json, style);

    try
    {
      wmsConfig.applyMember(collId, theRequest.getParameter("member"), json);
    }
    catch (...)
    {
      sendError(400, "Bad Request", "Invalid member", theResponse);
      return QueryStatus::OK;
    }

    if (!json.isMember("xmargin"))
      json["xmargin"] = wmsConfig.getMargin();
    if (!json.isMember("ymargin"))
      json["ymargin"] = wmsConfig.getMargin();

    // Dali reads dimension parameters (time, elevation, reference/origin time)
    // from the State's request, which is fixed at construction. When the request
    // carried dimension parameters, bind a State to the augmented request so the
    // normalized dimensions reach the renderer. Non-dimension tiles keep the
    // original State unchanged.
    std::optional<Dali::State> dimState;
    if (has_dimension)
    {
      dimState.emplace(theState.getPlugin(), thisRequest);
      dimState->setType(demimetype(format));
      // A freshly constructed State defaults to useWms(false), which resolves
      // CSS, markers, patterns, filters and gradients under the Dali root
      // instead of the WMS root. Carry the flag over from the State the plugin
      // configured for this request, or a tile that renders fine without
      // dimensions fails with "Failed to find CSS file" once datetime,
      // elevation or reference_time is added.
      dimState->useWms(theState.useWms());
    }
    Dali::State& renderState = dimState ? *dimState : theState;

    renderState.setName(collId);
    renderState.setCustomer(wmsConfig.layerCustomer(collId));

    // Store the tile z/x/y in State so that layers backed by vector tile datasets
    // can return the tiles directly. Only the WebMercatorQuad tiling matches them.
    const int zoom = WMTS::webMercatorZoom(*tms, *tm);
    if (zoom >= 0)
      renderState.setTileCoords(
          static_cast<uint8_t>(zoom), static_cast<uint32_t>(col), static_cast<uint32_t>(row));

    Dali::Product product;
    product.init(json, renderState, itsDaliConfig);
    Dali::Press::rejectOutsideDali(product.press);
    if (product.type.empty())
      product.type = renderState.getType();

    auto status = generateTile(renderState, thisRequest, theResponse, product);

    // The plugin sets the cache headers from the State it passed in, not from
    // the one bound to the dimension parameters
    if (dimState)
      theState.mergeCacheTimes(*dimState);

    return status;
  }
  catch (...)
  {
    Fmi::rethrow_if_cancelled();
    Fmi::Exception ex(BCP, "OGC Tiles GetTile failed!", nullptr);
    sendError(500, "Internal Server Error", ex.what(), theResponse);
    return QueryStatus::OK;
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief Serve a feature-info request for a tile pixel
 *
 * Non-standard extension (OGC API - Tiles defines no GetFeatureInfo
 * equivalent) mirroring the WMTS RESTful FeatureInfo resource: the tile
 * address is converted into WMS GetFeatureInfo vocabulary and delegated to
 * the WMS handler, so all three services share one feature-info
 * implementation, output templates and the geonames place naming.
 */
// -----------------------------------------------------------------------
QueryStatus Handler::handleGetFeatureInfo(const Spine::Reactor& theReactor,
                                          Dali::State& theState,
                                          const Spine::HTTP::Request& theRequest,
                                          Spine::HTTP::Response& theResponse,
                                          const std::string& collId,
                                          const std::string& tmsId,
                                          const std::string& tmId,
                                          unsigned row,
                                          unsigned col,
                                          unsigned pixel_j,
                                          unsigned pixel_i)
{
  try
  {
    if (itsWMSHandler == nullptr)
      throw Fmi::Exception(BCP, "WMS handler not wired to the Tiles handler");

    if (!itsTilesConfig->isValidCollection(collId))
    {
      sendError(404, "Not Found", "Collection not found: " + collId, theResponse);
      return QueryStatus::OK;
    }

    const std::string style = Spine::optional_string(theRequest.getParameter("style"), "default");
    if (style != "default" && !itsTilesConfig->isValidStyle(collId, style))
    {
      sendError(404,
                "Not Found",
                "Style '" + style + "' not found for collection: " + collId,
                theResponse);
      return QueryStatus::OK;
    }

    const WMTS::TileMatrixSet* tms = itsTilesConfig->findTileMatrixSet(tmsId);
    if (tms == nullptr)
    {
      sendError(404, "Not Found", "TileMatrixSet not found: " + tmsId, theResponse);
      return QueryStatus::OK;
    }

    const WMTS::TileMatrix* tm = itsTilesConfig->findTileMatrix(*tms, tmId);
    if (tm == nullptr)
    {
      sendError(404, "Not Found", "TileMatrix '" + tmId + "' not found in: " + tmsId, theResponse);
      return QueryStatus::OK;
    }

    if (row >= tm->matrix_height || col >= tm->matrix_width)
    {
      sendError(
          400,
          "Bad Request",
          fmt::format(
              "Tile ({},{}) out of range ({}x{})", col, row, tm->matrix_width, tm->matrix_height),
          theResponse);
      return QueryStatus::OK;
    }

    if (pixel_i >= tm->tile_width || pixel_j >= tm->tile_height)
    {
      sendError(400,
                "Bad Request",
                fmt::format("Pixel ({},{}) out of range ({}x{})",
                            pixel_i,
                            pixel_j,
                            tm->tile_width,
                            tm->tile_height),
                theResponse);
      return QueryStatus::OK;
    }

    // Info format from the 'f' parameter (the tile route's negotiation covers
    // image formats only): json is the OGC-natural default, html for browsers.
    const std::string f = Spine::optional_string(theRequest.getParameter("f"), "json");
    std::string info_format;
    if (f == "json" || f == "application/json")
      info_format = "application/json";
    else if (f == "html" || f == "text/html")
      info_format = "text/html";
    else
    {
      sendError(400, "Bad Request", "Unsupported info format: " + f, theResponse);
      return QueryStatus::OK;
    }

    WMTS::TileBBox bbox = WMTS::computeTileBBox(*tms, *tm, row, col);

    // Build the WMS GetFeatureInfo request. WMS 1.3.0 BBOX uses the CRS axis
    // order: lat,lon for geographic CRSs, x,y otherwise (same convention the
    // tile route uses for the Dali projection bbox).
    auto thisRequest = theRequest;
    thisRequest.addParameter("service", "WMS");
    thisRequest.addParameter("request", "GetFeatureInfo");
    thisRequest.addParameter("version", "1.3.0");
    thisRequest.addParameter("layers", collId);
    thisRequest.addParameter("query_layers", collId);
    thisRequest.addParameter("styles", style == "default" ? "" : style);
    thisRequest.addParameter("crs", tms->crs);
    thisRequest.addParameter(
        "bbox",
        tms->is_geographic
            ? fmt::format("{},{},{},{}", bbox.min_y, bbox.min_x, bbox.max_y, bbox.max_x)
            : fmt::format("{},{},{},{}", bbox.min_x, bbox.min_y, bbox.max_x, bbox.max_y));
    thisRequest.addParameter("width", Fmi::to_string(tm->tile_width));
    thisRequest.addParameter("height", Fmi::to_string(tm->tile_height));
    thisRequest.addParameter("format", "image/png");
    thisRequest.addParameter("info_format", info_format);
    thisRequest.addParameter("i", Fmi::to_string(pixel_i));
    thisRequest.addParameter("j", Fmi::to_string(pixel_j));

    // Dimension query parameters (OGC API - Common Part 2), same vocabulary
    // as the tile route: datetime -> time, reference_time -> origintime;
    // elevation is already present verbatim.
    // Without a time GetFeatureInfo uses the most current time of the requested data.
    // thisRequest is a copy of the request and may already contain TIME (accepted
    // for parity, as on the tile route): never add a second value.
    auto datetime_param = theRequest.getParameter("datetime");
    auto time_param = theRequest.getParameter("TIME");
    if (datetime_param && !datetime_param->empty())
      thisRequest.setParameter("time", *datetime_param);
    else if (time_param && !time_param->empty())
      thisRequest.setParameter("time", *time_param);
    auto reftime_param = theRequest.getParameter("reference_time");
    if (reftime_param && !reftime_param->empty())
      thisRequest.addParameter("origintime", *reftime_param);
    auto member_param = theRequest.getParameter("member");
    if (member_param)
      thisRequest.addParameter("dim_member", *member_param);

    return itsWMSHandler->query(theReactor, theState, thisRequest, theResponse);
  }
  catch (...)
  {
    Fmi::rethrow_if_cancelled();
    Fmi::Exception ex(BCP, "OGC Tiles feature info failed!", nullptr);
    sendError(500, "Internal Server Error", ex.what(), theResponse);
    return QueryStatus::OK;
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief Run the Dali rendering pipeline and return the tile image.
 * Mirrors WMTS::Handler::generateTile.
 */
// -----------------------------------------------------------------------
QueryStatus Handler::generateTile(Dali::State& theState,
                                  const Spine::HTTP::Request& theRequest,
                                  Spine::HTTP::Response& theResponse,
                                  Dali::Product& theProduct)
{
  try
  {
    std::size_t product_hash = Fmi::bad_hash;
    try
    {
      product_hash = theProduct.hash_value(theState);
    }
    catch (...)
    { /* non-fatal: hash failure disables caching */
      Fmi::rethrow_if_cancelled();
    }

    if (product_hash != Fmi::bad_hash)
    {
      auto etag = fmt::sprintf("\"%x\"", product_hash);
      theResponse.setHeader("ETag", etag);

      // Standalone conditional handling (RFC 7232): If-None-Match -> 304,
      // If-Match failure -> 412, with no body, before generating the tile.
      if (auto status = Spine::HTTP::conditionalResponseStatus(theRequest, etag))
      {
        theResponse.setStatus(*status);
        return QueryStatus::OK;
      }
    }

    auto cached = theState.getPlugin().findInImageCache(product_hash);
    if (cached)
    {
      theResponse.setHeader("Content-Type", mimeType(theProduct.type));
      theResponse.setContent(cached);
      return QueryStatus::OK;
    }

    // GeoTiff: bypass CTPP/SVG pipeline entirely and return raw grid data
    if (theProduct.type == "geotiff")
    {
      auto bytes = theProduct.generateGeoTiff(theState);
      auto buffer = std::make_shared<std::string>(std::move(bytes));
      theState.getPlugin().insertInImageCache(product_hash, buffer);
      theResponse.setHeader("Content-Type", mimeType("geotiff"));
      theResponse.setContent(buffer);
      return QueryStatus::OK;
    }

    // MVT: bypass CTPP/SVG pipeline and return protobuf-encoded vector tile
    if (theProduct.type == "mvt")
    {
      auto bytes = theProduct.generateMVT(theState);
      auto buffer = std::make_shared<std::string>(std::move(bytes));
      theState.getPlugin().insertInImageCache(product_hash, buffer);
      theResponse.setHeader("Content-Type", mimeType("mvt"));
      theResponse.setContent(buffer);
      return QueryStatus::OK;
    }

    // DataTile: bypass CTPP/SVG pipeline and return RGBA-encoded float data PNG
    if (theProduct.type == "datatile")
    {
      auto bytes = theProduct.generateDataTile(theState);
      auto buffer = std::make_shared<std::string>(std::move(bytes));
      theState.getPlugin().insertInImageCache(product_hash, buffer);
      theResponse.setHeader("Content-Type", mimeType("datatile"));
      theResponse.setContent(buffer);
      return QueryStatus::OK;
    }

    if (!theProduct.svg_tmpl)
      theProduct.svg_tmpl = itsDaliConfig.defaultTemplate(theProduct.type);

    auto tmpl = theState.getPlugin().getTemplate(*theProduct.svg_tmpl);

    CTPP::CDT hash(CTPP::CDT::HASH_VAL);
    theProduct.generate(hash, theState);

    std::string output;
    std::string log;
    tmpl->process(hash, output, log);

    theState.getPlugin().formatResponse(output,
                                        theProduct.type,
                                        theRequest,
                                        theResponse,
                                        theState.useTimer(),
                                        theProduct,
                                        product_hash,
                                        "");

    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "OGC Tiles tile generation failed!");
  }
}

// -----------------------------------------------------------------------
/*!
 * \brief Send an RFC 7807 problem+json error response
 */
// -----------------------------------------------------------------------
void Handler::sendError(int status,
                        const std::string& title,
                        const std::string& detail,
                        Spine::HTTP::Response& resp)
{
  try
  {
    Json::Value doc;
    doc["type"] = "https://www.rfc-editor.org/rfc/rfc9110";
    doc["title"] = title;
    doc["status"] = status;
    doc["detail"] = detail;

    resp.setHeader("Content-Type", "application/problem+json; charset=UTF-8");
    resp.setStatus(static_cast<Spine::HTTP::Status>(status));
    resp.setContent(toJson(doc));
  }
  catch (...)
  {
    resp.setHeader("Content-Type", "text/plain");
    resp.setStatus(Spine::HTTP::Status::internal_server_error);
    resp.setContent(title + ": " + detail);
  }
}

// -----------------------------------------------------------------------

void Handler::setJsonResponse(Spine::HTTP::Response& resp, const std::string& body)
{
  resp.setHeader("Content-Type", "application/json; charset=UTF-8");
  resp.setContent(body);
}

// -----------------------------------------------------------------------

std::string Handler::computeBaseUrl(const Spine::HTTP::Request& req) const
{
  // Host, X-Forwarded-Proto and the apikey are client-controlled, so they are validated
  // before being written into the links of the JSON responses
  const bool check_token = true;
  return OGC::requestProtocol(req) + OGC::requestHost(req, "localhost") +
         OGC::requestApiKeyPath(req, check_token) + itsDaliConfig.tilesUrl();
}

std::string Handler::negotiateFormat(const Spine::HTTP::Request& req) const
{
  // 1. 'f' query parameter, empty if the format is not known
  auto f_param = req.getParameter("f");
  if (f_param && !f_param->empty())
    return extensionOrParamToMime(*f_param);

  // 2. Accept header, empty if none of the formats is acceptable
  auto accept = req.getHeader("Accept");
  if (accept && !accept->empty())
    return accepted_format(*accept);

  // 3. Default
  return "image/png";
}

}  // namespace Tiles
}  // namespace Plugin
}  // namespace SmartMet
