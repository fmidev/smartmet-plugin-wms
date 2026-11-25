#include "press/BlockLayers.h"
#include "Config.h"
#include "JsonTools.h"
#include "Layers.h"
#include "State.h"
#include "press/Blocks.h"
#include "press/ConverterCache.h"
#include <ctpp2/CDT.hpp>
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <cmath>
#include <set>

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
const char* weathermap_what = "Weathermap";

std::string describe(const std::string& theKind, const std::string& theQid)
{
  return theKind + (theQid.empty() ? "" : " '" + theQid + "'");
}

// The JSON of a customer file, throws naming the file
Json::Value customerJson(const State& theState, const std::string& theRelativePath)
{
  const auto root =
      customerRoot(theState.getConfig().rootDirectory(theState.useWms()), theState.getCustomer());
  return readJsonFile(resolveCustomerPath(root, theRelativePath));
}

double numberKey(const Json::Value& theJson, const std::string& theContext)
{
  if (!theJson.isNumeric())
    throw Fmi::Exception(BCP, theContext + " must be a number");
  return theJson.asDouble();
}

void rejectUnknownKeys(const Json::Value& theJson,
                       const std::set<std::string>& theKnown,
                       const std::string& theContext)
{
  for (const auto& name : theJson.getMemberNames())
    if (theKnown.find(name) == theKnown.end())
      throw Fmi::Exception(BCP, theContext + ": unknown setting '" + name + "'");
}

// The area of the 'area' key: a preset name or an inline area, null if not given
std::optional<AreaPreset> readArea(const Json::Value& theJson,
                                   const State& theState,
                                   const std::string& theContext)
{
  if (theJson.isNull())
    return {};
  if (theJson.isString())
  {
    const auto name = theJson.asString();
    return parseArea(customerJson(theState, areaFile(name)), name);
  }
  if (theJson.isObject())
    return parseArea(theJson, "inline");
  throw Fmi::Exception(BCP, theContext + ": 'area' must be a preset name or an object");
}

// ----------------------------------------------------------------------
// weathermap
// ----------------------------------------------------------------------

struct Town
{
  Json::Value location;  // the pointgrid location without the time offset
  double dx = 0;
  double dy = 0;
  bool placed = false;  // place x,y: no area needed
};

struct MapTime
{
  Json::Value at;  // null: the pointgrid default
  double dx = 0;
  double dy = 0;
};

std::vector<Town> readTowns(const Json::Value& theTowns,
                            bool theHasArea,
                            const std::string& theContext)
{
  if (!theTowns.isArray() || theTowns.empty())
    throw Fmi::Exception(BCP, theContext + ": 'towns' must be a non-empty array");

  std::vector<Town> towns;
  for (const auto& json : theTowns)
  {
    if (!json.isObject())
      throw Fmi::Exception(BCP, theContext + ": every town must be an object");
    rejectUnknownKeys(
        json, {"name", "display", "longitude", "latitude", "place", "dx", "dy", "tz"}, theContext + " town");
    const std::string name = json.get("name", "").asString();
    const std::string tname = theContext + " town '" + name + "'";

    if (!json.isMember("longitude") || !json.isMember("latitude"))
      throw Fmi::Exception(BCP, tname + " needs longitude and latitude (the data point)");
    numberKey(json["longitude"], tname + ": longitude");
    numberKey(json["latitude"], tname + ": latitude");

    Town town;
    town.location = Json::Value(Json::objectValue);
    for (const char* key : {"name", "display", "longitude", "latitude", "tz"})
      if (json.isMember(key))
        town.location[key] = json[key];

    if (json.isMember("dx"))
      town.dx = numberKey(json["dx"], tname + ": dx");
    if (json.isMember("dy"))
      town.dy = numberKey(json["dy"], tname + ": dy");

    Json::Value place(Json::objectValue);
    if (json.isMember("place"))
    {
      if (!json["place"].isObject())
        throw Fmi::Exception(BCP, tname + ": 'place' must be an object");
      place = json["place"];
    }
    town.placed = place.isMember("x") && place.isMember("y");
    // Without a hand-placed position the data point or the place longitude/latitude is
    // projected with the area
    if (!town.placed && !theHasArea)
      throw Fmi::Exception(
          BCP, tname + " has no place {x, y} and the block has no area to project it with");
    if (place.isMember("dx") || place.isMember("dy"))
    {
      town.dx += place.get("dx", 0).asDouble();
      town.dy += place.get("dy", 0).asDouble();
      place.removeMember("dx");
      place.removeMember("dy");
    }
    if (!place.empty())
      town.location["place"] = place;
    towns.push_back(town);
  }
  return towns;
}

