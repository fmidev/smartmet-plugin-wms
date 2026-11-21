#include "press/TableLayer.h"
#include "Config.h"
#include "Hash.h"
#include "JsonTools.h"
#include "State.h"
#include "press/Aggregation.h"
#include "press/Settings.h"
#include "press/TimeFormat.h"
#include <ctpp2/CDT.hpp>
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeZoneFactory.h>
#include <newbase/NFmiFastQueryInfo.h>
#include <timeseries/ParameterFactory.h>
#include <memory>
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
// Unknown keys are errors: the JSON is written by the qdpress converter, and a typo would
// otherwise silently change the table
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

// SVG coordinate with at most two decimals
std::string coord(double theValue)
{
  auto s = fmt::format("{:.2f}", theValue);
  while (s.back() == '0')
    s.pop_back();
  if (s.back() == '.')
    s.pop_back();
  if (s == "-0")
    s = "0";
  return s;
}

CTPP::CDT element(const std::string& theTag, const std::string& theClass)
{
  CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
  cdt["start"] = "<" + theTag;
  cdt["end"] = "/>";
  cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
  if (!theClass.empty())
    cdt["attributes"]["class"] = Fmi::safexmlescape(theClass);
  return cdt;
}

CTPP::CDT text(double theX, double theY, const std::string& theClass, const std::string& theText)
{
  auto cdt = element("text", theClass);
  cdt["attributes"]["x"] = coord(theX);
  cdt["attributes"]["y"] = coord(theY);
  cdt["end"] = ">" + Fmi::safexmlescape(theText) + "</text>";
  return cdt;
}

TableLayer::Header parseHeader(const Json::Value& theJson, const std::string& theName)
{
  TableLayer::Header h;
  if (theJson.isNull())
    return h;
  checkKeys(theJson, {"class", "dx", "dy", "format"}, theName);
  h.css_class = getString(theJson, "class");
  h.dx = getDouble(theJson, "dx", 0);
  h.dy = getDouble(theJson, "dy", 0);
  if (theJson.isMember("format"))
    h.format = getString(theJson, "format");
  return h;
}

TableLocation parseLocation(const Json::Value& theJson)
{
  checkKeys(theJson, {"name", "display", "longitude", "latitude", "tz"}, "locations");
  TableLocation loc;
  loc.name = getString(theJson, "name");
  if (!theJson.isMember("longitude") || !theJson.isMember("latitude"))
    throw Fmi::Exception(BCP, "Table layer: location '" + loc.name + "' needs coordinates");
  loc.longitude = getDouble(theJson, "longitude", 0);
  loc.latitude = getDouble(theJson, "latitude", 0);
  if (theJson.isMember("tz"))
    loc.tz = getString(theJson, "tz");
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

TableLayer::Cell parseCell(const Json::Value& theJson)
{
  checkKeys(theJson, {"type", "parameter", "dx", "dy", "format", "classes", "missing"}, "cells");
  TableLayer::Cell cell;
  cell.type = getString(theJson, "type");
  if (cell.type.empty())
    cell.type = "number";
  if (cell.type != "number")
    throw Fmi::Exception(BCP, "Table layer: unknown cell type '" + cell.type + "'");
  cell.parameter = getString(theJson, "parameter");
  if (cell.parameter.empty())
    throw Fmi::Exception(BCP, "Table layer: number cell needs a parameter");
  cell.dx = getDouble(theJson, "dx", 0);
  cell.dy = getDouble(theJson, "dy", 0);
  cell.format_json = theJson["format"];
  cell.format.init(cell.format_json, nullptr);

  const auto& classes = theJson["classes"];
  if (!classes.isNull())
  {
    if (!classes.isArray())
      throw Fmi::Exception(BCP, "Table layer: cell 'classes' must be an array");
    for (const auto& c : classes)
    {
      checkKeys(c, {"lolimit", "hilimit", "negative", "class"}, "classes");
      ClassRule rule;
      if (c.isMember("lolimit"))
        rule.lolimit = getDouble(c, "lolimit", 0);
      if (c.isMember("hilimit"))
        rule.hilimit = getDouble(c, "hilimit", 0);
      if (c.isMember("negative"))
      {
        if (!c["negative"].isBool())
          throw Fmi::Exception(BCP, "Table layer: 'negative' must be a boolean");
        rule.negative = c["negative"].asBool();
      }
      rule.css_class = getString(c, "class");
      cell.classes.push_back(rule);
    }
  }

  const auto& missing = theJson["missing"];
  if (!missing.isNull())
  {
    checkKeys(missing, {"text", "class"}, "missing");
    if (missing.isMember("text"))
      cell.missing_text = getString(missing, "text");
    cell.missing_class = getString(missing, "class");
  }
  return cell;
}

TableLayer::LocalTime parseLocalTime(const std::string& theName)
{
  if (theName == "utc")
    return TableLayer::LocalTime::Utc;
  if (theName == "product")
    return TableLayer::LocalTime::Product;
  if (theName == "station")
    return TableLayer::LocalTime::Station;
  if (theName == "legacy")
    return TableLayer::LocalTime::Legacy;
  throw Fmi::Exception(BCP, "Table layer: unknown localtime '" + theName + "'");
}

std::size_t hash_header(const TableLayer::Header& theHeader)
{
  auto hash = Fmi::hash_value(theHeader.css_class);
  Fmi::hash_combine(hash, Fmi::hash_value(theHeader.dx));
  Fmi::hash_combine(hash, Fmi::hash_value(theHeader.dy));
  Fmi::hash_combine(hash, Fmi::hash_value(theHeader.format));
  return hash;
}

}  // namespace

