#include "press/BlockLayers.h"
#include "Config.h"
#include "Plugin.h"
#include "JsonTools.h"
#include "Layers.h"
#include "State.h"
#include "press/Blocks.h"
#include "press/ConverterCache.h"
#include "press/Repeat.h"
#include "press/TableModel.h"
#include "press/ViewTime.h"
#include <ctpp2/CDT.hpp>
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeParser.h>
#include <macgyver/TimeZoneFactory.h>
#include <cmath>
#include <filesystem>
#include <map>
#include <set>
#include <spine/Json.h>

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
std::string describe(const std::string& theKind, const std::string& theQid)
{
  return theKind + (theQid.empty() ? "" : " '" + theQid + "'");
}

// The JSON of a customer file, throws naming the file
Json::Value customerJson(const State& theState, const std::string& theRelativePath)
{
  const auto root =
      customerRoot(theState.getConfig().rootDirectory(theState.useWms()), theState.getCustomer());
  const auto path = resolveCustomerPath(root, theRelativePath);
  // cached by the modification time of the file, like the json: includes of the products
  try
  {
    return theState.getPlugin().getJsonCache().get(path);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Reading the customer file failed!").addParameter("Path", path);
  }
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
      // only an offset: the time of the block
      if (at.empty())
        at = theAt;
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

// The item defaults by type and parameter: the missing keys of an item are those the `show`
// shortcut expands to, so that the minimal items and `show` render identically
void applyItemDefaults(Json::Value& theCell)
{
  const std::string type = theCell.get("type", "number").asString();
  const std::string parameter = theCell.get("parameter", "").asString();
  auto dflt = [&theCell](const char* key, const Json::Value& value)
  {
    if (!theCell.isMember(key))
      theCell[key] = value;
  };
  if (type == "symbol" || type == "wind")
  {
    dflt("dx", 0);
    dflt("dy", 0);
  }
  else if (type == "number" && parameter == "Temperature")
  {
    dflt("dx", 0);
    dflt("dy", 14);
    if (!theCell.isMember("format"))
      theCell["format"]["precision"] = 0;
  }
  else if (type == "number" && parameter == "WindSpeedMS")
  {
    dflt("dx", 0);
    dflt("dy", 26);
    if (!theCell.isMember("format"))
      theCell["format"]["precision"] = 0;
  }
}

Json::Value cellOfItem(const Json::Value& theItem,
                       const Json::Value& theBlockSymbols,
                       const Json::Value& theWindSymbols,
                       const State& theState,
                       const std::string& theContext)
{
  if (!theItem.isObject())
    throw Fmi::Exception(BCP, theContext + ": every item must be an object");
  Json::Value cell = theItem;
  std::string type = cell.get("type", "number").asString();

  // wind: a symbol cell of the wind speed rotated by the wind direction
  const bool wind = (type == "wind");
  if (wind)
  {
    if (!cell.isMember("parameter"))
      cell["parameter"] = "WindSpeedMS";
    if (!cell.isMember("rotate"))
    {
      Json::Value rotate(Json::objectValue);
      rotate["parameter"] = "WindDirection";
      cell["rotate"] = rotate;
    }
  }
  applyItemDefaults(cell);
  if (wind)
  {
    type = "symbol";
    cell["type"] = "symbol";
  }

  if (type == "symbol")
  {
    Json::Value symbols = cell.get("symbols", wind ? theWindSymbols : theBlockSymbols);
    if (symbols.isNull())
      throw Fmi::Exception(
          BCP, theContext + ": " + (wind ? "a wind item needs 'symbols' or the block 'wind_symbols'"
                                         : "a symbol item needs 'symbols' or the block 'symbols'") +
                   " (a symbol set name or an array)");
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

// The `show` shortcut: the minimal items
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
      item["parameter"] = "WeatherSymbol3";
    }
    else if (name == "temperature")
    {
      item["type"] = "number";
      item["parameter"] = "Temperature";
    }
    else if (name == "wind")
    {
      item["type"] = "wind";
      item["parameter"] = "WindSpeedMS";
    }
    else
      throw Fmi::Exception(BCP, theContext + ": 'show' entries must be symbol, temperature or wind");
    items.append(item);
  }
  return items;
}

}  // namespace

