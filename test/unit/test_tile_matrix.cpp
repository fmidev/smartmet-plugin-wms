// Tile matrix sets of WMTS and OGC API Tiles

#define BOOST_TEST_MODULE TileMatrix
#include "wmts/TileMatrix.h"
#include <boost/test/unit_test.hpp>
#include <fmt/format.h>
#include <gis/EPSGInfo.h>
#include <algorithm>

using SmartMet::Plugin::WMTS::buildTileMatrixSets;
using SmartMet::Plugin::WMTS::computeTileBBox;

// The tile matrix sets derived from the area of use of EPSG codes without a standard tile
// matrix set must cover the whole area on all levels. The numbers of tiles at the top level
// are rounded from the shape of the area, and the 10 rows of EPSG:3047 used to cover 5599 km
// of the 5650 km of its area.
BOOST_AUTO_TEST_CASE(derived_tile_matrix_sets_cover_the_area_of_use)
{
  // Projected systems taller than wide, polar systems, a system wider than tall, and
  // geographic systems
  for (int epsg : {3047, 25835, 32635, 2393, 3413, 3575, 5072, 4258, 4269})
  {
    const auto info = Fmi::EPSGInfo::getInfo(epsg);
    BOOST_REQUIRE_MESSAGE(info, fmt::format("EPSG:{} is unknown to PROJ", epsg));
    const auto& area = info->bounds;

    const auto sets = buildTileMatrixSets({epsg}, 256, 256);
    BOOST_REQUIRE_EQUAL(sets.size(), 1U);
    const auto& tms = sets.front();
    BOOST_REQUIRE(!tms.tile_matrices.empty());

    // Tolerance for rounding errors in the scale denominators
    const double eps = 1e-9 * std::max(area.east - area.west, area.north - area.south);

    // Report the first level which fails only
    for (const auto& tm : tms.tile_matrices)
    {
      const auto first = computeTileBBox(tms, tm, 0, 0);
      const auto last = computeTileBBox(tms, tm, tm.matrix_height - 1, tm.matrix_width - 1);
      if (first.min_x > area.west + eps || last.max_x < area.east - eps ||
          last.min_y > area.south + eps || first.max_y < area.north - eps)
      {
        BOOST_ERROR(
            fmt::format("EPSG:{} tile matrix {}: the tiles cover {}...{} x {}...{} "
                        "instead of the area of use {}...{} x {}...{}",
                        epsg,
                        tm.identifier,
                        first.min_x,
                        last.max_x,
                        last.min_y,
                        first.max_y,
                        area.west,
                        area.east,
                        area.south,
                        area.north));
        break;
      }
    }
  }
}
