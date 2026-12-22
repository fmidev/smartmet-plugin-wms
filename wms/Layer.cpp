// ======================================================================

#include "Layer.h"
#include "AggregationUtility.h"
#include "Config.h"
#include "ContourUsage.h"
#include "GridQueryTools.h"
#include "Hash.h"
#include "JsonTools.h"
#include "LegendLabels.h"
#include "ObservationReader.h"
#include "Plugin.h"
#include "PointData.h"
#include "Positions.h"
#include "Precontour.h"
#include "PrecontourWorker.h"
#include "Projection.h"
#include "State.h"
#include "Station.h"
#include "Stations.h"
#include "Warnings.h"
#ifndef WITHOUT_OBSERVATION
#include <engines/observation/Engine.h>
#endif
#include "press/LayerCondition.h"
#include "wms/Exception.h"
#include <ctpp2/CDT.hpp>
#include <engines/grid/Engine.h>
#include <engines/observation/Settings.h>
#include <engines/querydata/ParameterOptions.h>
#include <fmt/format.h>
#include <gis/Box.h>
#include <gis/CoordinateTransformation.h>
#include <gis/SpatialReference.h>
#include <grid-content/contentServer/definition/GenerationInfo.h>
#include <grid-content/contentServer/definition/GenerationInfoList.h>
#include <grid-content/contentServer/definition/ProducerInfo.h>
#include <grid-content/contentServer/definition/ServiceInterface.h>
#include <grid-content/queryServer/definition/ParameterValues.h>
#include <grid-content/queryServer/definition/Query.h>
#include <grid-content/queryServer/definition/QueryConfigurator.h>
#include <grid-content/queryServer/definition/QueryParameter.h>
#include <grid-files/common/AttributeList.h>
#include <grid-files/common/GeneralFunctions.h>
#include <grid-files/common/Typedefs.h>
#include <grid-files/grid/GridValue.h>
#include <grid-files/grid/GridValueList.h>
#include <grid-files/grid/Typedefs.h>
#include <json/reader.h>
#include <macgyver/Cache.h>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeFormatter.h>
#include <newbase/NFmiGlobals.h>
#include <newbase/NFmiPoint.h>
#include <spine/HTTP.h>
#include <spine/Location.h>
#include <spine/Station.h>
#include <timeseries/ParameterFactory.h>
#include <timeseries/TimeSeries.h>
#include <timeseries/TimeSeriesInclude.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <list>
#include <locale>
#include <memory>
#include <variant>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
// Cache for the latlon bbox corresponding to the clipbox

const int default_cache_size = 10000;
using BBoxCache = Fmi::Cache::Cache<std::size_t, std::map<std::string, double>>;
BBoxCache g_bbox_cache(default_cache_size);

using PointValues = std::vector<PointData>;

// ----------------------------------------------------------------------
/*!
 * \brief Grid forecast reader for a single point
 */
// ----------------------------------------------------------------------

