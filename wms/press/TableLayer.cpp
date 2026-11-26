#include "press/TableLayer.h"
#include "Config.h"
#include "JsonTools.h"
#include "State.h"
#include "press/Settings.h"
#include "press/TableJson.h"
#include "press/TimeFormat.h"
#include <ctpp2/CDT.hpp>
#include <engines/geonames/Engine.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/TimeZoneFactory.h>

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
std::size_t hash_header(const TableLayer::Header& theHeader)
{
  auto hash = Fmi::hash_value(theHeader.css_class);
  Fmi::hash_combine(hash, Fmi::hash_value(theHeader.dx));
  Fmi::hash_combine(hash, Fmi::hash_value(theHeader.dy));
  Fmi::hash_combine(hash, Fmi::hash_value(theHeader.format));
  // Not set in the headers of earlier versions, whose hash stays the same
  if (!theHeader.draw)
    Fmi::hash_combine(hash, Fmi::hash_value(theHeader.draw));
  if (theHeader.tz)
    Fmi::hash_combine(hash, Fmi::hash_value(*theHeader.tz));
  if (theHeader.tz_location)
    Fmi::hash_combine(hash, Fmi::hash_value(*theHeader.tz_location));
  return hash;
}

// The time header settings are not allowed on the location header
void checkLocationHeader(const TableLayer::Header& theHeader, const std::string& theName)
{
  if (theHeader.tz || theHeader.tz_location)
    throw Fmi::Exception(BCP,
                         "Table layer: 'tz' and 'tz_location' are allowed only on the time "
                         "header, not on '" +
                             theName + "'");
}

}  // namespace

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
      locations.push_back(TableJson::parseLocation(j, false, true));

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

    // Time zone settings only on the time header, a valid location and zone
    if (geometry.transpose)
      checkLocationHeader(column_header, "column_header");
    else
      checkLocationHeader(row_header, "row_header");
    const auto& time_header = geometry.transpose ? row_header : column_header;
    if (time_header.tz_location &&
        static_cast<std::size_t>(*time_header.tz_location) >= locations.size())
      throw Fmi::Exception(BCP, "Table layer: 'tz_location' is not a location index")
          .addParameter("tz_location", std::to_string(*time_header.tz_location));
    if (time_header.tz && *time_header.tz != legacy_tz)
      Fmi::TimeZoneFactory::instance().time_zone_from_string(*time_header.tz);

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
      {
        cells.push_back(TableJson::parseCell(j, theConfig));
        if (cells.back().hasMask())
          throw Fmi::Exception(
              BCP, "Table layer: cells cannot have 'inside', 'outside' or 'intersect' (pointgrid only)");
        if (cells.back().isoline_label)
          throw Fmi::Exception(BCP, "Table layer: cells cannot have 'isoline_label' (pointgrid only)");
        // A table has no map whose north the direction could be corrected to
        if (cells.back().rotate && cells.back().rotate->true_north)
          throw Fmi::Exception(BCP, "Table layer: rotate 'north' 'true' needs a map (pointgrid)");
      }
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The time shown in a time header
 *
 * Without a header tz: the local date and hour of a column are the same at all locations, only
 * the UTC times differ. The header shows that wall clock time in the press time zone, or in UTC
 * in the UTC mode.
 *
 * With a header tz: the cell time of the tz location (default the first one) in the zone, or
 * for "legacy" in the qdpress station local time of that location.
 */
// ----------------------------------------------------------------------