namespace
{
// The default css of an isobands include "json:isobands/<name>.json": "isobands/<name>.css" if the
// file exists, else empty
std::string includeCss(const Json::Value& theIsobands,
                       const std::string& theRoot,
                       const std::string& theLayersRoot)
{
  if (!theIsobands.isString())
    return {};
  const std::string value = theIsobands.asString();
  const std::string prefix = "json:isobands/";
  if (value.rfind(prefix, 0) != 0 || value.size() < prefix.size() + 6 ||
      value.compare(value.size() - 5, 5, ".json") != 0 || value.find("..") != std::string::npos)
    return {};
  const std::string css =
      "isobands/" + value.substr(prefix.size(), value.size() - prefix.size() - 5) + ".css";
  std::error_code ec;
  if (std::filesystem::exists(theLayersRoot + css, ec) ||
      std::filesystem::exists(theRoot + "/resources/layers/" + css, ec))
    return css;
  return {};
}

const Json::Value* findLayerQid(const Json::Value& theLayers, const std::string& theQid)
{
  if (!theLayers.isArray())
    return nullptr;
  for (const auto& layer : theLayers)
  {
    if (!layer.isObject())
      continue;
    if (layer.isMember("qid") && layer["qid"].isString() && layer["qid"].asString() == theQid)
      return &layer;
    if (layer.isMember("layers"))
      if (const auto* found = findLayerQid(layer["layers"], theQid))
        return found;
  }
  return nullptr;
}

// A repeat copy that sets "<qid>.contours.<n>.isobands" to another include also gets the css of
// that include, when the contour entry of the template has a css (the default of its own include)
void defaultRepeatCss(Json::Value& theRepeat,
                      const std::string& theRoot,
                      const std::string& theLayersRoot)
{
  if (!theRepeat.isMember("copies") || !theRepeat["copies"].isArray())
    return;
  for (auto& copy : theRepeat["copies"])
  {
    if (!copy.isObject() || !copy.isMember("set") || !copy["set"].isObject())
      continue;
    auto& set = copy["set"];
    for (const auto& key : set.getMemberNames())
    {
      const std::string suffix = ".isobands";
      const auto pos = key.find(".contours.");
      if (pos == std::string::npos || key.size() <= suffix.size() ||
          key.compare(key.size() - suffix.size(), suffix.size(), suffix) != 0)
        continue;
      const std::string index =
          key.substr(pos + 10, key.size() - suffix.size() - pos - 10);
      if (index.empty() || index.find_first_not_of("0123456789") != std::string::npos)
        continue;
      const std::string css_key = key.substr(0, key.size() - suffix.size()) + ".css";
      if (set.isMember(css_key))
        continue;
      const auto css = includeCss(set[key], theRoot, theLayersRoot);
      if (css.empty())
        continue;
      const auto* layer = findLayerQid(theRepeat["layers"], key.substr(0, pos));
      if (!layer || !(*layer)["contours"].isArray())
        continue;
      const auto n = static_cast<Json::ArrayIndex>(std::stoul(index));
      if (n < (*layer)["contours"].size() && (*layer)["contours"][n].isObject() &&
          (*layer)["contours"][n].isMember("css"))
        set[css_key] = css;
    }
  }
}
}  // namespace

