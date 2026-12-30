// ======================================================================
/*!
 * \brief SmartMet WMS HTTP handler implementation
 */
// ======================================================================
#include "Handler.h"
#include "../Animation.h"
#include "../CaseInsensitiveComparator.h"
#include "../Config.h"
#include "../JsonTools.h"
#include "../Layer.h"
#include "../Layers.h"
#include "../Mime.h"
#include "../ParameterInfo.h"
#include "../Plugin.h"
#include "../Product.h"
#include "../Projection.h"
#include "../State.h"
#include "../TextUtility.h"
#include "../View.h"
#include "../Views.h"
#include "../ogc/Layer.h"
#include "../ogc/LayerFactory.h"
#include "../ogc/LegendGraphicSettings.h"
#include "../ogc/QueryStatus.h"
#include "../ogc/StyleSelection.h"
#include "Config.h"
#include "Exception.h"
#include "GetCapabilities.h"
#include "GetLegendGraphic.h"
#include "GetMap.h"
#include "RequestType.h"
#include <boost/algorithm/string.hpp>
#include <boost/timer/timer.hpp>
#include <ctpp2/CDT.hpp>
#include <engines/geonames/Engine.h>
#include <fmt/printf.h>
#include <giza/Svg.h>
#include <grid-files/common/ImageFunctions.h>
#include <grid-files/common/Typedefs.h>
#include <json/writer.h>
#include <macgyver/Cancellation.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TemplateFormatter.h>
#include <spine/Convenience.h>
#include <spine/FmiApiKey.h>
#include <spine/HTTP.h>
#include <spine/HostInfo.h>
#include <spine/Json.h>
#include <spine/Location.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <list>
#include <memory>
#include <optional>
#include <set>
#include <unistd.h>
#include <utility>
#include <vector>

namespace SmartMet::Spine
{
class JsonCache;
}  // namespace SmartMet::Spine

using namespace boost::placeholders;

