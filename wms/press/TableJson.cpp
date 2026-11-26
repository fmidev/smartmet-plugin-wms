#include "press/TableJson.h"
#include "press/TimeFormat.h"
#include "Config.h"
#include "JsonTools.h"
#include <macgyver/Exception.h>
#include <cmath>
#include <macgyver/TimeZoneFactory.h>
#include <timeseries/ParameterFactory.h>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
namespace TableJson
{
namespace
{
bool getBool(const Json::Value& theJson, const char* theName, bool theDefault)
{
  const auto& j = theJson[theName];
  if (j.isNull())
    return theDefault;
  if (!j.isBool())
    throw Fmi::Exception(BCP, std::string("Table layer: '") + theName + "' must be a boolean");
  return j.asBool();
}

// An array of two integers
std::pair<int, int> getIntPair(const Json::Value& theJson, const char* theName)
{
  const auto& j = theJson[theName];
  if (!j.isArray() || j.size() != 2 || !j[0].isInt() || !j[1].isInt())
    throw Fmi::Exception(
        BCP, std::string("Table layer: '") + theName + "' must be an array of two integers");
  return {j[0].asInt(), j[1].asInt()};
}

Modifier parseFunction(const std::string& theName)
{
  if (theName == "max")
    return Modifier::Max;
  if (theName == "min")
    return Modifier::Min;
  if (theName == "mean")
    return Modifier::Mean;
  if (theName == "sum")
    return Modifier::Sum;
  throw Fmi::Exception(BCP, "Table layer: unknown aggregate function '" + theName + "'");
}

}  // namespace

std::vector<ClassRule> parseClasses(const Json::Value& theJson, const std::string& theLayerName)
{
  std::vector<ClassRule> rules;
  if (theJson.isNull())
    return rules;
  if (!theJson.isArray())
    throw Fmi::Exception(BCP, theLayerName + ": 'classes' must be an array");
  for (const auto& c : theJson)
  {
    checkKeys(c, {"lolimit", "hilimit", "negative", "class"}, "classes");
    ClassRule rule;
    if (c.isMember("lolimit"))
      rule.lolimit = getDouble(c, "lolimit", 0);
    if (c.isMember("hilimit"))
      rule.hilimit = getDouble(c, "hilimit", 0);
    if (c.isMember("negative"))
      rule.negative = getBool(c, "negative", false);
    rule.css_class = getString(c, "class");
    rules.push_back(rule);
  }
  return rules;
}

namespace
{
std::vector<TextRule> parseTexts(const Json::Value& theJson, bool theCircular)
{
  if (!theJson.isArray() || theJson.empty())
    throw Fmi::Exception(BCP, "Table layer: text cell needs a non-empty 'texts' array");
  std::vector<TextRule> rules;
  for (const auto& t : theJson)
  {
    checkKeys(t, {"value", "lolimit", "hilimit", "text", "class"}, "texts");
    TextRule rule;
    if (t.isMember("value"))
      rule.value = getDouble(t, "value", 0);
    if (t.isMember("lolimit"))
      rule.lolimit = getDouble(t, "lolimit", 0);
    if (t.isMember("hilimit"))
      rule.hilimit = getDouble(t, "hilimit", 0);
    if (rule.value && (rule.lolimit || rule.hilimit))
      throw Fmi::Exception(BCP, "Table layer: texts entry has both 'value' and limits");
    if (rule.lolimit && rule.hilimit && *rule.lolimit > *rule.hilimit && !theCircular)
      throw Fmi::Exception(BCP, "Table layer: texts entry has lolimit > hilimit without 'circular'")
          .addParameter("lolimit", std::to_string(*rule.lolimit))
          .addParameter("hilimit", std::to_string(*rule.hilimit));

    const auto& text = t["text"];
    if (text.isString())
      rule.text["default"] = text.asString();
    else if (text.isObject() && !text.empty())
      for (const auto& lang : text.getMemberNames())
        rule.text[lang] = getString(text, lang.c_str());
    else
      throw Fmi::Exception(BCP,
                           "Table layer: texts entry needs 'text' as a string or an object of "
                           "translations");
    rule.css_class = getString(t, "class");
    rules.push_back(rule);
  }
  return rules;
}

}  // namespace

void checkKeys(const Json::Value& theJson,
               const std::set<std::string>& theAllowed,
               const std::string& theContext)
{
  if (!theJson.isObject())
    throw Fmi::Exception(BCP, "Table layer: '" + theContext + "' must be a JSON object");
  for (const auto& name : theJson.getMemberNames())
    if (theAllowed.count(name) == 0)
      throw Fmi::Exception(BCP, "Table layer: unknown setting '" + name + "' in " + theContext);
}

double getDouble(const Json::Value& theJson, const char* theName, double theDefault)
{
  const auto& j = theJson[theName];
  if (j.isNull())
    return theDefault;
  if (!j.isNumeric())
    throw Fmi::Exception(BCP, std::string("Table layer: '") + theName + "' must be a number");
  return j.asDouble();
}

std::string getString(const Json::Value& theJson, const char* theName)
{
  const auto& j = theJson[theName];
  if (j.isNull())
    return {};
  if (!j.isString())
    throw Fmi::Exception(BCP, std::string("Table layer: '") + theName + "' must be a string");
  return j.asString();
}

TableLayer::Header parseHeader(const Json::Value& theJson, const std::string& theName)
{
  TableLayer::Header h;
  if (theJson.isNull())
    return h;
  checkKeys(theJson, {"class", "dx", "dy", "format", "draw", "tz", "tz_location"}, theName);
  h.css_class = getString(theJson, "class");
  h.dx = getDouble(theJson, "dx", 0);
  h.dy = getDouble(theJson, "dy", 0);
  if (theJson.isMember("format"))
    h.format = getString(theJson, "format");
  h.draw = getBool(theJson, "draw", true);
  if (theJson.isMember("tz"))
  {
    h.tz = getString(theJson, "tz");
    if (h.tz->empty())
      throw Fmi::Exception(BCP, "Table layer: '" + theName + ".tz' must not be empty");
  }
  if (theJson.isMember("tz_location"))
  {
    const auto& j = theJson["tz_location"];
    if (!j.isInt() || j.asInt() < 0)
      throw Fmi::Exception(
          BCP, "Table layer: '" + theName + ".tz_location' must be a non-negative integer");
    h.tz_location = j.asInt();
  }
  return h;
}

LocalTimeMode parseLocalTime(const std::string& theName)
{
  if (theName == "utc")
    return LocalTimeMode::Utc;
  if (theName == "product")
    return LocalTimeMode::Product;
  if (theName == "station")
    return LocalTimeMode::Station;
  if (theName == "legacy")
    return LocalTimeMode::Legacy;
  throw Fmi::Exception(BCP, "Table layer: unknown localtime '" + theName + "'");
}

TableLocation parseLocation(const Json::Value& theJson,
                            bool thePlace,
                            bool theOffset,
                            bool theFmisid)
{
  std::set<std::string> keys{"name", "display", "longitude", "latitude", "tz"};
  if (thePlace)
    keys.insert("place");
  if (theOffset)
  {
    keys.insert("dx");
    keys.insert("dy");
  }
  if (theFmisid)
    keys.insert("fmisid");
  checkKeys(theJson, keys, "locations");
  TableLocation loc;
  loc.name = getString(theJson, "name");
  loc.dx = getDouble(theJson, "dx", 0);
  loc.dy = getDouble(theJson, "dy", 0);
  if (!theJson.isMember("longitude") || !theJson.isMember("latitude"))
    throw Fmi::Exception(BCP, "Table layer: location '" + loc.name + "' needs coordinates");
  loc.longitude = getDouble(theJson, "longitude", 0);
  loc.latitude = getDouble(theJson, "latitude", 0);
  if (theJson.isMember("tz"))
    loc.tz = getString(theJson, "tz");
  if (theJson.isMember("fmisid"))
  {
    const auto& fmisid = theJson["fmisid"];
    if (!fmisid.isInt() || fmisid.asInt() <= 0)
      throw Fmi::Exception(
          BCP, "Chart layer: location '" + loc.name + "' fmisid must be a positive integer");
    loc.fmisid = fmisid.asInt();
  }
  const auto& place = theJson["place"];
  if (!place.isNull())
  {
    checkKeys(place, {"longitude", "latitude", "x", "y", "dx", "dy"}, "place");
    const bool lonlat = place.isMember("longitude") || place.isMember("latitude");
    const bool xy = place.isMember("x") || place.isMember("y");
    const bool offset = place.isMember("dx") || place.isMember("dy");
    // Only dx and dy: the data point and an offset
    if ((lonlat && xy) || (!lonlat && !xy && !offset))
      throw Fmi::Exception(BCP,
                           "Table layer: 'place' needs either longitude and latitude or x and y")
          .addParameter("location", loc.name);
    loc.place_dx = getDouble(place, "dx", 0);
    loc.place_dy = getDouble(place, "dy", 0);
    if (lonlat)
    {
      if (!place.isMember("longitude") || !place.isMember("latitude"))
        throw Fmi::Exception(BCP, "Table layer: 'place' needs both longitude and latitude")
            .addParameter("location", loc.name);
      loc.place = NFmiPoint(getDouble(place, "longitude", 0), getDouble(place, "latitude", 0));
    }
    else if (xy)
    {
      if (!place.isMember("x") || !place.isMember("y"))
        throw Fmi::Exception(BCP, "Table layer: 'place' needs both x and y")
            .addParameter("location", loc.name);
      loc.page_xy = std::make_pair(getDouble(place, "x", 0), getDouble(place, "y", 0));
    }
  }
  const auto& display = theJson["display"];
  if (!display.isNull())
  {
    if (!display.isObject())
      throw Fmi::Exception(BCP, "Table layer: location 'display' must be a JSON object");
    for (const auto& lang : display.getMemberNames())
      loc.display[lang] = getString(display, lang.c_str());
  }
  return loc;
}

TableLayer::Times parseTimes(const Json::Value& theJson)
{
  checkKeys(theJson, {"days", "hour", "hours", "localtime"}, "times");
  TableLayer::Times times;
  const auto& days = theJson["days"];
  if (!days.isArray() || days.empty())
    throw Fmi::Exception(BCP, "Table layer: 'times.days' must be a non-empty array");
  for (const auto& d : days)
  {
    if (!d.isInt())
      throw Fmi::Exception(BCP, "Table layer: 'times.days' must contain integers");
    times.days.push_back(d.asInt());
  }
  const auto& hour = theJson["hour"];
  if (!hour.isNull())
  {
    if (!hour.isInt() || hour.asInt() < 0 || hour.asInt() > 23)
      throw Fmi::Exception(BCP, "Table layer: 'times.hour' must be an integer in the range 0-23");
    times.hour = hour.asInt();
  }
  const auto& hours = theJson["hours"];
  if (!hours.isNull())
  {
    if (!hour.isNull())
      throw Fmi::Exception(BCP, "Table layer: 'times' has both 'hour' and 'hours'");
    if (!hours.isArray() || hours.size() != days.size())
      throw Fmi::Exception(BCP, "Table layer: 'times.hours' must be an array as long as 'days'");
    for (const auto& h : hours)
    {
      if (!h.isInt() || h.asInt() < 0 || h.asInt() > 23)
        throw Fmi::Exception(BCP, "Table layer: 'times.hours' must contain integers 0-23");
      times.hours.push_back(h.asInt());
    }
  }
  if (theJson.isMember("localtime"))
    times.localtime = parseLocalTime(getString(theJson, "localtime"));
  return times;
}

AtTime parseAt(const Json::Value& theJson, const std::string& theLayerName)
{
  AtTime t;
  if (theJson.isNull())
    return t;
  checkKeys(theJson, {"day", "hour", "localtime"}, "at");
  const auto& day = theJson["day"];
  if (!day.isNull())
  {
    if (!day.isInt())
      throw Fmi::Exception(BCP, theLayerName + ": 'at.day' must be an integer");
    t.day = day.asInt();
  }
  const auto& hour = theJson["hour"];
  if (!hour.isNull())
  {
    if (!hour.isInt() || hour.asInt() < 0 || hour.asInt() > 23)
      throw Fmi::Exception(BCP, theLayerName + ": 'at.hour' must be an integer in the range 0-23");
    t.hour = hour.asInt();
  }
  if (theJson.isMember("localtime"))
    t.localtime = parseLocalTime(getString(theJson, "localtime"));
  return t;
}

TableLayer::Aggregate parseAggregate(const Json::Value& theJson)
{
  checkKeys(
      theJson,
      {"function", "hours", "relative", "years", "backup_day", "allow_missing", "temp_not_mean"},
      "aggregate");
  TableLayer::Aggregate agg;
  agg.function = parseFunction(getString(theJson, "function"));
  const auto hours = getIntPair(theJson, "hours");
  agg.hours = HourWindow{hours.first, hours.second, getBool(theJson, "relative", false)};
  // Same validity rule as resolveWindow, but reported at init
  if (agg.hours.first > agg.hours.last || agg.hours.first < -23)
    throw Fmi::Exception(BCP, "Table layer: invalid aggregate hours")
        .addParameter("first", std::to_string(agg.hours.first))
        .addParameter("last", std::to_string(agg.hours.last));
  if (theJson.isMember("years"))
    agg.years = getIntPair(theJson, "years");
  agg.backup_day = getBool(theJson, "backup_day", false);
  agg.rules.allow_missing = getBool(theJson, "allow_missing", false);
  agg.rules.temp_not_mean = getBool(theJson, "temp_not_mean", false);
  return agg;
}

namespace
{
// The 'scale' and 'rotate' keys of symbol and multisymbol cells
void parseSymbolOptions(TableLayer::Cell& theCell, const Json::Value& theJson)
{
  if (theJson.isMember("scale"))
    theCell.scale = getDouble(theJson, "scale", 1);
  if (theJson.isMember("rotate"))
  {
    const auto& rotate = theJson["rotate"];
    checkKeys(rotate, {"parameter", "offset", "north"}, "rotate");
    CellRotate r;
    r.parameter = getString(rotate, "parameter");
    if (r.parameter.empty())
      throw Fmi::Exception(BCP, "Table layer: " + theCell.type + " cell rotate needs a parameter");
    r.param =
        static_cast<FmiParameterName>(TS::ParameterFactory::instance().parse(r.parameter).number());
    r.offset = getDouble(rotate, "offset", 0);
    if (rotate.isMember("north"))
    {
      const auto& north = rotate["north"];
      if (!north.isString() || (north.asString() != "grid" && north.asString() != "true"))
        throw Fmi::Exception(BCP, "Table layer: rotate 'north' must be 'grid' or 'true'");
      r.true_north = (north.asString() == "true");
    }
    theCell.rotate = r;
  }
}

// A non-empty array of non-negative integers, empty if the key is not given
std::vector<int> parseIndexes(const Json::Value& theJson, const char* theName)
{
  std::vector<int> ret;
  if (!theJson.isMember(theName))
    return ret;
  const auto& j = theJson[theName];
  if (!j.isArray() || j.empty())
    throw Fmi::Exception(
        BCP, std::string("Table layer: '") + theName + "' must be a non-empty array of indexes");
  for (const auto& i : j)
  {
    if (!i.isInt() || i.asInt() < 0)
      throw Fmi::Exception(
          BCP, std::string("Table layer: '") + theName + "' must contain non-negative integers");
    ret.push_back(i.asInt());
  }
  return ret;
}

// The parameters and the inline 'rules' or the shared 'table' of a multisymbol cell
void parseMultiSymbol(TableLayer::Cell& theCell, const Json::Value& theJson)
{
  const auto& params = theJson["parameters"];
  if (!params.isArray() || params.empty())
    throw Fmi::Exception(BCP, "Table layer: multisymbol cell needs a non-empty 'parameters' array");
  for (const auto& p : params)
  {
    if (!p.isString() || p.asString().empty())
      throw Fmi::Exception(BCP, "Table layer: multisymbol cell parameters must be names");
    theCell.parameters.push_back(p.asString());
    theCell.params.push_back(static_cast<FmiParameterName>(
        TS::ParameterFactory::instance().parse(p.asString()).number()));
  }

  // One aggregate block for every parameter, or an array with one entry (block or null) each
  if (theJson.isMember("aggregate"))
  {
    const auto& j = theJson["aggregate"];
    if (j.isArray())
    {
      if (j.size() != theCell.parameters.size())
        throw Fmi::Exception(BCP,
                             "Table layer: multisymbol 'aggregate' array must have one entry per "
                             "parameter");
      for (const auto& a : j)
      {
        if (a.isNull())
          theCell.aggregates.emplace_back();
        else
          theCell.aggregates.emplace_back(parseAggregate(a));
      }
    }
    else
      theCell.aggregates.assign(theCell.parameters.size(), parseAggregate(j));
    bool any = false;
    for (const auto& a : theCell.aggregates)
      any = any || a.has_value();
    if (!any)
      theCell.aggregates.clear();
  }

  const bool has_rules = theJson.isMember("rules");
  const bool has_table = theJson.isMember("table");
  if (has_rules == has_table)
    throw Fmi::Exception(BCP, "Table layer: multisymbol cell needs either 'rules' or 'table'");
  if (has_rules)
    theCell.rules = parseMultiRules(
        theJson["rules"], theCell.parameters.size(), "Table layer: multisymbol cell");
  else
  {
    if (!theJson["table"].isString())
      throw Fmi::Exception(BCP, "Table layer: multisymbol cell 'table' must be a string");
    theCell.table = theJson["table"].asString();
    multiTablePath(theCell.table);  // validates the name
  }

  if (theJson.isMember("missing_symbol"))
  {
    const auto& j = theJson["missing_symbol"];
    if (!j.isString() || j.asString().empty())
      throw Fmi::Exception(BCP, "Table layer: multisymbol 'missing_symbol' must be a symbol name");
    theCell.missing_symbol = j.asString();
  }

  if (theJson.isMember("night"))
  {
    const auto& night = theJson["night"];
    checkKeys(night, {"suffix"}, "night");
    theCell.night_suffix = "_night";
    if (night.isMember("suffix"))
    {
      const auto& j = night["suffix"];
      if (!j.isString() || j.asString().empty())
        throw Fmi::Exception(BCP, "Table layer: multisymbol 'night.suffix' must be a string");
      theCell.night_suffix = j.asString();
    }
  }
}
}  // namespace

TableLayer::Cell parseCell(Json::Value& theJson, const Config& theConfig)
{
  TableLayer::Cell cell;
  cell.type = getString(theJson, "type");
  if (cell.type.empty())
    cell.type = "number";

  // The keys of every cell type
  const std::set<std::string> common{"type",        "class",       "dx",     "dy",
                                     "active_rows", "active_columns", "inside", "outside",
                                     "intersect"};
  auto keys = [&common](std::set<std::string> theKeys)
  {
    theKeys.insert(common.begin(), common.end());
    return theKeys;
  };

  if (cell.type == "number")
    checkKeys(
        theJson, keys({"parameter", "format", "classes", "missing", "aggregate", "factor", "isoline_label"}),
        "number cell");
  else if (cell.type == "symbol")
    checkKeys(theJson,
              keys({"parameter",
                    "scale",
                    "rotate",
                    "symbols",
                    "classes",
                    "missing",
                    "missing_symbol",
                    "aggregate",
                    "factor",
                    "isoline_label"}),
              "symbol cell");
  else if (cell.type == "text")
    checkKeys(theJson,
              keys({"parameter",
                    "texts",
                    "circular",
                    "classes",
                    "missing",
                    "aggregate",
                    "factor",
                    "isoline_label"}),
              "text cell");
  else if (cell.type == "multisymbol")
  {
    checkKeys(theJson,
              keys({"parameters",
                    "aggregate",
                    "rules",
                    "table",
                    "scale",
                    "rotate",
                    "missing_symbol",
                    "night",
                    "factor"}),
              "multisymbol cell");
    parseMultiSymbol(cell, theJson);
  }
  else if (cell.type == "name")
    checkKeys(theJson, keys({"time_suffix"}), "name cell");
  else if (cell.type == "constant")
    checkKeys(theJson, keys({"text"}), "constant cell");
  else if (cell.type == "time")
    checkKeys(theJson, keys({"format", "language", "tz"}), "time cell");
  else
    throw Fmi::Exception(BCP, "Table layer: unknown cell type '" + cell.type + "'");

  if (theJson.isMember("factor"))
  {
    const auto& j = theJson["factor"];
    if (!j.isNumeric() || !std::isfinite(j.asDouble()) || j.asDouble() == 0)
      throw Fmi::Exception(BCP, "Table layer: cell 'factor' must be a finite non-zero number");
    cell.factor = j.asDouble();
  }
  if (theJson.isMember("isoline_label"))
    cell.isoline_label = IsolineLabelSpec::parse(theJson["isoline_label"]);
  cell.active_rows = parseIndexes(theJson, "active_rows");
  cell.active_columns = parseIndexes(theJson, "active_columns");
  for (const auto& [name, target] : {std::make_pair("inside", &cell.mask_inside),
                                     std::make_pair("outside", &cell.mask_outside),
                                     std::make_pair("intersect", &cell.mask_intersect)})
    if (theJson.isMember(name))
    {
      const auto& j = theJson[name];
      if (!j.isObject() && !(j.isArray() && !j.empty()))
        throw Fmi::Exception(BCP, std::string("Pointgrid layer: cell '") + name +
                                      "' must be an object or a non-empty array of them");
      *target = j;
    }

  if (cell.type == "constant")
  {
    // A constant text (qdpress #Text in #Parameters): the one catch-all text rule
    cell.css_class = getString(theJson, "class");
    cell.dx = getDouble(theJson, "dx", 0);
    cell.dy = getDouble(theJson, "dy", 0);
    cell.format.init(cell.format_json, nullptr);
    Json::Value rule(Json::objectValue);
    if (!theJson.isMember("text"))
      throw Fmi::Exception(BCP, "Table layer: constant cell needs 'text'");
    rule["text"] = theJson["text"];
    Json::Value rules(Json::arrayValue);
    rules.append(rule);
    cell.texts = parseTexts(rules, false);
    return cell;
  }

  if (cell.type == "name")
  {
    cell.css_class = getString(theJson, "class");
    cell.dx = getDouble(theJson, "dx", 0);
    cell.dy = getDouble(theJson, "dy", 0);
    cell.format.init(cell.format_json, nullptr);
    if (theJson.isMember("time_suffix"))
    {
      // The time of the cell after the name, formatted as in a time cell
      const auto& suffix = theJson["time_suffix"];
      checkKeys(suffix, {"format", "language", "tz", "hours"}, "name cell time_suffix");
      if (suffix.isMember("hours"))
      {
        if (!suffix["hours"].isInt())
          throw Fmi::Exception(BCP, "Table layer: name cell time_suffix hours must be an integer");
        cell.name_time_shift = suffix["hours"].asInt();
      }
      if (!suffix.isMember("format"))
        throw Fmi::Exception(BCP, "Table layer: name cell time_suffix needs a format");
      cell.name_time = true;
      cell.time_format = getString(suffix, "format");
      checkTimeFormat(cell.time_format);
      if (suffix.isMember("language"))
      {
        cell.language = getString(suffix, "language");
        checkLanguage(*cell.language);
      }
      if (suffix.isMember("tz"))
      {
        cell.tz = getString(suffix, "tz");
        if (cell.tz->empty())
          throw Fmi::Exception(BCP, "Table layer: name cell time_suffix tz must not be empty");
        if (*cell.tz != legacy_tz)
          Fmi::TimeZoneFactory::instance().time_zone_from_string(*cell.tz);  // throws if unknown
      }
    }
    return cell;
  }

  if (cell.type == "time")
  {
    cell.css_class = getString(theJson, "class");
    cell.dx = getDouble(theJson, "dx", 0);
    cell.dy = getDouble(theJson, "dy", 0);
    cell.format.init(cell.format_json, nullptr);
    if (theJson.isMember("format"))
      cell.time_format = getString(theJson, "format");
    checkTimeFormat(cell.time_format);
    if (theJson.isMember("language"))
    {
      cell.language = getString(theJson, "language");
      checkLanguage(*cell.language);
    }
    if (theJson.isMember("tz"))
    {
      cell.tz = getString(theJson, "tz");
      if (cell.tz->empty())
        throw Fmi::Exception(BCP, "Table layer: time cell 'tz' must not be empty");
      if (*cell.tz != legacy_tz)
        Fmi::TimeZoneFactory::instance().time_zone_from_string(*cell.tz);  // throws if unknown
    }
    return cell;
  }

  if (cell.type == "multisymbol")
  {
    cell.css_class = getString(theJson, "class");
    cell.dx = getDouble(theJson, "dx", 0);
    cell.dy = getDouble(theJson, "dy", 0);
    cell.format.init(cell.format_json, nullptr);
    parseSymbolOptions(cell, theJson);
    return cell;
  }

  cell.parameter = getString(theJson, "parameter");
  if (cell.parameter.empty())
    throw Fmi::Exception(BCP, "Table layer: " + cell.type + " cell needs a parameter");
  cell.param = static_cast<FmiParameterName>(
      TS::ParameterFactory::instance().parse(cell.parameter).number());

  cell.css_class = getString(theJson, "class");
  cell.dx = getDouble(theJson, "dx", 0);
  cell.dy = getDouble(theJson, "dy", 0);
  cell.format_json = theJson["format"];
  cell.format.init(cell.format_json, nullptr);
  cell.classes = parseClasses(theJson["classes"]);

  const auto& missing = theJson["missing"];
  if (!missing.isNull())
  {
    checkKeys(missing, {"text", "class"}, "missing");
    if (missing.isMember("text"))
      cell.missing_text = getString(missing, "text");
    cell.missing_class = getString(missing, "class");
  }

  if (theJson.isMember("aggregate"))
    cell.aggregate = parseAggregate(theJson["aggregate"]);

  if (cell.type == "symbol")
  {
    parseSymbolOptions(cell, theJson);
    auto& symbols = theJson["symbols"];
    if (!symbols.isArray() || symbols.empty())
      throw Fmi::Exception(BCP, "Table layer: symbol cell needs a non-empty 'symbols' array");
    JsonTools::extract_array("symbols", cell.symbols, symbols, theConfig);
    if (theJson.isMember("missing_symbol"))
    {
      const auto& j = theJson["missing_symbol"];
      if (!j.isString() || j.asString().empty())
        throw Fmi::Exception(BCP,
                             "Table layer: symbol cell 'missing_symbol' must be a symbol name");
      cell.missing_symbol = j.asString();
    }
  }
  if (cell.type == "text")
  {
    if (theJson.isMember("circular"))
    {
      cell.circular = getDouble(theJson, "circular", 0);
      if (*cell.circular <= 0)
        throw Fmi::Exception(BCP, "Table layer: 'circular' must be positive");
    }
    cell.texts = parseTexts(theJson["texts"], cell.circular.has_value());
  }
  return cell;
}

}  // namespace TableJson
}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