// Per request state of the table generation
struct TableLayer::Context
{
  std::string language;
  LocalTime localtime = LocalTime::Product;
  Fmi::Date product_date;  // the date of the valid time in the press time zone
  Fmi::TimeZonePtr product_tz;
  std::shared_ptr<NFmiFastQueryInfo> info;
  std::vector<NumberFormat> formats;  // per cell, with the page defaults
  std::vector<FmiParameterName> params;
};

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void TableLayer::init(Json::Value& theJson,
                      const State& theState,
                      const Config& theConfig,
                      const Properties& theProperties)
{
  try
  {
    requireEnabled(theConfig, "table");

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Table-layer JSON is not a JSON object");

    Layer::init(theJson, theState, theConfig, theProperties);

    type = "table";

    JsonTools::remove_double(geometry.x, theJson, "x");
    JsonTools::remove_double(geometry.y, theJson, "y");

    auto json = JsonTools::remove(theJson, "locations");
    if (!json.isArray() || json.empty())
      throw Fmi::Exception(BCP, "Table layer: 'locations' must be a non-empty array");
    for (const auto& j : json)
      locations.push_back(parseLocation(j));

    json = JsonTools::remove(theJson, "times");
    checkKeys(json, {"days", "hour", "localtime"}, "times");
    if (!json["days"].isArray() || json["days"].empty())
      throw Fmi::Exception(BCP, "Table layer: 'times.days' must be a non-empty array");
    for (const auto& d : json["days"])
      times.days.push_back(d.asInt());
    times.hour = static_cast<int>(getDouble(json, "hour", 12));
    if (times.hour < 0 || times.hour > 23)
      throw Fmi::Exception(BCP, "Table layer: 'times.hour' must be in the range 0-23");
    if (json.isMember("localtime"))
      times.localtime = parseLocalTime(getString(json, "localtime"));

    json = JsonTools::remove(theJson, "geometry");
    checkKeys(
        json,
        {"row_height", "column_width", "header_column_width", "header_row_height", "transpose"},
        "geometry");
    geometry.row_height = getDouble(json, "row_height", 0);
    geometry.column_width = getDouble(json, "column_width", 0);
    geometry.header_column_width = getDouble(json, "header_column_width", 0);
    geometry.header_row_height = getDouble(json, "header_row_height", 0);
    geometry.transpose = json.get("transpose", false).asBool();
    if (geometry.row_height <= 0 || geometry.column_width <= 0)
      throw Fmi::Exception(BCP, "Table layer: row_height and column_width must be positive");

    row_header = parseHeader(JsonTools::remove(theJson, "row_header"), "row_header");
    column_header = parseHeader(JsonTools::remove(theJson, "column_header"), "column_header");

    json = JsonTools::remove(theJson, "stripes");
    if (!json.isNull())
    {
      checkKeys(json, {"every", "offset", "class"}, "stripes");
      stripes.every = static_cast<int>(getDouble(json, "every", 0));
      stripes.offset = static_cast<int>(getDouble(json, "offset", 0));
      stripes.css_class = getString(json, "class");
    }

    json = JsonTools::remove(theJson, "grid");
    if (!json.isNull())
    {
      checkKeys(json, {"vertical", "horizontal", "class"}, "grid");
      grid.vertical = json.get("vertical", false).asBool();
      grid.horizontal = json.get("horizontal", false).asBool();
      grid.css_class = getString(json, "class");
    }

    json = JsonTools::remove(theJson, "cells");
    if (!json.isNull())
    {
      if (!json.isArray())
        throw Fmi::Exception(BCP, "Table layer: 'cells' must be an array");
      for (const auto& j : json)
        cells.push_back(parseCell(j));
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The local time mode, the default depends on the page compatibility
 */
// ----------------------------------------------------------------------

TableLayer::LocalTime TableLayer::localTimeMode(const Settings& thePage) const
{
  if (times.localtime)
    return *times.localtime;
  return (thePage.compat == Compat::Qdpress ? LocalTime::Legacy : LocalTime::Product);
}

// ----------------------------------------------------------------------
/*!
 * \brief The UTC time of a cell
 *
 * The date is the product day plus the day offset, the hour is in the chosen local time.
 */
// ----------------------------------------------------------------------

Fmi::DateTime TableLayer::cellTime(const Context& theContext,
                                   const TableLocation& /* theLocation */,
                                   std::size_t theTime) const
{
  const auto date = theContext.product_date + times.days.at(theTime);
  const auto hour = Fmi::Hours(times.hour);

  switch (theContext.localtime)
  {
    case LocalTime::Utc:
      return Fmi::DateTime(date, hour);
    case LocalTime::Product:
      return Fmi::LocalDateTime(date, hour, theContext.product_tz).utc_time();
    case LocalTime::Station:
    case LocalTime::Legacy:
      break;
  }
  throw Fmi::Exception(BCP, "Table layer: localtime 'station' and 'legacy' are not yet supported");
}

// ----------------------------------------------------------------------
/*!
 * \brief The time shown in a time header
 */
// ----------------------------------------------------------------------

Fmi::LocalDateTime TableLayer::headerTime(const Context& theContext, std::size_t theTime) const
{
  // The time is the same for all locations in the supported modes
  const auto utc = cellTime(theContext, locations.front(), theTime);
  if (theContext.localtime == LocalTime::Utc)
    return {utc, Fmi::TimeZoneFactory::instance().time_zone_from_string("UTC")};
  return {utc, theContext.product_tz};
}

// ----------------------------------------------------------------------
/*!
 * \brief The text and class of one cell definition of a table cell
 */
// ----------------------------------------------------------------------

TableLayer::CellText TableLayer::cellText(const Context& theContext,
                                          std::size_t theCell,
                                          const TableLocation& theLocation,
                                          const Fmi::DateTime& theTime) const
{
  const auto& cell = cells.at(theCell);
  const auto& fmt = theContext.formats.at(theCell);
  auto& info = *theContext.info;

  if (!info.Param(theContext.params.at(theCell)))
    throw Fmi::Exception(BCP, "Table layer: parameter not available in the data")
        .addParameter("parameter", cell.parameter);

  const NFmiPoint lonlat(theLocation.longitude, theLocation.latitude);
  const auto value =
      aggregateTime(info, lonlat, Modifier::None, TimeRange{theTime, theTime}, theTime, {}).value;

  CellText result;
  result.text = format(value, fmt);
  if (value == kFloatMissing)
  {
    if (!cell.missing_class.empty())
      result.css_class = cell.missing_class;
  }
  else
    result.css_class = cellClass(cell.classes, value, printsNegative(value, fmt));
  return result;
}

// ----------------------------------------------------------------------
/*!
 * \brief Stripes and grid lines
 */
// ----------------------------------------------------------------------

void TableLayer::addDecorations(CTPP::CDT& theGroup) const
{
  const auto nrows = geometry.transpose ? times.days.size() : locations.size();
  const auto ncols = geometry.transpose ? locations.size() : times.days.size();
  const auto width = geometry.width(ncols);
  const auto height = geometry.height(nrows);

  for (std::size_t r = 0; r < nrows; r++)
  {
    if (!isStriped(r, stripes.every, stripes.offset))
      continue;
    const auto rect = geometry.rowHeader(r);
    auto cdt = element("rect", stripes.css_class);
    cdt["attributes"]["x"] = coord(rect.x);
    cdt["attributes"]["y"] = coord(rect.y);
    cdt["attributes"]["width"] = coord(width);
    cdt["attributes"]["height"] = coord(rect.height);
    theGroup["tags"].PushBack(cdt);
  }

  auto line = [&](double x1, double y1, double x2, double y2)
  {
    auto cdt = element("line", grid.css_class);
    cdt["attributes"]["x1"] = coord(x1);
    cdt["attributes"]["y1"] = coord(y1);
    cdt["attributes"]["x2"] = coord(x2);
    cdt["attributes"]["y2"] = coord(y2);
    theGroup["tags"].PushBack(cdt);
  };

  // Lines between adjacent columns or rows, including the edge of the headers
  if (grid.vertical)
  {
    for (std::size_t c = (geometry.header_column_width > 0 ? 0 : 1); c < ncols; c++)
    {
      const auto xpos = geometry.columnHeader(c).x;
      line(xpos, geometry.y, xpos, geometry.y + height);
    }
  }
  if (grid.horizontal)
  {
    for (std::size_t r = (geometry.header_row_height > 0 ? 0 : 1); r < nrows; r++)
    {
      const auto ypos = geometry.rowHeader(r).y;
      line(geometry.x, ypos, geometry.x + width, ypos);
    }
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Location and time headers
 */
// ----------------------------------------------------------------------

void TableLayer::addHeaders(CTPP::CDT& theGroup, const Context& theContext) const
{
  // Location names are row headers unless transposed
  const auto& loc_header = geometry.transpose ? column_header : row_header;
  const auto& time_header = geometry.transpose ? row_header : column_header;

  for (std::size_t i = 0; i < locations.size(); i++)
  {
    const auto rect = geometry.transpose ? geometry.columnHeader(i) : geometry.rowHeader(i);
    theGroup["tags"].PushBack(text(rect.x + loc_header.dx,
                                   rect.y + loc_header.dy,
                                   loc_header.css_class,
                                   locations[i].displayName(theContext.language)));
  }

  const auto time_format = time_header.format.value_or("%a");
  for (std::size_t j = 0; j < times.days.size(); j++)
  {
    const auto rect = geometry.transpose ? geometry.rowHeader(j) : geometry.columnHeader(j);
    theGroup["tags"].PushBack(
        text(rect.x + time_header.dx,
             rect.y + time_header.dy,
             time_header.css_class,
             formatTime(headerTime(theContext, j), time_format, theContext.language)));
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Cell values
 */
// ----------------------------------------------------------------------

void TableLayer::addCells(CTPP::CDT& theGroup, const Context& theContext) const
{
  for (std::size_t i = 0; i < locations.size(); i++)
  {
    const auto& loc = locations[i];
    for (std::size_t j = 0; j < times.days.size(); j++)
    {
      const auto rect = geometry.cell(i, j);
      const auto t = cellTime(theContext, loc, j);
      for (std::size_t k = 0; k < cells.size(); k++)
      {
        const auto value = cellText(theContext, k, loc, t);
        theGroup["tags"].PushBack(text(
            rect.x + cells[k].dx, rect.y + cells[k].dy, value.css_class.value_or(""), value.text));
      }
    }
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void TableLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    static const Settings default_settings;
    const auto* page = theState.pressSettings();
    if (!page)
      page = &default_settings;

    Context ctx;
    ctx.language = language ? *language : theState.getConfig().defaultLanguage();
    ctx.localtime = localTimeMode(*page);
    ctx.product_tz = Fmi::TimeZoneFactory::instance().time_zone_from_string(page->tz);
    ctx.product_date = Fmi::LocalDateTime(getValidTime(), ctx.product_tz).local_time().date();

    if (!cells.empty())
    {
      auto q = getModel(theState);
      if (!q)
        throw Fmi::Exception(BCP, "Table layer: no querydata for the producer")
            .addParameter("producer", paraminfo.producer ? *paraminfo.producer : "");
      if (!q->firstLevel())
        throw Fmi::Exception(BCP, "Table layer: unable to set the first level in querydata");
      ctx.info = q->info();

      for (const auto& cell : cells)
      {
        NumberFormat f;
        f.init(cell.format_json, page);
        if (cell.missing_text)
          f.missing = *cell.missing_text;
        ctx.formats.push_back(f);
        auto param = TS::ParameterFactory::instance().parse(cell.parameter);
        ctx.params.push_back(static_cast<FmiParameterName>(param.number()));
      }
    }

    addCss(theGlobals, theState);

    // One group with the layer attributes, the qid is the default id
    Attributes attrs = attributes;
    if (!qid.empty() && attrs.value("id").empty())
      attrs.add("id", qid);

    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";
    group_cdt["end"] = "</g>";
    group_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
    theState.addAttributes(theGlobals, group_cdt, attrs);

    addDecorations(group_cdt);
    addHeaders(group_cdt, ctx);
    addCells(group_cdt, ctx);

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

void TableLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t TableLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
    if (!cells.empty())
      Fmi::hash_combine(hash, getModelHashValueOrEmpty(theState));

    for (const auto& loc : locations)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(loc.name));
      for (const auto& name_value : loc.display)
      {
        Fmi::hash_combine(hash, Fmi::hash_value(name_value.first));
        Fmi::hash_combine(hash, Fmi::hash_value(name_value.second));
      }
      Fmi::hash_combine(hash, Fmi::hash_value(loc.longitude));
      Fmi::hash_combine(hash, Fmi::hash_value(loc.latitude));
      Fmi::hash_combine(hash, Fmi::hash_value(loc.tz));
    }

    for (auto d : times.days)
      Fmi::hash_combine(hash, Fmi::hash_value(d));
    Fmi::hash_combine(hash, Fmi::hash_value(times.hour));
    Fmi::hash_combine(hash,
                      Fmi::hash_value(times.localtime ? static_cast<int>(*times.localtime) : -1));

    Fmi::hash_combine(hash, geometry.hash_value());
    Fmi::hash_combine(hash, hash_header(row_header));
    Fmi::hash_combine(hash, hash_header(column_header));

    Fmi::hash_combine(hash, Fmi::hash_value(stripes.every));
    Fmi::hash_combine(hash, Fmi::hash_value(stripes.offset));
    Fmi::hash_combine(hash, Fmi::hash_value(stripes.css_class));

    Fmi::hash_combine(hash, Fmi::hash_value(grid.vertical));
    Fmi::hash_combine(hash, Fmi::hash_value(grid.horizontal));
    Fmi::hash_combine(hash, Fmi::hash_value(grid.css_class));

    for (const auto& cell : cells)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(cell.type));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.parameter));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.dx));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.dy));
      Fmi::hash_combine(hash, cell.format.hash_value());
      for (const auto& rule : cell.classes)
        Fmi::hash_combine(hash, rule.hash_value());
      Fmi::hash_combine(hash, Fmi::hash_value(cell.missing_text));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.missing_class));
    }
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