namespace SmartMet
{
namespace Plugin
{
namespace WMS
{
using Dali::demimetype;
using Dali::mimeType;
using OGC::useStyle;
namespace
{
// ----------------------------------------------------------------------
/*!
 * \brief Replace NaN numbers with null for the JSON feature info template
 *
 * The template prints the values as such, and a bare NAN is not valid JSON.
 */
// ----------------------------------------------------------------------

void replace_nan_with_null(CTPP::CDT& theData)
{
  switch (theData.GetType())
  {
    case CTPP::CDT::REAL_VAL:
    case CTPP::CDT::STRING_REAL_VAL:
      if (std::isnan(theData.GetFloat()))
        theData = "null";
      break;
    case CTPP::CDT::HASH_VAL:
      for (auto it = theData.Begin(); it != theData.End(); ++it)
        replace_nan_with_null(it->second);
      break;
    case CTPP::CDT::ARRAY_VAL:
      for (unsigned int i = 0; i < theData.Size(); i++)
        replace_nan_with_null(theData.At(i));
      break;
    default:
      break;
  }
}

// ----------------------------------------------------------------------
// GetCapabilities response cache configuration
// ----------------------------------------------------------------------

// Max entries in the per-Handler GetCapabilities cache. Each entry holds
// one rendered ~4.5 MB response body. The realistic working set with the
// allowlist in computeCapabilitiesCacheKey() is low double digits — a few
// distinct combinations of (apikey, namespace, layout, language, format,
// host) — so 25 is comfortable headroom and bounds the absolute memory
// ceiling at ~110 MB even under adversarial input.
constexpr std::size_t kCapabilitiesCacheMaxEntries = 25;

// Cache entries are considered stale this many seconds after they were
// rendered, even if Config::getCapabilitiesModificationTime() has not
// advanced. This bounds staleness of layer time-dimension upper bounds
// (observation `metaData.period.end()` advances with wall clock).
constexpr long kCapabilitiesCacheTtlSeconds = 30;

// Names of URL parameters that influence the GetCapabilities response body.
// Spine's getParameter() is case-insensitive, so these are listed in their
// canonical lowercase form for readability. Anything not on this list is
// ignored in the cache key, which makes the cache robust against
// adversarial / accidental cache-busting query params.
constexpr std::array<const char*, 11> kCapabilitiesKeyParams = {
    "dim_reference_time",
    "enableintervals",
    "endtime",
    "format",
    "language",
    "layout",
    "namespace",
    "show_hidden",
    "starttime",
    "service",
    "version",
};

// Names of request headers that influence the response body. Spine's
// getHeader() is case-insensitive too. These headers are used by
// GetCapabilities to construct absolute URLs (legend graphics, online
// resources) and to control apikey embedding, so they must participate
// in the cache key.
constexpr std::array<const char*, 3> kCapabilitiesKeyHeaders = {
    "Host",
    "X-Forwarded-Proto",
    "omit-fmi-apikey",
};

// Compute the cache key for a GetCapabilities request. The key is a hash
// of (param_name, param_value) and (header_name, header_value) pairs from
// the allowlists above, plus the apikey (which is sourced from the
// authentication context, not the URL). Names are hashed alongside values
// so that e.g. ?starttime=foo and ?endtime=foo cannot collide.
std::size_t computeCapabilitiesCacheKey(const Spine::HTTP::Request& theRequest,
                                        const std::optional<std::string>& apikey)
{
  std::size_t h = 0;

  for (const auto* name : kCapabilitiesKeyParams)
  {
    Fmi::hash_combine(h, Fmi::hash_value(std::string{name}));
    Fmi::hash_combine(h, Fmi::hash_value(theRequest.getParameter(name).value_or("")));
  }

  for (const auto* name : kCapabilitiesKeyHeaders)
  {
    Fmi::hash_combine(h, Fmi::hash_value(std::string{name}));
    Fmi::hash_combine(h, Fmi::hash_value(theRequest.getHeader(name).value_or("")));
  }

  Fmi::hash_combine(h, Fmi::hash_value(std::string{"apikey"}));
  Fmi::hash_combine(h, Fmi::hash_value(apikey.value_or("")));

  return h;
}

void check_remaining_wms_json(Json::Value& json, const std::string& name)
{
  std::vector<std::string> deletions{"abstract",
                                     "capabilities_start",
                                     "capabilities_end",
                                     "cascaded",
                                     "fixed_height",
                                     "fixed_width",
                                     "intervals",
                                     "keyword",
                                     "legend",
                                     "legend_url_layer",
                                     "no_subsets",
                                     "opaque",
                                     "queryable",
                                     "refs",
                                     "styles",

                                     // parameter specific inheritable extensions from ParameterInfo
                                     "forecasttype",
                                     "levelid",
                                     "forecastnumber",
                                     "geometryid",
                                     "levelid",
                                     "elevation_unit"};

  for (const auto& delete_name : deletions)
    static_cast<void>(Dali::JsonTools::remove(json, delete_name));

  if (!json.empty())
  {
    Json::StyledWriter writer;
    std::cout << fmt::format("{} Remaining WMS json for product {}:\n{}\n",
                             Spine::log_time_str(),
                             name,
                             writer.write(json))
              << std::flush;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Init margins from config defaults if necessary
 */
// ----------------------------------------------------------------------
void init_wms_margins(Json::Value& json, int default_margin)
{
  if (default_margin == 0)
    return;

  Json::Value nulljson;
  auto xmargin = json.get("xmargin", nulljson);
  if (xmargin.isNull())
    json["xmargin"] = default_margin;
  auto ymargin = json.get("ymargin", nulljson);
  if (ymargin.isNull())
    json["ymargin"] = default_margin;
}

std::string get_json_element_value(const Json::Value& json, const std::string& keyStr)
{
  std::string ret;

  std::vector<std::string> keys;
  boost::algorithm::split(keys, keyStr, boost::is_any_of("."), boost::token_compress_on);

  const Json::Value* jsonPtr = &json;
  for (const auto& key : keys)
  {
    if (jsonPtr->isMember(key))
    {
      jsonPtr = &((*jsonPtr)[key]);
      if (key == keys.back())
        ret = jsonPtr->asString();
    }
  }

  return ret;
}

void relocate_producer_to_view(const std::string& /* layername */, Json::Value& root)
{
  // settings which should not be at the top level if different layers are merged
  // are moved to the view level unless the view already has the setting

  const std::vector<std::string> vars = {"producer",
                                         "source",
                                         "forecastType",
                                         "forecastNumber",
                                         "geometryId",
                                         "level",
                                         "elevation_unit",
                                         "pressure",
                                         "levelId",
                                         "timestep",
                                         "interval_start",
                                         "interval_end"};

  // Nothing to do? Looks like invalid config but we let other code do the checks

  Json::Value nulljson;
  if (!root.isMember("views"))
    return;

  auto& views = root["views"];
  if (views.isNull() || !views.isArray())
    return;

  // Move the settings from top level to views

  for (const auto& var : vars)
  {
    const auto& value = root.get(var, nulljson);
    if (!value.isNull())
    {
      for (auto& view : views)
      {
        auto view_value = view.get(var, nulljson);
        if (view_value.isNull())
          view[var] = value;  // add to each view where not set yet
      }
      Dali::JsonTools::remove(root, var);  // remove from top level
    }
  }
}

// Move the time of a layer to its views, so that merged layers can have different times
void relocate_time_to_view(Json::Value& root)
{
  if (!root.isMember("time") || !root.isMember("views") || !root["views"].isArray())
    return;
  for (auto& view : root["views"])
    if (view.isObject() && !view.isMember("time"))
      view["time"] = root["time"];
}

// Fill the image with the color below all the views. Does not concern the formats for data.
void add_background(Json::Value& root, const std::string& color, const std::string& type)
{
  if (color.empty() || (type != "png" && type != "webp" && type != "svg" && type != "pdf"))
    return;

  Json::Value layer(Json::objectValue);
  layer["qid"] = "wms_background";
  layer["layer_type"] = "background";
  layer["attributes"]["fill"] = color;

  Json::Value view(Json::objectValue);
  view["qid"] = "wms_background_view";
  view["layers"].append(layer);

  Json::Value views(Json::arrayValue);
  views.append(view);
  if (root.isMember("views") && root["views"].isArray())
    for (const auto& old_view : root["views"])
      views.append(old_view);
  root["views"] = views;
}

// Append the suffix to a string valued member, returning the old value if it was renamed
std::optional<std::string> rename_member(Json::Value& json,
                                         const char* name,
                                         const std::string& suffix)
{
  if (!json.isObject() || !json.isMember(name) || !json[name].isString())
    return std::nullopt;
  auto old_value = json[name].asString();
  json[name] = old_value + suffix;
  return old_value;
}

// Add the suffix to the qid and id settings of the layer and its sublayers at any depth,
// collecting the renamed ids
void rename_layer_tree_ids(Json::Value& layer,
                           const std::string& suffix,
                           std::set<std::string>& renamed_ids)
{
  if (!layer.isObject())
    return;

  rename_member(layer, "qid", suffix);

  if (layer.isMember("attributes"))
  {
    if (auto old_id = rename_member(layer["attributes"], "id", suffix))
      renamed_ids.insert(*old_id);
  }

  if (layer.isMember("layers") && layer["layers"].isArray())
  {
    for (auto& sublayer : layer["layers"])
      rename_layer_tree_ids(sublayer, suffix, renamed_ids);
  }
}

// Update references to renamed ids such as "#id" in xlink:href or "url(#id)" in mask,
// filter, clip-path or fill attributes
void rename_id_references(Json::Value& json,
                          const std::set<std::string>& renamed_ids,
                          const std::string& suffix)
{
  if (json.isString())
  {
    const auto value = json.asString();
    if (value.find('#') == std::string::npos)
      return;

    if (value.size() > 1 && value[0] == '#' && renamed_ids.count(value.substr(1)) > 0)
    {
      json = value + suffix;
      return;
    }

    auto result = value;
    for (const auto& id : renamed_ids)
      boost::algorithm::replace_all(result, "url(#" + id + ")", "url(#" + id + suffix + ")");
    if (result != value)
      json = result;
  }
  else if (json.isArray() || json.isObject())
  {
    for (auto& member : json)
      rename_id_references(member, renamed_ids, suffix);
  }
}

// Add the suffix to the qid and id settings of the view and its layers and sublayers, and
// to the references to the renamed ids so that masks, filters etc remain intact
void rename_view_ids(Json::Value& view, const std::string& suffix)
{
  std::set<std::string> renamed_ids;
  rename_layer_tree_ids(view, suffix, renamed_ids);
  if (!renamed_ids.empty())
    rename_id_references(view, renamed_ids, suffix);
}

// Merge defs: arrays are appended, objects are merged (first-seen wins), scalars use first-seen
void merge_defs(Json::Value& retDefs, const Json::Value& fromDefs)
{
  for (const auto& key : fromDefs.getMemberNames())
  {
    const auto& fromVal = fromDefs[key];
    if (!retDefs.isMember(key))
    {
      retDefs[key] = fromVal;
    }
    else if (fromVal.isArray() && retDefs[key].isArray())
    {
      for (const auto& item : fromVal)
        retDefs[key].append(item);
    }
    else if (fromVal.isObject() && retDefs[key].isObject())
    {
      for (const auto& subkey : fromVal.getMemberNames())
        if (!retDefs[key].isMember(subkey))
          retDefs[key][subkey] = fromVal[subkey];
    }
  }
}

// Add unique suffixes to the qid and id settings of the views of all the layers
void rename_layer_ids(std::vector<Json::Value>& layers)
{
  unsigned int suffix = 1;

  for (auto& layer : layers)
  {
    if (layer.isMember("views") && layer["views"].isArray())
    {
      for (auto& view : layer["views"])
      {
        std::string suffixString = "_" + Fmi::to_string(suffix);

        rename_view_ids(view, suffixString);
        suffix++;
      }
    }
  }
}

Json::Value merge_layers(std::vector<Json::Value>& layers)
{
  Json::Value nulljson;

  // Make the ids unique
  rename_layer_ids(layers);

  Json::Value ret;
  ret["views"] = Json::Value(Json::arrayValue);
  auto& retViews = ret["views"];

  for (const auto& layer : layers)
  {
    std::string layerId = get_json_element_value(layer, "attributes.id");

    for (const auto& prop : {"title",
                             "abstract",
                             "language",
                             "projection",
                             "margin",
                             "xmargin",
                             "ymargin",
                             "time",
                             "origintime",
                             "timestep",
                             "interval_start",
                             "interval_end",
                             "tz"})
    {
      const auto propStr = std::string(prop);
      if (!ret.isMember(propStr) && layer.isMember(propStr))
        ret[propStr] = layer[propStr];
    }

    // Merge styles
    auto& retStyles = ret["styles"];
    const auto& fromStyles = layer.get("styles", nulljson);
    if (!fromStyles.isNull() && fromStyles.isArray())
    {
      for (const auto& fromStyle : fromStyles)
        retStyles.append(fromStyle);
    }

    // Merge views, just append one after another
    auto fromViews = layer.get("views", nulljson);
    if (!fromViews.isNull() && fromViews.isArray())
    {
      for (const auto& fromView : fromViews)
        retViews.append(fromView);
    }

    // Merge defs: arrays are appended, objects are merged (first-seen wins), scalars use first-seen
    const auto& fromDefs = layer.get("defs", nulljson);
    if (!fromDefs.isNull() && fromDefs.isObject())
      merge_defs(ret["defs"], fromDefs);
  }

  return ret;
}

// ----------------------------------------------------------------------
/*!
 * \brief Set Legend expiration time if so configured
 */
// ----------------------------------------------------------------------
void update_legend_expiration(const Dali::State& theState, int theExpirationTime)
{
  if (theExpirationTime > 0)
  {
    auto tmp = Fmi::SecondClock::universal_time() + Fmi::Seconds(theExpirationTime);
    theState.updateExpirationTime(tmp);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Print grid parameter information (debug helper)
 */
// ----------------------------------------------------------------------
void print_params(const SmartMet::Plugin::Dali::ParameterInfos& infos)
{
  if (infos.empty())
  {
    std::cout << "No grid parameters used in the product\n";
  }
  else
  {
    const std::string missing = "?";
    std::cout << "Parameter information:\n";
    for (const auto& info : infos)
    {
      std::cout << fmt::format("Parameter={} Producer={} Level={}\n",
                               info.parameter,
                               (info.producer ? *info.producer : missing),
                               (info.level ? Fmi::to_string(*info.level) : missing));
    }
  }
  std::cout << std::flush;
}

// Shift the valid times of the layers by the data timestep for the next animation frame
void shift_layer_times(Dali::Product& theProduct, int data_timestep)
{
  for (const auto& view : theProduct.views.views)
  {
    for (auto& layer : view->layers.layers)
    {
      auto tm = layer->getValidTime();
      tm += Fmi::Minutes(data_timestep);
      layer->setValidTime(tm);

      for (auto& ilayer : layer->layers.layers)
        ilayer->setValidTime(tm);
    }
  }
}

}  // namespace

// ----------------------------------------------------------------------
// Handler lifecycle
// ----------------------------------------------------------------------

Handler::Handler(const Dali::Config& daliConfig, Spine::JsonCache& jsonCache)
    : itsDaliConfig(daliConfig), itsJsonCache(jsonCache)
{
}

Handler::~Handler() = default;

void Handler::init(std::unique_ptr<Config> wmsConfig)
{
  itsWMSConfig = std::move(wmsConfig);

  // Server-side cache for GetCapabilities responses. Sized by entry count;
  // the cardinality is structurally bounded by the allowlist of request
  // inputs used to compute the cache key (see computeCapabilitiesCacheKey
  // below), so 10k entries is comfortably above any realistic working set.
  itsCapabilitiesCache = std::make_unique<CapabilitiesCache>(kCapabilitiesCacheMaxEntries);
}

void Handler::shutdown()
{
  if (itsWMSConfig)
    itsWMSConfig->shutdown();
}

Fmi::Cache::CacheStats Handler::getCapabilitiesCacheStats() const
{
  if (itsCapabilitiesCache)
    return itsCapabilitiesCache->statistics();
  return {};
}

// ----------------------------------------------------------------------

std::string Handler::getExceptionFormat(const std::string& theFormat) const
{
  const auto& supported_formats = itsWMSConfig->supportedWMSExceptions();
  if (supported_formats.find(theFormat) == supported_formats.end())
    return "xml";

  if (theFormat == "application/json")
    return "json";

  return "xml";
}

std::string Handler::getCapabilityFormat(const std::string& theFormat) const
{
  const auto& supported_formats = itsWMSConfig->supportedWMSGetCapabilityFormats();
  if (supported_formats.find(theFormat) == supported_formats.end())
    return "xml";

  if (theFormat == "application/json")
    return "json";

  return "xml";
}

void Handler::formatWmsExceptionResponse(const Fmi::Exception& wmsException,
                                         const std::string& theFormat,
                                         bool isdebug,
                                         Dali::State& theState,
                                         const Spine::HTTP::Request& theRequest,
                                         Spine::HTTP::Response& theResponse)
{
  try
  {
    auto format = getExceptionFormat(theFormat);

    CTPP::CDT hash;

    const Fmi::Exception* e = wmsException.getExceptionByParameterName(WMS_EXCEPTION_CODE);

    std::string exceptionCode;
    std::string exceptionText;

    if (e != nullptr)
    {
      exceptionCode = e->getParameterValue(WMS_EXCEPTION_CODE);
      if (!isdebug)
        exceptionText = e->getWhat();
      else
        exceptionText = e->getStackTrace();
    }
    else
    {
      exceptionCode = WMS_VOID_EXCEPTION_CODE;
      exceptionText = wmsException.getWhat();
    }

    // The code is optional, and only the ones given in the standard are allowed
    if (exceptionCode != WMS_VOID_EXCEPTION_CODE)
      hash["exception_code"] = exceptionCode;
    hash["exception_text"] = exceptionText;

    auto tmpl_name = "wms_exception_" + format;
    auto wms_exception_template = theState.getPlugin().getTemplate(tmpl_name);

    std::string msg;
    std::string log;
    wms_exception_template->process(hash, msg, log);

    theState.getPlugin().formatResponse(msg,
                                        getExceptionFormat(theFormat),
                                        theRequest,
                                        theResponse,
                                        theState.useTimer(),
                                        Dali::Product(),
                                        Fmi::bad_hash,
                                        "");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Authenticate a query
 */
// ----------------------------------------------------------------------
bool Handler::authenticate(const Spine::HTTP::Request& theRequest) const
{
#ifdef WITHOUT_AUTHENTICATION
  return true;
#else
  if (itsDaliConfig.authenticate())
    return itsWMSConfig->validateGetMapAuthorization(theRequest);
  return true;
#endif
}

// ----------------------------------------------------------------------
/*!
 * \brief Perform a WMS query (main entry point)
 */
// ----------------------------------------------------------------------
QueryStatus Handler::query(const Spine::Reactor& /* theReactor */,
                           Dali::State& theState,
                           const Spine::HTTP::Request& theRequest,
                           Spine::HTTP::Response& theResponse)
{
  try
  {
    RequestType requestType = WMS::requestType(theRequest);

    // Handle common errors immediately

    if (requestType == RequestType::NOT_A_WMS_REQUEST)
    {
      // An unknown operation of the service, or something else
      const bool unknown_operation =
          (boost::algorithm::iequals(Spine::optional_string(theRequest.getParameter("SERVICE"), ""),
                                     "WMS") &&
           !Spine::optional_string(theRequest.getParameter("REQUEST"), "").empty());
      Fmi::Exception ex(BCP, ERROR_NOT_WMS_REQUEST);
      ex.addParameter(WMS_EXCEPTION_CODE,
                      unknown_operation ? WMS_OPERATION_NOT_SUPPORTED : WMS_VOID_EXCEPTION_CODE);
      return handleWmsException(ex, theState, theRequest, theResponse);
    }

    // Handle GetCapabilities separately

    if (requestType == RequestType::GET_CAPABILITIES)
      return wmsGetCapabilitiesQuery(theState, theRequest, theResponse);

    // Authorize the request

    if (!authenticate(theRequest))
    {
      theResponse.setStatus(Spine::HTTP::Status::forbidden, true);
      return QueryStatus::FORBIDDEN;  // 403 FORBIDDEN
    }

    if (requestType == RequestType::GET_MAP)
      return wmsGetMapQuery(theState, theRequest, theResponse);

    if (requestType == RequestType::GET_LEGEND_GRAPHIC)
      return wmsGetLegendGraphicQuery(theState, theRequest, theResponse);

    if (requestType == RequestType::GET_FEATURE_INFO)
      return wmsGetFeatureInfoQuery(theState, theRequest, theResponse);

    Fmi::Exception ex(BCP, ERROR_NOT_WMS_REQUEST);
    ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
    return handleWmsException(ex, theState, theRequest, theResponse);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Perform a WMS GetMap query
 */
// ----------------------------------------------------------------------
QueryStatus Handler::wmsGetMapQuery(Dali::State& theState,
                                    const Spine::HTTP::Request& theRequest,
                                    Spine::HTTP::Response& theResponse)
{
  try
  {
    // Establish debugging related variables

    const auto print_json = Spine::optional_bool(theRequest.getParameter("printjson"), false);
    const auto json_stage = Spine::optional_int(theRequest.getParameter("stage"), 0);
    const auto cnf_request = Spine::optional_string(theRequest.getParameter("format"), "") == "cnf";

    // WMS-functionality is handled by adjusting requests parameters accordingly
    // Make a copy here since incoming requests are const

    Dali::Product product;
    auto thisRequest = theRequest;

    // Catch other errors and handle them with handleWmsException
    try
    {
      GetMap wmsGetMapRequest(*itsWMSConfig);
      wmsGetMapRequest.parseHTTPRequest(theState.getPlugin().getQEngine(), thisRequest);

      theState.setName(*thisRequest.getParameter("LAYERS"));

      std::vector<std::string> names;
      boost::algorithm::split(names, theState.getName(), boost::is_any_of(","));

      auto json_layers = wmsGetMapRequest.jsons();
      auto styles = wmsGetMapRequest.styles();

      // Process the JSON layers

      bool has_many_layers = (json_layers.size() > 1);

      const auto warnings = wmsPreprocessLayers(
          theState, thisRequest, wmsGetMapRequest, names, json_layers, cnf_request, json_stage);
      if (!warnings.empty())
        theResponse.setHeader("Warning", boost::algorithm::join(warnings, ", "));

      for (auto i = 0UL; i < json_layers.size(); i++)
      {
        auto& json = json_layers.at(i);
        const auto& style = styles.at(i);
        const auto& name = names.at(i);

        useStyle(json, style);
        if (has_many_layers)
          relocate_producer_to_view(name, json);
      }

      // Merge multiple layers into one

      Json::Value json;
      if (has_many_layers)
        json = merge_layers(json_layers);
      else
        json = json_layers.back();

      // Set defaults if some settings are missing

      init_wms_margins(json, itsWMSConfig->getMargin());

      // Debugging

      if (print_json)
      {
        Json::StyledWriter writer;
        std::cout << fmt::format("Expanded Spine::JSON:\n{}\n", writer.write(json));
      }

      // Special product
      if (cnf_request)
      {
        theResponse.setHeader("Content-Type", mimeType("cnf"));
        Json::StyledWriter writer;
        theResponse.setContent(writer.write(json));
        return QueryStatus::OK;
      }

      // Establish type forced by the query. Must not use 'thisRequest' here
      auto fmt = Spine::optional_string(theRequest.getParameter("format"), "image/svg+xml");
      theState.setType(demimetype(fmt));

      add_background(json, wmsGetMapRequest.background(), theState.getType());

      // And initialize the product specs from the JSON

      product.init(json, theState, itsDaliConfig);

      Dali::Press::rejectOutsideDali(product.press);
      check_remaining_wms_json(json, theState.getName());

      product.check_errors(theRequest.getURI(), theState.getPlugin().itsWarnedURLs);

      // If the desired type is not defined in the JSON, the state object knows from earlier code
      // what format to output (HTTP request or default format), and we can not set the Product to
      // use it.

      if (product.type.empty())
        product.type = theState.getType();
    }
    catch (...)
    {
      Fmi::rethrow_if_cancelled();
      Fmi::Exception ex(BCP, "Operation failed!", nullptr);
      if (ex.getExceptionByParameterName(WMS_EXCEPTION_CODE) == nullptr)
        ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
      return handleWmsException(ex, theState, theRequest, theResponse);
    }

    const auto print_params_flag =
        Spine::optional_bool(theRequest.getParameter("printparams"), false);
    if (print_params_flag)
      print_params(product.getGridParameterInfo(theState));

    return wmsGenerateProduct(theState, thisRequest, theResponse, product);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Perform a WMS GetLegendGraphic query
 */
// ----------------------------------------------------------------------
QueryStatus Handler::wmsGetLegendGraphicQuery(Dali::State& theState,
                                              const Spine::HTTP::Request& theRequest,
                                              Spine::HTTP::Response& theResponse)
{
  try
  {
    // Establish debugging related variables

    const auto print_json = Spine::optional_bool(theRequest.getParameter("printjson"), false);
    const auto json_stage = Spine::optional_int(theRequest.getParameter("stage"), 0);
    const auto cnf_request = Spine::optional_string(theRequest.getParameter("format"), "") == "cnf";

    // WMS-functionality is handled by adjusting requests parameters accordingly
    // Make a copy here since incoming requests are const

    Dali::Product product;
    auto thisRequest = theRequest;

    // Catch other errors and handle them with handleWmsException
    try
    {
      Json::Value json;

      GetLegendGraphic wmsGetLegendGraphic(*itsWMSConfig);
      wmsGetLegendGraphic.parseHTTPRequest(theState.getPlugin().getQEngine(), thisRequest);

      // The current time depends on query string substitutions such as a different producer
      auto requested_layer =
          itsWMSConfig->requestedLayer(*thisRequest.getParameter("LAYER"), thisRequest);
      if (requested_layer)
        wmsGetLegendGraphic.resolveTime(thisRequest, *requested_layer);
      json = wmsGetLegendGraphic.json();
      update_legend_expiration(theState, itsWMSConfig->getLegendGraphicSettings().expires);

      // Add variant information to the JSON so that variants can change legend titles etc

      const auto opt_sourcelayer = thisRequest.getParameter("SOURCELAYER");
      if (opt_sourcelayer)
      {
        auto shared_layer = itsWMSConfig->getLayer(*opt_sourcelayer);
        if (shared_layer)
          SmartMet::Spine::JSON::expand(json, shared_layer->getSubstitutions());
      }

      // Process the JSON

      std::string layer_name;
      wmsPreprocessJSON(theState, thisRequest, layer_name, json, cnf_request, json_stage);

      // Legends can have alternative styles as well
      auto styleOpt = theRequest.getParameter("STYLE");
      std::string styleName = (styleOpt && !styleOpt->empty() ? *styleOpt : "default");
      useStyle(json, styleName);

      // Debugging

      if (print_json)
      {
        Json::StyledWriter writer;
        std::cout << fmt::format("Expanded Spine::JSON:\n{}\n", writer.write(json));
      }

      // Special product
      if (cnf_request)
      {
        theResponse.setHeader("Content-Type", mimeType("cnf"));
        Json::StyledWriter writer;
        theResponse.setContent(writer.write(json));
        return QueryStatus::OK;
      }

      // Establish type forced by the query

      auto fmt = Spine::optional_string(theRequest.getParameter("format"), "application/svg+xml");
      theState.setType(demimetype(fmt));

      // And initialize the product specs from the JSON

      product.init(json, theState, itsDaliConfig);

      Dali::Press::rejectOutsideDali(product.press);

      product.check_errors(theRequest.getURI(), theState.getPlugin().itsWarnedURLs);

      // If the desired type is not defined in the JSON, the state object knows from earlier code
      // what format to output (HTTP request or default format), and we can not set the Product to
      // use it.

      if (product.type.empty())
        product.type = theState.getType();

      // Only a given size overrides the size of the generated legend
      if (!theRequest.getParameter("WIDTH"))
        thisRequest.removeParameter("projection.xsize");
      if (!theRequest.getParameter("HEIGHT"))
        thisRequest.removeParameter("projection.ysize");

      wmsPrepareGetLegendGraphicQuery(theState, thisRequest, product);
    }
    catch (...)
    {
      Fmi::rethrow_if_cancelled();
      Fmi::Exception ex(BCP, "Operation failed!", nullptr);
      if (ex.getExceptionByParameterName(WMS_EXCEPTION_CODE) == nullptr)
        ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
      return handleWmsException(ex, theState, theRequest, theResponse);
    }

    return wmsGenerateProduct(theState, thisRequest, theResponse, product);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Perform a WMS GetFeatureInfo query
 *
 * This is a simplified version of wmsGetMapQuery, some calls have just been
 * removed.
 */
// ----------------------------------------------------------------------

QueryStatus Handler::wmsGetFeatureInfoQuery(Dali::State& theState,
                                            const Spine::HTTP::Request& theRequest,
                                            Spine::HTTP::Response& theResponse)
{
  try
  {
    // WMS-functionality is handled by adjusting requests parameters accordingly
    // Make a copy here since incoming requests are const

    Dali::Product product;
    auto thisRequest = theRequest;

    // Catch other errors and handle them with handleWmsException
    try
    {
      if (!theRequest.getParameter("QUERY_LAYERS"))
      {
        throw Fmi::Exception(BCP, "QUERY_LAYERS option has not been specified")
            .addParameter(WMS_EXCEPTION_CODE, WMS_LAYER_NOT_DEFINED)
            .disableLogging();
      }

      if (!theRequest.getParameter("I") || !theRequest.getParameter("J"))
      {
        throw Fmi::Exception(BCP, "I and J must be specified")
            .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_POINT)
            .disableLogging();
      }

      // Note the parameter is INFO_FORMAT and not FORMAT as for GetMap requests.
      const auto info_format = Spine::optional_string(theRequest.getParameter("INFO_FORMAT"), "");
      if (info_format.empty())
        throw Fmi::Exception(BCP, "INFO_FORMAT option has not been specified")
            .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE)
            .disableLogging();
      if (info_format != "application/json" && info_format != "text/html")
        throw Fmi::Exception(BCP, "The requested INFO_FORMAT is not supported")
            .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_FORMAT)
            .addParameter("Requested format", info_format)
            .addParameter("Supported formats", "application/json, text/html")
            .disableLogging();

      GetMap wmsGetMapRequest(*itsWMSConfig);

      // Since we merge JSON settings, some information would be lost unless we stored the original
      // layer names into the JSON. A simpler solution is to just remove the layers not listed in
      // QUERY_LAYERS as well as the corresponding STYLES elements.
      wmsGetMapRequest.selectQueryLayers(thisRequest);
      wmsGetMapRequest.parseHTTPRequest(theState.getPlugin().getQEngine(), thisRequest);

      theState.setName(*thisRequest.getParameter("LAYERS"));

      std::vector<std::string> names;
      boost::algorithm::split(names, theState.getName(), boost::is_any_of(","));

      auto json_layers = wmsGetMapRequest.jsons();
      auto styles = wmsGetMapRequest.styles();

      // Process the JSON layers

      bool has_many_layers = (json_layers.size() > 1);

      const bool cnf_request = false;
      const int json_stage = 0;
      const auto warnings = wmsPreprocessLayers(
          theState, thisRequest, wmsGetMapRequest, names, json_layers, cnf_request, json_stage);
      if (!warnings.empty())
        theResponse.setHeader("Warning", boost::algorithm::join(warnings, ", "));

      for (auto i = 0UL; i < json_layers.size(); i++)
      {
        auto& json = json_layers.at(i);
        const auto& style = styles.at(i);
        const auto& name = names.at(i);

        useStyle(json, style);
        if (has_many_layers)
          relocate_producer_to_view(name, json);
      }

      // Merge multiple layers into one

      Json::Value json;
      if (has_many_layers)
        json = merge_layers(json_layers);
      else
        json = json_layers.back();

      theState.setType(demimetype(info_format));

      // And initialize the product specs from the JSON

      product.init(json, theState, itsDaliConfig);

      Dali::Press::rejectOutsideDali(product.press);

      // If the desired type is not defined in the JSON, the state object knows from earlier code
      // what format to output (HTTP request or default format), and we can not set the Product to
      // use it.

      if (product.type.empty())
        product.type = theState.getType();
    }
    catch (...)
    {
      Fmi::rethrow_if_cancelled();
      Fmi::Exception ex(BCP, "Operation failed!", nullptr);
      if (ex.getExceptionByParameterName(WMS_EXCEPTION_CODE) == nullptr)
        ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
      return handleWmsException(ex, theState, theRequest, theResponse);
    }

    return wmsGenerateFeatureInfo(theState, thisRequest, theResponse, product);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Perform a WMS GetCapabilities query
 */
// ----------------------------------------------------------------------
QueryStatus Handler::wmsGetCapabilitiesQuery(Dali::State& theState,
                                             const Spine::HTTP::Request& theRequest,
                                             Spine::HTTP::Response& theResponse)
{
  try
  {
    const std::string format = Spine::optional_string(theRequest.getParameter("format"), "xml");

    // Look up in the server-side cache before doing any rendering work. The
    // cache is keyed on a fixed allowlist of request inputs (see
    // computeCapabilitiesCacheKey above), so unknown / adversarial query
    // params don't fragment the cache. apikey is sourced from the auth
    // context, not the URL.
    const auto apikey = Spine::FmiApiKey::getFmiApiKey(theRequest);
    const auto cache_key = computeCapabilitiesCacheKey(theRequest, apikey);
    const auto current_version = itsWMSConfig->getCapabilitiesModificationTime();
    const auto now = Fmi::SecondClock::universal_time();

    std::shared_ptr<std::string> body;
    std::string etag;
    std::size_t product_hash = 0;
    bool cache_hit = false;

    if (itsCapabilitiesCache)
    {
      if (auto hit = itsCapabilitiesCache->find(cache_key))
      {
        const bool fresh = hit->config_version == current_version &&
                           (now - hit->built_at) < Fmi::Seconds(kCapabilitiesCacheTtlSeconds);
        if (fresh)
        {
          body = hit->body;
          etag = hit->etag;
          product_hash = hit->product_hash;
          cache_hit = true;
        }
      }
    }

    // Cache miss or stale: render fresh and store before serving so concurrent
    // requests with the same key see a populated entry on their next lookup.
    if (!cache_hit)
    {
      auto tmpl =
          theState.getPlugin().getTemplate("wms_get_capabilities_" + getCapabilityFormat(format));
      auto msg = GetCapabilities::response(
          tmpl, theRequest, theState.getPlugin().getQEngine(), *itsWMSConfig);

      product_hash = Fmi::hash_value(msg);
      etag = fmt::sprintf("\"%x\"", product_hash);
      body = std::make_shared<std::string>(std::move(msg));

      if (itsCapabilitiesCache)
      {
        CachedCapabilities entry;
        entry.body = body;
        entry.product_hash = product_hash;
        entry.etag = etag;
        entry.config_version = current_version;
        entry.built_at = now;
        // upsert, not insert: insert keeps an existing (stale) entry, and a
        // frequently requested key is never evicted, so it would be rendered
        // again for every request once the entry has gone stale
        itsCapabilitiesCache->upsert(cache_key, std::move(entry));
      }
    }

    // Attach the standard cache headers regardless of hit/miss.
    theResponse.setHeader("ETag", etag);
    theState.updateExpirationTime(
        itsWMSConfig->getCapabilitiesExpirationTime(theRequest.getParameter("namespace")));
    theState.updateModificationTime(itsWMSConfig->getCapabilitiesModificationTime());

    // X-Request-ETag is the internal "just give me the hash, no body"
    // shortcut used by the SmartMet frontend's ResponseCache to probe the
    // backend before deciding whether to fetch the body. It is checked before
    // the conditional evaluation, because while probing the frontend performs
    // the If-Match / If-None-Match decision itself.
    if (theRequest.getHeader("X-Request-ETag"))
    {
      theResponse.setHeader("Content-Type", mimeType(getCapabilityFormat(format)));
      theResponse.setStatus(Spine::HTTP::Status::no_content);
      return QueryStatus::OK;
    }

    // Standalone conditional handling (RFC 7232): return 304 Not Modified when
    // the client already has this version (If-None-Match), or 412 Precondition
    // Failed when an If-Match precondition fails, with no body. The Expires /
    // Last-Modified headers attached by the state above remain in the response.
    if (auto status = Spine::HTTP::conditionalResponseStatus(theRequest, etag))
    {
      theResponse.setStatus(*status);
      return QueryStatus::OK;
    }

    // 200 with body. Pass product_hash into formatResponse so it sets the
    // ETag from our hash instead of falling back to its placeholder (which
    // would render as ETag: "0" and break the frontend's ResponseCache by
    // making the probe ETag differ from the content-response ETag).
    // The requested format is a MIME type such as text/xml, the response is formatted by type
    theState.getPlugin().formatResponse(*body,
                                        getCapabilityFormat(format),
                                        theRequest,
                                        theResponse,
                                        theState.useTimer(),
                                        Dali::Product(),
                                        product_hash,
                                        "");
    return QueryStatus::OK;
  }
  catch (const Fmi::Exception& wmsException)
  {
    Fmi::rethrow_if_cancelled();
    Fmi::Exception ex(
        BCP,
        "Error in generating GetCapabilities response! " + std::string(wmsException.what()),
        nullptr);
    if (ex.getExceptionByParameterName(WMS_EXCEPTION_CODE) == nullptr)
      ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
    return handleWmsException(ex, theState, theRequest, theResponse);
  }
  catch (...)
  {
    Fmi::rethrow_if_cancelled();
    Fmi::Exception ex(BCP, "Error in generating GetCapabilities response!", nullptr);
    if (ex.getExceptionByParameterName(WMS_EXCEPTION_CODE) == nullptr)
      ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
    return handleWmsException(ex, theState, theRequest, theResponse);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Respond to ETag and conditional requests, and serve cached and template-less products
 *
 * Returns the status if the response has been set.
 */
// ----------------------------------------------------------------------

std::optional<QueryStatus> Handler::serveWithoutTemplate(Dali::State& theState,
                                                         const Spine::HTTP::Request& theRequest,
                                                         Spine::HTTP::Response& theResponse,
                                                         Dali::Product& theProduct,
                                                         std::size_t product_hash)
{
  // We always return valid ETags

  if (product_hash != Fmi::bad_hash)
  {
    auto etag = fmt::sprintf("\"%x\"", product_hash);
    theResponse.setHeader("ETag", etag);

    // If request was an ETag request, we're done already

    if (theRequest.getHeader("X-Request-ETag"))
    {
      theResponse.setHeader("Content-Type", mimeType(theProduct.type));
      theResponse.setStatus(Spine::HTTP::Status::no_content);
      return QueryStatus::OK;
    }

    // Standalone conditional handling (RFC 7232): If-None-Match -> 304,
    // If-Match failure -> 412, with no body, before generating the product.
    if (auto status = Spine::HTTP::conditionalResponseStatus(theRequest, etag))
    {
      theResponse.setStatus(*status);
      return QueryStatus::OK;
    }
  }

  auto obj = theState.getPlugin().findInImageCache(product_hash);
  if (obj && !theProduct.animation.enabled)
  {
    theResponse.setHeader("Content-Type", mimeType(theProduct.type));
    theResponse.setContent(obj);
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

  return std::nullopt;
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the product and process the template into SVG
 *
 * Returns the status if an error response has been set.
 */
// ----------------------------------------------------------------------

std::optional<QueryStatus> Handler::generateSvg(CTPP::CDT& hash,
                                                std::string& output,
                                                const Fmi::SharedFormatter& tmpl,
                                                Dali::State& theState,
                                                const Spine::HTTP::Request& theRequest,
                                                Spine::HTTP::Response& theResponse,
                                                Dali::Product& theProduct)
{
  try
  {
    theProduct.generate(hash, theState);
  }
  catch (...)
  {
    Fmi::rethrow_if_cancelled();
    // Do not continue with a half-built CDT: Views::generate() only appends a view after
    // its layers have been generated, so a failure here leaves 'views' empty and we would
    // silently serve - and cache - a blank image with status 200.
    Fmi::Exception ex(BCP, "Failed to generate product", nullptr);
    if (ex.getExceptionByParameterName(WMS_EXCEPTION_CODE) == nullptr)
      ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
    return handleWmsException(ex, theState, theRequest, theResponse);
  }

  // Build the template
  Fmi::check_cancelled();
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
  catch (...)
  {
    Fmi::rethrow_if_cancelled();
    Fmi::Exception ex(
        BCP, "Error in processing the template '" + *theProduct.svg_tmpl + "'!", nullptr);
    if (ex.getExceptionByParameterName(WMS_EXCEPTION_CODE) == nullptr)
      ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
    return handleWmsException(ex, theState, theRequest, theResponse);
  }

  return std::nullopt;
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate an animated WebP product
 */
// ----------------------------------------------------------------------

QueryStatus Handler::generateAnimation(Dali::State& theState,
                                       const Spine::HTTP::Request& theRequest,
                                       Spine::HTTP::Response& theResponse,
                                       Dali::Product& theProduct,
                                       const Fmi::SharedFormatter& tmpl)
{
  theState.animation_enabled = true;

  int animation_timesteps = theProduct.animation.timesteps;
  int data_timestep = theProduct.animation.data_timestep;
  int animation_loopsteps = theProduct.animation.loopsteps;
  int frameCount = animation_timesteps * animation_loopsteps;
  uint width = *theProduct.width;
  uint height = *theProduct.height;
  std::vector<std::shared_ptr<CImage>> images;

  for (int tt = 0; tt < animation_timesteps; tt++)
  {
    theState.animation_timestep = tt;
    theState.animation_timesteps = animation_timesteps;

    for (int loop = 0; loop < animation_loopsteps; loop++)
    {
      Fmi::check_cancelled();

      CTPP::CDT hash(CTPP::CDT::HASH_VAL);
      // if (requestType == RequestType::GET_LEGEND_GRAPHIC)
      //   hash["legend"] = "true";

      theState.animation_loopstep = loop;
      theState.animation_loopsteps = animation_loopsteps;

      std::string output;
      auto status = generateSvg(hash, output, tmpl, theState, theRequest, theResponse, theProduct);
      if (status)
        return *status;

      const auto print_hash = Spine::optional_bool(theRequest.getParameter("printhash"), false);
      if (print_hash)
        std::cout << fmt::format("Generated CDT:\n{}\n", hash.RecursiveDump());

      // Only one SVG is live here; all rendered ARGB frames remain live until encoding.
      theProduct.checkAnimationMemory(itsDaliConfig, frameCount, output.size(), 1);

      // Converting SVG to ARGB-image:
      Fmi::check_cancelled();
      uint* vectorImage = Giza::Svg::toargb(output);
      if (!vectorImage)
        throw Fmi::Exception(BCP, "Failed to convert an animation frame to an image");
      images.push_back(std::make_shared<CImage>(width, height, vectorImage));

      /* Saving animation frame for debugging

      char fname[100];
      sprintf(fname, "/tmp/WMS_animation_%d_%llu_%u_%u.svg", getpid(), getTime(),tt,loop);
      FILE *file = fopen(fname,"w");
      fprintf(file,"%s",output.c_str());
      fclose(file);
      */
    }

    if (animation_timesteps > 1)
    {
      // This is time animation so we have to changing the time of the layers.
      // There is probably an easier way to do this.
      shift_layer_times(theProduct, data_timestep);
    }
  }

  // *** Creating the animation file:

  // One delay per frame: the last loop step of each time step waits for the time step interval
  std::vector<int> timeVect;
  std::vector<uint*> image(frameCount, nullptr);  // the pixels are owned by the CImages
  for (int tt = 0; tt < animation_timesteps; tt++)
  {
    for (int t = 0; t < animation_loopsteps; t++)
    {
      uint idx = tt * animation_loopsteps + t;
      image[idx] = images[idx]->pixel;
      if (t + 1 < animation_loopsteps)
        timeVect.push_back(theProduct.animation.loopstep_interval);
      else
        timeVect.push_back(theProduct.animation.timestep_interval);
    }
  }

  char fname[] = "/tmp/WMS_animation_XXXXXX.webp";
  int fd = mkstemps(fname, 5);
  if (fd < 0)
    throw Fmi::Exception(BCP, "Failed to create a temporary file for the animation");
  close(fd);

  // Removes the animation file also when an exception is thrown, for example when the
  // request is cancelled
  struct FileRemover
  {
    const char* name;
    explicit FileRemover(const char* theName) : name(theName) {}
    FileRemover(const FileRemover& other) = delete;
    FileRemover& operator=(const FileRemover& other) = delete;
    ~FileRemover() { (void)remove(name); }
  } remover{fname};

  webp_anim_save_ARGB(fname, image.data(), width, height, frameCount, timeVect);
  images.clear();

  theResponse.setHeader("Content-Type", "image/webp");

  std::string content;
  std::ifstream in(fname);
  if (!in)
    throw Fmi::Exception(BCP, "Failed to open '" + std::string(fname) + "' for reading!");

  content.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  theResponse.setContent(std::move(content));

  return QueryStatus::OK;
}

// ----------------------------------------------------------------------
/*!
 * \brief Postprocess a successfully handled GetMap/GetLegendGraphic product
 */
// ----------------------------------------------------------------------
QueryStatus Handler::wmsGenerateProduct(Dali::State& theState,
                                        const Spine::HTTP::Request& theRequest,
                                        Spine::HTTP::Response& theResponse,
                                        Dali::Product& theProduct)
{
  // Calculate hash for the product

  std::size_t product_hash = 0;
  try
  {
    product_hash = theProduct.hash_value(theState);
  }
  catch (const Fmi::Exception& exception)
  {
    Fmi::rethrow_if_cancelled();
    auto layers = theRequest.getParameter("LAYERS");

    std::string msg;
    if (layers)
      msg = " for layer '" + *layers + "'";  // The LAYERS option may be missing

    Fmi::Exception ex(
        BCP, "Error in calculating hash_value" + msg + "! " + exception.what(), nullptr);
    ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
    return handleWmsException(ex, theState, theRequest, theResponse);
  }

  // We always return valid ETags, and some products are served without the template

  auto status = serveWithoutTemplate(theState, theRequest, theResponse, theProduct, product_hash);
  if (status)
    return *status;

  if (!theProduct.svg_tmpl)
    theProduct.svg_tmpl = itsDaliConfig.defaultTemplate(theProduct.type);

  auto tmpl = theState.getPlugin().getTemplate(*theProduct.svg_tmpl);

  // Build the response CDT
  RequestType requestType = WMS::requestType(theRequest);
  CTPP::CDT hash(CTPP::CDT::HASH_VAL);
  if (requestType == RequestType::GET_LEGEND_GRAPHIC)
    hash["legend"] = "true";

  // ####################### NO ANIMATION ############################################

  if (!theProduct.animation.enabled)
  {
    std::string output;
    status = generateSvg(hash, output, tmpl, theState, theRequest, theResponse, theProduct);
    if (status)
      return *status;

    const auto print_hash = Spine::optional_bool(theRequest.getParameter("printhash"), false);
    if (print_hash)
      std::cout << fmt::format("Generated CDT:\n{}\n", hash.RecursiveDump());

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

  // ####################### ANIMATION ENABLED #######################################

  return generateAnimation(theState, theRequest, theResponse, theProduct, tmpl);
}

// ----------------------------------------------------------------------
/*!
 * \brief Process a GetFeatureInfo query
 */
// ----------------------------------------------------------------------

QueryStatus Handler::wmsGenerateFeatureInfo(Dali::State& theState,
                                            const Spine::HTTP::Request& theRequest,
                                            Spine::HTTP::Response& theResponse,
                                            Dali::Product& theProduct)
{
  // We do not cache the results
  // std::size_t product_hash = 0;

  CTPP::CDT info(CTPP::CDT::HASH_VAL);
  try
  {
    // WMS 1.3.0 says the parameters are i and j, but we use x,y in code
    double pixel_i = 0;
    double pixel_j = 0;
    try
    {
      pixel_i = Fmi::stod(*theRequest.getParameter("i"));
      pixel_j = Fmi::stod(*theRequest.getParameter("j"));
    }
    catch (...)
    {
      throw Fmi::Exception(BCP, "Invalid I or J value, a pixel coordinate is expected")
          .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_POINT)
          .disableLogging();
    }

    // The point must be inside the image (WMS 1.3.0 section 7.4.3.7). GetMap parsing has
    // converted WIDTH and HEIGHT into the projection size.
    const auto width = Fmi::stod(Spine::required_string(theRequest.getParameter("projection.xsize"),
                                                        "Image width is not known"));
    const auto height = Fmi::stod(Spine::required_string(
        theRequest.getParameter("projection.ysize"), "Image height is not known"));
    if (!(pixel_i >= 0 && pixel_i < width && pixel_j >= 0 && pixel_j < height))
    {
      throw Fmi::Exception(BCP,
                           fmt::format("Point ({},{}) is outside the image ({}x{})",
                                       *theRequest.getParameter("i"),
                                       *theRequest.getParameter("j"),
                                       width,
                                       height))
          .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_POINT)
          .disableLogging();
    }

    info["x"] = pixel_i;
    info["y"] = pixel_j;

    info["features"] = CTPP::CDT(CTPP::CDT::HASH_VAL);

    theProduct.getFeatureInfo(info, theState);
    // std::cout << fmt::format("Generated CDT:\n{}\n", info.RecursiveDump());

    // Name the clicked point: nearest place from the geonames engine within
    // the configured search radius (featureinfo.location_search_radius, km).
    // Best effort — a failed or empty lookup never fails the query. The
    // engine returns a coordinate-named placeholder with geoid 0 when no
    // place is found within the radius.
    const double search_radius = itsDaliConfig.featureInfoSearchRadius();
    if (search_radius > 0 && info.Exists("longitude") && info.Exists("latitude"))
    {
      try
      {
        const double lon = info.At("longitude").GetFloat();
        const double lat = info.At("latitude").GetFloat();
        auto language = Spine::optional_string(theRequest.getParameter("LANGUAGE"),
                                               itsDaliConfig.defaultLanguage());
        auto loc = theState.getGeoEngine().lonlatSearch(lon, lat, language, search_radius);
        if (loc && loc->geoid != 0 && !loc->name.empty())
        {
          info["location"] = loc->name;
          if (!loc->area.empty() && loc->area != loc->name)
            info["region"] = loc->area;
        }
      }
      catch (...)
      {
        Fmi::rethrow_if_cancelled();
        // best effort only
      }
    }

    if (theState.getType() == "json")
      replace_nan_with_null(info);

    auto tmpl_name = "wms_get_feature_info_" + theState.getType();
    auto tmpl = theState.getPlugin().getTemplate(tmpl_name);

    std::string output;
    std::string log;
    try
    {
      tmpl->process(info, output, log);
      // std::cout << "Response: " << output << "\n";
      theState.getPlugin().formatResponse(output,
                                          theState.getType(),  // not theProduct.type!
                                          theRequest,
                                          theResponse,
                                          theState.useTimer(),
                                          theProduct,
                                          Fmi::bad_hash,
                                          "");
    }
    catch (...)
    {
      Fmi::rethrow_if_cancelled();
      Fmi::Exception ex(BCP, "Error in processing the template '" + tmpl_name + "'!", nullptr);
      if (ex.getExceptionByParameterName(WMS_EXCEPTION_CODE) == nullptr)
        ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
      return handleWmsException(ex, theState, theRequest, theResponse);
    }

    return QueryStatus::OK;
  }
  catch (...)
  {
    Fmi::rethrow_if_cancelled();
    // Report the error like GetMap does instead of returning an empty response with status 200.
    // handleWmsException adds the request details and the caller logs the error.
    Fmi::Exception ex(BCP, "Failed to generate FeatureInfo", nullptr);
    if (ex.getExceptionByParameterName(WMS_EXCEPTION_CODE) == nullptr)
      ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
    return handleWmsException(ex, theState, theRequest, theResponse);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Alter the product to be a legend graphic query
 */
// ----------------------------------------------------------------------
void Handler::wmsPrepareGetLegendGraphicQuery(const Dali::State& theState,
                                              Spine::HTTP::Request& theRequest,
                                              Dali::Product& product) const
{
  auto layerOpt = theRequest.getParameter("LAYER");
  if (!layerOpt)
  {
    throw Fmi::Exception(BCP, "Layer must be defined in GetLegendGraphic request")
        .addParameter(WMS_EXCEPTION_CODE, WMS_LAYER_NOT_DEFINED);
  }
  const auto& layerName = *layerOpt;

  // Style is optional.
  auto styleOpt = theRequest.getParameter("STYLE");
  std::string styleName = (styleOpt && !styleOpt->empty() ? *styleOpt : "default");

  // Default language from configuration file
  std::string language = itsDaliConfig.defaultLanguage();

  // Language overwritten from product file
  if (product.language)
    language = *product.language;

  // Finally language overwritten from URL-parameter
  auto languageParam = theRequest.getParameter("LANGUAGE");
  if (languageParam)
    language = *languageParam;

  itsWMSConfig->getLegendGraphic(layerName, styleName, product, theState, language);

  // getLegendGraphic-function sets width and height, but if width & height is given in
  // request override values
  std::string xsize = Fmi::to_string(*product.width);
  std::string ysize = Fmi::to_string(*product.height);
  // (GetLegendGraphic passes WIDTH and HEIGHT on as projection.xsize and projection.ysize)
  if (auto width = theRequest.getParameter("projection.xsize"))
  {
    xsize = *width;
    product.width = Fmi::stoi(xsize);
  }
  if (auto height = theRequest.getParameter("projection.ysize"))
  {
    ysize = *height;
    product.height = Fmi::stoi(ysize);
  }
  Dali::Projection::checkSize(*product.width, *product.height, itsDaliConfig.maxImageSize());
  theRequest.setParameter("projection.xsize", xsize);
  theRequest.setParameter("projection.ysize", ysize);
}

// ----------------------------------------------------------------------
/*!
 * \brief Preprocess product JSON
 */
// ----------------------------------------------------------------------
void Handler::wmsPreprocessJSON(Dali::State& theState,
                                const Spine::HTTP::Request& theRequest,
                                const std::string& theName,
                                Json::Value& theJson,
                                bool isCnfRequest,
                                int theStage,
                                bool* theDimensionsChanged)
{
  // Define the customer. Note that parseHTTPRequest may have set a customer
  // for the layer, so this needs to be done after parsing the request

  auto customer =
      Spine::optional_string(theRequest.getParameter("customer"), itsDaliConfig.defaultCustomer());

  if (customer.empty())
    throw Fmi::Exception(BCP, ERROR_NO_CUSTOMER)
        .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);

  // The customer is inserted into a path below
  if (customer.find("..") != std::string::npos || customer.find("./") != std::string::npos)
    throw Fmi::Exception(BCP, "Attack IRI detected, relative paths upwards are not safe")
        .addParameter("customer", customer)
        .addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);

  theState.setCustomer(customer);

  // Preprocess

  std::string customer_root =
      (itsDaliConfig.rootDirectory(theState.useWms()) + "/customers/" + customer);

  std::string layers_root = customer_root + "/layers/";

  // Variant settings with json:/ref: values (e.g. a different isobands file) must be
  // substituted before the includes are expanded, the rest after (see apply_variant)
  Dali::JsonTools::apply_variant_references(theJson, theName);

  if (!isCnfRequest || (theStage == 0 || theStage > 1))
    Spine::JSON::preprocess(
        theJson, itsDaliConfig.rootDirectory(theState.useWms()), layers_root, itsJsonCache);

  if (!isCnfRequest || (theStage == 0 || theStage > 2))
    Spine::JSON::dereference(theJson);

  // Handle variants before query string parameters
  Dali::JsonTools::apply_variant(theJson, theName);

  if (!isCnfRequest || (theStage == 0 || theStage > 3))
  {
    // Do querystring replacements, but remove dangerous substitutions first
    auto params = Dali::Plugin::extractValidParameters(theRequest.getParameterMap());

    if (theDimensionsChanged == nullptr)
      Spine::JSON::expand(theJson, params, "", false);
    else
    {
      // The time is substituted only after it has been validated (or resolved when the
      // current time is requested) using the dimensions of the expanded product
      params.erase("time");
      const auto key = OGC::LayerFactory::dimensionKey(theJson);
      Spine::JSON::expand(theJson, params, "", false);
      *theDimensionsChanged = (key != OGC::LayerFactory::dimensionKey(theJson));
    }
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Preprocess the products of GetMap and GetFeatureInfo requests
 *
 * The dimensions are validated against the expanded products, since query string
 * substitutions such as a different producer may change the available times. Returns the
 * warnings on using default values for the dimensions.
 */
// ----------------------------------------------------------------------

std::vector<std::string> Handler::wmsPreprocessLayers(Dali::State& theState,
                                                      Spine::HTTP::Request& theRequest,
                                                      const GetMap& theGetMap,
                                                      const std::vector<std::string>& theNames,
                                                      std::vector<Json::Value>& theJsons,
                                                      bool isCnfRequest,
                                                      int theStage)
{
  const auto layer_names = theGetMap.layerNames();

  // Merged layers may have different default intervals, for example 5 minutes for local
  // observations and 3 hours for foreign ones. Unless an interval was requested, each layer
  // gets its own default, which relocate_producer_to_view keeps in the views of the layer.
  const bool per_layer_intervals = (theJsons.size() > 1 && !theGetMap.hasRequestedInterval());

  std::vector<OGC::SharedLayer> layers;
  for (auto i = 0UL; i < theJsons.size(); i++)
  {
    auto& json = theJsons.at(i);
    bool dimensions_changed = false;

    if (!per_layer_intervals)
      wmsPreprocessJSON(
          theState, theRequest, theNames.at(i), json, isCnfRequest, theStage, &dimensions_changed);
    else
    {
      auto layer_request = theRequest;
      const auto default_interval = itsWMSConfig->getDefaultInterval(layer_names.at(i));
      if (!default_interval.first.empty() || !default_interval.second.empty())
      {
        layer_request.addParameter("interval_start",
                                   default_interval.first.empty() ? "0" : default_interval.first);
        layer_request.addParameter("interval_end",
                                   default_interval.second.empty() ? "0" : default_interval.second);
      }
      wmsPreprocessJSON(theState,
                        layer_request,
                        theNames.at(i),
                        json,
                        isCnfRequest,
                        theStage,
                        &dimensions_changed);
    }
    layers.push_back(itsWMSConfig->effectiveLayer(layer_names.at(i), json, dimensions_changed));
  }

  const auto dimensions = theGetMap.validateDimensions(theRequest, layers);

  // Now substitute the validated or resolved time
  if (!isCnfRequest || (theStage == 0 || theStage > 3))
  {
    // The time of the request is for the layers without a time of their own
    const auto request_time = Spine::optional_string(theRequest.getParameter("time"), "");
    bool different_times = false;
    for (const auto& time : dimensions.times)
      different_times |= (!time.empty() && time != request_time);

    if (!request_time.empty())
      for (auto i = 0UL; i < theJsons.size(); i++)
      {
        const auto& time = dimensions.times.at(i);
        Spine::HTTP::ParamMap time_params;
        time_params.insert(std::make_pair("time", time.empty() ? request_time : time));
        Spine::JSON::expand(theJsons[i], time_params, "", false);
        if (different_times)
          relocate_time_to_view(theJsons[i]);
      }
  }
  return dimensions.warnings;
}

QueryStatus Handler::handleWmsException(Fmi::Exception& exception,
                                        Dali::State& theState,
                                        const Spine::HTTP::Request& theRequest,
                                        Spine::HTTP::Response& theResponse)
{
  // Console logging
  exception.addParameter("URI", theRequest.getURI());
  exception.addParameter("ClientIP", theRequest.getClientIP());
  exception.addParameter("HostName", Spine::HostInfo::getHostName(theRequest.getClientIP()));

  const bool check_token = true;
  auto apikey = Spine::FmiApiKey::getFmiApiKey(theRequest, check_token);
  exception.addParameter("Apikey", (apikey ? *apikey : std::string("-")));

  CaseInsensitiveComparator cicomp;
  ExceptionFormat exceptionFormat = ExceptionFormat::XML;
  std::string exceptionFormatStr =
      Spine::optional_string(theRequest.getParameter("EXCEPTIONS"), "XML");
  if (cicomp(exceptionFormatStr, "INIMAGE"))
    exceptionFormat = ExceptionFormat::INIMAGE;
  else if (cicomp(exceptionFormatStr, "BLANK"))
    exceptionFormat = ExceptionFormat::BLANK;
  else if (cicomp(exceptionFormatStr, "JSON") || cicomp(exceptionFormatStr, "application/json"))
    exceptionFormat = ExceptionFormat::JSON;

  std::string mapFormat = Spine::optional_string(theRequest.getParameter("format"), "xml");

  bool isdebug = Spine::optional_bool(theRequest.getParameter("debug"), false);

  if (exceptionFormat != ExceptionFormat::INIMAGE && exceptionFormat != ExceptionFormat::BLANK)
  {
    if (exceptionFormat == ExceptionFormat::JSON)
      mapFormat = "application/json";

    formatWmsExceptionResponse(exception, mapFormat, isdebug, theState, theRequest, theResponse);
    // Note: a simple throw is not sufficient, the exception object may not have been thrown.
    // The error is logged by the caller (Plugin::wmsQuery).
    throw exception;
  }

  // The error is reported in the image instead of being thrown, hence log it here
  if (!Dali::Plugin::isQuiet(theRequest))
    exception.printError();

  // Draw the error image at the requested size only if the size is sane, otherwise
  // fall back to an image sized to fit the error text
  unsigned int imageWidth = 0;
  unsigned int imageHeight = 0;
  try
  {
    std::optional<std::string> width = theRequest.getParameter("WIDTH");
    std::optional<std::string> height = theRequest.getParameter("HEIGHT");
    const int w = Fmi::stoi(width ? *width : "0");
    const int h = Fmi::stoi(height ? *height : "0");
    if (w > 0 && h > 0)
    {
      Dali::Projection::checkSize(w, h, itsDaliConfig.maxImageSize());
      imageWidth = w;
      imageHeight = h;
    }
  }
  catch (...)
  {
    // Invalid or too large size, use the text size instead
  }

  Json::Value json =
      getExceptionJson(exception.what(), mapFormat, exceptionFormat, imageWidth, imageHeight);

  // The background is filled as for the map. The options themselves may be invalid.
  if (cicomp(Spine::optional_string(theRequest.getParameter("TRANSPARENT"), ""), "FALSE"))
  {
    std::string color = "FFFFFF";
    const auto bgcolor = Spine::optional_string(theRequest.getParameter("BGCOLOR"), "");
    if (bgcolor.size() == 8 && boost::algorithm::istarts_with(bgcolor, "0x") &&
        bgcolor.find_first_not_of("0123456789abcdefABCDEF", 2) == std::string::npos)
      color = bgcolor.substr(2);
    add_background(json, "#" + color, json["type"].asString());
  }

  try
  {
    Dali::Product product;
    // Initialize the product specs from the JSON
    product.init(json, theState, itsDaliConfig);
    Dali::Press::rejectOutsideDali(product.press);

    product.check_errors(theRequest.getURI(), theState.getPlugin().itsWarnedURLs);

    if (!product.svg_tmpl)
      product.svg_tmpl = itsDaliConfig.defaultTemplate(product.type);

    auto tmpl = theState.getPlugin().getTemplate(*product.svg_tmpl);

    // Build the response CDT
    CTPP::CDT hash(CTPP::CDT::HASH_VAL);

    product.generate(hash, theState);

    // Build the template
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
    catch (...)
    {
      Fmi::Exception ex(
          BCP, "Error in processing the template '" + *product.svg_tmpl + "'!", nullptr);
      if (ex.getExceptionByParameterName(WMS_EXCEPTION_CODE) == nullptr)
        ex.addParameter(WMS_EXCEPTION_CODE, WMS_VOID_EXCEPTION_CODE);
      // Render a simple text error response
      auto format = getExceptionFormat(mapFormat);
      theResponse.setHeader("Content-Type", mimeType(format));
      theResponse.setContent(ex.what());
      throw ex;
    }
    theState.getPlugin().formatResponse(output,
                                        product.type,
                                        theRequest,
                                        theResponse,
                                        theState.useTimer(),
                                        product,
                                        Fmi::bad_hash,
                                        "");

    return QueryStatus::OK;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

Json::Value Handler::getExceptionJson(const std::string& description,
                                      const std::string& mapFormat,
                                      ExceptionFormat format,
                                      unsigned int width,
                                      unsigned int height)
{
  std::string jsonStr;

  std::string errorString = "Error: " + description;
  SmartMet::Plugin::Dali::text_style_t textStyle;
  textStyle.fontsize = "26";
  SmartMet::Plugin::Dali::text_dimension_t textDimension =
      SmartMet::Plugin::Dali::getTextDimension(errorString, textStyle);

  // A long error message must not produce an arbitrarily wide image
  const unsigned int max_side = Dali::Projection::max_image_side;
  unsigned int pictureWidth = std::min(width > 0 ? width : textDimension.width + 20, max_side);
  unsigned int pictureHeight = std::min(height > 0 ? height : textDimension.height + 10, max_side);

  jsonStr = "{";
  jsonStr += "\"title\": \"Error\",\n";
  jsonStr += "\"language\": \"fi\",\n";
  if (mapFormat.find("png") != std::string::npos)
    jsonStr += "\"type\": \"png\",\n";
  else if (mapFormat.find("webp") != std::string::npos)
    jsonStr += "\"type\": \"webp\",\n";
  else if (mapFormat.find("pdf") != std::string::npos)
    jsonStr += "\"type\": \"pdf\",\n";
  else
    jsonStr += "\"type\": \"svg\",\n";
  jsonStr += "\"projection\":\n";
  jsonStr += "{\n";
  jsonStr += "   \"crs\": \"data\",\n";
  jsonStr += "   \"xsize\": " + Fmi::to_string(pictureWidth) + ",\n";
  jsonStr += "   \"ysize\": " + Fmi::to_string(pictureHeight) + "\n";
  jsonStr += "},\n";
  jsonStr += "\"views\": [\n";
  jsonStr += "    {\n";
  jsonStr += "        \"qid\": \"v1\",\n";
  jsonStr += "        \"attributes\":\n";
  jsonStr += "        {\n";
  jsonStr += "            \"id\": \"view1\"\n";
  jsonStr += "        },\n";
  jsonStr += "        \"layers\": [\n";
  if (format == ExceptionFormat::INIMAGE)
  {
    jsonStr += "{\n";
    jsonStr += "	   \"qid\": \"tagi\",\n";
    jsonStr += "	   \"tag\": \"g\",\n";
    jsonStr += "	   \"layer_type\": \"tag\"\n";
    jsonStr += "},\n";
    jsonStr += "{";
    jsonStr += "     \"tag\": \"text\",\n";
    jsonStr += "     \"cdata\":\n";
    jsonStr += "     {\n";
    // The error message may echo request values, hence it must be JSON quoted
    const auto quotedError = Json::valueToQuotedString(errorString.c_str());
    jsonStr += ("           \"en\": " + quotedError + ",\n");
    jsonStr += ("           \"fi\": " + quotedError + "\n");
    jsonStr += "     },\n";
    jsonStr += "     \"attributes\":\n";
    jsonStr += "     {\n";
    jsonStr += "           \"x\": \"5\",\n";
    jsonStr += R"(           "y": ")" + Fmi::to_string(textDimension.height) + "\",\n";
    jsonStr += R"(           "font-family": ")" + textStyle.fontfamily + "\",\n";
    jsonStr += R"(           "font-weight": ")" + textStyle.fontweight + "\",\n";
    jsonStr += R"(           "font-size": ")" + textStyle.fontsize + "\",\n";
    jsonStr += "           \"text-anchor\": \"start\"\n";
    jsonStr += "      }\n";
    jsonStr += "}\n";
  }
  jsonStr += "         ]\n";
  jsonStr += "    }\n";
  jsonStr += "       ]\n";
  jsonStr += "}\n";

  return OGC::Layer::parseJsonString(jsonStr);
}

}  // namespace WMS
}  // namespace Plugin
}  // namespace SmartMet
