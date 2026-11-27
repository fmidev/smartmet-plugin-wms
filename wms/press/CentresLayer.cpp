#include "press/CentresLayer.h"
#include "Config.h"
#include "JsonTools.h"
#include "LonLatToXYTransformation.h"
#include "State.h"
#include "press/LocalExtrema.h"
#include "press/Settings.h"
#include "press/TableJson.h"
#include <ctpp2/CDT.hpp>
#include <engines/geonames/Engine.h>
#include <gis/Box.h>
#include <gis/DEM.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <newbase/NFmiFastQueryInfo.h>
#include <newbase/NFmiMetTime.h>
#include <spine/Convenience.h>
#include <timeseries/ParameterFactory.h>
#include <atomic>
#include <future>
#include <iostream>
#include <list>
#include <map>
#include <mutex>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
namespace
{
const char* layer_name = "Centres layer";

std::string optionalString(const Json::Value& theJson, const char* theName)
{
  const auto& json = theJson[theName];
  if (json.isNull())
    return "";
  if (!json.isString())
    throw Fmi::Exception(BCP, std::string("Centres layer: '") + theName + "' must be a string");
  return json.asString();
}

// "high" or "low": a letter ('text') or a symbol, with a class
CentresLayer::Mark parseMark(Json::Value& theJson, const char* theName, const Config& theConfig)
{
  CentresLayer::Mark mark;
  if (theJson.isNull())
    return mark;

  const std::string name = theName;
  if (!theJson.isObject())
    throw Fmi::Exception(BCP, "Centres layer: '" + name + "' must be a JSON object");
  TableJson::checkKeys(theJson, {"text", "symbol", "scale", "class"}, name);

  const bool has_text = theJson.isMember("text");
  const bool has_symbol = theJson.isMember("symbol");
  if (has_text == has_symbol)
    throw Fmi::Exception(BCP,
                         "Centres layer: '" + name + "' needs exactly one of 'text', 'symbol'");

  mark.used = true;
  mark.css_class = optionalString(theJson, "class");
  if (has_text)
  {
    mark.text = optionalString(theJson, "text");
    if (!theJson["text"].isString())
      throw Fmi::Exception(BCP, "Centres layer: '" + name + ".text' must be a string");
  }
  else
  {
    if (!theJson["symbol"].isString() || theJson["symbol"].asString().empty())
      throw Fmi::Exception(BCP, "Centres layer: '" + name + ".symbol' must be a non-empty string");
    mark.symbol.type = "symbol";
    mark.symbol.css_class = mark.css_class;
    Json::Value sel(Json::objectValue);
    sel["symbol"] = theJson["symbol"];
    AttributeSelection selection;
    selection.init(sel, theConfig);
    mark.symbol.symbols.push_back(selection);
    if (theJson.isMember("scale"))
    {
      if (!theJson["scale"].isNumeric())
        throw Fmi::Exception(BCP, "Centres layer: '" + name + ".scale' must be a number");
      mark.symbol.scale = theJson["scale"].asDouble();
    }
  }
  return mark;
}

void addMark(CTPP::CDT& theGlobals,
             CTPP::CDT& theGroup,
             State& theState,
             const CentresLayer::Mark& theMark,
             const NumberFormat& theFormat,
             const CellContext& theContext,
             double theX,
             double theY,
             float theValue)
{
  if (theMark.text)
    theGroup["tags"].PushBack(text(theX, theY, theMark.css_class, *theMark.text));
  else
  {
    CellData data;
    data.value = theValue;
    addCell(
        theGlobals, theGroup, theState, theMark.symbol, theFormat, theContext, theX, theY, data);
  }
}

void hashMark(std::size_t& theHash, const CentresLayer::Mark& theMark, const State& theState)
{
  Fmi::hash_combine(theHash, Fmi::hash_value(theMark.used));
  Fmi::hash_combine(theHash, Fmi::hash_value(theMark.text));
  Fmi::hash_combine(theHash, Fmi::hash_value(theMark.css_class));
  if (theMark.used && !theMark.text)
    hash_combine_cells(theHash, {theMark.symbol}, theState);
}

// ----------------------------------------------------------------------
// Method "persistence": settings, the querydata access and the analysis cache
// ----------------------------------------------------------------------

const std::vector<std::string> persistence_keys = {"interval",
                                                   "min_depth",
                                                   "keep_depth",
                                                   "coarse",
                                                   "sampling",
                                                   "slack",
                                                   "hold",
                                                   "terrain",
                                                   "speed",
                                                   "cluster",
                                                   "merge",
                                                   "min_life",
                                                   "plateau",
                                                   "seed",
                                                   "smooth"};

double numberSetting(Json::Value& theJson,
                     const char* theName,
                     double theDefault,
                     double theMin,
                     bool theStrict = false)
{
  auto json = JsonTools::remove(theJson, theName);
  if (json.isNull())
    return theDefault;
  if (!json.isNumeric() || (theStrict ? json.asDouble() <= theMin : json.asDouble() < theMin))
    throw Fmi::Exception(BCP,
                         std::string("Centres layer: '") + theName + "' must be a number " +
                             (theStrict ? "greater than " : "at least ") + Fmi::to_string(theMin));
  return json.asDouble();
}

int intSetting(Json::Value& theJson, const char* theName, int theDefault, int theMin)
{
  auto json = JsonTools::remove(theJson, theName);
  if (json.isNull())
    return theDefault;
  if (!json.isIntegral() || json.asInt() < theMin)
    throw Fmi::Exception(BCP,
                         std::string("Centres layer: '") + theName +
                             "' must be an integer at least " + std::to_string(theMin));
  return json.asInt();
}

PersistenceSettings parsePersistence(Json::Value& theJson)
{
  PersistenceSettings p;
  p.interval = numberSetting(theJson, "interval", p.interval, 0, true);
  p.min_depth = numberSetting(theJson, "min_depth", p.min_depth, 0);
  auto json = JsonTools::remove(theJson, "keep_depth");
  if (!json.isNull())
  {
    if (!json.isNumeric() || json.asDouble() < 0 || json.asDouble() > p.min_depth)
      throw Fmi::Exception(BCP, "Centres layer: 'keep_depth' must be a number from 0 to min_depth");
    p.keep_depth = json.asDouble();
  }
  p.coarse = intSetting(theJson, "coarse", p.coarse, 1);
  json = JsonTools::remove(theJson, "sampling");
  if (!json.isNull())
  {
    if (!json.isString() || (json.asString() != "sample" && json.asString() != "minmax"))
      throw Fmi::Exception(BCP, "Centres layer: 'sampling' must be \"sample\" or \"minmax\"");
    p.minmax = (json.asString() == "minmax");
  }
  p.slack = numberSetting(theJson, "slack", p.slack, 0);
  p.hold = intSetting(theJson, "hold", p.hold, 0);
  json = JsonTools::remove(theJson, "terrain");
  if (!json.isNull())
  {
    if (json.isBool() && !json.asBool())
      p.max_height.reset();
    else if (json.isObject())
    {
      TableJson::checkKeys(json, {"max_height"}, "terrain");
      p.max_height = numberSetting(json, "max_height", *p.max_height, 0);
    }
    else
      throw Fmi::Exception(BCP, "Centres layer: 'terrain' must be false or a JSON object");
  }
  p.speed = numberSetting(theJson, "speed", p.speed, 0, true);
  p.cluster = numberSetting(theJson, "cluster", p.cluster, 0);
  p.merge = numberSetting(theJson, "merge", p.merge, 0);
  p.min_life = numberSetting(theJson, "min_life", p.min_life, 0);
  p.plateau = numberSetting(theJson, "plateau", p.plateau, 0);
  p.seed = numberSetting(theJson, "seed", p.seed, 0);
  p.smooth = intSetting(theJson, "smooth", p.smooth, 0);
  return p;
}

// One parameter and level of gridded querydata, read lazily
class QueryDataCentres : public CentresData
{
 public:
  explicit QueryDataCentres(const NFmiFastQueryInfo& theInfo)
      : info(theInfo),
        nx(static_cast<int>(theInfo.GridXNumber())),
        ny(static_cast<int>(theInfo.GridYNumber()))
  {
    param_index = info.ParamIndex();
    level_index = info.LevelIndex();
    subparam = info.IsSubParamUsed();
    info.ResetTime();
    std::optional<NFmiMetTime> first;
    while (info.NextTime())
    {
      const NFmiMetTime& t = info.ValidTime();
      if (!first)
        first = t;
      hrs.push_back(t.DifferenceInMinutes(*first) / 60.0);
    }
  }