PointValues read_gridForecasts(const Positions::Point& point,
                               const Engine::Grid::Engine* /* gridEngine */,
                               const QueryServer::Query& query,
                               const Fmi::DateTime& valid_time,
                               const State& state)
{
  try
  {
    Positions::Points points;
    points.push_back(point);

    PointValues pointvalues;
    T::GridValueList* values = nullptr;

    for (const auto& param : query.mQueryParameterList)
      for (const auto& val : param.mValueList)
        if (val->mValueList.getLength() == points.size())
          values = &val->mValueList;

    if (values && values->getLength())
    {
      uint len = values->getLength();
      for (uint t = 0; t < len; t++)
      {
        T::GridValue* rec = values->getGridValuePtrByIndex(t);
        auto pt = points[t];
        pointvalues.emplace_back(pt,
                                 rec->mValue != ParamValueMissing ? rec->mValue : kFloatMissing);
      }
    }

    return pointvalues;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// The label of the value from the conversions of a legend layer, or an empty string
std::string legend_layer_label(const Json::Value& layer_json,
                               double theValue,
                               const std::optional<std::string>& language,
                               const Config& config)
{
  Json::Value nulljson;
  if (!layer_json.isObject())
    return {};
  const auto layer_type = layer_json.get("layer_type", nulljson);
  if (!layer_type.isString() || layer_type.asString() != "legend")
    return {};

  const auto& labels_json = layer_json.get("labels", nulljson);
  if (labels_json.isNull() || !labels_json.isObject())
    return {};

  LegendLabels labels;
  Json::Value labels_copy = labels_json;
  labels.init(labels_copy, config);

  return labels.findConversion(theValue, language);
}
// Range of the non-NaN values, returns false if there are none
bool valid_range(const std::vector<double>& values, double& minvalue, double& maxvalue)
{
  bool missing = true;
  for (auto value : values)
  {
    if (!std::isnan(value))
    {
      minvalue = (missing ? value : std::min(minvalue, value));
      maxvalue = (missing ? value : std::max(maxvalue, value));
      missing = false;
    }
  }
  return !missing;
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void Layer::init(Json::Value& theJson,
                 const State& theState,
                 const Config& theConfig,
                 const Properties& theProperties)
{
  try
  {
    Properties::init(theJson, theState, theConfig, theProperties);

    JsonTools::remove_string(qid, theJson, "qid");
    State::validateId(qid);
    JsonTools::remove_length_km(minresolution, theJson, "minresolution");
    JsonTools::remove_length_km(maxresolution, theJson, "maxresolution");

    auto json = JsonTools::remove(theJson, "enable");
    if (!json.isNull())
      JsonTools::extract_set("enable", enable, json);

    json = JsonTools::remove(theJson, "disable");
    if (!json.isNull())
      JsonTools::extract_set("disable", disable, json);

    JsonTools::remove_string(css, theJson, "css");

    json = JsonTools::remove(theJson, "attributes");
    attributes.init(json, theConfig);

    json = JsonTools::remove(theJson, "layers");
    layers.init(json, theState, theConfig, *this);

    JsonTools::remove_string(type, theJson, "layer_type");

    JsonTools::remove_double(multiplier, theJson, "multiplier");
    JsonTools::remove_double(offset, theJson, "offset");

    // Alter units if requested
    JsonTools::remove_string(unit_conversion, theJson, "unit_conversion");
    if (!unit_conversion.empty())
    {
      auto conv = theState.getConfig().unitConversion(unit_conversion);
      multiplier = conv.multiplier;
      offset = conv.offset;
    }

    JsonTools::remove_length_km(maxdistance_km, theJson, "maxdistance");

    if (paraminfo.producer)
    {
      std::vector<std::string> partList;
      splitString(*paraminfo.producer, ':', partList);
      if (partList.size() == 2)
      {
        paraminfo.producer = partList[0];
        paraminfo.geometryId = toUInt32(partList[1]);
      }
    }

    const auto& request = theState.getRequest();

    std::optional<std::string> v = request.getParameter("geometryId");
    if (v)
      paraminfo.geometryId = toInt32(*v);

    JsonTools::remove_string(legend_url_layer, theJson, "legend_url_layer");

    JsonTools::remove_bool(visible, theJson, "visible");

    condition = Press::parseCondition(JsonTools::remove(theJson, "condition"), theConfig);
    JsonTools::remove_bool(animation_enabled, theJson, "animation_enabled");

    json = JsonTools::remove(theJson, "native_grid");
    if (!json.isNull())
    {
      // Request overrides of settings missing from the product are strings
      if (json.isBool())
        native_grid = json.asBool();
      else if (json.isString() && (json.asString() == "true" || json.asString() == "false"))
        native_grid = (json.asString() == "true");
      else
        throw Fmi::Exception(BCP, "native_grid must be true or false");
    }

    json = JsonTools::remove(theJson, "animation_effects");
    if (!json.isNull())
      animation_effects.init(json);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Add the CSS file of the layer, if any, to the globals
 */
// ----------------------------------------------------------------------

void Layer::addCss(CTPP::CDT& theGlobals, const State& theState) const
{
  if (css)
  {
    std::string name = theState.getCustomer() + "/" + *css;
    theGlobals["css"][name] = theState.getStyle(*css);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Test if the layer generation is OK
 */
// ----------------------------------------------------------------------

bool Layer::validLayer(const State& theState) const
{
  try
  {
    if (!validResolution())
      return false;
    return validType(theState.getType());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Precontouring recipes, lookups and usage statistics
 */
// ----------------------------------------------------------------------

ContourRecipe Layer::contourRecipe(const State& theState,
                                   const std::string& theType,
                                   const Engine::Contour::Options& theOptions,
                                   std::size_t theExtraHash,
                                   std::string theIneligible,
                                   const Fmi::SpatialReference& theCRS) const
{
  ContourRecipe recipe;
  try
  {
    auto& plugin = theState.getPlugin();
    if (plugin.getContourUsage() == nullptr && plugin.getPrecontourStore() == nullptr)
      return recipe;

    // Only the latest data is precontoured
    if (theIneligible.empty() && origintime)
      theIneligible = "origintime";

    recipe.type = theType;
    recipe.source = (paraminfo.source == std::string("grid") ? "grid" : "querydata");
    const auto& producer =
        (paraminfo.producer ? *paraminfo.producer : theState.getConfig().defaultModel());
    if (recipe.source == "grid")
    {
      const auto* gridEngine = theState.getGridEngine();
      recipe.producer = (gridEngine ? gridEngine->getProducerName(producer) : producer);
    }
    else
      recipe.producer = plugin.resolveProducer(producer);
    recipe.parameter = paraminfo.parameter;
    recipe.level = paraminfo.level;
    recipe.crs = (projection.crs ? *projection.crs : std::string("data"));
    recipe.crs_hash = theCRS.hashValue();
    recipe.options_hash = ContourRecipe::optionsHash(theOptions);
    Fmi::hash_combine(recipe.options_hash, theExtraHash);
    recipe.ineligible = std::move(theIneligible);
    recipe.forced = plugin.isPrecontourRequest(theState.getRequest());
    if (recipe.ineligible.empty())
      recipe.options =
          std::make_shared<Engine::Contour::Options>(Precontour::precontourOptions(theOptions));
  }
  catch (...)
  {
    Fmi::Exception(BCP, "Failed to establish the contouring recipe", nullptr).printError();
    recipe.ineligible = "error";
  }
  return recipe;
}

PrecontourStore::StoredPtr Layer::findPrecontoured(const State& theState,
                                                   const ContourRecipe& theRecipe,
                                                   const Engine::Querydata::Q& theQ,
                                                   const Fmi::DateTime& theValidTime,
                                                   const Fmi::SpatialReference& theCRS,
                                                   const Engine::Contour::Options& theOptions) const
{
  return Precontour::find(
      theState.getPlugin().getPrecontourStore(), theRecipe, theQ, theValidTime, theCRS, theOptions);
}

void Layer::recordContourUsage(const State& theState,
                               const ContourRecipe& theRecipe,
                               const std::optional<Fmi::DateTime>& theOriginTime,
                               const Fmi::DateTime& theValidTime,
                               std::optional<double> theCost) const
{
  try
  {
    auto* usage = theState.getPlugin().getContourUsage();
    if (usage == nullptr || theRecipe.type.empty())
      return;

    double leadhours = 0;
    if (theOriginTime)
      leadhours =
          static_cast<double>(theValidTime.as_time_t() - theOriginTime->as_time_t()) / 3600.0;

    usage->record(theRecipe, leadhours, theCost);
  }
  catch (...)
  {
    Fmi::Exception(BCP, "Failed to record contouring usage", nullptr).printError();
  }
}

bool Layer::useNativeGrid(const State& theState, const std::string& theObstacle) const
{
  if (paraminfo.source != std::string("grid"))
    return false;

  if (!native_grid.value_or(theState.getConfig().precontour().native_grid))
    return false;

  std::string obstacle = theObstacle;
  try
  {
    const auto* gridEngine = theState.getGridEngine();
    if (!obstacle.empty())
    {
      // Reported below
    }
    else if (origintime)
      obstacle = "an origin time is set";
    else if (!projection.crs || *projection.crs == "data")
      obstacle = "the data CRS is used";
    else if (paraminfo.parameter.empty())
      obstacle = "the parameter is not set";
    else if (gridEngine == nullptr || !gridEngine->isEnabled())
      obstacle = "the grid engine is disabled";
  }
  catch (...)
  {
    obstacle = "the layer settings could not be checked";
  }

  if (obstacle.empty())
    return true;

  if (native_grid)
    throw Fmi::Exception(BCP, "The layer requires native grid values, but " + obstacle)
        .addParameter("Parameter", paraminfo.parameter);
  return false;
}

void Layer::nativeGridUnavailable() const
{
  if (native_grid.value_or(false))
    throw Fmi::Exception(BCP,
                         "The layer requires native grid values, but the query server did not "
                         "return the values in the data geometry")
        .addParameter("Parameter", paraminfo.parameter);
}

GridNative::SpecPtr Layer::gridSpec(const State& theState) const
{
  auto spec = std::make_shared<GridNative::Spec>();
  const auto& producer =
      (paraminfo.producer ? *paraminfo.producer : theState.getConfig().defaultModel());
  spec->producer = theState.getGridEngine()->getProducerName(producer);
  spec->parameter = paraminfo.parameter;
  spec->multiplier = multiplier;
  spec->offset = offset;
  spec->paraminfo = paraminfo;
  return spec;
}

PrecontourStore::StoredPtr Layer::findPrecontoured(const State& theState,
                                                   const ContourRecipe& theRecipe,
                                                   const GridNative::Values& theValues,
                                                   const Fmi::DateTime& theValidTime,
                                                   const Fmi::SpatialReference& theCRS,
                                                   const Engine::Contour::Options& theOptions) const
{
  return Precontour::find(theState.getPlugin().getPrecontourStore(),
                          theRecipe,
                          theValues.model,
                          theValues.hash,
                          theValidTime,
                          theCRS,
                          theOptions);
}

// ----------------------------------------------------------------------
/*!
 * \brief Queue the full grid contours of a request which found nothing stored
 */
// ----------------------------------------------------------------------

namespace
{
PrecontourWorker* triggered_worker(const State& theState,
                                   const ContourRecipe& theRecipe,
                                   const Fmi::SpatialReference& theCRS,
                                   const Engine::Contour::Options& theOptions)
{
  // The internal requests of forced layers have their jobs queued by the scheduler
  // already, queueing them again would only raise their priority above the load check
  auto* worker = theState.getPlugin().getPrecontourWorker();
  if (worker == nullptr || theRecipe.forced || !theRecipe.options ||
      !theState.getConfig().precontour().triggeredEnabled(theRecipe.producer) ||
      !Precontour::usable(theRecipe, theCRS, theOptions))
    return nullptr;
  return worker;
}
}  // namespace

void Layer::queueFullGrid(const State& theState,
                          const ContourRecipe& theRecipe,
                          const Engine::Querydata::Q& theQ,
                          const Fmi::DateTime& theValidTime,
                          const Fmi::SpatialReference& theCRS,
                          const Engine::Contour::Options& theOptions) const
{
  try
  {
    auto* worker = triggered_worker(theState, theRecipe, theCRS, theOptions);
    if (worker == nullptr || theRecipe.source != "querydata")
      return;

    const auto key = Precontour::storeKey(theRecipe, theQ, theValidTime);
    if (!key)
      return;

    PrecontourWorker::Job job;
    job.recipe = theRecipe;
    job.producer = theRecipe.producer;
    job.time = theValidTime;
    job.model_hash = theQ->modelHashValue(theValidTime);
    job.key = *key;
    job.disk = false;
    worker->queueRequested(std::move(job));
  }
  catch (...)
  {
    Fmi::Exception(BCP, "Failed to queue full grid contours", nullptr).printError();
  }
}

void Layer::queueFullGrid(const State& theState,
                          const ContourRecipe& theRecipe,
                          const GridNative::Values& theValues,
                          const Fmi::DateTime& theValidTime,
                          const Fmi::SpatialReference& theCRS,
                          const Engine::Contour::Options& theOptions) const
{
  try
  {
    auto* worker = triggered_worker(theState, theRecipe, theCRS, theOptions);
    if (worker == nullptr || theRecipe.source != "grid" || !theRecipe.grid)
      return;

    PrecontourWorker::Job job;
    job.recipe = theRecipe;
    job.producer = theRecipe.producer;
    job.time = theValidTime;
    job.model_hash = theValues.model;
    job.key = Precontour::gridJobKey(theRecipe, theValues.model, theValidTime);
    job.disk = false;
    worker->queueRequested(std::move(job));
  }
  catch (...)
  {
    Fmi::Exception(BCP, "Failed to queue full grid contours", nullptr).printError();
  }
}

void Layer::recordContourUsage(const State& theState,
                               const ContourRecipe& theRecipe,
                               const Engine::Querydata::Q& theQ,
                               const Fmi::DateTime& theValidTime,
                               std::optional<double> theCost) const
{
  // Statistics must never fail a request
  try
  {
    auto* usage = theState.getPlugin().getContourUsage();
    if (usage == nullptr || theRecipe.type.empty())
      return;

    double leadhours = 0;
    if (theQ)
      leadhours =
          static_cast<double>(theValidTime.as_time_t() - theQ->originTime().EpochTime()) / 3600.0;

    usage->record(theRecipe, leadhours, theCost);
  }
  catch (...)
  {
    Fmi::Exception(BCP, "Failed to record contouring usage", nullptr).printError();
  }
}

double Layer::elapsedMilliseconds(std::chrono::steady_clock::time_point theStart)
{
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - theStart)
      .count();
}

// ----------------------------------------------------------------------
/*!
 * \brief Get the model data
 *
 * Note: It is not an error to request a model when the producer
 * refers to observations; we'll simply return an empty model instead.
 */
// ----------------------------------------------------------------------

Engine::Querydata::Q Layer::getModel(const State& theState) const
{
  try
  {
    std::string model =
        (paraminfo.producer ? *paraminfo.producer : theState.getConfig().defaultModel());

    if (theState.isObservation(model))
      return {};

    if (paraminfo.source == std::string("grid"))
      return {};

    if (origintime)
      return theState.getModel(model, *origintime);

    if (!hasValidTime())
      return theState.getModel(model);

    return theState.getModel(model, getValidTimePeriod());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to get required model data!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value of the required model data
 *
 * Mirrors getModel() above, but no Q is constructed: for ETag calculation only
 * the identity of the data is needed. Returns zero for producers which are not
 * served by the querydata engine, just as getModel() returns an empty Q.
 */
// ----------------------------------------------------------------------

std::optional<std::size_t> Layer::getModelHashValue(const State& theState) const
{
  try
  {
    std::string model =
        (paraminfo.producer ? *paraminfo.producer : theState.getConfig().defaultModel());

    if (theState.isObservation(model))
      return {};

    if (paraminfo.source == std::string("grid"))
      return {};

    if (origintime)
      return theState.getModelHashValue(model, *origintime);

    if (!hasValidTime())
      return theState.getModelHashValue(model);

    return theState.getModelHashValue(model, getValidTimePeriod());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to get the hash value of the required model data!");
  }
}

std::size_t Layer::getModelHashValueOrEmpty(const State& theState) const
{
  try
  {
    auto hash = getModelHashValue(theState);
    if (hash)
      return *hash;

    // The hash value getModel() would produce for a producer of its own
    return Engine::Querydata::hash_value(Engine::Querydata::Q());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to get the hash value of the required model data!");
  }
}

void Layer::validateGridOrigintime(const State& theState) const
{
  try
  {
    if (!origintime)
      return;
    if (paraminfo.source != std::string("grid"))
      return;

    const auto* gridEngine = theState.getGridEngine();
    if (!gridEngine || !gridEngine->isEnabled())
      return;

    const std::string producer =
        (paraminfo.producer ? *paraminfo.producer : theState.getConfig().defaultModel());
    if (producer.empty())
      return;

    // The producer may be an alias for several producers, which GetMap searches in order. The
    // reference time is valid if any of them has it.

    std::vector<std::string> producerNames;
    gridEngine->getProducerNameList(producer, producerNames);

    auto contentServer = gridEngine->getContentServer_sptr();
    bool hasGenerations = false;
    for (const auto& producerName : producerNames)
    {
      T::ProducerInfo producerInfo;
      if (contentServer->getProducerInfoByName(0, producerName, producerInfo) != 0)
        continue;

      T::GenerationInfoList generationInfoList;
      if (contentServer->getGenerationInfoListByProducerId(
              0, producerInfo.mProducerId, generationInfoList) != 0)
        return;

      const auto len = generationInfoList.getLength();
      hasGenerations = (hasGenerations || len > 0);

      for (unsigned int i = 0; i < len; ++i)
      {
        const T::GenerationInfo* gInfo = generationInfoList.getGenerationInfoByIndex(i);
        if (gInfo == nullptr || gInfo->mStatus != T::GenerationInfo::Status::Ready)
          continue;
        if (toTimeStamp(gInfo->mAnalysisTime) == *origintime)
          return;
      }
    }

    if (!hasGenerations)
      return;  // no advertised generations: static-layer escape hatch

    throw Fmi::Exception(BCP, "Invalid reference time requested!")
        .addParameter(WMS_EXCEPTION_CODE, WMS_INVALID_DIMENSION_VALUE)
        .addParameter("Requested reference time", Fmi::to_iso_string(*origintime))
        .addParameter("Producer", producer)
        .disableLogging();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Origin time validation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Test if the projection resolution is in the allowed range
 */
// ----------------------------------------------------------------------

bool Layer::validResolution() const
{
  try
  {
    if (!minresolution && !maxresolution)
      return true;

    // A rectangular bounding box gets its resolution when the box is established
    if (!projection.resolution && (projection.xsize || projection.ysize))
      projection.getBox();

    if (!projection.resolution)
      throw Fmi::Exception(
          BCP,
          "Projection resolution has not been specified, cannot use min/maxresolution settings");

    // Valid if minresolution <= resolution < maxresolution
    if (minresolution && *projection.resolution < *minresolution)
      return false;

    if (maxresolution && *projection.resolution >= *maxresolution)
      return false;

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void Layer::setProjection(const Projection& proj)
{
  try
  {
    projection = proj;
    layers.setProjection(proj);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Test if the set format is allowed for the layer
 *
 * The disabled setting is checked first.
 */
// ----------------------------------------------------------------------

bool Layer::validType(const std::string& theType) const
{
  try
  {
    if (!enable.empty() && !disable.empty())
      throw Fmi::Exception(BCP,
                           "Setting disable and enable image formats simultaneously is an error");

    if (!disable.empty())
      return disable.find(theType) == disable.end();

    if (!enable.empty())
      return enable.find(theType) != enable.end();

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate a clipping rectangle for the current layer.
 */
// ----------------------------------------------------------------------

void Layer::addClipRect(CTPP::CDT& theCdt,
                        CTPP::CDT& theGlobals,
                        const Fmi::Box& theBox,
                        const State& theState)
{
  if (!clip)
    return;

  if (!attributes.value("clip-path").empty())
    return;

  auto id = theState.generateUniqueId();
  attributes.add("clip-path", "url(#" + id + ')');

  CTPP::CDT clip_cdt(CTPP::CDT::HASH_VAL);
  clip_cdt["start"] = "<clipPath";
  clip_cdt["end"] = "</clipPath>";

  Attributes clip_attributes;
  clip_attributes.add("id", id);
  theState.addAttributes(theGlobals, clip_cdt, clip_attributes);

  clip_cdt["cdata"] = R"(<rect x="0" y="0" width=")" + Fmi::to_string(theBox.width()) +
                      R"(" height=")" + Fmi::to_string(theBox.height()) + R"("/>)";

  theCdt.PushBack(clip_cdt);
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate bounding box for clipping paths
 */
// ----------------------------------------------------------------------

Fmi::Box Layer::getClipBox(const Fmi::Box& theBox) const
{
  if (xmargin == 0 && ymargin == 0)
    return theBox;

  auto w = theBox.width();
  auto h = theBox.height();

  auto xmin = theBox.xmin();
  auto xmax = theBox.xmax();
  auto ymin = theBox.ymin();
  auto ymax = theBox.ymax();

  auto dx = (xmax - xmin) * xmargin / w;
  auto dy = (ymax - ymin) * ymargin / h;

  return Fmi::Box{xmin - dx, ymin - dy, xmax + dx, ymax + dy, w, h};
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate bounding box for fetching latlon based data
 *
 * 1. Expand current box by the margins
 * 2. Sample the box boundaries
 * 3. Project the sampled coordinates to WGS84
 * 4. Establish the WGS84 bounding box from the projected coordinates
 */
// ----------------------------------------------------------------------

std::map<std::string, double> Layer::getClipBoundingBox(const Fmi::Box& theBox,
                                                        const Fmi::SpatialReference& theCRS) const
{
  const auto clipbox = getClipBox(theBox);

  auto hash = clipbox.hashValue();
  Fmi::hash_combine(hash, theCRS.hashValue());

  const auto& obj = g_bbox_cache.find(hash);
  if (obj)
    return *obj;

  Fmi::CoordinateTransformation transformation(theCRS, "WGS84");

  const std::size_t npixels = 5;
  const std::size_t minsamples = 2;
  const std::size_t w = theBox.width() + 2U * xmargin;
  const std::size_t h = theBox.height() + 2U * ymargin;

  std::size_t wsamples = minsamples;
  std::size_t hsamples = minsamples;

  if (!theCRS.isGeographic())
  {
    wsamples = std::max(wsamples, w / npixels);
    hsamples = std::max(hsamples, h / npixels);
  }

  std::vector<double> x;
  std::vector<double> y;
  x.reserve(wsamples * hsamples);
  y.reserve(wsamples * hsamples);

  const double dx = (clipbox.xmax() - clipbox.xmin()) / (wsamples - 1);
  const double dy = (clipbox.ymax() - clipbox.ymin()) / (hsamples - 1);
  const double x0 = clipbox.xmin();
  const double y0 = clipbox.ymin();

  for (auto i = 0UL; i < wsamples; i++)
  {
    auto px = x0 + i * dx;
    for (auto j = 0UL; j < hsamples; j++)
    {
      x.push_back(px);
      y.push_back(y0 + j * dy);
    }
  }

  if (!theCRS.isGeographic())
    if (!transformation.transform(x, y))
      return {};

  double minlon = 0;
  double maxlon = 0;
  double minlat = 0;
  double maxlat = 0;

  const bool lon_missing = !valid_range(x, minlon, maxlon);
  const bool lat_missing = !valid_range(y, minlat, maxlat);

  if (lon_missing || lat_missing)
    return {};

  if (minlat < -89)
    minlat = -90;
  if (maxlat > 89)
    maxlat = 90;

  std::map<std::string, double> ret;
  ret["minx"] = minlon;
  ret["maxx"] = maxlon;
  ret["miny"] = minlat;
  ret["maxy"] = maxlat;

  g_bbox_cache.insert(hash, ret);

  return ret;
}

// ----------------------------------------------------------------------
/*!
 * \brief Convert a pixel coordinate to WGS84 lon/lat.
 *
 * Reads x and y from theInfo, applies the inverse box transform, then
 * the CRS-to-WGS84 coordinate transformation.  Returns nullopt if the
 * transformation fails.
 */
// ----------------------------------------------------------------------

std::optional<std::pair<double, double>> Layer::pixel_to_lonlat(
    const CTPP::CDT& theInfo, const Fmi::Box& box, const Fmi::SpatialReference& crs) const
{
  Fmi::CoordinateTransformation transformation(crs, "WGS84");
  double lon = theInfo["x"].GetFloat();
  double lat = theInfo["y"].GetFloat();
  box.itransform(lon, lat);
  if (!transformation.transform(lon, lat))
    return std::nullopt;
  return std::make_pair(lon, lat);
}

// ----------------------------------------------------------------------
/*!
 * \brief Fill station metadata into theInfo["features"].
 *
 * Adds Fmisid, URL and StationName (if the station can be looked up).
 */
// ----------------------------------------------------------------------

std::string Layer::json_string(const std::string& theValue)
{
  std::string ret = "\"";
  for (const char c : theValue)
  {
    switch (c)
    {
      case '"':
        ret += "\\\"";
        break;
      case '\\':
        ret += "\\\\";
        break;
      case '\n':
        ret += "\\n";
        break;
      case '\r':
        ret += "\\r";
        break;
      case '\t':
        ret += "\\t";
        break;
      default:
        if (static_cast<unsigned char>(c) < 0x20)
          ret += fmt::format("\\u{:04x}", static_cast<unsigned char>(c));
        else
          ret += c;
    }
  }
  ret += '"';
  return ret;
}

void Layer::enrich_with_station_info(CTPP::CDT& theInfo, const State& theState, int fmisid) const
{
  theInfo["features"]["Fmisid"] = fmisid;
  theInfo["features"]["URL"] =
      json_string("https://hav.fmi.fi/hav/asema/?fmisid=" + std::to_string(fmisid));

  Engine::Observation::Settings settings;
  settings.maxdistance = maxdistance_km * 1000;
  settings.taggedFMISIDs.emplace_back("tag", fmisid);

  Spine::Stations stations;
  theState.getObsEngine().getStations(stations, settings);
  if (!stations.empty() && stations.front().fmisid == fmisid)
    theInfo["features"]["StationName"] = json_string(stations.front().formal_name_fi);
}

// ----------------------------------------------------------------------
/*!
 * \brief Build a single-station Positions object for a given coordinate.
 */
// ----------------------------------------------------------------------

Positions Layer::make_single_station_positions(double lon, double lat)
{
  Station station;
  station.longitude = lon;
  station.latitude = lat;

  Positions positions;
  positions.layout = Positions::Layout::Station;
  positions.stations.stations.emplace_back(station);
  return positions;
}

// ----------------------------------------------------------------------
/*!
 * \brief Extract information on used parameters (base: none)
 */
// ----------------------------------------------------------------------

void Layer::addGridParameterInfo(ParameterInfos& infos, const State& theState) const
{
  // By default a layer uses no parameters
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate warnings if needed
 */
// ----------------------------------------------------------------------

void Layer::check_warnings(Warnings& warnings) const
{
  try
  {
    if (!qid.empty())
      ++warnings.qid_counts[qid];
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Default GeoTiff generation — layers that do not support GeoTiff
 *        output return an empty string.
 */
// ----------------------------------------------------------------------

std::string Layer::generateGeoTiff(State& /*theState*/)
{
  return {};
}

std::string Layer::generateDataTile(State& /*theState*/)
{
  return {};
}

void Layer::addMVTLayer(MVTTileBuilder& builder, State& theState)
{
  // Default: recurse into child layers (handles group/tag wrapper layers).
  for (const auto& child : layers.layers)
    child->addMVTLayer(builder, theState);
}

std::optional<std::string> Layer::getRawMVTBytes(const State& /*theState*/) const
{
  return std::nullopt;
}

// ----------------------------------------------------------------------
/*!
 * \brief Look up text label for a numeric value using the legend_url_layer conversions
 */
// ----------------------------------------------------------------------

std::string Layer::getLegendLabelText(double theValue, const State& theState) const
{
  try
  {
    if (!legend_url_layer)
      return {};

    // Parse customer and product path from legend_url_layer.
    // Format: "customer:path:to:product" (all colons after the first become slashes).
    std::string customer;
    std::string product_path;
    const auto colon_pos = legend_url_layer->find(':');
    if (colon_pos != std::string::npos)
    {
      customer = legend_url_layer->substr(0, colon_pos);
      product_path = legend_url_layer->substr(colon_pos + 1);
      std::replace(product_path.begin(), product_path.end(), ':', '/');
    }
    else
    {
      customer = theState.getCustomer();
      product_path = *legend_url_layer;
    }

    // Construct the path to the legend product JSON file
    const auto& config = theState.getConfig();
    const std::string legend_path = config.rootDirectory(theState.useWms()) + "/customers/" +
                                    customer + "/products/" + product_path + ".json";

    // Read the file
    std::ifstream file(legend_path);
    if (!file.is_open())
      return {};

    const std::string json_text((std::istreambuf_iterator<char>(file)),
                                std::istreambuf_iterator<char>());

    // Parse JSON (allow C-style comments since product files use them)
    Json::Value root;
    Json::CharReaderBuilder builder;
    builder["allowComments"] = true;
    std::string errors;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
    if (!reader->parse(json_text.c_str(), json_text.c_str() + json_text.size(), &root, &errors))
      return {};

    // Walk views[*].layers[*] looking for a legend layer with labels.conversions
    Json::Value nulljson;
    const auto& views = root.get("views", nulljson);
    if (views.isNull() || !views.isArray())
      return {};

    for (const auto& view : views)
    {
      const auto& layers_json = view.get("layers", nulljson);
      if (layers_json.isNull() || !layers_json.isArray())
        continue;

      for (const auto& layer_json : layers_json)
      {
        const auto text = legend_layer_label(layer_json, theValue, language, config);
        if (!text.empty())
          return text;
      }
    }

    return {};
  }
  catch (...)
  {
    // Legend lookup is supplementary — do not propagate errors
    return {};
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get data value for the given pixel (dispatch)
 */
// ----------------------------------------------------------------------

void Layer::getFeatureValue(CTPP::CDT& theInfo, const State& theState)
{
  try
  {
    if (theState.isObservation(paraminfo.producer))
      getObservationValue(theInfo, theState);
    else if (paraminfo.source == std::string("grid"))
      getGridValue(theInfo, theState);
    else
      getQuerydataValue(theInfo, theState);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo for querydata
 */
// ----------------------------------------------------------------------

void Layer::getQuerydataValue(CTPP::CDT& theInfo, const State& theState)
{
  try
  {
    auto q = getModel(theState);
    if (!q || !q->isGrid())
      return;

    auto param_funcs = TS::ParameterFactory::instance().parseNameAndFunctions(paraminfo.parameter);

    auto valid_time = getValidTime();

    if (!q->firstLevel())
      return;
    if (paraminfo.level && !q->selectLevel(*paraminfo.level))
      return;

    projection.update(q);
    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();

    auto lonlat = pixel_to_lonlat(theInfo, box, crs);
    if (!lonlat)
      return;
    auto [lon, lat] = *lonlat;

    std::shared_ptr<Fmi::TimeFormatter> timeformatter(Fmi::TimeFormatter::create("iso"));
    Fmi::LocalDateTime localdatetime(valid_time, Fmi::TimeZonePtr::utc);
    const auto& mylocale = std::locale::classic();
    NFmiPoint dummy;

    Spine::Location loc(lon, lat);
    Engine::Querydata::ParameterOptions options(param_funcs.parameter,
                                                "",
                                                loc,
                                                "",
                                                "",
                                                *timeformatter,
                                                "",
                                                "",
                                                mylocale,
                                                "",
                                                false,
                                                0,
                                                dummy);

    TS::Value result =
        AggregationUtility::get_qengine_value(q, options, localdatetime, param_funcs);

    double value = std::numeric_limits<double>::quiet_NaN();
    if (const double* tmp = std::get_if<double>(&result))
      value = *tmp;
    else if (const int* ptr = std::get_if<int>(&result))
      value = *ptr;

    value = multiplier.value_or(1.0) * value + offset.value_or(0.0);

    theInfo["features"][paraminfo.parameter] = value;
    const auto label = getLegendLabelText(value, theState);
    if (!label.empty())
      theInfo["features"][paraminfo.parameter + "_label"] = json_string(label);
    theInfo["time"] = Fmi::to_iso_string(valid_time);
    theInfo["longitude"] = std::round(lon * 1e5) / 1e5;
    theInfo["latitude"] = std::round(lat * 1e5) / 1e5;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo for grid engine
 */
// ----------------------------------------------------------------------

void Layer::getGridValue(CTPP::CDT& theInfo, const State& theState)
{
  try
  {
    const auto* gridEngine = theState.getGridEngine();
    if (!gridEngine || !gridEngine->isEnabled())
      return;

    std::shared_ptr<QueryServer::Query> originalGridQuery(new QueryServer::Query());
    QueryServer::QueryConfigurator queryConfigurator;
    T::AttributeList attributeList;

    std::string producerName = gridEngine->getProducerName(*paraminfo.producer);

    auto valid_time = getValidTime();

    std::string wkt = *projection.crs;
    if (strstr(wkt.c_str(), "+proj") != wkt.c_str())
      wkt = projection.getCRS().WKT();

    const auto& box = projection.getBox();

    auto bl = projection.bottomLeftLatLon();
    auto tr = projection.topRightLatLon();
    originalGridQuery->mAttributeList.addAttribute(
        "grid.llbox", fmt::format("{},{},{},{}", bl.X(), bl.Y(), tr.X(), tr.Y()));
    originalGridQuery->mAttributeList.addAttribute(
        "grid.bbox", fmt::format("{},{},{},{}", box.xmin(), box.ymin(), box.xmax(), box.ymax()));

    std::string pName = paraminfo.parameter;
    auto pos = pName.find(".raw");
    if (pos != std::string::npos)
    {
      attributeList.addAttribute("grid.areaInterpolationMethod",
                                 Fmi::to_string(T::AreaInterpolationMethod::Nearest));
      pName.erase(pos, 4);
    }

    std::string param = gridEngine->getParameterString(producerName, pName);
    attributeList.addAttribute("param", param);

    if (!projection.projectionParameter)
      projection.projectionParameter = param;

    if (param == pName && originalGridQuery->mProducerNameList.empty())
    {
      gridEngine->getProducerNameList(producerName, originalGridQuery->mProducerNameList);
      if (originalGridQuery->mProducerNameList.empty())
        originalGridQuery->mProducerNameList.push_back(producerName);
    }

    std::string forecastTime = Fmi::to_iso_string(valid_time);
    attributeList.addAttribute("startTime", forecastTime);
    attributeList.addAttribute("endTime", forecastTime);
    attributeList.addAttribute("timelist", forecastTime);
    attributeList.addAttribute("timezone", "UTC");

    if (origintime)
    {
      validateGridOrigintime(theState);
      attributeList.addAttribute("analysisTime", Fmi::to_iso_string(*origintime));
    }

    queryConfigurator.configure(*originalGridQuery, attributeList);

    originalGridQuery->mFlags |= QueryServer::Query::Flags::GeometryHitNotRequired;
    if (origintime)
      originalGridQuery->mFlags |= QueryServer::Query::Flags::AnalysisTimeMatchRequired;

    auto crs = projection.getCRS();

    auto lonlat = pixel_to_lonlat(theInfo, box, crs);
    if (!lonlat)
      return;
    auto [lon, lat] = *lonlat;

    T::Coordinate_vec coordinates;
    coordinates.emplace_back(lon, lat);
    originalGridQuery->mAreaCoordinates.push_back(coordinates);

    for (auto& param : originalGridQuery->mQueryParameterList)
    {
      param.mLocationType = QueryServer::QueryParameter::LocationType::Point;
      param.mType = QueryServer::QueryParameter::Type::PointValues;

      set_query_parameter_selections(param, paraminfo);
    }

    originalGridQuery->mSearchType = QueryServer::Query::SearchType::TimeSteps;
    originalGridQuery->mAttributeList.addAttribute("grid.crs", wkt);

    add_grid_size_attributes(*originalGridQuery, projection);

    std::shared_ptr<QueryServer::Query> query = gridEngine->executeQuery(originalGridQuery);

    update_projection_size(projection, *query);

    if (!projection.xsize && !projection.ysize)
      throw Fmi::Exception(BCP, "The projection size is unknown!");

    Positions::Point point(theInfo["x"].GetFloat(), theInfo["y"].GetFloat(), {lon, lat});

    auto pointvalues =
        read_gridForecasts(point, gridEngine, *originalGridQuery, valid_time, theState);

    if (pointvalues.empty())
      return;

    double value = pointvalues.front()[0];
    if (value == kFloatMissing)
      value = std::numeric_limits<double>::quiet_NaN();
    value = multiplier.value_or(1.0) * value + offset.value_or(0.0);

    theInfo["time"] = Fmi::to_iso_string(valid_time);
    theInfo["features"][paraminfo.parameter] = value;
    const auto label = getLegendLabelText(value, theState);
    if (!label.empty())
      theInfo["features"][paraminfo.parameter + "_label"] = json_string(label);
    theInfo["longitude"] = std::round(lon * 1e5) / 1e5;
    theInfo["latitude"] = std::round(lat * 1e5) / 1e5;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo for observations
 */
// ----------------------------------------------------------------------

void Layer::getObservationValue(CTPP::CDT& theInfo, const State& theState)
{
  try
  {
    auto valid_time = getValidTime();
    auto valid_time_period = getValidTimePeriod();

    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();

    auto lonlat = pixel_to_lonlat(theInfo, box, crs);
    if (!lonlat)
      return;
    auto [lon, lat] = *lonlat;

    auto positions = make_single_station_positions(lon, lat);

    auto pointvalues = ObservationReader::read(theState,
                                               {paraminfo.parameter, "fmisid"},
                                               *this,
                                               positions,
                                               maxdistance_km,
                                               crs,
                                               box,
                                               valid_time,
                                               valid_time_period);

    if (pointvalues.empty())
      return;

    const auto& values = pointvalues.front();

    double value = values[0];
    if (value == kFloatMissing)
      value = std::numeric_limits<double>::quiet_NaN();
    value = multiplier.value_or(1.0) * value + offset.value_or(0.0);

    int fmisid = values[1];

    theInfo["time"] = Fmi::to_iso_string(valid_time);
    theInfo["longitude"] = std::round(lon * 1e5) / 1e5;
    theInfo["latitude"] = std::round(lat * 1e5) / 1e5;
    theInfo["features"][paraminfo.parameter] = value;

    enrich_with_station_info(theInfo, theState, fmisid);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the hash for the layer
 */
// ----------------------------------------------------------------------

std::size_t Layer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Properties::hash_value(theState);
    Fmi::hash_combine(hash, Fmi::hash_value(qid));
    Fmi::hash_combine(hash, Fmi::hash_value(minresolution));
    Fmi::hash_combine(hash, Fmi::hash_value(maxresolution));
    Fmi::hash_combine(hash, Fmi::hash_value(enable));
    Fmi::hash_combine(hash, Fmi::hash_value(disable));
    Fmi::hash_combine(hash, Fmi::hash_value(maxdistance_km));
    Fmi::hash_combine(hash, Fmi::hash_value(unit_conversion));
    Fmi::hash_combine(hash, Fmi::hash_value(multiplier));
    Fmi::hash_combine(hash, Fmi::hash_value(offset));
    Fmi::hash_combine(hash, Dali::hash_css(css, theState));
    Fmi::hash_combine(hash, Dali::hash_value(attributes, theState));
    Fmi::hash_combine(hash, Dali::hash_value(layers, theState));
    Fmi::hash_combine(hash, Fmi::hash_value(visible));
    if (condition)
      Fmi::hash_combine(hash, Press::conditionHash(condition, *this, theState));
    // The new keys only when set
    if (!animation_enabled)
      Fmi::hash_combine(hash, Fmi::hash_value(std::string("animation disabled")));
    if (!animation_effects.effects.empty())
      Fmi::hash_combine(hash, animation_effects.hash_value());
    if (native_grid)
      Fmi::hash_combine(
          hash, Fmi::hash_value(std::string(*native_grid ? "native grid" : "interpolated")));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool Layer::isFlashOrMobileProducer(const std::string& producer)
{
  return (producer == "flash" || producer == "roadcloud" || producer == "netatmo");
}

bool Layer::isAnimationStepVisible(const State& theState) const
{
  try
  {
    return !theState.animation_enabled || !animation_effects.hides(theState.animation_loopstep);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
