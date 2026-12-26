#include "LayerFactory.h"
#include "../Config.h"
#include "../JsonTools.h"
#include "../Text.h"
#include "../gridding/Gridder.h"
#include "GridDataLayer.h"
#include "IntervalDimension.h"
#include "Layer.h"
#include "LayerConfig.h"
#include "NonTemporalLayer.h"
#include "ObsGridLayer.h"
#include "PostGISLayer.h"
#include "QueryDataLayer.h"
#include "SatelliteLayer.h"
#include "SupportedReference.h"
#ifndef WITHOUT_OBSERVATION
#include "ObservationLayer.h"
#endif
#include <grid-files/common/GeneralFunctions.h>
#include <grid-files/common/Typedefs.h>
#include <json/value.h>
#include <macgyver/Exception.h>
#include <spine/Json.h>
#include <spine/JsonCache.h>
#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

using namespace SmartMet::Plugin::Dali::JsonTools;

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
namespace
{
enum class LayerType
{
  PostGISLayer,    // PostGIS layer
  QueryDataLayer,  // Querydata layer
#ifndef WITHOUT_OBSERVATION
  ObservationLayer,  // Observation layer
#endif
  GridDataLayer,
  MapLayer,
  SatelliteLayer,
  NotLayer
};

std::set<std::string> querydata_layers = {"arrow",
                                          "isoband",
                                          "isoline",
                                          "isolabel",
                                          "null",
                                          "number",
                                          "pictorial",
                                          "symbol",
                                          "tag",
                                          "location",
                                          "raster",
                                          "stream"};

std::set<std::string> postgis_layers = {"postgis", "icemap"};

LayerType get_wms_layer_type(const Json::Value& layer)
{
  try
  {
    Json::Value nulljson;
    auto layer_type = layer.get("layer_type", nulljson);
    if (layer_type.isNull())
    {
      // No layer type defined, not a wms layer
      return LayerType::NotLayer;
    }

    auto type_name = layer_type.asString();

    if (type_name == "map" || type_name == "graticule" || type_name == "circle" ||
        type_name == "osm")
      return LayerType::MapLayer;

    if (type_name == "satellite")
      return LayerType::SatelliteLayer;

    if (postgis_layers.find(type_name) != postgis_layers.end())
      return LayerType::PostGISLayer;

    if (querydata_layers.find(type_name) != querydata_layers.end())
      return LayerType::QueryDataLayer;

    // No identified special layers, this is not a Layer;
    return LayerType::NotLayer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to get WMS layer type!");
  }
}

LayerType find_layer_type(const Json::Value& layers, Json::Value& layerRef)
{
  LayerType layer_type = LayerType::NotLayer;
  Json::Value nulljson;

  Json::Value mapLayers = Json::Value(Json::arrayValue);
  for (const auto& layer : layers)
  {
    if (!layer.isNull())
    {
      Json::Value sublayers = layer.get("layers", nulljson);
      // if sublayers exists examine them
      if (!sublayers.isNull())
      {
        layer_type = find_layer_type(sublayers, layerRef);
        if (layer_type == LayerType::MapLayer)
        {
          for (const auto& maplayer : layerRef)
            mapLayers.append(maplayer);
          layerRef = mapLayers;
          continue;
        }
        if (layer_type != LayerType::NotLayer)
          return layer_type;
      }
    }

    // Match first layer which defines "layer_type" - directive
    // Layer can have auxiliary layers (such as taglayers) for clipping and such
    if (layer.isNull() || layer["layer_type"].isNull())
    {
      // This is auxiliary layer, does not count
      continue;
    }

    layer_type = get_wms_layer_type(layer);

    if (layer_type == LayerType::NotLayer)
    {
      // NotLayer means we should proceed to find a more significant layer
      continue;
    }
    if (layer_type == LayerType::MapLayer)
    {
      // Map layer may be part of other layer
      mapLayers.append(layer);
      layerRef = mapLayers;
      continue;
    }

    layerRef = layer;
    return layer_type;
  }

  // The last layer may be for example a legend, which does not matter if there are map layers
  return (mapLayers.empty() ? layer_type : LayerType::MapLayer);
}

// This function deduces the WMS product type. In case of several layer definitions in the product
// the most significant is chosen
LayerType determine_product_type(const LayerConfig& wmsconfig,
                                 const std::string& producer,
                                 const Json::Value& root,
                                 Json::Value& layerRef)
{
  try
  {
#ifndef WITHOUT_OBSERVATION
    const auto& obsProducers = wmsconfig.getObservationProducers();
    if (obsProducers.find(producer) != obsProducers.end())
      return LayerType::ObservationLayer;
#endif

    Json::Value nulljson;
    Json::Value views = root.get("views", nulljson);

    // browse layers and if 'postgis'-layer is found type is LayerType::PostGISLayer
    // otherwise it is LayerType::QueryDataLayer
    if (views.isNull())
      throw Fmi::Exception(BCP, "No views in WMS layer definition");

    const Json::Value& view = views[0];

    Json::Value layers = view.get("layers", nulljson);
    if (layers.isNull())
      throw Fmi::Exception(BCP, "No layers in WMS layer definition");

    LayerType layer_type = find_layer_type(layers, layerRef);  // The resolved layer type

    if (layer_type != LayerType::NotLayer)
      return layer_type;

    Json::Value hidden = root.get("hidden", nulljson);
    if (!hidden.isNull() && hidden.asBool())
      return LayerType::QueryDataLayer;

    // If we are here, the most significant encountered layer is a NotLayer.
    // This is currently an error, WMS layer must contain some spatio-temporal data

    // Misconfigured layer is this
    throw Fmi::Exception(BCP, "No valid Dali layer definitions in WMS layer definition");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to determine layer product type!");
  }
}

// Add an interval given as an object with interval_start, interval_end and default settings
void add_object_interval(Json::Value& json, std::vector<interval_dimension_item>& intervals)
{
  std::optional<int> interval_start;
  std::optional<int> interval_end;
  bool interval_default = false;
  remove_int(interval_start, json, "interval_start");
  remove_int(interval_end, json, "interval_end");
  remove_bool(interval_default, json, "default");

  if (interval_start || interval_end)
    intervals.emplace_back(
        interval_start ? *interval_start : 0, interval_end ? *interval_end : 0, interval_default);
}

std::vector<interval_dimension_item> extract_intervals(Json::Value& root)
{
  try
  {
    std::optional<int> interval_default;
    remove_int(interval_default, root, "interval");

    auto json = remove(root, "intervals");
    std::vector<interval_dimension_item> intervals;

    if (!json.isNull())
    {
      if (!json.isArray())
        throw Fmi::Exception(BCP, "Layer intervals settings must be an array");

      for (unsigned int i = 0; i < json.size(); i++)
      {
        if (json[i].isInt())
        {
          int interval_start = json[i].asInt();
          intervals.emplace_back(
              interval_start,
              0,
              (interval_default ? (*interval_default == interval_start) : i == 0));
        }
        else if (json[i].isObject())
          add_object_interval(json[i], intervals);
      }
    }
    else
    {
      std::optional<int> interval_start;
      std::optional<int> interval_end;
      remove_int(interval_start, root, "interval_start");
      remove_int(interval_end, root, "interval_end");
      if (interval_start || interval_end)
        intervals.emplace_back(
            interval_start ? *interval_start : 0, interval_end ? *interval_end : 0, true);
    }
    return intervals;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract layer interval settings!");
  }
}

void extract_crs(Json::Value& root,
                 std::set<std::string>& enabled_refs,
                 std::set<std::string>& disabled_refs)
{
  try
  {
    auto json = remove(root, "crs");
    if (!json.isNull())
    {
      if (!json.isObject())
        throw Fmi::Exception(BCP, "top level crs setting must be a group");

      auto j = remove(json, "enable");
      if (!j.isNull())
        extract_set("crs.enable", enabled_refs, j);

      j = remove(json, "disable");
      if (!j.isNull())
        extract_set("crs.disable", disabled_refs, j);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract CRS settings!");
  }
}

void extract_keyword(Json::Value& root, std::optional<std::set<std::string>>& keywords)
{
  try
  {
    auto json = remove(root, "keyword");
    if (!json.isNull())
    {
      keywords = std::set<std::string>();
      if (json.isString())
        keywords->insert(json.asString());
      else if (json.isArray())
      {
        for (auto& j : json)
          keywords->insert(j.asString());
      }
      else
        throw Fmi::Exception(BCP, "Keyword value must be a string or an array of strings");
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract keyword settings!");
  }
}

std::string determine_string(Json::Value& root, const std::string& name)
{
  try
  {
    std::string value;

    // From product
    remove_string(value, root, name);

    // Iterate views and layers
    Json::Value nulljson;
    auto views = root.get("views", nulljson);
    if (!views.isNull())
    {
      // Iterate views
      for (auto view : views)
      {
        remove_string(value, view, name);

        auto layers = view.get("layers", nulljson);
        if (!layers.isNull())
        {
          // Iterate layers
          for (auto layer : layers)
          {
            remove_string(value, layer, name);
            if (!value.empty())
              return value;
          }
        }
      }
    }

    return value;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to determine producer!");
  }
}

std::optional<int> determine_optional_int(Json::Value& root, const std::string& name)
{
  try
  {
    // The first layer defining the setting wins, then the view, then the product.
    std::optional<int> product_value;
    remove_int(product_value, root, name);

    std::optional<int> view_value;

    Json::Value nulljson;
    auto views = root.get("views", nulljson);
    if (!views.isNull())
    {
      for (auto view : views)
      {
        if (!view_value)
          remove_int(view_value, view, name);

        auto layers = view.get("layers", nulljson);
        if (!layers.isNull())
        {
          for (auto layer : layers)
          {
            std::optional<int> layer_value;
            remove_int(layer_value, layer, name);
            if (layer_value)
              return layer_value;
          }
        }
      }
    }

    if (view_value)
      return view_value;
    return product_value;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to determine " + name);
  }
}

// -1 allows all levels, types etc, zero would be a requirement.
int determine_int(Json::Value& root, const std::string& name)
{
  return determine_optional_int(root, name).value_or(-1);
}

int determine_uint(Json::Value& root, const std::string& name)
{
  try
  {
    uint value = 0;

    // From product
    remove_uint(value, root, name);

    // Iterate views and layers
    Json::Value nulljson;
    auto views = root.get("views", nulljson);
    if (!views.isNull())
    {
      // Iterate views
      for (auto view : views)
      {
        remove_uint(value, view, name);

        auto layers = view.get("layers", nulljson);
        if (!layers.isNull())
        {
          // Iterate layers
          for (auto layer : layers)
          {
            remove_uint(value, layer, name);
            if (value != 0)
              return value;
          }
        }
      }
    }

    return value;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to determine " + name);
  }
}

std::string determine_parameter(Json::Value& root)
{
  try
  {
    // Normally we use 'parameter', but arrow layers may use 'direction' and 'speed' or 'u' and 'v'
    std::vector<std::string> names = {"parameter", "direction", "u"};

    for (const auto& name : names)
    {
      std::string value = determine_string(root, name);

      if (!value.empty())
        return value;
    }

    return {};
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to determine producer!");
  }
}

// Read producer info from
//  1) layer
//  2) view
//  3) product
//  4) config file

std::string determine_producer(const LayerConfig& theConfig, Json::Value& root)
{
  try
  {
    std::string producer = determine_string(root, "producer");

    if (!producer.empty())
      return producer;

    // If no producer defined, let's use default producer
    return theConfig.getDaliConfig().defaultModel();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to determine producer!");
  }
}

SharedLayer create_wms_layer(const LayerConfig& theConfig, Json::Value& root)
{
  try
  {
    auto producer = determine_producer(theConfig, root);
    uint geometryId = determine_uint(root, "geometryId");
    std::string source = determine_string(root, "source");

    Json::Value parsedLayer;
    LayerType layerType = determine_product_type(theConfig, producer, root, parsedLayer);

    if (source == "grid")
    {
      layerType = LayerType::GridDataLayer;

      std::vector<std::string> partList;
      splitString(producer, ':', partList);
      if (partList.size() == 2)
      {
        producer = partList[0];
        geometryId = toUInt32(partList[1]);
      }
    }

    SharedLayer layer;

    switch (layerType)
    {
      case LayerType::MapLayer:
      {
        layer = std::make_shared<MapLayer>(theConfig, parsedLayer);
        break;
      }
      case LayerType::PostGISLayer:
      {
        layer = std::make_shared<PostGISLayer>(theConfig, parsedLayer);
        break;
      }
      case LayerType::QueryDataLayer:
      {
        // Gridded observations are drawn as querydata, but their times come from the gridding
        const auto* obsgrid = theConfig.gridder();
        if (obsgrid != nullptr && obsgrid->hasProducer(producer))
          layer = std::make_shared<ObsGridLayer>(theConfig, producer);
        else
          layer = std::make_shared<QueryDataLayer>(theConfig, producer);
        break;
      }
      case LayerType::GridDataLayer:
      {
        auto parameter = determine_parameter(root);
        auto elevation_unit = determine_string(root, "elevation_unit");
        int levelId = determine_int(root, "levelId");
        int forecastType = determine_int(root, "forecastType");
        int forecastNumber = determine_int(root, "forecastNumber");
        layer = std::make_shared<GridDataLayer>(theConfig,
                                                producer,
                                                parameter,
                                                forecastType,
                                                forecastNumber,
                                                geometryId,
                                                levelId,
                                                elevation_unit);
        break;
      }
      case LayerType::SatelliteLayer:
      {
        layer =
            std::make_shared<OGC::SatelliteLayer>(theConfig, producer, determine_parameter(root));
        break;
      }
      case LayerType::ObservationLayer:
      {
#ifndef WITHOUT_OBSERVATION
        // timestep -1 indicates that no timestep is given in product-file
        // in that case timestep is read from obsengine configuration file (default value is 1min)
        layer = std::make_shared<ObservationLayer>(theConfig, producer);
#endif
        break;
      }
      default:  // we should never end up here
        throw Fmi::Exception(BCP, "WMS Layer enum not handled in LayerFactory.");
    }

    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to create WMS layer!");
  }
}

// Settings read by create_wms_layer and createLayer which affect the layer dimensions
const std::vector<std::string> dimension_settings = {"producer",
                                                     "source",
                                                     "geometryId",
                                                     "parameter",
                                                     "direction",
                                                     "u",
                                                     "levelId",
                                                     "forecastType",
                                                     "forecastNumber",
                                                     "elevation_unit"};

void copy_dimension_settings(const Json::Value& from, Json::Value& to)
{
  if (!from.isObject())
    return;
  for (const auto& name : dimension_settings)
    if (from.isMember(name))
      to[name] = from[name];
}

}  // anonymous namespace

// ----------------------------------------------------------------------
/*!
 * \brief Summarize the settings which determine the layer dimensions
 *
 * The settings are resolved with the same precedence rules as when the layer is created.
 * Only the relevant settings are copied, the full product would be expensive to copy.
 */
// ----------------------------------------------------------------------

std::string LayerFactory::dimensionKey(const Json::Value& theProduct)
{
  try
  {
    if (!theProduct.isObject())
      return {};

    Json::Value root(Json::objectValue);
    copy_dimension_settings(theProduct, root);
    if (theProduct.isMember("timestep"))
      root["timestep"] = theProduct["timestep"];  // only read from the product level

    const auto& views = theProduct["views"];
    if (views.isArray())
    {
      auto& rviews = root["views"] = Json::Value(Json::arrayValue);
      for (const auto& view : views)
      {
        Json::Value rview(Json::objectValue);
        copy_dimension_settings(view, rview);
        const auto& layers = view["layers"];
        if (layers.isArray())
        {
          auto& rlayers = rview["layers"] = Json::Value(Json::arrayValue);
          for (const auto& layer : layers)
          {
            Json::Value rlayer(Json::objectValue);
            copy_dimension_settings(layer, rlayer);
            rlayers.append(rlayer);
          }
        }
        rviews.append(rview);
      }
    }

    std::optional<int> timestep;
    remove_int(timestep, root, "timestep");

    std::string key = determine_string(root, "producer");
    key += '\n' + determine_string(root, "source");
    key += '\n' + std::to_string(determine_uint(root, "geometryId"));
    key += '\n' + determine_parameter(root);
    key += '\n' + std::to_string(determine_int(root, "levelId"));
    key += '\n' + std::to_string(determine_int(root, "forecastType"));
    key += '\n' + std::to_string(determine_int(root, "forecastNumber"));
    key += '\n' + determine_string(root, "elevation_unit");
    key += '\n' + (timestep ? std::to_string(*timestep) : std::string());
    return key;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to determine layer dimension settings!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Test whether a substitution may change the layer dimensions
 *
 * The name may be a path such as "views[0].layers[1].producer" or "l1.producer".
 * Substituting whole views may change anything.
 */
// ----------------------------------------------------------------------

bool LayerFactory::isDimensionSetting(const std::string& theName)
{
  auto pos = theName.find_last_of(".]");
  auto name = (pos == std::string::npos ? theName : theName.substr(pos + 1));
  if (name.empty())
    return true;  // a substitution like views[0] replaces a whole object
  if (name == "views" || name == "layers" || name == "timestep")
    return true;
  return std::find(dimension_settings.begin(), dimension_settings.end(), name) !=
         dimension_settings.end();
}

// ----------------------------------------------------------------------
/*!
 * \brief Create a layer from an expanded product using the settings of a configured layer
 */
// ----------------------------------------------------------------------

SharedLayer LayerFactory::createLayer(const Json::Value& theProduct,
                                      const Layer& theConfiguredLayer,
                                      const LayerConfig& theConfig)
{
  try
  {
    Json::Value root = theProduct;  // createLayer consumes the settings it reads
    return createLayer(root,
                       theConfiguredLayer.getProductFile(),
                       theConfiguredLayer.getName(),
                       "",
                       theConfiguredLayer.getCustomer(),
                       theConfig);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to create WMS layer from expanded product!");
  }
}

SharedLayer LayerFactory::createLayer(Json::Value& root,
                                      const std::string& theFileName,
                                      const std::string& theFullLayerName,
                                      const std::string& /* theNamespace */,
                                      const std::string& theCustomer,
                                      const LayerConfig& theConfig)
{
  try
  {
    SharedLayer layer = create_wms_layer(theConfig, root);

    // Generic variables.

    // Note how this is given externally. It may be filename based or generated
    // from JSON settings.
    layer->name = theFullLayerName;

    // The quiet flag must be set before updateLayerMetaData is called.
    layer->quiet = theConfig.getDaliConfig().quiet();

    layer->setProductFile(theFileName);
    layer->setCustomer(theCustomer);

    std::vector<interval_dimension_item> intervals = extract_intervals(root);

    // WMS GetCapability settings

    Json::Value nulljson;

    // for hiding the layer from GetCapabilities queries for example if the layer is not public
    remove_bool(layer->hidden, root, "hidden");

    // Optional limits for GetCapabilities responses
    remove_duration(layer->capabilities_start, root, "capabilities_start");
    remove_duration(layer->capabilities_end, root, "capabilities_end");

    remove_bool(layer->timeDimensionDisabled, root, "disable_wms_time_dimension");
    remove_string(layer->name, root, "name");
    remove_int(layer->opaque, root, "opaque");
    remove_int(layer->queryable, root, "queryable");
    remove_int(layer->cascaded, root, "cascaded");
    remove_int(layer->no_subsets, root, "no_subsets");
    remove_int(layer->fixed_width, root, "fixed_width");
    remove_int(layer->fixed_height, root, "fixed_height");
    remove_int(layer->timestep, root, "timestep");

    auto json = remove(root, "title");
    if (!json.isNull())
    {
      layer->title = Dali::Text("WMS layer title");
      layer->title->init(json, theConfig.getDaliConfig());
    }

    json = remove(root, "abstract");
    if (!json.isNull())
    {
      layer->abstract = Dali::Text("WMS layer abstract");
      layer->abstract->init(json, theConfig.getDaliConfig());
    }

    extract_keyword(root, layer->keywords);

    extract_crs(root, layer->enabled_refs, layer->disabled_refs);

    // Update metadata from DB etc

    if (!layer->updateLayerMetaData())
      return {};

    // Spatial references supported by default, if applicable
    layer->refs = theConfig.getSupportedReferences();

    // And extra references supported by the layer itself

    auto projection = remove(root, "projection");

    std::string mapcrs;
    remove_string(mapcrs, projection, "crs");

    // Calculate projected bboxes only once to speed up GetCapabilities
    layer->initProjectedBBoxes();

    // Calculate LegedGraphicInfo only once
    layer->initLegendGraphicInfo(root);

    // Add interval dimension
    for (const auto& item : intervals)
      layer->addIntervalDimension(item.interval_start, item.interval_end, item.interval_default);

    // Default elevation. The level is usually set in the layers instead of the product,
    // just like levelId. "elevation" is an alias for "level".
    auto default_level = determine_optional_int(root, "level");
    if (!default_level)
      default_level = determine_optional_int(root, "elevation");
    if (default_level)
      layer->setDefaultElevation(*default_level);

    return layer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to create WMS layer!");
  }
}

std::list<SharedLayer> LayerFactory::createLayers(const std::string& theFileName,
                                                  const std::string& theFullLayerName,
                                                  const std::string& theNamespace,
                                                  const std::string& theCustomer,
                                                  const LayerConfig& theConfig)
{
  try
  {
    std::list<SharedLayer> ret;

    // First process the JSON

    Json::Value root = theConfig.getJsonCache().get(theFileName);

    const bool use_wms = true;
    const auto root_dir = theConfig.getDaliConfig().rootDirectory(use_wms);
    const auto customer_layers_dir = root_dir + "/customers/" + theCustomer + "/layers";

    // If there are no variants, process the layer as is

    auto variants_j = remove(root, "variants");

    if (variants_j.isNull())
    {
      Spine::JSON::preprocess(root, root_dir, customer_layers_dir, theConfig.getJsonCache());
      Spine::JSON::dereference(root);

      auto layer =
          createLayer(root, theFileName, theFullLayerName, theNamespace, theCustomer, theConfig);
      if (layer)
        ret.emplace_back(layer);
      return ret;
    }

    // Process variants as if the settings were overridden by a query string.
    // Variants must define at least name and title, all other settings are optional.

    if (!variants_j.isArray())
      throw Fmi::Exception(
          BCP, "WMS layer " + theFullLayerName + " variants setting must be a JSON array");

    for (auto& settings_j : variants_j)
    {
      if (!settings_j.isObject())
        throw Fmi::Exception(BCP,
                             "WMS layer " + theFullLayerName +
                                 " variants setting must be a JSON array containing JSON objects");

      Json::Value variant_j = root;  // deep copy of the unexpanded product for this variant

      // Process obligatory settings name and title:
      std::string name;
      remove_string(name, settings_j, "name");
      if (name.empty())
        throw Fmi::Exception(BCP, "WMS layer " + theFullLayerName + " variants must all be named");

      auto title = remove(settings_j, "title");
      if (title.isNull())
        throw Fmi::Exception(BCP,
                             "WMS layer " + theFullLayerName + " variants must all have titles");
      variant_j["title"] = title;

      // Process optional settings (abstract etc)

      std::map<std::string, Json::Value> substitutions;
      const auto members = settings_j.getMemberNames();
      for (const auto& name : members)
        substitutions.insert({name, settings_j[name]});

      // Two phases as in the request handlers: json:/ref: valued settings (e.g. a
      // different isobands file) before include expansion, the rest after it

      Spine::JSON::replaceReferences(variant_j, substitutions);
      Spine::JSON::preprocess(variant_j, root_dir, customer_layers_dir, theConfig.getJsonCache());
      Spine::JSON::dereference(variant_j);
      Spine::JSON::expand(variant_j, substitutions);

      // Note: using variant name instead of theFullLayerName
      try
      {
        auto layer =
            createLayer(variant_j, theFileName, name, theNamespace, theCustomer, theConfig);
        if (layer)
          ret.emplace_back(layer);
      }
      catch (...)
      {
        // Some variant may require data that is not available. We do not wish it to stop other
        // variants from working. However, you will not get a warning into the journal with
        // this solution like you would for normal (non-variant) files.
      }
    }

    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to create WMS layers!");
  }
}

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