  int width() const override { return nx; }
  int height() const override { return ny; }
  int times() const override { return static_cast<int>(hrs.size()); }
  double hours(int theTime) const override { return hrs[theTime]; }

  float value(int theTime, int theI, int theJ) const override
  {
    const auto loc = static_cast<unsigned long>(theJ) * nx + theI;
    float v = kFloatMissing;
    if (!subparam)
      v = info.IndexFloatValue(
          info.Index(param_index, loc, level_index, static_cast<unsigned long>(theTime)));
    else
    {
      info.TimeIndex(static_cast<unsigned long>(theTime));
      info.LocationIndex(loc);
      v = info.FloatValue();
    }
    return (v == kFloatMissing ? std::numeric_limits<float>::quiet_NaN() : v);
  }

  void lonlat(int theI, int theJ, double& theLon, double& theLat) const override
  {
    const auto p = info.LatLon(static_cast<unsigned long>(theJ) * nx + theI);
    theLon = p.X();
    theLat = p.Y();
  }

 private:
  mutable NFmiFastQueryInfo info;
  int nx;
  int ny;
  unsigned long param_index = 0;
  unsigned long level_index = 0;
  bool subparam = false;
  std::vector<double> hrs;
};

// One analysis per data set, parameter, level and settings, computed by the first request that
// needs it (others wait for it) and kept in a bounded LRU cache
class AnalysisCache
{
 public:
  using Result = std::shared_ptr<const CentresAnalysis>;