void defaultContourCss(Json::Value& theJson,
                       const std::string& theRoot,
                       const std::string& theLayersRoot)
{
  if (theJson.isArray())
  {
    for (auto& item : theJson)
      defaultContourCss(item, theRoot, theLayersRoot);
  }
  else if (theJson.isObject())
  {
    if (theJson.get("layer_type", "").asString() == "weathermap" && theJson.isMember("contours") &&
        theJson["contours"].isArray())
      for (auto& entry : theJson["contours"])
      {
        if (!entry.isObject() || entry.isMember("css") || !entry.isMember("isobands") ||
            !entry["isobands"].isString())
          continue;
        const std::string value = entry["isobands"].asString();
        const std::string prefix = "json:isobands/";
        if (value.rfind(prefix, 0) != 0 || value.size() < prefix.size() + 6 ||
            value.compare(value.size() - 5, 5, ".json") != 0 ||
            value.find("..") != std::string::npos)
          continue;
        const std::string css =
            "isobands/" + value.substr(prefix.size(), value.size() - prefix.size() - 5) + ".css";
        std::error_code ec;
        if (std::filesystem::exists(theLayersRoot + css, ec) ||
            std::filesystem::exists(theRoot + "/resources/layers/" + css, ec))
          entry["css"] = css;
      }
    for (const auto& name : theJson.getMemberNames())
      defaultContourCss(theJson[name], theRoot, theLayersRoot);
    // After the template layers got theirs
    if (theJson.get("layer_type", "").asString() == "repeat")
      defaultRepeatCss(theJson, theRoot, theLayersRoot);
  }
}

namespace
{
// Every qid of the layers (nested ones too) must be unique: throws naming the qid and the two layers
void collectQids(const Layers& theLayers, std::map<std::string, std::string>& theQids)
{
  for (const auto& layer : theLayers.layers)
  {
    if (!layer->qid.empty())
    {
      const std::string kind = layer->type ? *layer->type : std::string("layer");
      const auto result = theQids.emplace(layer->qid, kind);
      if (!result.second)
        throw Fmi::Exception(BCP, "The qid '" + layer->qid + "' is used by a " + result.first->second +
                                      " layer and a " + kind + " layer of the block");
    }
    collectQids(layer->layers, theQids);
  }
}

void checkUniqueQids(const Layers& theLayers)
{
  std::map<std::string, std::string> qids;
  collectQids(theLayers, qids);
}
}  // namespace

std::string partQid(const std::string& theQid, const std::string& thePart)
{
  return theQid.empty() ? std::string() : theQid + "." + thePart;
}