std::vector<MapTime> readTimes(const Json::Value& theTimes,
                               const Json::Value& theAt,
                               const std::string& theContext)
{
  std::vector<MapTime> times;
  if (theTimes.isNull())
  {
    MapTime t;
    t.at = theAt;
    times.push_back(t);
    return times;
  }
  if (!theTimes.isArray() || theTimes.empty())
    throw Fmi::Exception(BCP, theContext + ": 'times' must be a non-empty array");
  for (const auto& json : theTimes)
  {
    if (!json.isObject())
      throw Fmi::Exception(BCP, theContext + ": every time must be an object");
    MapTime t;
    Json::Value at = json;
    if (json.isMember("dx"))
      t.dx = numberKey(json["dx"], theContext + ": time dx");
    if (json.isMember("dy"))
      t.dy = numberKey(json["dy"], theContext + ": time dy");
    if (json.isMember("at"))
    {
      rejectUnknownKeys(json, {"at", "dx", "dy"}, theContext + " time");
      at = json["at"];
    }
    else
    {
      at.removeMember("dx");
      at.removeMember("dy");
    }
    t.at = at;
    times.push_back(t);
  }
  return times;
}

// The symbol set of a symbols key (string) or the inline array
struct SymbolSource
{
  Json::Value entries;
  std::string parameter;
  std::optional<double> scale;
};

SymbolSource readSymbols(const Json::Value& theSymbols,
                         const State& theState,
                         const std::string& theContext)
{
  SymbolSource source;
  if (theSymbols.isArray())
  {
    source.entries = theSymbols;
    return source;
  }
  if (!theSymbols.isString())
    throw Fmi::Exception(BCP, theContext + ": 'symbols' must be a symbol set name or an array");
  const auto set = theSymbols.asString();
  const auto mapping = parseSymbolMapping(customerJson(theState, symbolMappingFile(set)), set);
  source.entries = symbolCellEntries(mapping, set);
  source.parameter = mapping.parameter;
  source.scale = mapping.scale;
  return source;
}

Json::Value cellOfItem(const Json::Value& theItem,
                       const Json::Value& theBlockSymbols,
                       const State& theState,
                       const std::string& theContext)
{
  if (!theItem.isObject())
    throw Fmi::Exception(BCP, theContext + ": every item must be an object");
  Json::Value cell = theItem;
  std::string type = cell.get("type", "number").asString();

  const bool wind = (type == "wind");
  if (wind)
  {
    type = "symbol";
    cell["type"] = "symbol";
    if (!cell.isMember("parameter"))
      cell["parameter"] = "WindSpeedMS";
    if (!cell.isMember("rotate"))
    {
      Json::Value rotate(Json::objectValue);
      rotate["parameter"] = "WindDirection";
      cell["rotate"] = rotate;
    }
  }

  if (type == "symbol")
  {
    Json::Value symbols = cell.get("symbols", theBlockSymbols);
    if (symbols.isNull())
      throw Fmi::Exception(
          BCP, theContext + ": a " + (wind ? "wind" : "symbol") +
                   " item needs 'symbols' (a symbol set name or an array), or the block 'symbols'");
    const auto source = readSymbols(symbols, theState, theContext);
    cell["symbols"] = source.entries;
    if (!cell.isMember("parameter"))
    {
      if (source.parameter.empty())
        throw Fmi::Exception(BCP, theContext + ": a symbol item needs a 'parameter'");
      cell["parameter"] = source.parameter;
    }
    if (!cell.isMember("scale") && source.scale)
      cell["scale"] = *source.scale;
  }
  return cell;
}

