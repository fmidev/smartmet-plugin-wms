#include "press/PointGridLayer.h"
#include "Config.h"
#include "JsonTools.h"
#include "LonLatToXYTransformation.h"
#include "State.h"
#include "press/Settings.h"
#include "press/TableJson.h"
#include <ctpp2/CDT.hpp>
#include <engines/geonames/Engine.h>
#include <gis/CoordinateTransformation.h>
#include <gis/OGR.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <memory>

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
// ----------------------------------------------------------------------
/*!
 * \brief A direction from true north as a direction on the map
 *
 * Adds the grid north convergence of the projection at the placement point of the location (the
 * place longitude/latitude, else the data point). For a polar stereographic map this is
 * longitude_0 - longitude, the qdpress VerticalLongitude correction of rotating symbols
 * (NFmiRotatingParamRect::AdjustToMap). Unchanged if the convergence cannot be computed.
 */
// ----------------------------------------------------------------------

float trueNorthDirection(const Fmi::CoordinateTransformation& theTransformation,
                         const TableLocation& theLocation,
                         float theDirection)
{
  const auto lonlat = theLocation.place ? *theLocation.place
                                        : NFmiPoint(theLocation.longitude, theLocation.latitude);
  const auto fix = Fmi::OGR::gridNorth(theTransformation, lonlat.X(), lonlat.Y());
  if (!fix)
    return theDirection;
  return static_cast<float>(theDirection + *fix);
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void PointGridLayer::init(Json::Value& theJson,
                          const State& theState,
                          const Config& theConfig,
                          const Properties& theProperties)
{
  try
  {
    requireEnabled(theConfig, "pointgrid");

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Pointgrid-layer JSON is not a JSON object");

    Layer::init(theJson, theState, theConfig, theProperties);

    type = "pointgrid";

    point_time = TableJson::parseAt(JsonTools::remove(theJson, "at"), "Pointgrid layer");

    auto json = JsonTools::remove(theJson, "locations");
    if (!json.isArray() || json.empty())
      throw Fmi::Exception(BCP, "Pointgrid layer: 'locations' must be a non-empty array");
    for (const auto& j : json)
      locations.push_back(TableJson::parseLocation(j, true));

    // Station local time needs a time zone for every location, look up the missing ones
    if (point_time.localtime == LocalTimeMode::Station)
      for (auto& loc : locations)
        if (!loc.tz)
          loc.tz = theState.getGeoEngine().getTimeZoneName(loc.longitude, loc.latitude);

    json = JsonTools::remove(theJson, "cells");
    if (!json.isNull())
    {
      if (!json.isArray())
        throw Fmi::Exception(BCP, "Pointgrid layer: 'cells' must be an array");
      for (auto& j : json)
      {
        cells.push_back(TableJson::parseCell(j, theConfig));
        // The locations are the rows of a pointgrid, there are no columns
        if (!cells.back().active_columns.empty())
          throw Fmi::Exception(BCP, "Pointgrid layer: cells cannot have 'active_columns'");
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
 * \brief True if the projection comes from the querydata (crs=data)
 */
// ----------------------------------------------------------------------

bool PointGridLayer::dataProjection() const
{
  return projection.crs && *projection.crs == "data";
}

// ----------------------------------------------------------------------
/*!
 * \brief True if a rotated symbol cell is corrected to true north
 */
// ----------------------------------------------------------------------

bool PointGridLayer::trueNorth() const
{
  for (const auto& cell : cells)
    if (cell.rotate && cell.rotate->true_north)
      return true;
  return false;
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void PointGridLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    // The querydata is needed for the cell values and for a crs=data projection only
    Engine::Querydata::Q q;
    if (cellsNeedData(cells) || dataProjection())
      q = getModel(theState);

    const auto ctx = makeCellContext(
        *this, theState, q, "Pointgrid layer", point_time.localtime, locations, cells);

    // Update projection specs from querydata in case crs=data
    projection.update(q);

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

    // No culling by position: a location placed outside the view may have cells moved inside
    // by their dx,dy, the view clips the pixels.
    LonLatToXYTransformation transformation(projection);

    // Rotations from true north: the grid north of the projection (as in the arrow layer)
    std::unique_ptr<Fmi::CoordinateTransformation> north_transformation;
    if (trueNorth())
      north_transformation =
          std::make_unique<Fmi::CoordinateTransformation>("WGS84", projection.getCRS());
    for (const auto& loc : locations)
    {
      double x = 0;
      double y = 0;
      if (loc.page_xy)
      {
        x = loc.page_xy->first;
        y = loc.page_xy->second;
      }
      else
      {
        const auto lonlat = loc.place ? *loc.place : NFmiPoint(loc.longitude, loc.latitude);
        if (!transformation.transform(lonlat.X(), lonlat.Y(), x, y))
          throw Fmi::Exception(BCP, "Pointgrid layer: the place cannot be projected to the view")
              .addParameter("location", loc.name)
              .addParameter("longitude", std::to_string(lonlat.X()))
              .addParameter("latitude", std::to_string(lonlat.Y()));
      }

      // Editor: the location as a group with the anchor before the place offset
      const bool mark = theState.qidAttributes() && !theState.inDefs() && !qid.empty();
      if (mark)
      {
        auto open = element("g", "");
        open["end"] = ">";
        open["attributes"]["data-qid"] =
            Fmi::safexmlescape(qid + "/" + Fmi::to_string(&loc - locations.data()));
        open["attributes"]["data-x"] = coord(x);
        open["attributes"]["data-y"] = coord(y);
        group_cdt["tags"].PushBack(open);
      }
      x += loc.place_dx;
      y += loc.place_dy;

      const auto t = cellTime(
          ctx.product_day, point_time.day, point_time.hour, loc, ctx.localtime, ctx.product_tz);
      const auto row = static_cast<std::size_t>(&loc - locations.data());
      for (std::size_t k = 0; k < cells.size(); k++)
      {
        if (!isActive(cells[k].active_rows, row))
          continue;
        auto data = cellData(cells[k], k, loc, t, ctx);
        if (north_transformation && cells[k].rotate && cells[k].rotate->true_north &&
            data.direction != kFloatMissing)
          data.direction = trueNorthDirection(*north_transformation, loc, data.direction);
        addCell(theGlobals, group_cdt, theState, cells[k], ctx.formats[k], ctx, x, y, data);
      }

      if (mark)
      {
        CTPP::CDT close(CTPP::CDT::HASH_VAL);
        close["start"] = "</g";
        close["end"] = ">";
        close["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
        group_cdt["tags"].PushBack(close);
      }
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

void PointGridLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t PointGridLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
    if (cellsNeedData(cells) || dataProjection())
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
      Fmi::hash_combine(hash, Fmi::hash_value(loc.place.has_value()));
      if (loc.place)
      {
        Fmi::hash_combine(hash, Fmi::hash_value(loc.place->X()));
        Fmi::hash_combine(hash, Fmi::hash_value(loc.place->Y()));
      }
      Fmi::hash_combine(hash, Fmi::hash_value(loc.place_dx));
      Fmi::hash_combine(hash, Fmi::hash_value(loc.place_dy));
      Fmi::hash_combine(hash, Fmi::hash_value(loc.page_xy.has_value()));
      if (loc.page_xy)
      {
        Fmi::hash_combine(hash, Fmi::hash_value(loc.page_xy->first));
        Fmi::hash_combine(hash, Fmi::hash_value(loc.page_xy->second));
      }
    }

    Fmi::hash_combine(hash, Fmi::hash_value(point_time.day));
    Fmi::hash_combine(hash, Fmi::hash_value(point_time.hour));
    Fmi::hash_combine(
        hash, Fmi::hash_value(point_time.localtime ? static_cast<int>(*point_time.localtime) : -1));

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