namespace
{
// The smoothing of a contour entry: null smoother/filter for "none"
void readSmoothing(const Json::Value& theJson,
                   const AreaPreset* theArea,
                   const Json::Value& theProjection,
                   const std::string& theContext,
                   Json::Value& theSmoother,
                   Json::Value& theFilter)
{
  if (theJson.isNull() || (theJson.isString() && theJson.asString() == "none"))
    return;

  Json::Value spec = theJson;
  if (spec.isString() && spec.asString() == "shape2ps")
  {
    spec = Json::Value(Json::objectValue);
    spec["method"] = "shape2ps";
  }
  if (!spec.isObject())
    throw Fmi::Exception(BCP,
                         theContext + ": 'smoothing' must be \"none\", \"shape2ps\" or an object");

  if (spec.isMember("method"))
  {
    rejectUnknownKeys(spec, {"method", "factor", "radius", "radius_m"}, theContext + " smoothing");
    if (spec["method"] != "shape2ps")
      throw Fmi::Exception(BCP, theContext + ": smoothing.method must be \"shape2ps\"");
    if (theArea == nullptr || theArea->grid_cell_m <= 0)
      throw Fmi::Exception(BCP,
                           theContext + ": smoothing shape2ps needs grid.cell_m in the area");
    const double mpp = areaMetresPerPixel(theProjection);
    const double factor = spec.isMember("factor")
                              ? numberKey(spec["factor"], theContext + ": smoothing.factor")
                              : 2.0;
    double radius = spec.isMember("radius")
                        ? numberKey(spec["radius"], theContext + ": smoothing.radius")
                        : 10.0;
    if (spec.isMember("radius_m"))
      radius = numberKey(spec["radius_m"], theContext + ": smoothing.radius_m") / mpp;
    const auto box =
        shape2psSmoother(pseudoGaussianVariance(factor, radius), theArea->grid_cell_m / mpp);
    if (box)
    {
      theSmoother = Json::Value(Json::objectValue);
      theSmoother["method"] = "box";
      theSmoother["radius"] = box->radius;
      theSmoother["passes"] = box->passes;
    }
    theFilter = Json::Value(Json::objectValue);
    theFilter["bezier"]["accuracy"] = 2;
    theFilter["bezier"]["maxdepth"] = 8;
  }
  else
  {
    rejectUnknownKeys(spec, {"smoother", "filter"}, theContext + " smoothing");
    theSmoother = spec.get("smoother", Json::Value());
    theFilter = spec.get("filter", Json::Value());
  }
}

// One contours[] entry as a group of its contour layers
Json::Value contourEntry(const Json::Value& theEntry,
                         std::size_t theIndex,
                         const std::string& theBlockQid,
                         const AreaPreset& theArea,
                         const Json::Value& theProjection,
                         const Json::Value& theBlockInside,
                         const Json::Value& theBlockOutside,
                         bool theBlockHasAt,
                         const std::string& theContext)
{
  const std::string context = theContext + " contour " + Fmi::to_string(theIndex);
  if (!theEntry.isObject())
    throw Fmi::Exception(BCP, context + " must be an object");
  rejectUnknownKeys(theEntry,
                    {"qid", "parameter", "producer", "at", "time", "isobands", "isoband_attributes",
                     "isolines", "isoline_attributes", "labels", "time_aggregate", "smoothing",
                     "attributes", "css", "inside", "outside", "intersect"},
                    context);

  if (theEntry.isMember("at"))
    throw Fmi::Exception(BCP,
                         context + ": 'at' is resolved only for press products (a 'press' block) "
                                   "and not inside superblock definitions: use 'time'");
  if (theBlockHasAt && !theEntry.isMember("time"))
    throw Fmi::Exception(BCP, context + ": the block 'at' sets the time of the contours only for "
                                          "press products, not inside superblock definitions: "
                                          "give the contour a 'time'");
  if (!theEntry.isMember("parameter") || !theEntry["parameter"].isString() ||
      theEntry["parameter"].asString().empty())
    throw Fmi::Exception(BCP, context + ": 'parameter' is required");
  if (!theEntry.isMember("isobands") && !theEntry.isMember("isolines"))
    throw Fmi::Exception(BCP, context + ": 'isobands' or 'isolines' is required");
  if (theEntry.isMember("labels") && !theEntry.isMember("isolines"))
    throw Fmi::Exception(BCP, context + ": 'labels' needs 'isolines'");

  std::string name = "contour" + Fmi::to_string(theIndex);
  if (theEntry.isMember("qid"))
  {
    if (!theEntry["qid"].isString() || theEntry["qid"].asString().empty())
      throw Fmi::Exception(BCP, context + ": 'qid' must be a non-empty string");
    name = theEntry["qid"].asString();
    if (name == "background" || name.rfind("towns", 0) == 0 || name.rfind("overlay", 0) == 0)
      throw Fmi::Exception(BCP, context + ": the qid '" + name +
                                    "' is a part of the block itself (background, towns, overlay)");
  }
  const std::string qid = partQid(theBlockQid, name);
  auto sub = [&](const std::string& part) { return qid.empty() ? std::string() : qid + "." + part; };

  Json::Value smoother;
  Json::Value filter;
  readSmoothing(theEntry.get("smoothing", Json::Value()), &theArea, theProjection, context,
                smoother, filter);

  Json::Value group(Json::objectValue);
  if (!qid.empty())
    group["qid"] = qid;
  group["layer_type"] = "group";
  for (const char* key : {"producer", "time"})
    if (theEntry.isMember(key))
      group[key] = theEntry[key];
  group["projection"] = theProjection;
  if (theEntry.isMember("css"))
    group["css"] = theEntry["css"];

  Json::Value inner(Json::arrayValue);
  // The masks: the layers have one inside and one outside Map, so the block-wide mask and that of
  // the entry cannot both be given for the same slot
  Json::Value inside = theBlockInside;
  Json::Value outside = theBlockOutside;
  if (theEntry.isMember("inside"))
  {
    if (!inside.isNull())
      throw Fmi::Exception(BCP, context + ": 'inside' is also given for the whole block, a contour "
                                          "layer has only one inside shape");
    inside = theEntry["inside"];
  }
  if (theEntry.isMember("outside"))
  {
    if (!outside.isNull())
      throw Fmi::Exception(BCP, context + ": 'outside' is also given for the whole block, a "
                                          "contour layer has only one outside shape");
    outside = theEntry["outside"];
  }
  auto contour_layer = [&](const std::string& type, const std::string& part)
  {
    Json::Value layer(Json::objectValue);
    if (!sub(part).empty())
      layer["qid"] = sub(part);
    layer["layer_type"] = type;
    layer["parameter"] = theEntry["parameter"];
    if (!smoother.isNull())
      layer["smoother"] = smoother;
    // isolabel layers have no masks
    if (type != "isolabel")
    {
      if (!inside.isNull())
        layer["inside"] = inside;
      if (!outside.isNull())
        layer["outside"] = outside;
      if (theEntry.isMember("intersect"))
        layer["intersect"] = theEntry["intersect"];
    }
    return layer;
  };

  if (theEntry.isMember("isobands"))
  {
    if (!theEntry["isobands"].isArray())
      throw Fmi::Exception(
          BCP, context + ": 'isobands' must be an array or a json: include of one");
    auto layer = contour_layer("isoband", "isobands");
    layer["isobands"] = theEntry["isobands"];
    if (theEntry.isMember("isoband_attributes"))
      layer["attributes"] = theEntry["isoband_attributes"];
    else if (theEntry.isMember("attributes"))
      layer["attributes"] = theEntry["attributes"];
    if (!filter.isNull())
      layer["filter"] = filter;
    if (theEntry.isMember("time_aggregate"))
    {
      const auto& aggregate = theEntry["time_aggregate"];
      if (!aggregate.isObject())
        throw Fmi::Exception(BCP, context + ": 'time_aggregate' must be an object");
      rejectUnknownKeys(aggregate, {"function", "interval_start"}, context + " time_aggregate");
      layer["time_aggregate"] = aggregate.get("function", "sum");
      layer["interval_start"] = aggregate.get("interval_start", Json::Value());
    }
    inner.append(layer);
  }
  if (theEntry.isMember("isolines"))
  {
    if (!theEntry["isolines"].isArray())
      throw Fmi::Exception(BCP, context + ": 'isolines' must be an array");
    auto layer = contour_layer("isoline", "isolines");
    layer["isolines"] = theEntry["isolines"];
    if (theEntry.isMember("isoline_attributes"))
      layer["attributes"] = theEntry["isoline_attributes"];
    else if (theEntry.isMember("attributes"))
      layer["attributes"] = theEntry["attributes"];
    if (!filter.isNull())
      layer["filter"] = filter;
    inner.append(layer);

    if (theEntry.isMember("labels"))
    {
      const auto& labels_json = theEntry["labels"];
      if (!labels_json.isObject())
        throw Fmi::Exception(BCP, context + ": 'labels' must be an object");
      rejectUnknownKeys(labels_json, {"attributes"}, context + " labels");
      auto labels = contour_layer("isolabel", "labels");
      labels["isolines"] = theEntry["isolines"];
      if (labels_json.isMember("attributes"))
        labels["attributes"] = labels_json["attributes"];
      inner.append(labels);
    }
  }
  group["layers"] = inner;
  return group;
}
}  // namespace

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
    const auto contours_json = JsonTools::remove(theJson, "contours");
    const auto overlay_json = JsonTools::remove(theJson, "overlay");
    const auto inside_json = JsonTools::remove(theJson, "inside");
    const auto outside_json = JsonTools::remove(theJson, "outside");
    const auto towns_json = JsonTools::remove(theJson, "towns");
    const auto items_json = JsonTools::remove(theJson, "items");
    const auto show_json = JsonTools::remove(theJson, "show");
    const auto symbols_json = JsonTools::remove(theJson, "symbols");
    const auto wind_symbols_json = JsonTools::remove(theJson, "wind_symbols");
    const auto times_json = JsonTools::remove(theJson, "times");
    const auto at_json = JsonTools::remove(theJson, "at");
    const auto clip_json = JsonTools::remove(theJson, "clip");
    const auto width_json = JsonTools::remove(theJson, "width");
    const auto height_json = JsonTools::remove(theJson, "height");

    GroupLayer::init(theJson, theState, theConfig, theProperties);

    const std::string context = describe("Weathermap", qid);

    const auto area = readArea(area_json, theState, context);

    std::optional<double> width;
    std::optional<double> height;
    if (!width_json.isNull())
      width = numberKey(width_json, context + ": width");
    if (!height_json.isNull())
      height = numberKey(height_json, context + ": height");
    if ((width && *width <= 0) || (height && *height <= 0))
      throw Fmi::Exception(BCP, context + ": width and height must be positive");

    const bool has_contours = !contours_json.isNull();
    const bool has_overlay = !overlay_json.isNull();
    const bool has_map_background =
        background_json.isObject() && background_json.isMember("map");

    if ((!inside_json.isNull() && !inside_json.isObject()) ||
        (!outside_json.isNull() && !outside_json.isObject()))
      throw Fmi::Exception(BCP, context + ": 'inside' and 'outside' must be a shape (a Map)");

    if ((has_contours || has_overlay || has_map_background) && !area)
      throw Fmi::Exception(BCP, context + ": contours, overlay and a background map need an area");
    if (area && (!width || !height))
      throw Fmi::Exception(BCP, context + ": an area needs both width and height");

    Json::Value projection;
    if (area)
    {
      projection = areaProjection(*area, *width, *height);
      width_ = *width;
      height_ = *height;
    }

    Json::Value inner(Json::arrayValue);

    // Background
    if (!background_json.isNull())
    {
      if (!background_json.isObject())
        throw Fmi::Exception(BCP, context + ": 'background' must be an object");
      rejectUnknownKeys(background_json, {"symbol", "map", "attributes"}, context + " background");
      const bool has_symbol = background_json.isMember("symbol");
      if (has_symbol == has_map_background)
        throw Fmi::Exception(BCP,
                             context + ": the background needs exactly one of 'symbol' and 'map'");

      Json::Value layer(Json::objectValue);
      if (!partQid(qid, "background").empty())
        layer["qid"] = partQid(qid, "background");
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
        layer["layer_type"] = "map";
        layer["map"] = background_json["map"];
        layer["projection"] = projection;
      }
      if (background_json.isMember("attributes"))
        layer["attributes"] = background_json["attributes"];
      inner.append(layer);
    }

    // Contours
    if (has_contours)
    {
      if (!contours_json.isArray() || contours_json.empty())
        throw Fmi::Exception(BCP, context + ": 'contours' must be a non-empty array");
      std::set<std::string> used;
      std::size_t index = 0;
      for (const auto& entry : contours_json)
      {
        ++index;
        auto group = contourEntry(entry, index, qid, *area, projection, inside_json, outside_json, !at_json.isNull(), context);
        if (!qid.empty() && !used.insert(group["qid"].asString()).second)
          throw Fmi::Exception(BCP, context + ": two contours have the qid '" +
                                        group["qid"].asString() + "'");
        inner.append(group);
      }
    }

    // Overlay
    if (has_overlay)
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

    // The town items
    if (towns_json.isNull())
    {
      if (!items_json.isNull() || !times_json.isNull())
        throw Fmi::Exception(BCP, context + ": 'items' and 'times' need 'towns'");
    }
    else
    {
      const auto towns = readTowns(towns_json, area.has_value(), context);
      const auto times = readTimes(times_json, at_json, context);

      Json::Value cells(Json::arrayValue);
      const Json::Value items = items_json.isNull() ? defaultItems(show_json, context) : items_json;
      if (!items.isArray())
        throw Fmi::Exception(BCP, context + ": 'items' must be an array");
      for (const auto& item : items)
      {
        auto cell = cellOfItem(item, symbols_json, wind_symbols_json, theState, context);
        // The block-wide masks are combined with those of the item (all must hold)
        for (const auto& [name, block] : {std::make_pair("inside", &inside_json),
                                          std::make_pair("outside", &outside_json)})
          if (!block->isNull())
          {
            Json::Value list(Json::arrayValue);
            list.append(*block);
            if (cell.isMember(name))
            {
              if (cell[name].isArray())
                for (const auto& m : cell[name])
                  list.append(m);
              else
                list.append(cell[name]);
            }
            cell[name] = list;
          }
        cells.append(cell);
      }

      int index = 0;
      for (const auto& t : times)
      {
        index++;
        const std::string part = (times.size() == 1 ? "towns" : "towns" + Fmi::to_string(index));
        Json::Value layer(Json::objectValue);
        if (!partQid(qid, part).empty())
          layer["qid"] = partQid(qid, part);
        layer["layer_type"] = "pointgrid";
        if (!t.at.isNull())
          layer["at"] = t.at;
        if (area)
          layer["projection"] = projection;
        else if (!theProperties.projection.crs)
        {
          // Hand-placed towns need no projection of the product (a press product has only
          // press.page): the positions come from place and the data is read at the longitude and
          // latitude of the town. A geographic placeholder satisfies the pointgrid.
          Json::Value placeholder(Json::objectValue);
          placeholder["crs"] = "EPSG:4326";
          placeholder["bboxcrs"] = "EPSG:4326";
          placeholder["x1"] = -180;
          placeholder["y1"] = -90;
          placeholder["x2"] = 180;
          placeholder["y2"] = 90;
          placeholder["xsize"] = 360;
          placeholder["ysize"] = 180;
          layer["projection"] = placeholder;
        }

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
    }

    if (inner.empty())
      throw Fmi::Exception(
          BCP, context + ": the map has no parts: give a background, contours, overlay or towns");

    // Clipping to the block: on by default for contours, overlay and a drawn map background
    bool clip = !qid.empty() && (has_contours || has_overlay || has_map_background);
    if (!clip_json.isNull())
    {
      if (!clip_json.isBool())
        throw Fmi::Exception(BCP, context + ": 'clip' must be a boolean");
      clip = clip_json.asBool();
      if (clip && qid.empty())
        throw Fmi::Exception(BCP, context + ": 'clip' needs a qid");
      if (clip && !area)
        throw Fmi::Exception(BCP, context + ": 'clip' needs the block size (an area)");
    }
    if (clip)
    {
      if (!attributes.value("clip-path").empty())
        throw Fmi::Exception(BCP, context + ": 'clip' conflicts with attributes.clip-path");
      clip_id = qid + "_clip";
      attributes.add("clip-path", "url(#" + clip_id + ")");
    }

    layers.init(inner, theState, theConfig, *this);
    checkUniqueQids(layers);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

void WeatherMapLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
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
      clip_cdt["cdata"] =
          fmt::format(R"(<rect x="0" y="0" width="{}" height="{}"/>)", width_, height_);
      theLayersCdt.PushBack(clip_cdt);
    }

    layers.generate(theGlobals, theLayersCdt, theState);
    generateEnd(theLayersCdt, theState);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

