#include "press/TableLayer.h"
#include "Config.h"
#include "Hash.h"
#include "Iri.h"
#include "JsonTools.h"
#include "Select.h"
#include "State.h"
#include "press/Settings.h"
#include "press/TableJson.h"
#include "press/TimeFormat.h"
#include <ctpp2/CDT.hpp>
#include <engines/geonames/Engine.h>
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeZoneFactory.h>
#include <newbase/NFmiFastQueryInfo.h>
#include <memory>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
using TableJson::checkKeys;
using TableJson::getDouble;
using TableJson::getString;

namespace
{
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

std::size_t hash_header(const TableLayer::Header& theHeader)
{
  auto hash = Fmi::hash_value(theHeader.css_class);
  Fmi::hash_combine(hash, Fmi::hash_value(theHeader.dx));
  Fmi::hash_combine(hash, Fmi::hash_value(theHeader.dy));
  Fmi::hash_combine(hash, Fmi::hash_value(theHeader.format));
  return hash;
}

}  // namespace

std::size_t TableLayer::Aggregate::hash_value() const
{
  auto hash = Fmi::hash_value(static_cast<int>(function));
  Fmi::hash_combine(hash, Fmi::hash_value(hours.first));
  Fmi::hash_combine(hash, Fmi::hash_value(hours.last));
  Fmi::hash_combine(hash, Fmi::hash_value(hours.relative));
  Fmi::hash_combine(hash, Fmi::hash_value(years.has_value()));
  if (years)
  {
    Fmi::hash_combine(hash, Fmi::hash_value(years->first));
    Fmi::hash_combine(hash, Fmi::hash_value(years->second));
  }
  Fmi::hash_combine(hash, Fmi::hash_value(backup_day));
  Fmi::hash_combine(hash, Fmi::hash_value(rules.allow_missing));
  Fmi::hash_combine(hash, Fmi::hash_value(rules.temp_not_mean));
  return hash;
}

// Per request state of the table generation
struct TableLayer::Context
{
  std::string language;
  std::string default_language;
  LocalTimeMode localtime = LocalTimeMode::Product;
  Fmi::DateTime product_day;  // midnight of the valid time's date in the press time zone
  std::string product_tz;
  Fmi::TimeZonePtr product_zone;
  std::shared_ptr<NFmiFastQueryInfo> info;
  std::vector<NumberFormat> formats;  // per cell, with the page defaults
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
      locations.push_back(TableJson::parseLocation(j));

    times = TableJson::parseTimes(JsonTools::remove(theJson, "times"));

    // Station local time needs a time zone for every location, look up the missing ones
    if (times.localtime == LocalTimeMode::Station)
      for (auto& loc : locations)
        if (!loc.tz)
          loc.tz = theState.getGeoEngine().getTimeZoneName(loc.longitude, loc.latitude);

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

