#include "HeatmapGrid.h"
#include <algorithm>
#include <cmath>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
HeatmapStamp::HeatmapStamp(unsigned theRadius, const std::function<float(float)>& theKernel)
    : itsRadius(theRadius), itsValues(size() * size())
{
  const double r = theRadius;
  auto* value = itsValues.data();
  for (std::size_t y = 0; y < size(); ++y)
    for (std::size_t x = 0; x < size(); ++x)
    {
      const double dx = x - r;
      const double dy = y - r;
      const auto dist = static_cast<float>(std::sqrt(dx * dx + dy * dy) / (r + 1));
      *value++ = std::clamp(theKernel(dist), 0.0F, 1.0F);
    }
}

HeatmapGrid::HeatmapGrid(unsigned theWidth, unsigned theHeight)
    : itsWidth(theWidth), itsHeight(theHeight), itsValues(std::size_t{theWidth} * theHeight)
{
}

void HeatmapGrid::add(long x, long y, const HeatmapStamp& theStamp)
{
  if (x < 0 || y < 0 || x >= itsWidth || y >= itsHeight)
    return;

  const long r = theStamp.radius();
  const long x1 = std::max(x - r, 0L);
  const long x2 = std::min(x + r, itsWidth - 1);
  const long y1 = std::max(y - r, 0L);
  const long y2 = std::min(y + r, itsHeight - 1);
  const long n = x2 - x1 + 1;

  for (long j = y1; j <= y2; ++j)
  {
    float* out = &itsValues[j * itsWidth + x1];
    const float* in = theStamp.row(j - (y - r)) + (x1 - (x - r));
    for (long i = 0; i < n; ++i)
      out[i] += in[i];
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