  Result get(const std::string& theKey, const std::function<CentresAnalysis()>& theCompute)
  {
    std::promise<Result> promise;
    std::shared_future<Result> future;
    bool compute = false;
    {
      std::lock_guard<std::mutex> lock(mutex);
      auto it = entries.find(theKey);
      if (it != entries.end())
      {
        lru.splice(lru.begin(), lru, it->second.second);
        future = it->second.first;
      }
      else
      {
        future = promise.get_future().share();
        lru.push_front(theKey);
        entries.emplace(theKey, std::make_pair(future, lru.begin()));
        while (entries.size() > max_size)
        {
          entries.erase(lru.back());
          lru.pop_back();
        }
        compute = true;
      }
    }
    if (!compute)
      return future.get();

    try
    {
      promise.set_value(std::make_shared<const CentresAnalysis>(theCompute()));
    }
    catch (...)
    {
      promise.set_exception(std::current_exception());
      std::lock_guard<std::mutex> lock(mutex);
      auto it = entries.find(theKey);
      if (it != entries.end())
      {
        lru.erase(it->second.second);
        entries.erase(it);
      }
    }
    return future.get();
  }

 private:
  std::mutex mutex;
  std::size_t max_size = 32;
  std::list<std::string> lru;
  std::map<std::string, std::pair<std::shared_future<Result>, std::list<std::string>::iterator>>
      entries;
};

AnalysisCache analysis_cache;
std::atomic<bool> no_dem_logged{false};

std::shared_ptr<const CentresAnalysis> persistenceAnalysis(const Engine::Querydata::Q& theQ,
                                                           const NFmiFastQueryInfo& theInfo,
                                                           const PersistenceSettings& theSettings,
                                                           const State& theState)
{
  std::shared_ptr<Fmi::DEM> dem;
  if (theSettings.max_height)
  {
    dem = theState.getGeoEngine().dem();
    if (!dem && !no_dem_logged.exchange(true))
      std::cerr << Spine::log_time_str()
                << " Warning: press centres: no DEM configured in the geonames engine, the "
                   "terrain mask of method persistence is not applied\n";
  }

  // The data set: the querydata hash (its files), modification and origin times
  std::string key = std::to_string(theQ->hashValue());
  key += '|' + Fmi::to_iso_string(theQ->modificationTime());
  key += '|' + Fmi::to_iso_string(theQ->originTime().PosixTime());
  key += '|' + std::to_string(theInfo.Param().GetParamIdent());
  key += '|' + std::to_string(theInfo.Level()->LevelType()) + ':' +
         Fmi::to_string(theInfo.Level()->LevelValue());
  key += '|' + std::to_string(theSettings.hash_value());
  key += (dem ? "|dem" : "|nodem");

  return analysis_cache.get(key,
                            [&]()
                            {
                              QueryDataCentres data(theInfo);
                              HeightFunction height;
                              if (dem)
                                height = [dem](double lon, double lat)
                                { return dem->elevation(lon, lat, 10.0); };
                              return analysePressureCentres(data, theSettings, height);
                            });
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void CentresLayer::init(Json::Value& theJson,
                        const State& theState,
                        const Config& theConfig,
                        const Properties& theProperties)
{
  try
  {
    requireEnabled(theConfig, "centres");

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Centres-layer JSON is not a JSON object");

    Layer::init(theJson, theState, theConfig, theProperties);

    type = "centres";

    if (paraminfo.parameter.empty())
      throw Fmi::Exception(BCP, "Centres layer: 'parameter' is required");
    param = static_cast<FmiParameterName>(
        TS::ParameterFactory::instance().parse(paraminfo.parameter).number());

    auto json = JsonTools::remove(theJson, "method");
    if (!json.isNull())
    {
      if (!json.isString() || (json.asString() != "window" && json.asString() != "persistence"))
        throw Fmi::Exception(BCP, "Centres layer: 'method' must be \"window\" or \"persistence\"");
      method = (json.asString() == "persistence" ? Method::Persistence : Method::Window);
    }
    if (method == Method::Persistence)
    {
      for (const char* name : {"radius", "min_prominence"})
        if (theJson.isMember(name))
          throw Fmi::Exception(BCP,
                               std::string("Centres layer: '") + name +
                                   "' is a setting of method \"window\", not \"persistence\"");
      persistence = parsePersistence(theJson);
    }
    else
      for (const auto& name : persistence_keys)
        if (theJson.isMember(name))
          throw Fmi::Exception(BCP,
                               "Centres layer: '" + name +
                                   "' is a setting of method \"persistence\", not \"window\"");

    json = JsonTools::remove(theJson, "radius");
    if (!json.isNull())
    {
      if (!json.isIntegral() || json.asInt() < 1)
        throw Fmi::Exception(BCP, "Centres layer: 'radius' must be a positive integer");
      radius = json.asInt();
    }

    json = JsonTools::remove(theJson, "min_prominence");
    if (!json.isNull())
    {
      if (!json.isNumeric() || json.asDouble() < 0)
        throw Fmi::Exception(BCP, "Centres layer: 'min_prominence' must be a non-negative number");
      min_prominence = json.asDouble();
    }

    at = TableJson::parseAt(JsonTools::remove(theJson, "at"), layer_name);
    if (at.localtime == LocalTimeMode::Station)
      throw Fmi::Exception(BCP, "Centres layer: localtime 'station' is not supported");

    json = JsonTools::remove(theJson, "high");
    high = parseMark(json, "high", theConfig);
    json = JsonTools::remove(theJson, "low");
    low = parseMark(json, "low", theConfig);
    if (!high.used && !low.used)
      throw Fmi::Exception(BCP, "Centres layer: 'high' or 'low' is required");

    json = JsonTools::remove(theJson, "value");
    if (!json.isNull())
    {
      if (!json.isObject())
        throw Fmi::Exception(BCP, "Centres layer: 'value' must be a JSON object");
      TableJson::checkKeys(json, {"format", "dx", "dy", "class"}, "value");
      value.used = true;
      value.format_json = json["format"];
      value.format.init(value.format_json, nullptr);
      value.dx = TableJson::getDouble(json, "dx", 0);
      value.dy = TableJson::getDouble(json, "dy", 0);
      value.css_class = optionalString(json, "class");
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void CentresLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    auto q = getModel(theState);
    if (!q)
      throw Fmi::Exception(BCP, "Centres layer: no querydata for the producer")
          .addParameter("producer", paraminfo.producer ? *paraminfo.producer : "");

    // No cells: the context only gives the language, time zone and product day
    const auto ctx = makeCellContext(*this, theState, q, layer_name, at.localtime, {}, {});

    if (!q->firstLevel())
      throw Fmi::Exception(BCP, "Centres layer: unable to set the first level in querydata");
    auto info = q->info();
    if (!info->IsGrid())
      throw Fmi::Exception(BCP, "Centres layer: the data is not gridded")
          .addParameter("producer", paraminfo.producer ? *paraminfo.producer : "");
    if (!info->Param(param))
      throw Fmi::Exception(BCP, "Centres layer: parameter not available in the data")
          .addParameter("parameter", paraminfo.parameter);

    // The grid at the 'at' time, no location involved
    const auto t =
        cellTime(ctx.product_day, at.day, at.hour, TableLocation{}, ctx.localtime, ctx.product_tz);

    // No data at the time: the layer draws nothing, the empty group is kept for the editor.
    // Grid convention: grid[i][j] = [x][y], the location index of a point is j * NX + i.
    std::vector<Extremum> extrema;
    if (method == Method::Persistence)
    {
      // One analysis of all times, this request only looks up its time
      const auto analysis = persistenceAnalysis(q, *info, persistence, theState);
      if (info->Time(NFmiMetTime(t)))
        for (const auto& c : analysis->centres.at(info->TimeIndex()))
        {
          Extremum e;
          e.i = c.i;
          e.j = c.j;
          e.value = c.value;
          e.is_max = c.is_max;
          extrema.push_back(e);
        }
    }
    else if (info->Time(NFmiMetTime(t)))
    {
      const NFmiDataMatrix<float> grid = info->Values();
      extrema = findLocalExtrema(grid, radius, min_prominence);
    }

    // Update projection specs from querydata in case crs=data
    projection.update(q);
    const auto& box = projection.getBox();
    LonLatToXYTransformation transformation(projection);

    static const Settings default_settings;
    const auto* page = theState.pressSettings();
    if (!page)
      page = &default_settings;
    NumberFormat fmt;
    fmt.init(
        value.format_json, page, language ? *language : theState.getConfig().defaultLanguage());

    addCss(theGlobals, theState);

    Attributes attrs = attributes;
    if (!qid.empty() && attrs.value("id").empty())
      attrs.add("id", qid);

    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";
    group_cdt["end"] = "</g>";
    group_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
    theState.addAttributes(theGlobals, group_cdt, attrs);

    const auto nx = static_cast<unsigned long>(info->GridXNumber());
    for (const auto& e : extrema)
    {
      const auto& mark = e.is_max ? high : low;
      if (!mark.used)
        continue;

      const auto lonlat = info->LatLon(static_cast<unsigned long>(e.j) * nx + e.i);
      double x = 0;
      double y = 0;
      if (!transformation.transform(lonlat.X(), lonlat.Y(), x, y))
        continue;
      // Centres outside the map are not drawn
      if (x < 0 || y < 0 || x > box.width() || y > box.height())
        continue;

      addMark(theGlobals, group_cdt, theState, mark, fmt, ctx, x, y, e.value);
      if (value.used)
        group_cdt["tags"].PushBack(
            text(x + value.dx, y + value.dy, value.css_class, format(e.value, fmt)));
    }

    theLayersCdt.PushBack(group_cdt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo
 */
// ----------------------------------------------------------------------

void CentresLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t CentresLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
    Fmi::hash_combine(hash, getModelHashValueOrEmpty(theState));

    Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(param)));
    Fmi::hash_combine(hash, Fmi::hash_value(radius));
    Fmi::hash_combine(hash, Fmi::hash_value(min_prominence));
    // Method "window" hashes as before the method existed
    if (method == Method::Persistence)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(std::string("persistence")));
      Fmi::hash_combine(hash, persistence.hash_value());
    }
    Fmi::hash_combine(hash, Fmi::hash_value(at.day));
    Fmi::hash_combine(hash, Fmi::hash_value(at.hour));
    Fmi::hash_combine(hash, Fmi::hash_value(at.localtime ? static_cast<int>(*at.localtime) : -1));
    hashMark(hash, high, theState);
    hashMark(hash, low, theState);
    Fmi::hash_combine(hash, Fmi::hash_value(value.used));
    Fmi::hash_combine(hash, value.format.hash_value());
    Fmi::hash_combine(hash, Fmi::hash_value(value.dx));
    Fmi::hash_combine(hash, Fmi::hash_value(value.dy));
    Fmi::hash_combine(hash, Fmi::hash_value(value.css_class));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Calculating hash_value for the layer failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
