// ======================================================================
/*!
 * \brief Press chart model: axes, polylines and the chart period
 *
 * Pure helpers of the press chart layer, which replaces the matplotlib
 * graphs of the press production (the monthly fractile graph and the
 * precipitation bar graphs).
 */
// ======================================================================

#pragma once

#include "press/TimeFormat.h"
#include <macgyver/DateTime.h>
#include <macgyver/LocalDateTime.h>
#include <cstddef>
#include <optional>
#include <string>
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

// An end of the chart period: the product day shifted by whole calendar months (the day clamped
// to the last day of the month, 31.3. one month back is 28.2.) or, with month_start, the first day
// of that month (months 0: the month of the product day), and then by a day offset
struct ChartPeriodEnd
{
  bool month_start = false;
  int day = 0;
  int months = 0;
};

// The day offset of a period end from the product day
int periodOffset(const Fmi::Date& theProductDay, const ChartPeriodEnd& theEnd);

// The day offsets (from the product day) of the period, empty if it ends before it starts
std::vector<int> chartDays(const Fmi::Date& theProductDay,
                           const ChartPeriodEnd& theFrom,
                           const ChartPeriodEnd& theTo);

// The step of the chart slots
enum class ChartStep
{
  Day,
  Month
};

// A slot of the chart: the day offsets [start, end) from the product day
struct ChartSlot
{
  int start = 0;
  int end = 0;
};

// The slots of the period: one per day, or one per calendar month holding the days of the
// month within the period. Empty if the period ends before it starts.
std::vector<ChartSlot> chartSlots(const Fmi::Date& theProductDay,
                                  const ChartPeriodEnd& theFrom,
                                  const ChartPeriodEnd& theTo,
                                  ChartStep theStep);

// How the daily values of a slot are combined
enum class SlotCombine
{
  Sum,
  Min,
  Max,
  Mean
};

// The value of a slot from its daily values: a missing day makes the slot missing unless
// theAllowMissing, then missing days are skipped. No values at all is missing. Daily values below
// theMinValue are raised to it first (trace precipitation -1 becomes 0).
std::optional<double> combineSlot(const std::vector<std::optional<double>>& theDays,
                                  SlotCombine theCombine,
                                  bool theAllowMissing,
                                  std::optional<double> theMinValue = std::nullopt);

// A bar or reference mark of a slot: x and width relative to the left edge of the plot area,
// low and high in data units
struct BarRect
{
  std::size_t slot = 0;
  double x = 0;
  double width = 0;
  double low = 0;
  double high = 0;
};

// The bars of a series: bar_width (fraction of the slot) wide, centred in the slot and moved
// by offset (fraction of the slot), from 0 to the value clipped to the axis (from the nearest
// axis end if the axis excludes 0). Missing values and zeros have no bar.
std::vector<BarRect> barRects(const std::vector<std::optional<double>>& ys,
                              const Axis& axis,
                              double slot_width,
                              double bar_width,
                              double offset);

// The reference marks of a series: placed as the bars, low = high = the value. Missing values
// have no mark.
std::vector<BarRect> referenceMarks(const std::vector<std::optional<double>>& ys,
                                    double slot_width,
                                    double bar_width,
                                    double offset);

// The indices 0, n, 2n, ... below theCount: the ticks of the y axis with a label (from the lowest)
std::vector<std::size_t> labelIndices(std::size_t theCount, int theEvery);

// The title of a period from theFirst to theLast day: theFormat of the last day, preceded by
// theRangeFormat of the first day and " - " when the two days format differently with
// theRangeFormat ("Lokakuu - Marraskuu 2026"), e.g. a period over two months
std::string chartTitle(const Fmi::LocalDateTime& theFirst,
                       const Fmi::LocalDateTime& theLast,
                       const std::string& theFormat,
                       const std::optional<std::string>& theRangeFormat,
                       const TimeLocale& theLanguage);

// x of slot index i of n slots: the centre of the i-th of n equal slots between left and right
double dayX(std::size_t i, std::size_t n, double left, double right);

// The decimals needed to print multiples of the step exactly (0.5 -> 1, 0.25 -> 2, 5 -> 0)
int stepDecimals(double step);

// y of a value on the axis: the axis minimum at bottom, the maximum at top
double valueY(double value, const Axis& axis, double top, double bottom);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
