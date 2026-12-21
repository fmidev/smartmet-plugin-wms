#include <engines/gis/Engine.h>
#include "../wms/AroundGlobe.h"
#include <gis/Box.h>
#include <gis/OGR.h>
#include <gis/SpatialReference.h>
#include <ogr_geometry.h>
#include <iostream>
#include <stdexcept>
#include <vector>

// Compare the tile path with normalizing the entire source before clipping.
int main()
{
  using namespace SmartMet::Plugin::Dali;
  const Fmi::SpatialReference crs("EPSG:4326");
  SmartMet::Engine::Gis::Engine gis("");
  int cases = 0;
  for (const char* wkt : {
           "GEOMETRYCOLLECTION EMPTY",
           "POLYGON ((0 0,10 0,10 10,0 10,0 0))",
           "MULTILINESTRING ((-1 -1,10 10),(20 20,30 30))",
           "MULTIPOLYGON (((-5 -5,12 -5,12 12,-5 12,-5 -5),(2 2,2 4,4 4,4 2,2 2)),"
           "((50 50,51 50,51 51,50 51,50 50)))",
           "GEOMETRYCOLLECTION (MULTIPOLYGON (((-179 1,-178 1,-178 5,-179 5,-179 1))),"
           "GEOMETRYCOLLECTION (LINESTRING (0 0,0 12),POINT (5 5)))"})
  {
    OGRGeometry* raw = nullptr;
    if (OGRGeometryFactory::createFromWkt(wkt, nullptr, &raw) != OGRERR_NONE)
      throw std::runtime_error("Invalid fixture");
    OGRGeometryPtr source(raw);
    const auto original = source->exportToWkt();
    for (auto x : {-50., -10., 0., 10., 45., 175.})
      for (bool lines : {false, true})
      {
        const Fmi::Box box(x, 0, x + 10, 10, 256, 256);
        OGRGeometryPtr copy(source->clone());
        Fmi::OGR::normalizeWindingOrder(copy.get());
        const auto expected = clip_around_globe(*copy, crs, box, box, lines);
        const auto actual = clip_map(gis, source, crs, box, box, lines);
        if (bool(expected) != bool(actual) ||
            (expected && expected->exportToWkt() != actual->exportToWkt()) ||
            source->exportToWkt() != original)
          throw std::runtime_error("Clipping mismatch in case " + std::to_string(cases));
        ++cases;
      }
  }
  // Reuse an address after the previous GIS owner disappears. Old bounds
  // would incorrectly reject the new line, which is inside this tile.
  OGRGeometryCollection slot;
  const Fmi::Box tile(0, 0, 10, 10, 256, 256);
  for (int x : {20, 2})
  {
    slot.empty();
    OGRLineString line;
    line.addPoint(x, 2);
    line.addPoint(x, 8);
    slot.addGeometry(&line);
    OGRGeometryPtr owner(&slot, [](OGRGeometry*) {});
    std::weak_ptr<OGRGeometry> weak = owner;
    const auto result = clip_map(gis, owner, crs, tile, tile, true);
    owner.reset();
    if (!weak.expired() || (result && !result->IsEmpty()) != (x == 2))
      throw std::runtime_error("Map cache reused a stale envelope or retained a source");
  }
  std::cout << cases << " map clipping comparisons passed\n";
}
