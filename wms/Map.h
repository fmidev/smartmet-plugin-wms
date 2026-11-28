// ======================================================================
/*!
 * \brief Map details
 */
// ======================================================================

#pragma once

#include <engines/gis/MapOptions.h>
#include <json/forwards.h>
#include <cstddef>

namespace Fmi
{
class Box;
}

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class Config;
class State;

class Map
{
 public:
  void init(Json::Value& theJson, const Config& theConfig);
  std::size_t hash_value(const State& theState) const;

  // The options of a request drawn in the box: the pixel tolerance in the CRS units of the box.
  // With "coverage" the polygons are simplified together (MapOptions::coverage, a linear
  // tolerance), else the simplifier's tolerance is converted as GeometrySimplifier::bbox() does.
  Engine::Gis::MapOptions optionsFor(const Fmi::Box& theBox) const;
  // The same in place (MapLayer: the map is made from JSON for each request), once per request
  void convertTolerance(const Fmi::Box& theBox);

  bool lines = false;
  // "coverage": simplify the polygons of the shape together, so that neighbours keep one border
  bool coverage = false;
  Engine::Gis::MapOptions options;

 private:
  double tolerance_px = 0;
};  // class Map

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