Fmi::LocalDateTime TableLayer::headerTime(const CellContext& theContext,
                                          const Header& theHeader,
                                          std::size_t theTime) const
{
  const auto day = times.days.at(theTime);
  const auto hour = columnHour(times.hours, times.hour, theTime);

  if (theHeader.tz)
  {
    const auto& loc = locations.at(theHeader.tz_location.value_or(0));
    const auto utc = cellTime(
        theContext.product_day, day, hour, loc, theContext.localtime, theContext.product_tz);
    return headerDisplayTime(utc, *theHeader.tz, loc, theContext.product_day);
  }

  const auto& loc = locations.front();
  if (theContext.localtime == LocalTimeMode::Utc)
  {
    const auto utc =
        cellTime(theContext.product_day, day, hour, loc, LocalTimeMode::Utc, theContext.product_tz);
    return {utc, Fmi::TimeZoneFactory::instance().time_zone_from_string("UTC")};
  }
  const auto utc = cellTime(
      theContext.product_day, day, hour, loc, LocalTimeMode::Product, theContext.product_tz);
  return {utc, theContext.product_zone};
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
    // A row of a location moves with the location offset
    auto rect = geometry.rowHeader(r);
    if (!geometry.transpose)
      rect = offsetRect(rect, locations[r].dx, locations[r].dy);
    auto cdt = element("rect", stripes.css_class);
    // Without a class CSS cannot style the stripe, and SVG would fill it black over the cells
    if (stripes.css_class.empty())
      cdt["attributes"]["fill"] = "#e6eef5";
    cdt["attributes"]["x"] = coord(rect.x);
    cdt["attributes"]["y"] = coord(rect.y);
    cdt["attributes"]["width"] = coord(width);
    cdt["attributes"]["height"] = coord(rect.height);
    theGroup["tags"].PushBack(cdt);
  }

  auto line = [&](double x1, double y1, double x2, double y2)
  {
    auto cdt = element("line", grid.css_class);
    // Without a class CSS cannot style the line, and SVG draws no stroke by default
    if (grid.css_class.empty())
    {
      cdt["attributes"]["stroke"] = "#808080";
      cdt["attributes"]["stroke-width"] = "0.5";
      cdt["attributes"]["fill"] = "none";
    }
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

void TableLayer::addHeaders(CTPP::CDT& theGroup, const CellContext& theContext) const
{
  // Location names are row headers unless transposed
  const auto& loc_header = geometry.transpose ? column_header : row_header;
  const auto& time_header = geometry.transpose ? row_header : column_header;

  if (loc_header.draw)
  {
    for (std::size_t i = 0; i < locations.size(); i++)
    {
      const auto rect =
          offsetRect(geometry.transpose ? geometry.columnHeader(i) : geometry.rowHeader(i),
                     locations[i].dx,
                     locations[i].dy);
      theGroup["tags"].PushBack(text(rect.x + loc_header.dx,
                                     rect.y + loc_header.dy,
                                     loc_header.css_class,
                                     locations[i].displayName(theContext.language)));
    }
  }

  if (!time_header.draw)
    return;

  const auto time_format = time_header.format.value_or("%a");
  for (std::size_t j = 0; j < times.days.size(); j++)
  {
    const auto rect = geometry.transpose ? geometry.rowHeader(j) : geometry.columnHeader(j);
    theGroup["tags"].PushBack(
        text(rect.x + time_header.dx,
             rect.y + time_header.dy,
             time_header.css_class,
             formatTime(headerTime(theContext, time_header, j),
                        time_format,
                        TimeLocale(theContext.language, theContext.names))));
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
                          const CellContext& theContext) const
{
  for (std::size_t i = 0; i < locations.size(); i++)
  {
    const auto& loc = locations[i];
    for (std::size_t j = 0; j < times.days.size(); j++)
    {
      const auto rect = offsetRect(geometry.cell(i, j), loc.dx, loc.dy);
      const auto t = cellTime(theContext.product_day,
                              times.days[j],
                              columnHour(times.hours, times.hour, j),
                              loc,
                              theContext.localtime,
                              theContext.product_tz);
      const auto row = geometry.row(i, j);
      const auto column = geometry.column(i, j);
      for (std::size_t k = 0; k < cells.size(); k++)
      {
        const auto& cell = cells[k];
        if (!isActive(cell.active_rows, row) || !isActive(cell.active_columns, column))
          continue;
        addCell(theGlobals,
                theGroup,
                theState,
                cell,
                theContext.formats[k],
                theContext,
                rect.x,
                rect.y,
                cellData(cell, k, loc, t, theContext));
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

    auto ctx = makeCellContext(*this,
                               theState,
                               cellsNeedData(cells) ? getModel(theState) : Engine::Querydata::Q(),
                               "Table layer",
                               times.localtime,
                               locations,
                               cells);

    // The default zone of the time cells is the one of the time header
    const auto& time_header = geometry.transpose ? row_header : column_header;
    if (time_header.tz)
      ctx.time_tz = *time_header.tz;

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
    if (cellsNeedData(cells))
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
      // Not set in the tables of earlier versions, whose hash stays the same
      if (loc.dx != 0 || loc.dy != 0)
      {
        Fmi::hash_combine(hash, Fmi::hash_value(loc.dx));
        Fmi::hash_combine(hash, Fmi::hash_value(loc.dy));
      }
    }

    for (auto d : times.days)
      Fmi::hash_combine(hash, Fmi::hash_value(d));
    Fmi::hash_combine(hash, Fmi::hash_value(times.hour));
    for (auto h : times.hours)
      Fmi::hash_combine(hash, Fmi::hash_value(-1 - h));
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

    hash_combine_cells(hash, cells, theState);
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
