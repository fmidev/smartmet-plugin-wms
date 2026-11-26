// ======================================================================
/*!
 * \brief Isoline value labels of a pointgrid cell (qdpress Equidistance*)
 *
 * qdpress EquidistanceMarking: the value is rounded to a multiple of a step and drawn only
 * when it is close to that multiple. EquidistanceAndAdjusting: the label of the rounded value
 * is moved to the nearest place where the field crosses the multiple, searched up, right,
 * down and left of the point within a radius; no crossing within the radius: not drawn
 * (NFmiParamRect::JustifyConturPlace; qdpress searches all four directions but only moves
 * the label for up and right, here all four are used).
 *
 * Directions: 0 up, 1 right, 2 down, 3 left on the view (y grows downwards).
 */
// ======================================================================

#pragma once

#include <json/value.h>
#include <array>
#include <cstddef>
#include <functional>
#include <optional>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
struct IsolineLabelSpec
{
  double step = 0;
  bool snap = false;      // false: "adjust"
  double radius = 0;      // adjust: search distance in layer pixels
  double tolerance = 0;   // snap: maximum |value - multiple|

  // Parses the 'isoline_label' object of a cell; throws for bad or unknown keys
  static IsolineLabelSpec parse(const Json::Value& theJson);
  std::size_t hash_value() const;
};

// The value rounded to the nearest multiple of the step: trunc((v + step/2) / step) * step
// (qdpress: the cast to long truncates towards zero)
double isolineRound(double theValue, double theStep);

// The nearest crossing of the multiple thePlot between theValue and the values sampled at
// theRadius up, right, down and left (kFloatMissing: no sample, that direction is skipped). The
// distance is |v - plot| / |v - sampled| * radius; the first direction wins a tie.
struct IsolineCrossing
{
  int direction = 0;
  double distance = 0;
};
std::optional<IsolineCrossing> isolineCrossing(double theValue,
                                               double thePlot,
                                               const std::array<float, 4>& theSampled,
                                               double theRadius);

// What a cell with isoline_label draws
struct IsolineResult
{
  bool drawn = false;
  float value = 0;  // the multiple to draw
  double dx = 0;    // the shift of the label in view pixels
  double dy = 0;
};

// theSample(direction) is the cell value at the radius in that direction (kFloatMissing if it
// cannot be read), called only in adjust mode. A missing theValue is not drawn.
IsolineResult isolineLabel(const IsolineLabelSpec& theSpec,
                           float theValue,
                           const std::function<float(int)>& theSample);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
