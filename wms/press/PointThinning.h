// ======================================================================
/*!
 * \brief Thinning of the points of a pointgrid (qdpress DistanceCheck)
 *
 * A point is dropped when an already accepted point lies within the box |dx| < thin.dx and
 * |dy| < thin.dy and (by "value") has the same rounded key value. Points are tested in the
 * order given. A point whose key value is missing is never dropped by "value" and is not
 * remembered.
 *
 * With thin.group the accepted points are shared by all the pointgrids of one product rendering
 * with the same group name (the qdpress list of one #Segment over all its time steps), compared in
 * page coordinates: the layer pixel plus the translations of the enclosing groups.
 */
// ======================================================================

#pragma once

#include <json/value.h>
#include <cstddef>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
struct PointThinSpec
{
  double dx = 0;
  double dy = 0;
  bool by_value = true;  // false: "any"
  std::size_t cell = 0;  // index of the key cell
  double round = 1;      // key rounded to a multiple of this
  std::string group;     // non-empty: the accepted points are shared by the layers of the group

  // Parses the 'thin' object of a pointgrid layer; throws for bad or unknown keys
  static PointThinSpec parse(const Json::Value& theJson);
  std::size_t hash_value() const;
};

// The accepted points of one layer, or of a thin.group shared by several layers
struct ThinMemory
{
  struct Accepted
  {
    double x;
    double y;
    double key;
    bool keyed;  // remembered by a "value" layer (else by "any": no key)
  };
  std::vector<Accepted> points;
};

class PointThinner
{
 public:
  // theShared: the memory of the thin.group (not owned), nullptr for the layer's own memory
  explicit PointThinner(const PointThinSpec& theSpec, ThinMemory* theShared = nullptr)
      : spec(theSpec), memory(theShared ? theShared : &own)
  {
  }
  PointThinner(const PointThinner&) = delete;
  PointThinner& operator=(const PointThinner&) = delete;

  // True when the point is accepted (and remembered), false when it is dropped. theKey is the
  // key value, kFloatMissing (32700) for missing. "value" compares with the keyed points of the
  // same rounded key, "any" with all points.
  bool accept(double theX, double theY, float theKey);

 private:
  PointThinSpec spec;
  ThinMemory own;
  ThinMemory* memory;
};

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