Json::Value defaultItems(const Json::Value& theShow, const std::string& theContext)
{
  Json::Value show = theShow;
  if (show.isNull())
  {
    show = Json::Value(Json::arrayValue);
    show.append("symbol");
    show.append("temperature");
  }
  if (!show.isArray())
    throw Fmi::Exception(BCP, theContext + ": 'show' must be an array of strings");

  Json::Value items(Json::arrayValue);
  for (const auto& s : show)
  {
    Json::Value item(Json::objectValue);
    const auto name = s.isString() ? s.asString() : std::string();
    if (name == "symbol")
    {
      item["type"] = "symbol";
      item["dx"] = 0;
      item["dy"] = 0;
    }
    else if (name == "temperature")
    {
      item["type"] = "number";
      item["parameter"] = "Temperature";
      item["dx"] = 0;
      item["dy"] = 14;
      item["format"]["precision"] = 0;
    }
    else if (name == "wind")
    {
      item["type"] = "number";
      item["parameter"] = "WindSpeedMS";
      item["dx"] = 0;
      item["dy"] = 26;
      item["format"]["precision"] = 0;
    }
    else
      throw Fmi::Exception(BCP, theContext + ": 'show' entries must be symbol, temperature or wind");
    items.append(item);
  }
  return items;
}

}  // namespace

std::string partQid(const std::string& theQid, const std::string& thePart)
{
  return theQid.empty() ? std::string() : theQid + "." + thePart;
}