std::size_t WeatherMapLayer::hash_value(const State& theState) const
{
  auto hash = GroupLayer::hash_value(theState);
  Fmi::hash_combine(hash, Fmi::hash_value(width_));
  Fmi::hash_combine(hash, Fmi::hash_value(height_));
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

    if (qid.empty())
      throw Fmi::Exception(BCP, "A superblock needs a qid: it prefixes the qids of the parts");

    DepthGuard guard;

    // The definition goes through the include expansion of the products (json: and ref:) before
    // the settings are substituted, so that substituted values cannot inject includes
    Json::Value raw = customerJson(theState, superBlockFile(name));
    {
      const auto root = customerRoot(theState.getConfig().rootDirectory(theState.useWms()),
                                     theState.getCustomer());
      defaultContourCss(raw, theState.getConfig().rootDirectory(theState.useWms()), root + "/layers/");
      Spine::JSON::preprocess(raw,
                              theState.getConfig().rootDirectory(theState.useWms()),
                              root + "/layers/",
                              theState.getPlugin().getJsonCache());
      Spine::JSON::dereference(raw);
    }
    const auto definition = parseSuperBlock(raw, name);
    const auto values = resolveSettings(definition, settings_json, name);
    Json::Value parts = substituteParameters(definition.layers, values, name);

    // The qids of the parts: <qid>.<part>, nested superblocks continue the chain
    if (!qid.empty())
      prefixQids(parts, qid);

    layers.init(parts, theState, theConfig, *this);
    checkUniqueQids(layers);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
// repeat
// ----------------------------------------------------------------------

void RepeatLayer::init(Json::Value& theJson,
                       const State& theState,
                       const Config& theConfig,
                       const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Repeat JSON is not a JSON object");

    const auto layers_json = JsonTools::remove(theJson, "layers");
    const auto times_json = JsonTools::remove(theJson, "times");
    const auto count_json = JsonTools::remove(theJson, "count");
    const auto grid_json = JsonTools::remove(theJson, "grid");
    const auto copies_json = JsonTools::remove(theJson, "copies");

    GroupLayer::init(theJson, theState, theConfig, theProperties);

    if (qid.empty())
      throw Fmi::Exception(BCP, "A repeat needs a qid: it names the qids of the copies");
    if (!layers_json.isArray())
      throw Fmi::Exception(BCP, "Repeat '" + qid + "': 'layers' must be an array");

    const auto plan = parseRepeat(times_json, count_json, grid_json, copies_json, qid);

    // Nested repeats: at most 1000 copies in all (the product of the counts)
    RepeatNestingGuard nesting(plan.count, qid);

    // An absolute time moves by the wall clock hours of the zone of the times entries
    std::string zone_name = plan.hour_tz;
    if (zone_name.empty())
      zone_name = (plan.localtime == "utc" ? std::string("UTC") : pressTimeZone(theState));
    const auto zone = Fmi::TimeZoneFactory::instance().time_zone_from_string(zone_name);
    const std::string name = qid;
    AbsoluteShift shift = [zone, name](const std::string& theTime, int theHours)
    {
      Fmi::DateTime t;
      try
      {
        t = Fmi::TimeParser::parse(theTime);
      }
      catch (...)
      {
        throw Fmi::Exception(BCP, "Repeat '" + name + "': cannot shift the time '" + theTime + "'");
      }
      const auto local = Fmi::LocalDateTime(t, zone).local_time() + Fmi::Hours(theHours);
      return Fmi::to_iso_string(localToUtc(local, zone));
    };

    Json::Value copies = expandRepeat(layers_json, plan, qid, shift, pressProductIds(theState));
    resolveRepeatTimes(copies, theState);

    layers.init(copies, theState, theConfig, *this);
    checkUniqueQids(layers);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

std::size_t RepeatLayer::hash_value(const State& theState) const
{
  try
  {
    // The copies are the inner layers: their times, places and overrides are in their hashes
    auto hash = GroupLayer::hash_value(theState);
    Fmi::hash_combine(hash, Fmi::hash_value(std::string("repeat v1")));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
