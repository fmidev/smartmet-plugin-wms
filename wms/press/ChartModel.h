// ======================================================================
/*!
 * \brief Press chart model: axes, polylines and the chart period
 *
 * Pure helpers of the press chart layer, which replaces the matplotlib
 * graphs of the press production (the monthly fractile graph).
 */
// ======================================================================

#pragma once

#include <macgyver/DateTime.h>
#include <optional>
#include <utility>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
struct Axis
{
  double min;
  double max;
  std::vector<double> ticks;
};

// An axis covering [data_min, data_max] with at most max_ticks ticks at multiples of a
// 1-2-5 step (so 0 is a tick when the range crosses it). The axis ends at the first ticks at
// or outside the data, max > min always. A single value is widened by 10 % of its magnitude
// (1 for zero). Throws if max_ticks < 3, a value is not finite or data_min > data_max.
Axis niceAxis(double data_min, double data_max, int max_ticks);

// The runs of consecutive non-missing values as (index, value) points
std::vector<std::vector<std::pair<double, double>>> polylines(
    const std::vector<std::optional<double>>& ys);

// An end of the chart period: the first day of the month of the product day, or a day offset
// from the product day
struct ChartPeriodEnd
{
  bool month_start = false;
  int day = 0;
};

// The day offsets (from the product day) of the period, empty if it ends before it starts
std::vector<int> chartDays(const Fmi::Date& theProductDay,
                           const ChartPeriodEnd& theFrom,
                           const ChartPeriodEnd& theTo);

// x of day index i of n days: the centre of the i-th of n equal slots between left and right
double dayX(std::size_t i, std::size_t n, double left, double right);

// The decimals needed to print multiples of the step exactly (0.5 -> 1, 0.25 -> 2, 5 -> 0)
int stepDecimals(double step);

// y of a value on the axis: the axis minimum at bottom, the maximum at top
double valueY(double value, const Axis& axis, double top, double bottom);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