void WeatherMapLayer::init(Json::Value& theJson,
                           const State& theState,
                           const Config& theConfig,
                           const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Weathermap JSON is not a JSON object");
    if (theJson.isMember("layers"))
      throw Fmi::Exception(BCP, "A weathermap builds its own layers, 'layers' is not allowed");

    // The block keys first, the common ones are handled by the group
    const auto area_json = JsonTools::remove(theJson, "area");
    const auto background_json = JsonTools::remove(theJson, "background");
    const auto towns_json = JsonTools::remove(theJson, "towns");
    const auto items_json = JsonTools::remove(theJson, "items");
    const auto show_json = JsonTools::remove(theJson, "show");
    const auto symbols_json = JsonTools::remove(theJson, "symbols");
    const auto times_json = JsonTools::remove(theJson, "times");
    const auto at_json = JsonTools::remove(theJson, "at");
    const auto width_json = JsonTools::remove(theJson, "width");
    const auto height_json = JsonTools::remove(theJson, "height");

    GroupLayer::init(theJson, theState, theConfig, theProperties);

    const std::string context = describe(weathermap_what, qid);

    const auto area = readArea(area_json, theState, context);

    std::optional<double> width;
    std::optional<double> height;
    if (!width_json.isNull())
      width = numberKey(width_json, context + ": width");
    if (!height_json.isNull())
      height = numberKey(height_json, context + ": height");
    if ((width && *width <= 0) || (height && *height <= 0))
      throw Fmi::Exception(BCP, context + ": width and height must be positive");
    if (area && (!width || !height))
      throw Fmi::Exception(BCP, context + ": an area needs both width and height");

    Json::Value inner(Json::arrayValue);

    // Background
    if (!background_json.isNull())
    {
      if (!background_json.isObject())
        throw Fmi::Exception(BCP, context + ": 'background' must be an object");
      rejectUnknownKeys(background_json, {"symbol", "map", "attributes"}, context + " background");
      const bool has_symbol = background_json.isMember("symbol");
      const bool has_map = background_json.isMember("map");
      if (has_symbol == has_map)
        throw Fmi::Exception(BCP, context + ": the background needs exactly one of 'symbol' and 'map'");

      Json::Value layer(Json::objectValue);
      if (!partQid(qid, "bg").empty())
        layer["qid"] = partQid(qid, "bg");
      if (has_symbol)
      {
        if (!width)
          throw Fmi::Exception(BCP, context + ": a background symbol needs the block width");
        layer["layer_type"] = "image";
        layer["symbol"] = background_json["symbol"];
        layer["x"] = 0;
        layer["y"] = 0;
        layer["width"] = *width;
        if (height)
          layer["height"] = *height;
      }
      else
      {
        if (!area)
          throw Fmi::Exception(BCP, context + ": a background map needs an area");
        layer["layer_type"] = "map";
        layer["map"] = background_json["map"];
        layer["projection"] = areaProjection(*area, *width, *height);
      }
      if (background_json.isMember("attributes"))
        layer["attributes"] = background_json["attributes"];
      inner.append(layer);
    }

    // The towns and the cells
    const auto towns = readTowns(towns_json, area.has_value(), context);
    const auto times = readTimes(times_json, at_json, context);

    Json::Value cells(Json::arrayValue);
    const Json::Value items = items_json.isNull() ? defaultItems(show_json, context) : items_json;
    if (!items.isArray())
      throw Fmi::Exception(BCP, context + ": 'items' must be an array");
    for (const auto& item : items)
      cells.append(cellOfItem(item, symbols_json, theState, context));

    int index = 0;
    for (const auto& t : times)
    {
      index++;
      Json::Value layer(Json::objectValue);
      if (!partQid(qid, "t" + Fmi::to_string(index)).empty())
        layer["qid"] = partQid(qid, "t" + Fmi::to_string(index));
      layer["layer_type"] = "pointgrid";
      if (!t.at.isNull())
        layer["at"] = t.at;
      if (area)
        layer["projection"] = areaProjection(*area, *width, *height);

      Json::Value locations(Json::arrayValue);
      for (const auto& town : towns)
      {
        Json::Value location = town.location;
        const double dx = town.dx + t.dx;
        const double dy = town.dy + t.dy;
        if (dx != 0 || dy != 0)
        {
          if (!location.isMember("place"))
            location["place"] = Json::Value(Json::objectValue);
          location["place"]["dx"] = dx;
          location["place"]["dy"] = dy;
        }
        locations.append(location);
      }
      layer["locations"] = locations;
      layer["cells"] = cells;
      inner.append(layer);
    }

    layers.init(inner, theState, theConfig, *this);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
// contourmap
// ----------------------------------------------------------------------

void ContourMapLayer::init(Json::Value& theJson,
                           const State& theState,
                           const Config& theConfig,
                           const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Contourmap JSON is not a JSON object");
    if (theJson.isMember("layers"))
      throw Fmi::Exception(BCP, "A contourmap builds its own layers, 'layers' is not allowed");

    const auto area_json = JsonTools::remove(theJson, "area");
    const auto parameter_json = JsonTools::remove(theJson, "parameter");
    const auto isobands_json = JsonTools::remove(theJson, "isobands");
    const auto isoband_attributes = JsonTools::remove(theJson, "isoband_attributes");
    const auto isolines_json = JsonTools::remove(theJson, "isolines");
    const auto isoline_attributes = JsonTools::remove(theJson, "isoline_attributes");
    const auto labels_json = JsonTools::remove(theJson, "labels");
    const auto aggregate_json = JsonTools::remove(theJson, "time_aggregate");
    const auto smoothing_json = JsonTools::remove(theJson, "smoothing");
    const auto overlay_json = JsonTools::remove(theJson, "overlay");
    const auto clip_json = JsonTools::remove(theJson, "clip");
    const auto width_json = JsonTools::remove(theJson, "width");
    const auto height_json = JsonTools::remove(theJson, "height");

    GroupLayer::init(theJson, theState, theConfig, theProperties);

    const std::string context = describe("Contourmap", qid);

    if (area_json.isNull())
      throw Fmi::Exception(BCP, context + ": 'area' is required");
    const auto area = *readArea(area_json, theState, context);

    if (width_json.isNull() || height_json.isNull())
      throw Fmi::Exception(BCP, context + ": 'width' and 'height' are required");
    width = numberKey(width_json, context + ": width");
    height = numberKey(height_json, context + ": height");
    if (width <= 0 || height <= 0)
      throw Fmi::Exception(BCP, context + ": width and height must be positive");

    if (!parameter_json.isString() || parameter_json.asString().empty())
      throw Fmi::Exception(BCP, context + ": 'parameter' is required");
    if (isobands_json.isNull() && isolines_json.isNull())
      throw Fmi::Exception(BCP, context + ": 'isobands' or 'isolines' is required");
    if (!labels_json.isNull() && isolines_json.isNull())
      throw Fmi::Exception(BCP, context + ": 'labels' needs 'isolines'");

    // Clipping to the block: on by default for a block with a qid (it names the clip path)
    bool clip = !qid.empty();
    if (!clip_json.isNull())
    {
      if (!clip_json.isBool())
        throw Fmi::Exception(BCP, context + ": 'clip' must be a boolean");
      clip = clip_json.asBool();
      if (clip && qid.empty())
        throw Fmi::Exception(BCP, context + ": 'clip' needs a qid");
    }
    if (clip)
    {
      clip_id = qid + "_clip";
      attributes.add("clip-path", "url(#" + clip_id + ")");
    }

    const Json::Value projection = areaProjection(area, width, height);

    // The smoothing of the contour layers
    Json::Value smoother;
    Json::Value filter;
    if (smoothing_json.isNull() || (smoothing_json.isString() && smoothing_json.asString() == "none"))
    {
    }
    else
    {
      Json::Value spec = smoothing_json;
      if (spec.isString() && spec.asString() == "shape2ps")
        spec = Json::Value(Json::objectValue), spec["method"] = "shape2ps";
      if (!spec.isObject())
        throw Fmi::Exception(BCP, context + ": 'smoothing' must be \"none\", \"shape2ps\" or an object");

      if (spec.isMember("method"))
      {
        rejectUnknownKeys(spec, {"method", "factor", "radius", "radius_m"}, context + " smoothing");
        if (spec["method"] != "shape2ps")
          throw Fmi::Exception(BCP, context + ": smoothing.method must be \"shape2ps\"");
        if (area.grid_cell_m <= 0)
          throw Fmi::Exception(
              BCP, context + ": smoothing shape2ps needs grid.cell_m in the area");
        const double mpp = areaMetresPerPixel(projection);
        const double factor = spec.isMember("factor") ? numberKey(spec["factor"], context + ": smoothing.factor") : 2.0;
        double radius = spec.isMember("radius") ? numberKey(spec["radius"], context + ": smoothing.radius") : 10.0;
        if (spec.isMember("radius_m"))
          radius = numberKey(spec["radius_m"], context + ": smoothing.radius_m") / mpp;
        const auto box = shape2psSmoother(pseudoGaussianVariance(factor, radius), area.grid_cell_m / mpp);
        if (box)
        {
          smoother = Json::Value(Json::objectValue);
          smoother["method"] = "box";
          smoother["radius"] = box->radius;
          smoother["passes"] = box->passes;
        }
        filter = Json::Value(Json::objectValue);
        filter["bezier"]["accuracy"] = 2;
        filter["bezier"]["maxdepth"] = 8;
      }
      else
      {
        rejectUnknownKeys(spec, {"smoother", "filter"}, context + " smoothing");
        smoother = spec.get("smoother", Json::Value());
        filter = spec.get("filter", Json::Value());
      }
    }

    Json::Value inner(Json::arrayValue);
    auto contour_layer = [&](const std::string& type, const std::string& part)
    {
      Json::Value layer(Json::objectValue);
      if (!partQid(qid, part).empty())
        layer["qid"] = partQid(qid, part);
      layer["layer_type"] = type;
      layer["parameter"] = parameter_json;
      layer["projection"] = projection;
      if (!smoother.isNull())
        layer["smoother"] = smoother;
      return layer;
    };

    if (!isobands_json.isNull())
    {
      if (!isobands_json.isArray())
        throw Fmi::Exception(BCP, context + ": 'isobands' must be an array or a json: include of one");
      auto layer = contour_layer("isoband", "isobands");
      layer["isobands"] = isobands_json;
      if (!isoband_attributes.isNull())
        layer["attributes"] = isoband_attributes;
      if (!filter.isNull())
        layer["filter"] = filter;
      if (!aggregate_json.isNull())
      {
        if (!aggregate_json.isObject())
          throw Fmi::Exception(BCP, context + ": 'time_aggregate' must be an object");
        rejectUnknownKeys(aggregate_json, {"function", "interval_start"}, context + " time_aggregate");
        layer["time_aggregate"] = aggregate_json.get("function", "sum");
        layer["interval_start"] = aggregate_json.get("interval_start", Json::Value());
      }
      inner.append(layer);
    }
    if (!isolines_json.isNull())
    {
      if (!isolines_json.isArray())
        throw Fmi::Exception(BCP, context + ": 'isolines' must be an array");
      auto layer = contour_layer("isoline", "isolines");
      layer["isolines"] = isolines_json;
      if (!isoline_attributes.isNull())
        layer["attributes"] = isoline_attributes;
      if (!filter.isNull())
        layer["filter"] = filter;
      inner.append(layer);

      if (!labels_json.isNull())
      {
        if (!labels_json.isObject())
          throw Fmi::Exception(BCP, context + ": 'labels' must be an object");
        rejectUnknownKeys(labels_json, {"attributes"}, context + " labels");
        auto labels = contour_layer("isolabel", "labels");
        labels["isolines"] = isolines_json;
        if (labels_json.isMember("attributes"))
          labels["attributes"] = labels_json["attributes"];
        inner.append(labels);
      }
    }

    if (!overlay_json.isNull())
    {
      if (!overlay_json.isArray())
        throw Fmi::Exception(BCP, context + ": 'overlay' must be an array");
      int index = 0;
      for (const auto& o : overlay_json)
      {
        index++;
        if (!o.isObject() || !o.isMember("map"))
          throw Fmi::Exception(BCP, context + ": every overlay entry needs a 'map'");
        rejectUnknownKeys(o, {"map", "attributes"}, context + " overlay");
        Json::Value layer(Json::objectValue);
        if (!partQid(qid, "overlay" + Fmi::to_string(index)).empty())
          layer["qid"] = partQid(qid, "overlay" + Fmi::to_string(index));
        layer["layer_type"] = "map";
        layer["map"] = o["map"];
        layer["projection"] = projection;
        if (o.isMember("attributes"))
          layer["attributes"] = o["attributes"];
        inner.append(layer);
      }
    }

    layers.init(inner, theState, theConfig, *this);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

void ContourMapLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!generateStart(theGlobals, theLayersCdt, theState))
      return;

    if (!clip_id.empty())
    {
      CTPP::CDT clip_cdt(CTPP::CDT::HASH_VAL);
      clip_cdt["start"] = "<clipPath";
      clip_cdt["end"] = "</clipPath>";
      clip_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
      clip_cdt["attributes"]["id"] = clip_id;
      clip_cdt["cdata"] = fmt::format(R"(<rect x="0" y="0" width="{}" height="{}"/>)", width, height);
      theLayersCdt.PushBack(clip_cdt);
    }

    layers.generate(theGlobals, theLayersCdt, theState);
    generateEnd(theLayersCdt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

std::size_t ContourMapLayer::hash_value(const State& theState) const
{
  auto hash = GroupLayer::hash_value(theState);
  Fmi::hash_combine(hash, Fmi::hash_value(width));
  Fmi::hash_combine(hash, Fmi::hash_value(height));
  Fmi::hash_combine(hash, Fmi::hash_value(clip_id));
  return hash;
}

// ----------------------------------------------------------------------
// superblock
// ----------------------------------------------------------------------

namespace
{
thread_local int superblock_depth = 0;

struct DepthGuard
{
  DepthGuard()
  {
    if (++superblock_depth > 8)
    {
      --superblock_depth;
      throw Fmi::Exception(BCP, "Superblocks are nested too deep (a superblock includes itself?)");
    }
  }
  ~DepthGuard() { --superblock_depth; }
  DepthGuard(const DepthGuard&) = delete;
  DepthGuard& operator=(const DepthGuard&) = delete;
};
}  // namespace

void SuperBlockLayer::init(Json::Value& theJson,
                           const State& theState,
                           const Config& theConfig,
                           const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Superblock JSON is not a JSON object");
    if (theJson.isMember("layers"))
      throw Fmi::Exception(BCP, "A superblock builds its own layers, 'layers' is not allowed");

    const auto definition_json = JsonTools::remove(theJson, "definition");
    const auto settings_json = JsonTools::remove(theJson, "settings");

    GroupLayer::init(theJson, theState, theConfig, theProperties);

    if (!definition_json.isString())
      throw Fmi::Exception(BCP, "Superblock: 'definition' must be the name of a definition");
    const std::string name = definition_json.asString();

    DepthGuard guard;

    const auto definition =
        parseSuperBlock(customerJson(theState, superBlockFile(name)), name);
    const auto values = resolveSettings(definition, settings_json, name);
    Json::Value parts = substituteParameters(definition.layers, values, name);

    // The qids of the parts: <qid>.<part>, nested superblocks continue the chain
    if (!qid.empty())
      prefixQids(parts, qid);

    layers.init(parts, theState, theConfig, *this);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