    row_header = TableJson::parseHeader(JsonTools::remove(theJson, "row_header"), "row_header");
    column_header =
        TableJson::parseHeader(JsonTools::remove(theJson, "column_header"), "column_header");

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
      for (auto& j : json)
        cells.push_back(TableJson::parseCell(j, theConfig));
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

LocalTimeMode TableLayer::localTimeMode(const Settings& thePage) const
{
  if (times.localtime)
    return *times.localtime;
  return (thePage.compat == Compat::Qdpress ? LocalTimeMode::Legacy : LocalTimeMode::Product);
}

// ----------------------------------------------------------------------
/*!
 * \brief The time shown in a time header
 *
 * The local date and hour of a column are the same at all locations, only the UTC times differ.
 * The header shows that wall clock time in the press time zone, or in UTC in the UTC mode.
 */
// ----------------------------------------------------------------------

Fmi::LocalDateTime TableLayer::headerTime(const Context& theContext, std::size_t theTime) const
{
  const auto& loc = locations.front();
  const auto day = times.days.at(theTime);
  if (theContext.localtime == LocalTimeMode::Utc)
  {
    const auto utc = cellTime(
        theContext.product_day, day, times.hour, loc, LocalTimeMode::Utc, theContext.product_tz);
    return {utc, Fmi::TimeZoneFactory::instance().time_zone_from_string("UTC")};
  }
  const auto utc = cellTime(
      theContext.product_day, day, times.hour, loc, LocalTimeMode::Product, theContext.product_tz);
  return {utc, theContext.product_zone};
}

// ----------------------------------------------------------------------
/*!
 * \brief The value of one cell definition of a table cell
 *
 * Without an aggregate block the value at the cell time. With one, the qdpress aggregation over
 * the hour window of the local day of the cell, in the same local time as the cell time.
 */
// ----------------------------------------------------------------------

float TableLayer::cellValue(const Context& theContext,
                            std::size_t theCell,
                            const TableLocation& theLocation,
                            const Fmi::DateTime& theTime) const
{
  const auto& cell = cells.at(theCell);
  auto& info = *theContext.info;

  if (!info.Param(cell.param))
    throw Fmi::Exception(BCP, "Table layer: parameter not available in the data")
        .addParameter("parameter", cell.parameter);

  const NFmiPoint lonlat(theLocation.longitude, theLocation.latitude);

  if (!cell.aggregate)
    return aggregateTime(info, lonlat, Modifier::None, TimeRange{theTime, theTime}, theTime, {})
        .value;

  const auto& agg = *cell.aggregate;

  WindowContext ctx;
  ctx.first_plot_time = theTime;
  ctx.segment_time = theTime;
  ctx.longitude = theLocation.longitude;
  switch (theContext.localtime)
  {
    case LocalTimeMode::Utc:
      ctx.local = false;
      break;
    case LocalTimeMode::Product:
      ctx.tz = theContext.product_tz;
      break;
    case LocalTimeMode::Station:
      ctx.tz = theLocation.tz.value_or("UTC");
      break;
    case LocalTimeMode::Legacy:
      ctx.rule = LocalTimeRule::Legacy;
      ctx.legacy_dst =
          Fmi::LocalDateTime(
              theContext.product_day.date(),
              Fmi::Hours(12),
              Fmi::TimeZoneFactory::instance().time_zone_from_string("Europe/Helsinki"))
              .dst_on();
      break;
  }

  const auto range = adjustWindow(resolveWindow(agg.hours, ctx), agg.backup_day, agg.years);
  return aggregateTime(info, lonlat, agg.function, range, theTime, agg.rules).value;
}

// ----------------------------------------------------------------------
/*!
 * \brief Add the text or symbol of one cell definition
 */
// ----------------------------------------------------------------------

void TableLayer::addCell(CTPP::CDT& theGlobals,
                         CTPP::CDT& theGroup,
                         State& theState,
                         const Context& theContext,
                         std::size_t theCell,
                         const CellRect& theRect,
                         float theValue) const
{
  const auto& cell = cells.at(theCell);
  const auto& fmt = theContext.formats.at(theCell);
  const double x = theRect.x + cell.dx;
  const double y = theRect.y + cell.dy;

  if (theValue == kFloatMissing)
  {
    theGroup["tags"].PushBack(
        text(x, y, joinClasses(cell.css_class, cell.missing_class), format(theValue, fmt)));
    return;
  }

  const auto css_class =
      joinClasses(cell.css_class, cellClass(cell.classes, theValue, printsNegative(theValue, fmt)));

  if (cell.type == "number")
  {
    theGroup["tags"].PushBack(text(x, y, css_class, format(theValue, fmt)));
    return;
  }

  if (cell.type == "text")
  {
    // No matching rule draws nothing
    const auto index = matchText(theValue, cell.texts, cell.circular);
    if (!index)
      return;
    const auto& rule = cell.texts[*index];
    theGroup["tags"].PushBack(
        text(x,
             y,
             joinClasses(css_class, rule.css_class),
             ruleText(rule, theContext.language, theContext.default_language)));
    return;
  }

  // A symbol as in SymbolLayer, no output if no symbol matches the value
  auto selection = Select::attribute(cell.symbols, theValue);
  if (!selection || !selection->symbol)
    return;

  auto cdt = element("use", css_class);

  // librsvg cannot handle scale + transform, the scale goes into the transform
  double scale = cell.scale.value_or(1.0);
  if (auto rescale = selection->attributes.remove("scale"))
    scale *= Fmi::stod(*rescale);
  theState.addAttributes(theGlobals, cdt, selection->attributes);

  const auto& iri = *selection->symbol;
  const auto IRI = Iri::normalize(iri);
  if (theState.addId(IRI))
    theGlobals["includes"][iri] = theState.getSymbol(iri);

  cdt["attributes"]["xlink:href"] = "#" + IRI;
  auto transform = "translate(" + coord(x) + "," + coord(y) + ")";
  if (scale != 1.0)
    transform += " scale(" + coord(scale) + ")";
  cdt["attributes"]["transform"] = transform;
  theGroup["tags"].PushBack(cdt);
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

void TableLayer::addCells(CTPP::CDT& theGlobals,
                          CTPP::CDT& theGroup,
                          State& theState,
                          const Context& theContext) const
{
  for (std::size_t i = 0; i < locations.size(); i++)
  {
    const auto& loc = locations[i];
    for (std::size_t j = 0; j < times.days.size(); j++)
    {
      const auto rect = geometry.cell(i, j);
      const auto t = cellTime(theContext.product_day,
                              times.days[j],
                              times.hour,
                              loc,
                              theContext.localtime,
                              theContext.product_tz);
      for (std::size_t k = 0; k < cells.size(); k++)
        addCell(
            theGlobals, theGroup, theState, theContext, k, rect, cellValue(theContext, k, loc, t));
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
    ctx.default_language = theState.getConfig().defaultLanguage();
    ctx.language = language ? *language : ctx.default_language;
    ctx.localtime = localTimeMode(*page);
    if (ctx.localtime == LocalTimeMode::Station)
      for (const auto& loc : locations)
        if (!loc.tz)
          throw Fmi::Exception(BCP, "Table layer: location has no time zone")
              .addParameter("location", loc.name);
    ctx.product_tz = page->tz;
    ctx.product_zone = Fmi::TimeZoneFactory::instance().time_zone_from_string(page->tz);
    ctx.product_day = Fmi::DateTime(productDay(getValidTime(), *page, theState.dayShift()));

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
    addCells(theGlobals, group_cdt, theState, ctx);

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
      Fmi::hash_combine(hash, Fmi::hash_value(cell.css_class));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.dx));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.dy));
      Fmi::hash_combine(hash, cell.format.hash_value());
      for (const auto& rule : cell.classes)
        Fmi::hash_combine(hash, rule.hash_value());
      Fmi::hash_combine(hash, Fmi::hash_value(cell.missing_text));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.missing_class));
      Fmi::hash_combine(hash, Fmi::hash_value(cell.aggregate.has_value()));
      if (cell.aggregate)
        Fmi::hash_combine(hash, cell.aggregate->hash_value());
      Fmi::hash_combine(hash, Fmi::hash_value(cell.scale));
      for (const auto& rule : cell.texts)
        Fmi::hash_combine(hash, rule.hash_value());
      Fmi::hash_combine(hash, Fmi::hash_value(cell.circular));
      // Includes the hashes of the symbol files
      Fmi::hash_combine(hash, Dali::hash_value(cell.symbols, theState));
    }
    if (theState.dayShift() != 0)
      Fmi::hash_combine(hash, Fmi::hash_value(theState.dayShift()));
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
