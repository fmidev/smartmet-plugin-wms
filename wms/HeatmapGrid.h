// ======================================================================
/*!
 * \brief Accumulation of points into a grid of heat values
 *
 * Each point adds a square stamp centered at the point to the grid.
 */
// ======================================================================

#pragma once

#include <cstddef>
#include <functional>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class HeatmapStamp
{
 public:
  // The value of a cell is given by the kernel as a function of the distance to the center
  // divided by radius+1. The result is clamped to 0...1.
  HeatmapStamp(unsigned theRadius, const std::function<float(float)>& theKernel);

  unsigned radius() const { return itsRadius; }
  std::size_t size() const { return 2 * std::size_t{itsRadius} + 1; }  // width and height
  const float* row(std::size_t y) const { return &itsValues[y * size()]; }

 private:
  unsigned itsRadius;
  std::vector<float> itsValues;
};

class HeatmapGrid
{
 public:
  HeatmapGrid() = default;
  HeatmapGrid(unsigned theWidth, unsigned theHeight);

  // The part of the stamp outside the grid is ignored, as are points outside the grid
  void add(long x, long y, const HeatmapStamp& theStamp);

  bool empty() const { return itsValues.empty(); }
  const std::vector<float>& values() const { return itsValues; }  // row by row

 private:
  long itsWidth = 0;
  long itsHeight = 0;
  std::vector<float> itsValues;
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
