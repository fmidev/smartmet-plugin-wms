#include "press/PointGridLayer.h"
#include "Config.h"
#include "JsonTools.h"
#include "LonLatToXYTransformation.h"
#include "State.h"
#include "press/IsolineLabel.h"
#include "press/Settings.h"
#include "press/TableJson.h"
#include <ctpp2/CDT.hpp>
#include <engines/geonames/Engine.h>
#include <engines/gis/Engine.h>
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

    json = JsonTools::remove(theJson, "thin");
    if (!json.isNull())
      thin = PointThinSpec::parse(json);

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
      initMasks(theConfig);
    }
    if (thin && thin->cell >= cells.size())
      throw Fmi::Exception(BCP, "Pointgrid layer: thin.cell is not a cell index");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Parse the masks of the cells (inside, outside, intersect)
 *
 * The parameters of the intersections are read with hidden cells of the layer, so that they use
 * the same data, location and time as the cell values.
 */
// ----------------------------------------------------------------------

void PointGridLayer::initMasks(const Config& theConfig)
{
  masks.assign(cells.size(), CellMask());
  for (std::size_t k = 0; k < cells.size(); k++)
  {
    const auto& cell = cells[k];
    if (!cell.hasMask())
      continue;
    auto& mask = masks[k];
    mask.active = true;

    auto maps = [&theConfig](const Json::Value& theJson, std::vector<Map>& theMaps)
    {
      if (theJson.isNull())
        return;
      Json::Value list = theJson.isArray() ? theJson : Json::Value(Json::arrayValue);
      if (!theJson.isArray())
        list.append(theJson);
      for (auto& j : list)
      {
        Map map;
        map.init(j, theConfig);
        theMaps.push_back(map);
      }
    };
    maps(cell.mask_inside, mask.inside);
    maps(cell.mask_outside, mask.outside);

    if (!cell.mask_intersect.isNull())
    {
      Json::Value json = cell.mask_intersect;
      mask.intersect.init(json, theConfig);
      for (const auto& name : mask.intersect.parameters())
      {
        Json::Value def(Json::objectValue);
        def["type"] = "number";
        def["parameter"] = name;
        mask.intersect_parameters.push_back(name);
        mask.intersect_cells.push_back(mask_cells.size());
        mask_cells.push_back(TableJson::parseCell(def, theConfig));
      }
    }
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
    // The hidden cells of the intersection masks are after the real cells
    std::vector<Cell> all_cells = cells;
    all_cells.insert(all_cells.end(), mask_cells.begin(), mask_cells.end());

    Engine::Querydata::Q q;
    if (cellsNeedData(all_cells) || dataProjection())
      q = getModel(theState);

    const auto ctx = makeCellContext(
        *this, theState, q, "Pointgrid layer", point_time.localtime, locations, all_cells);

    // Update projection specs from querydata in case crs=data
    projection.update(q);

    addCss(theGlobals, theState);

    // The shapes of the inside and outside masks in the view CRS
    struct Shapes
    {
      std::vector<OGRGeometryPtr> inside;
      std::vector<OGRGeometryPtr> outside;
    };
    std::vector<Shapes> shapes(cells.size());
    std::unique_ptr<Fmi::CoordinateTransformation> mask_transformation;
    for (std::size_t k = 0; k < cells.size(); k++)
    {
      if (!masks[k].active || (masks[k].inside.empty() && masks[k].outside.empty()))
        continue;
      const auto& gis = theState.getGisEngine();
      for (const auto& map : masks[k].inside)
      {
        auto shape = gis.getShape(&projection.getCRS(), map.options);
        if (!shape)
          throw Fmi::Exception(BCP, "Pointgrid layer: received an empty inside shape");
        shapes[k].inside.push_back(shape);
      }
      for (const auto& map : masks[k].outside)
      {
        auto shape = gis.getShape(&projection.getCRS(), map.options);
        if (shape)
          shapes[k].outside.push_back(shape);
      }
      if (!mask_transformation)
        mask_transformation =
            std::make_unique<Fmi::CoordinateTransformation>("WGS84", projection.getCRS());
    }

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
    // A thin.group shares the accepted points with the earlier layers of the group, compared in
    // page coordinates (the translations of the enclosing groups added)
    std::optional<PointThinner> thinner;
    std::pair<double, double> thin_offset{0.0, 0.0};
    if (thin)
    {
      if (thin->group.empty())
        thinner.emplace(*thin);
      else
      {
        thinner.emplace(*thin, &theState.thinGroup(thin->group));
        thin_offset = theState.translation();
      }
    }

    // Isoline labels sample the data around the placement point: the pixel to longitude/latitude
    bool isolines = false;
    for (const auto& cell : cells)
      isolines = isolines || cell.isoline_label.has_value();
    std::unique_ptr<Fmi::CoordinateTransformation> inverse_transformation;
    if (isolines)
      inverse_transformation =
          std::make_unique<Fmi::CoordinateTransformation>(projection.getCRS(), "WGS84");
    const auto& view_box = projection.getBox();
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

      const auto t = cellTime(
          ctx.product_day, point_time.day, point_time.hour, loc, ctx.localtime, ctx.product_tz);
      const auto row = static_cast<std::size_t>(&loc - locations.data());

      // Isoline label of a cell at this location: the value at the data point, the data sampled
      // at the radius around the placement point (before place and cell offsets), once per cell
      std::vector<std::optional<IsolineResult>> isoline_results(cells.size());
      const double anchor_x = x;
      const double anchor_y = y;
      auto isoline = [&](std::size_t k) -> const IsolineResult&
      {
        auto& result = isoline_results[k];
        if (result)
          return *result;
        const auto& spec = *cells[k].isoline_label;
        const float value = cellValue(all_cells[k], loc, t, ctx);
        auto sample = [&](int theDirection) -> float
        {
          static const double ux[4] = {0, 1, 0, -1};
          static const double uy[4] = {-1, 0, 1, 0};
          double px = anchor_x + spec.radius * ux[theDirection];
          double py = anchor_y + spec.radius * uy[theDirection];
          view_box.itransform(px, py);
          if (!inverse_transformation->transform(px, py))
            return kFloatMissing;
          TableLocation sampled = loc;
          sampled.longitude = px;
          sampled.latitude = py;
          return cellValue(all_cells[k], sampled, t, ctx);
        };
        result = isolineLabel(spec, value, sample);
        return *result;
      };

      // Thinning: the drawn position is compared with the accepted points. An isoline label
      // key cell is thinned by its rounded value at the unshifted position (qdpress: the place
      // of the symbol group), and when it is not drawn the point is neither dropped nor
      // remembered.
      if (thinner)
      {
        const double tx = x + loc.place_dx + thin_offset.first;
        const double ty = y + loc.place_dy + thin_offset.second;
        float key = kFloatMissing;
        bool check = true;
        if (cells[thin->cell].isoline_label)
        {
          const auto& r = isoline(thin->cell);
          check = r.drawn;
          key = r.value;
        }
        else
          key = cellValue(all_cells[thin->cell], loc, t, ctx);
        if (check && !thinner->accept(tx, ty, key))
          continue;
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

      for (std::size_t k = 0; k < cells.size(); k++)
      {
        if (!isActive(cells[k].active_rows, row))
          continue;
        if (masks[k].active)
        {
          // inside/outside by the data point, intersections by the data at the data point
          bool allowed = true;
          if (!shapes[k].inside.empty() || !shapes[k].outside.empty())
          {
            double mx = loc.longitude;
            double my = loc.latitude;
            if (!mask_transformation->transform(mx, my))
              allowed = false;
            else
            {
              for (const auto& shape : shapes[k].outside)
                if (Fmi::OGR::inside(*shape, mx, my))
                  allowed = false;
              for (const auto& shape : shapes[k].inside)
                if (!Fmi::OGR::inside(*shape, mx, my))
                  allowed = false;
            }
          }
          if (allowed && !masks[k].intersect_parameters.empty())
          {
            Intersections::IntersectValues values;
            for (std::size_t i = 0; i < masks[k].intersect_parameters.size(); i++)
            {
              const auto& mask_cell = all_cells[cells.size() + masks[k].intersect_cells[i]];
              const float value = cellValue(mask_cell, loc, t, ctx);
              if (value != kFloatMissing)
                values[masks[k].intersect_parameters[i]] = value;
            }
            allowed = masks[k].intersect.inside(values);
          }
          if (!allowed)
            continue;
        }
        auto data = cellData(cells[k], k, loc, t, ctx);
        double cell_x = x;
        double cell_y = y;
        if (cells[k].isoline_label)
        {
          const auto& r = isoline(k);
          if (!r.drawn)
            continue;
          data.value = r.value;
          cell_x += r.dx;
          cell_y += r.dy;
        }
        if (north_transformation && cells[k].rotate && cells[k].rotate->true_north &&
            data.direction != kFloatMissing)
          data.direction = trueNorthDirection(*north_transformation, loc, data.direction);
        addCell(theGlobals, group_cdt, theState, cells[k], ctx.formats[k], ctx, cell_x, cell_y, data);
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
    if (cellsNeedData(cells) || !mask_cells.empty() || dataProjection())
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

    // Only when present: the hash of the layers without thinning stays the same
    if (thin)
      Fmi::hash_combine(hash, thin->hash_value());

    // The masks only when there are some: the hash of the layers without them stays the same
    for (std::size_t k = 0; k < masks.size(); k++)
    {
      if (!masks[k].active)
        continue;
      Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(k)));
      Fmi::hash_combine(hash, Fmi::hash_value(std::string("inside")));
      for (const auto& map : masks[k].inside)
        Fmi::hash_combine(hash, map.hash_value(theState));
      Fmi::hash_combine(hash, Fmi::hash_value(std::string("outside")));
      for (const auto& map : masks[k].outside)
        Fmi::hash_combine(hash, map.hash_value(theState));
      Fmi::hash_combine(hash, masks[k].intersect.hash_value(theState));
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
