#include "press/ChartModel.h"
#include <macgyver/Exception.h>
#include <algorithm>
#include <cmath>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// ----------------------------------------------------------------------
/*!
 * \brief A nice axis with 1-2-5 steps
 *
 * Ticks are k * step for integer k, computed as k * mult * 10^e or k * mult / 10^-e so that
 * decimal steps give the exact decimal values (-4 * 0.2 would give -0.8000000000000002).
 */
// ----------------------------------------------------------------------

Axis niceAxis(double data_min, double data_max, int max_ticks)
{
  // Two ticks cannot cover a range crossing zero with multiples of a step
  if (max_ticks < 3)
    throw Fmi::Exception(BCP, "Chart axis needs at least 3 ticks");
  if (!std::isfinite(data_min) || !std::isfinite(data_max))
    throw Fmi::Exception(BCP, "Chart axis range is not finite");
  if (data_min > data_max)
    throw Fmi::Exception(BCP, "Chart axis minimum is greater than the maximum");

  double lo = data_min;
  double hi = data_max;
  if (lo == hi)
  {
    // A single value: widen by 10 % of its magnitude, 1 for zero
    const double span = (lo != 0 ? std::abs(lo) * 0.1 : 1.0);
    lo -= span;
    hi += span;
  }

  const double raw = (hi - lo) / (max_ticks - 1);
  int e = static_cast<int>(std::floor(std::log10(raw)));
  // Snap to a tick within rounding noise relative to the range in steps. The snapping keeps
  // lo/step < hi/step, so the axis always has at least two ticks.
  auto snap = [](double r, double tolerance, bool down)
  {
    const double k = std::round(r);
    if (std::abs(r - k) <= tolerance)
      return static_cast<long>(k);
    return static_cast<long>(down ? std::floor(r) : std::ceil(r));
  };

  for (;; ++e)
  {
    const double p = std::pow(10.0, std::abs(e));
    for (int mult : {1, 2, 5})
    {
      const double step = (e >= 0 ? mult * p : mult / p);
      const double tolerance = 1e-9 * (hi - lo) / step;
      const auto kmin = snap(lo / step, tolerance, true);
      const auto kmax = snap(hi / step, tolerance, false);
      if (kmax <= kmin || kmax - kmin + 1 > max_ticks)
        continue;

      Axis axis;
      for (long k = kmin; k <= kmax; k++)
      {
        const double tick =
            (e >= 0 ? static_cast<double>(k * mult) * p : static_cast<double>(k * mult) / p);
        axis.ticks.push_back(tick + 0.0);  // no negative zero
      }
      axis.min = axis.ticks.front();
      axis.max = axis.ticks.back();
      if (!(axis.max > axis.min))
        throw Fmi::Exception(BCP, "Internal error: degenerate chart axis");
      return axis;
    }
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Split a series into runs of non-missing values
 */
// ----------------------------------------------------------------------

std::vector<std::vector<std::pair<double, double>>> polylines(
    const std::vector<std::optional<double>>& ys)
{
  std::vector<std::vector<std::pair<double, double>>> lines;
  bool open = false;
  for (std::size_t i = 0; i < ys.size(); i++)
  {
    if (!ys[i])
    {
      open = false;
      continue;
    }
    if (!open)
      lines.emplace_back();
    open = true;
    lines.back().emplace_back(static_cast<double>(i), *ys[i]);
  }
  return lines;
}

// ----------------------------------------------------------------------
/*!
 * \brief The day offsets of the chart period
 */
// ----------------------------------------------------------------------

std::vector<int> chartDays(const Fmi::Date& theProductDay,
                           const ChartPeriodEnd& theFrom,
                           const ChartPeriodEnd& theTo)
{
  auto offset = [&](const ChartPeriodEnd& end)
  { return end.month_start ? 1 - static_cast<int>(theProductDay.day()) : end.day; };

  std::vector<int> days;
  for (int d = offset(theFrom); d <= offset(theTo); d++)
    days.push_back(d);
  return days;
}

// ----------------------------------------------------------------------
/*!
 * \brief The slots of the chart period
 */
// ----------------------------------------------------------------------

std::vector<ChartSlot> chartSlots(const Fmi::Date& theProductDay,
                                  const ChartPeriodEnd& theFrom,
                                  const ChartPeriodEnd& theTo,
                                  ChartStep theStep)
{
  std::vector<ChartSlot> slots;
  for (int day : chartDays(theProductDay, theFrom, theTo))
  {
    if (theStep == ChartStep::Month && !slots.empty())
    {
      const auto date = theProductDay + day;
      if (date.day() != 1)
      {
        slots.back().end = day + 1;
        continue;
      }
    }
    slots.push_back(ChartSlot{day, day + 1});
  }
  return slots;
}

std::optional<double> combineSlot(const std::vector<std::optional<double>>& theDays,
                                  SlotCombine theCombine,
                                  bool theAllowMissing,
                                  std::optional<double> theMinValue)
{
  std::optional<double> result;
  std::size_t n = 0;
  for (auto v : theDays)
  {
    if (!v)
    {
      if (!theAllowMissing)
        return std::nullopt;
      continue;
    }
    if (theMinValue && *v < *theMinValue)
      v = *theMinValue;
    ++n;
    if (!result)
      result = *v;
    else if (theCombine == SlotCombine::Min)
      result = std::min(*result, *v);
    else if (theCombine == SlotCombine::Max)
      result = std::max(*result, *v);
    else
      *result += *v;
  }
  if (result && theCombine == SlotCombine::Mean)
    *result /= static_cast<double>(n);
  return result;
}

namespace
{
double barLeft(std::size_t i, double slot_width, double bar_width, double offset)
{
  return slot_width * (static_cast<double>(i) + 0.5 + offset - bar_width / 2);
}
}  // namespace

std::vector<BarRect> barRects(const std::vector<std::optional<double>>& ys,
                              const Axis& axis,
                              double slot_width,
                              double bar_width,
                              double offset)
{
  const double base = std::clamp(0.0, axis.min, axis.max);
  std::vector<BarRect> rects;
  for (std::size_t i = 0; i < ys.size(); i++)
  {
    if (!ys[i] || *ys[i] == 0)
      continue;
    const double v = std::clamp(*ys[i], axis.min, axis.max);
    rects.push_back(BarRect{i,
                            barLeft(i, slot_width, bar_width, offset),
                            slot_width * bar_width,
                            std::min(base, v),
                            std::max(base, v)});
  }
  return rects;
}

std::vector<BarRect> referenceMarks(const std::vector<std::optional<double>>& ys,
                                    double slot_width,
                                    double bar_width,
                                    double offset)
{
  std::vector<BarRect> marks;
  for (std::size_t i = 0; i < ys.size(); i++)
    if (ys[i])
      marks.push_back(BarRect{
          i, barLeft(i, slot_width, bar_width, offset), slot_width * bar_width, *ys[i], *ys[i]});
  return marks;
}

double dayX(std::size_t i, std::size_t n, double left, double right)
{
  return left + (right - left) * (static_cast<double>(i) + 0.5) / static_cast<double>(n);
}

int stepDecimals(double step)
{
  for (int d = 0; d < 10; d++)
  {
    const double scaled = std::abs(step) * std::pow(10.0, d);
    if (std::abs(scaled - std::round(scaled)) < 1e-9 * std::max(1.0, scaled))
      return d;
  }
  return 10;
}

double valueY(double value, const Axis& axis, double top, double bottom)
{
  return bottom - (bottom - top) * (value - axis.min) / (axis.max - axis.min);
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
