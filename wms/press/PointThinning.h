// ======================================================================
/*!
 * \brief Thinning of the points of a pointgrid (qdpress DistanceCheck)
 *
 * A point is dropped when an already accepted point lies within the box |dx| < thin.dx and
 * |dy| < thin.dy and (by "value") has the same rounded key value. Points are tested in the
 * order given. A point whose key value is missing is never dropped by "value" and is not
 * remembered.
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

  // Parses the 'thin' object of a pointgrid layer; throws for bad or unknown keys
  static PointThinSpec parse(const Json::Value& theJson);
  std::size_t hash_value() const;
};

class PointThinner
{
 public:
  explicit PointThinner(const PointThinSpec& theSpec) : spec(theSpec) {}

  // True when the point is accepted (and remembered), false when it is dropped. theKey is the
  // key value, kFloatMissing (32700) for missing.
  bool accept(double theX, double theY, float theKey);

 private:
  struct Accepted
  {
    double x;
    double y;
    double key;
  };
  PointThinSpec spec;
  std::vector<Accepted> points;
};

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
