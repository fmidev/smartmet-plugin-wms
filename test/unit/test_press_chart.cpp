// ======================================================================
// Unit tests for the press chart model: nice axes, polylines split at
// missing values and the chart period.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressChartTest
#include <boost/test/unit_test.hpp>

#include "press/ChartModel.h"
#include "press/ChartObservations.h"

#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/TimeZoneFactory.h>
#include <spine/None.h>
#include <algorithm>
#include <cmath>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
void checkTicks(const Axis& a, const std::vector<double>& expected)
{
  BOOST_REQUIRE_EQUAL(a.ticks.size(), expected.size());
  for (std::size_t i = 0; i < expected.size(); i++)
    BOOST_CHECK_CLOSE_FRACTION(a.ticks[i] + 1000, expected[i] + 1000, 1e-12);
}
}  // namespace

BOOST_AUTO_TEST_CASE(nice_axis_basic)
{
  const auto a = niceAxis(-3.2, 17.8, 6);
  BOOST_CHECK_EQUAL(a.min, -5);
  BOOST_CHECK_EQUAL(a.max, 20);
  checkTicks(a, {-5, 0, 5, 10, 15, 20});
}

BOOST_AUTO_TEST_CASE(nice_axis_crossing_zero)
{
  // Ticks are multiples of the step, so zero is a tick whenever the range crosses it
  const auto a = niceAxis(-0.7, 0.4, 7);
  BOOST_CHECK(std::find(a.ticks.begin(), a.ticks.end(), 0.0) != a.ticks.end());
  BOOST_CHECK_CLOSE(a.min, -0.8, 1e-9);
  BOOST_CHECK_CLOSE(a.max, 0.4, 1e-9);
  checkTicks(a, {-0.8, -0.6, -0.4, -0.2, 0, 0.2, 0.4});
  for (auto t : a.ticks)
    BOOST_CHECK(!std::signbit(t) || t != 0);  // no negative zero
  // With fewer ticks the step grows to 0.5
  checkTicks(niceAxis(-0.7, 0.4, 6), {-1, -0.5, 0, 0.5});
}

BOOST_AUTO_TEST_CASE(nice_axis_steps)
{
  // 1-2-5 steps: 0..47 with at most 6 ticks needs step 10
  auto a = niceAxis(0, 47, 6);
  checkTicks(a, {0, 10, 20, 30, 40, 50});
  // 2.1..9.3 with 5 ticks: step 2
  a = niceAxis(2.1, 9.3, 5);
  checkTicks(a, {2, 4, 6, 8, 10});
  // A step of 2 would need 6 ticks, 5 allowed: step 5
  a = niceAxis(0.5, 10.5, 5);
  checkTicks(a, {0, 5, 10, 15});
  // Exact tick values are kept, not widened
  a = niceAxis(-10, 20, 4);
  checkTicks(a, {-10, 0, 10, 20});
}

BOOST_AUTO_TEST_CASE(nice_axis_degenerate)
{
  // A single value gets a range around it
  auto a = niceAxis(5, 5, 6);
  BOOST_CHECK(a.min < 5 && a.max > 5);
  BOOST_CHECK(a.ticks.size() >= 2 && a.ticks.size() <= 6);
  a = niceAxis(0, 0, 6);
  BOOST_CHECK(a.min < 0 && a.max > 0);

  // All-zero data and a single value crossing nothing, with the fewest ticks allowed
  a = niceAxis(0, 0, 3);
  BOOST_CHECK(a.min < 0 && a.max > 0);
  checkTicks(a, {-1, 0, 1});
  a = niceAxis(-1, 1, 3);
  checkTicks(a, {-1, 0, 1});
  a = niceAxis(5, 5, 3);
  BOOST_CHECK(a.min < 5 && a.max > 5);
  BOOST_CHECK(a.ticks.size() >= 2 && a.ticks.size() <= 3);
  // Tiny and huge ranges never give a degenerate axis
  for (const auto& r : {std::make_pair(-1e-12, 1e-12),
                        std::make_pair(0.0, 1e-12),
                        std::make_pair(1e12, 1e12 + 1),
                        std::make_pair(-1e-12, 5.0)})
    for (int n : {3, 4, 6, 10})
    {
      a = niceAxis(r.first, r.second, n);
      BOOST_CHECK(a.max > a.min);
      BOOST_CHECK(a.ticks.size() >= 2 && a.ticks.size() <= static_cast<std::size_t>(n));
    }

  // Two ticks cannot cover a range crossing zero
  BOOST_CHECK_THROW(niceAxis(-1, 1, 2), Fmi::Exception);
  BOOST_CHECK_THROW(niceAxis(0, 0, 2), Fmi::Exception);
  BOOST_CHECK_THROW(niceAxis(0, 1, 1), Fmi::Exception);
  BOOST_CHECK_THROW(niceAxis(2, 1, 6), Fmi::Exception);
  BOOST_CHECK_THROW(niceAxis(NAN, 1, 6), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(chart_series_gaps)
{
  const std::vector<std::optional<double>> ys{1.0, 2.0, std::nullopt, 4.0, 5.0, 6.0};
  const auto lines = polylines(ys);
  BOOST_REQUIRE_EQUAL(lines.size(), 2u);
  BOOST_REQUIRE_EQUAL(lines[0].size(), 2u);
  BOOST_CHECK_EQUAL(lines[0][0].first, 0);
  BOOST_CHECK_EQUAL(lines[0][1].second, 2.0);
  BOOST_REQUIRE_EQUAL(lines[1].size(), 3u);
  BOOST_CHECK_EQUAL(lines[1][0].first, 3);
  BOOST_CHECK_EQUAL(lines[1][0].second, 4.0);
  BOOST_CHECK_EQUAL(lines[1][2].first, 5);
}

BOOST_AUTO_TEST_CASE(chart_series_edges)
{
  BOOST_CHECK(polylines({}).empty());
  BOOST_CHECK(polylines({std::nullopt, std::nullopt}).empty());
  // Leading and trailing gaps, a single point is its own run
  const auto lines = polylines({std::nullopt, 1.0, std::nullopt, 2.0, 3.0, std::nullopt});
  BOOST_REQUIRE_EQUAL(lines.size(), 2u);
  BOOST_CHECK_EQUAL(lines[0].size(), 1u);
  BOOST_CHECK_EQUAL(lines[0][0].first, 1);
  BOOST_CHECK_EQUAL(lines[1].size(), 2u);
}

BOOST_AUTO_TEST_CASE(chart_period_days)
{
  // Product day 14.8.2008: month start is day offset -13
  const Fmi::Date day(2008, 8, 14);
  auto days = chartDays(day, ChartPeriodEnd{true, 0}, ChartPeriodEnd{false, 0});
  BOOST_REQUIRE_EQUAL(days.size(), 14u);
  BOOST_CHECK_EQUAL(days.front(), -13);
  BOOST_CHECK_EQUAL(days.back(), 0);

  days = chartDays(day, ChartPeriodEnd{false, -9}, ChartPeriodEnd{false, 0});
  BOOST_REQUIRE_EQUAL(days.size(), 10u);
  BOOST_CHECK_EQUAL(days.front(), -9);

  // To before the month start: an empty period
  days = chartDays(Fmi::Date(2008, 8, 2), ChartPeriodEnd{true, 0}, ChartPeriodEnd{false, -3});
  BOOST_CHECK(days.empty());

  // On the first day of the month the month start is the product day
  days = chartDays(Fmi::Date(2008, 8, 1), ChartPeriodEnd{true, 0}, ChartPeriodEnd{false, 0});
  BOOST_REQUIRE_EQUAL(days.size(), 1u);
  BOOST_CHECK_EQUAL(days.front(), 0);
}

BOOST_AUTO_TEST_CASE(chart_scale)
{
  // Day index to x: the centres of n equal slots (matplotlib xlim(0, n))
  BOOST_CHECK_EQUAL(dayX(0, 10, 10, 110), 15);
  BOOST_CHECK_EQUAL(dayX(9, 10, 10, 110), 105);
  BOOST_CHECK_EQUAL(dayX(0, 1, 10, 100), 55);
  // Value to y: the axis minimum at the bottom
  const Axis a{-5, 20, {}};
  BOOST_CHECK_EQUAL(valueY(-5, a, 10, 60), 60);
  BOOST_CHECK_EQUAL(valueY(20, a, 10, 60), 10);
  BOOST_CHECK_EQUAL(valueY(7.5, a, 10, 60), 35);
}

BOOST_AUTO_TEST_CASE(chart_step_decimals)
{
  BOOST_CHECK_EQUAL(stepDecimals(5), 0);
  BOOST_CHECK_EQUAL(stepDecimals(10), 0);
  BOOST_CHECK_EQUAL(stepDecimals(0.5), 1);
  BOOST_CHECK_EQUAL(stepDecimals(0.2), 1);
  BOOST_CHECK_EQUAL(stepDecimals(0.25), 2);
  BOOST_CHECK_EQUAL(stepDecimals(0.05), 2);
  // Ticks differences carry rounding noise
  BOOST_CHECK_EQUAL(stepDecimals(0.4 - 0.2), 1);
  BOOST_CHECK_EQUAL(stepDecimals(niceAxis(-0.7, 0.4, 7).ticks[1] - niceAxis(-0.7, 0.4, 7).ticks[0]),
                    1);
}

BOOST_AUTO_TEST_CASE(chart_slots_day)
{
  // Day slots are the days of the period, each a window of one day
  const Fmi::Date day(2008, 8, 14);
  const auto slots =
      chartSlots(day, ChartPeriodEnd{true, 0}, ChartPeriodEnd{false, 0}, ChartStep::Day);
  BOOST_REQUIRE_EQUAL(slots.size(), 14u);
  BOOST_CHECK_EQUAL(slots.front().start, -13);
  BOOST_CHECK_EQUAL(slots.front().end, -12);
  BOOST_CHECK_EQUAL(slots.back().start, 0);
  BOOST_CHECK_EQUAL(slots.back().end, 1);
  BOOST_CHECK(
      chartSlots(
          Fmi::Date(2008, 8, 2), ChartPeriodEnd{true, 0}, ChartPeriodEnd{false, -3}, ChartStep::Day)
          .empty());
}

BOOST_AUTO_TEST_CASE(chart_slots_month)
{
  // 31.12.2007, 365 days back: the whole year 2007 as 12 month slots
  const Fmi::Date day(2007, 12, 31);
  auto slots =
      chartSlots(day, ChartPeriodEnd{false, -364}, ChartPeriodEnd{false, 0}, ChartStep::Month);
  BOOST_REQUIRE_EQUAL(slots.size(), 12u);
  BOOST_CHECK_EQUAL(slots[0].start, -364);  // 1.1.
  BOOST_CHECK_EQUAL(slots[0].end, -333);    // 1.2.
  BOOST_CHECK_EQUAL(slots[1].end - slots[1].start, 28);
  BOOST_CHECK_EQUAL(slots[11].start, -30);  // 1.12.
  BOOST_CHECK_EQUAL(slots[11].end, 1);

  // Partial months at both ends: 20.1.-10.3.2008 is 12 + 29 + 10 days
  slots = chartSlots(Fmi::Date(2008, 3, 10),
                     ChartPeriodEnd{false, -50},
                     ChartPeriodEnd{false, 0},
                     ChartStep::Month);
  BOOST_REQUIRE_EQUAL(slots.size(), 3u);
  BOOST_CHECK_EQUAL(slots[0].end - slots[0].start, 12);
  BOOST_CHECK_EQUAL(slots[1].end - slots[1].start, 29);
  BOOST_CHECK_EQUAL(slots[2].end - slots[2].start, 10);
  BOOST_CHECK_EQUAL(slots[2].end, 1);

  // Month start of the product day: one slot
  slots = chartSlots(
      Fmi::Date(2008, 8, 14), ChartPeriodEnd{true, 0}, ChartPeriodEnd{false, 0}, ChartStep::Month);
  BOOST_REQUIRE_EQUAL(slots.size(), 1u);
  BOOST_CHECK_EQUAL(slots[0].start, -13);
  BOOST_CHECK_EQUAL(slots[0].end, 1);
}

BOOST_AUTO_TEST_CASE(chart_slot_combine)
{
  const std::vector<std::optional<double>> full{1.0, 2.5, 0.0, 4.0};
  BOOST_CHECK_EQUAL(*combineSlot(full, SlotCombine::Sum, false), 7.5);
  BOOST_CHECK_EQUAL(*combineSlot(full, SlotCombine::Min, false), 0.0);
  BOOST_CHECK_EQUAL(*combineSlot(full, SlotCombine::Max, false), 4.0);
  BOOST_CHECK_EQUAL(*combineSlot(full, SlotCombine::Mean, false), 7.5 / 4);

  // A missing day makes the slot missing unless missing values are allowed
  const std::vector<std::optional<double>> gap{1.0, std::nullopt, 3.0};
  BOOST_CHECK(!combineSlot(gap, SlotCombine::Sum, false));
  BOOST_CHECK_EQUAL(*combineSlot(gap, SlotCombine::Sum, true), 4.0);
  BOOST_CHECK_EQUAL(*combineSlot(gap, SlotCombine::Mean, true), 2.0);
  BOOST_CHECK(!combineSlot({std::nullopt, std::nullopt}, SlotCombine::Sum, true));
  BOOST_CHECK(!combineSlot({}, SlotCombine::Sum, true));
}

BOOST_AUTO_TEST_CASE(chart_slot_combine_min_value)
{
  using V = std::vector<std::optional<double>>;
  // Trace precipitation -1 is clamped to 0 before combining
  const V days{-1.0, 2.0, std::nullopt, -1.0};
  BOOST_CHECK_CLOSE(*combineSlot(days, SlotCombine::Sum, true, 0.0), 2.0, 1e-9);
  BOOST_CHECK_CLOSE(*combineSlot(days, SlotCombine::Sum, true), 0.0, 1e-9);
  BOOST_CHECK_CLOSE(*combineSlot(days, SlotCombine::Min, true, 0.0), 0.0, 1e-9);
  BOOST_CHECK_CLOSE(*combineSlot(days, SlotCombine::Mean, true, 0.0), 2.0 / 3, 1e-9);
  // A single trace day is a zero slot, which draws no bar
  BOOST_CHECK_EQUAL(*combineSlot(V{-1.0}, SlotCombine::Sum, false, 0.0), 0.0);
  // Missing stays missing
  BOOST_CHECK(!combineSlot(V{-1.0, std::nullopt}, SlotCombine::Sum, false, 0.0));
  // Values above the minimum are unchanged
  BOOST_CHECK_CLOSE(*combineSlot(V{3.0, 4.0}, SlotCombine::Max, false, 0.0), 4.0, 1e-9);
}

BOOST_AUTO_TEST_CASE(bar_rects_negative_and_missing)
{
  const Axis axis{-10, 20, {-10, 0, 10, 20}};
  // Slots of 10 units, bars of 0.8 slots
  const std::vector<std::optional<double>> ys{5.0, std::nullopt, -4.0, 0.0, 30.0};
  const auto rects = barRects(ys, axis, 10, 0.8, 0);
  BOOST_REQUIRE_EQUAL(rects.size(), 3u);  // no bar for missing and zero

  // Positive: from 0 up, centred in the slot
  BOOST_CHECK_EQUAL(rects[0].slot, 0u);
  BOOST_CHECK_CLOSE(rects[0].x, 1, 1e-9);
  BOOST_CHECK_CLOSE(rects[0].width, 8, 1e-9);
  BOOST_CHECK_EQUAL(rects[0].low, 0);
  BOOST_CHECK_EQUAL(rects[0].high, 5);

  // Negative: from 0 down
  BOOST_CHECK_EQUAL(rects[1].slot, 2u);
  BOOST_CHECK_CLOSE(rects[1].x, 21, 1e-9);
  BOOST_CHECK_EQUAL(rects[1].low, -4);
  BOOST_CHECK_EQUAL(rects[1].high, 0);

  // Clipped to the axis
  BOOST_CHECK_EQUAL(rects[2].slot, 4u);
  BOOST_CHECK_EQUAL(rects[2].high, 20);

  // Offset by a fraction of the slot for side by side bars
  const auto shifted = barRects({1.0}, axis, 10, 0.4, -0.2);
  BOOST_REQUIRE_EQUAL(shifted.size(), 1u);
  BOOST_CHECK_CLOSE(shifted[0].x, 1, 1e-9);
  BOOST_CHECK_CLOSE(shifted[0].width, 4, 1e-9);

  // An axis without 0: the bar starts at the nearest axis end
  const Axis above{10, 20, {10, 20}};
  const auto r = barRects({15.0}, above, 10, 0.8, 0);
  BOOST_REQUIRE_EQUAL(r.size(), 1u);
  BOOST_CHECK_EQUAL(r[0].low, 10);
  BOOST_CHECK_EQUAL(r[0].high, 15);
}

BOOST_AUTO_TEST_CASE(reference_marks)
{
  // A mark per slot with a value, as wide as the bars
  const auto marks = referenceMarks({std::nullopt, 7.0, -2.0}, 10, 0.8, 0.1);
  BOOST_REQUIRE_EQUAL(marks.size(), 2u);
  BOOST_CHECK_EQUAL(marks[0].slot, 1u);
  BOOST_CHECK_CLOSE(marks[0].x, 12, 1e-9);
  BOOST_CHECK_CLOSE(marks[0].width, 8, 1e-9);
  BOOST_CHECK_EQUAL(marks[0].low, 7);
  BOOST_CHECK_EQUAL(marks[0].high, 7);
  BOOST_CHECK_EQUAL(marks[1].low, -2);
}

// ----------------------------------------------------------------------
// Observation series: the values by the UTC date of the time stamp
// ----------------------------------------------------------------------

namespace
{
namespace TS = SmartMet::TimeSeries;

// A time stamp given as UTC, with the local time of the zone
Fmi::LocalDateTime stamp(const std::string& theUtc, const std::string& theZone = "UTC")
{
  const auto tz = Fmi::TimeZoneFactory::instance().time_zone_from_string(theZone);
  return Fmi::LocalDateTime(Fmi::DateTime::from_iso_string(theUtc), tz);
}
}  // namespace

BOOST_AUTO_TEST_CASE(obs_days_daily_stamp)
{
  // Daily values at 00 UTC: the keys are the UTC dates, also when the series has local time
  for (const auto* zone : {"UTC", "Europe/Helsinki", "America/New_York"})
  {
    TS::TimeSeries ts;
    ts.emplace_back(TS::TimedValue(stamp("20261101T000000", zone), TS::Value(1.5)));
    ts.emplace_back(TS::TimedValue(stamp("20261102T000000", zone), TS::Value(-1.0)));
    ts.emplace_back(TS::TimedValue(stamp("20261103T230000", zone), TS::Value(4)));
    const auto days = observationDays(ts);
    BOOST_REQUIRE_EQUAL(days.size(), 3u);
    BOOST_CHECK_EQUAL(days.at(Fmi::Date(2026, 11, 1)), 1.5);
    BOOST_CHECK_EQUAL(days.at(Fmi::Date(2026, 11, 2)), -1.0);
    BOOST_CHECK_EQUAL(days.at(Fmi::Date(2026, 11, 3)), 4.0);  // 23 UTC is still the 3rd
  }
}

BOOST_AUTO_TEST_CASE(obs_days_month_stamp)
{
  // A monthly value stamped at the month start
  TS::TimeSeries ts;
  ts.emplace_back(TS::TimedValue(stamp("20261001T000000", "Europe/Helsinki"), TS::Value(77.0)));
  const auto days = observationDays(ts);
  BOOST_REQUIRE_EQUAL(days.size(), 1u);
  BOOST_CHECK_EQUAL(days.at(Fmi::Date(2026, 10, 1)), 77.0);
}

BOOST_AUTO_TEST_CASE(obs_days_missing)
{
  TS::TimeSeries ts;
  ts.emplace_back(TS::TimedValue(stamp("20261101T000000"), TS::Value(SmartMet::Spine::None())));
  ts.emplace_back(TS::TimedValue(stamp("20261102T000000"), TS::Value("text")));
  ts.emplace_back(TS::TimedValue(stamp("20261103T000000"), TS::Value(std::nan(""))));
  ts.emplace_back(TS::TimedValue(stamp("20261104T000000"), TS::Value(2.0)));
  const auto days = observationDays(ts);
  BOOST_REQUIRE_EQUAL(days.size(), 1u);
  BOOST_CHECK_EQUAL(days.begin()->first, Fmi::Date(2026, 11, 4));
}

BOOST_AUTO_TEST_CASE(obs_days_first_wins)
{
  TS::TimeSeries ts;
  ts.emplace_back(TS::TimedValue(stamp("20261101T000000"), TS::Value(1.0)));
  ts.emplace_back(TS::TimedValue(stamp("20261101T120000"), TS::Value(2.0)));
  const auto days = observationDays(ts);
  BOOST_REQUIRE_EQUAL(days.size(), 1u);
  BOOST_CHECK_EQUAL(days.begin()->second, 1.0);
}

BOOST_AUTO_TEST_CASE(obs_days_empty)
{
  BOOST_CHECK(observationDays(TS::TimeSeries()).empty());
}

// Trace precipitation (-1) is raised to 0 by min_value, a missing day is no bar: the slot code
// combines the daily values of the observations
BOOST_AUTO_TEST_CASE(obs_days_trace)
{
  TS::TimeSeries ts;
  ts.emplace_back(TS::TimedValue(stamp("20261101T000000"), TS::Value(-1.0)));
  ts.emplace_back(TS::TimedValue(stamp("20261102T000000"), TS::Value(2.5)));
  const auto days = observationDays(ts);
  std::vector<std::optional<double>> daily;
  for (int d = 1; d <= 3; d++)
  {
    const auto it = days.find(Fmi::Date(2026, 11, d));
    daily.emplace_back(it == days.end() ? std::nullopt : std::optional<double>(it->second));
  }
  BOOST_CHECK_EQUAL(*combineSlot({daily[0]}, SlotCombine::Sum, false, 0.0), 0.0);
  BOOST_CHECK_EQUAL(*combineSlot({daily[1]}, SlotCombine::Sum, false, 0.0), 2.5);
  BOOST_CHECK(!combineSlot({daily[2]}, SlotCombine::Sum, false, 0.0));
}

// ----------------------------------------------------------------------
// Calendar-month periods, y label spacing and two-month titles
// ----------------------------------------------------------------------

BOOST_AUTO_TEST_CASE(period_months_back)
{
  // One month back from 31.3. is the last day of February, then the day offset
  const Fmi::Date day(2026, 3, 31);
  const auto days = chartDays(day, ChartPeriodEnd{false, 0, -1}, ChartPeriodEnd{false, 0});
  BOOST_REQUIRE(!days.empty());
  BOOST_CHECK_EQUAL(day + days.front(), Fmi::Date(2026, 2, 28));
  BOOST_CHECK_EQUAL(days.back(), 0);
  BOOST_CHECK_EQUAL(days.size(), 32u);

  // A leap year February, and the year boundary both ways
  BOOST_CHECK_EQUAL(Fmi::Date(2028, 3, 31) + periodOffset(Fmi::Date(2028, 3, 31), {false, 0, -1}),
                    Fmi::Date(2028, 2, 29));
  BOOST_CHECK_EQUAL(Fmi::Date(2026, 1, 15) + periodOffset(Fmi::Date(2026, 1, 15), {false, 0, -1}),
                    Fmi::Date(2025, 12, 15));
  BOOST_CHECK_EQUAL(Fmi::Date(2026, 12, 31) + periodOffset(Fmi::Date(2026, 12, 31), {false, 0, 2}),
                    Fmi::Date(2027, 2, 28));
  BOOST_CHECK_EQUAL(
      Fmi::Date(2026, 11, 24) + periodOffset(Fmi::Date(2026, 11, 24), {false, 0, -12}),
      Fmi::Date(2025, 11, 24));
  // Months, then days
  BOOST_CHECK_EQUAL(
      Fmi::Date(2026, 11, 24) + periodOffset(Fmi::Date(2026, 11, 24), {false, -1, -1}),
      Fmi::Date(2026, 10, 23));
}

BOOST_AUTO_TEST_CASE(period_months_back_plain)
{
  const Fmi::Date day(2026, 11, 24);
  const auto days = chartDays(day, ChartPeriodEnd{false, 0, -1}, ChartPeriodEnd{false, -1});
  BOOST_REQUIRE(!days.empty());
  BOOST_CHECK_EQUAL(day + days.front(), Fmi::Date(2026, 10, 24));
  BOOST_CHECK_EQUAL(day + days.back(), Fmi::Date(2026, 11, 23));
  BOOST_CHECK_EQUAL(days.size(), 31u);
  // Without months the offsets are as before
  BOOST_CHECK_EQUAL(periodOffset(day, ChartPeriodEnd{false, -5}), -5);
  BOOST_CHECK_EQUAL(periodOffset(day, ChartPeriodEnd{true, 0}), -23);
}

BOOST_AUTO_TEST_CASE(y_label_every_2)
{
  // Ticks -10, -5, 0, 5, 10: labels on -10, 0, 10
  const auto every2 = labelIndices(5, 2);
  BOOST_REQUIRE_EQUAL(every2.size(), 3u);
  BOOST_CHECK_EQUAL(every2[0], 0u);
  BOOST_CHECK_EQUAL(every2[1], 2u);
  BOOST_CHECK_EQUAL(every2[2], 4u);
  BOOST_CHECK_EQUAL(labelIndices(5, 1).size(), 5u);
  BOOST_CHECK_EQUAL(labelIndices(4, 2).size(), 2u);
  BOOST_CHECK(labelIndices(0, 2).empty());
}

BOOST_AUTO_TEST_CASE(title_range)
{
  const auto tz = Fmi::TimeZoneFactory::instance().time_zone_from_string("Europe/Helsinki");
  auto at = [&](int y, int m, int d)
  { return Fmi::LocalDateTime(Fmi::Date(y, m, d), Fmi::Hours(12), tz); };
  const std::optional<std::string> range("%~B");
  // 24.10. - 23.11.: two months
  BOOST_CHECK_EQUAL(chartTitle(at(2026, 10, 24), at(2026, 11, 23), "%~B %Y", range, "fi"),
                    "Lokakuu - Marraskuu 2026");
  // 1.11. - 23.11.: one month
  BOOST_CHECK_EQUAL(chartTitle(at(2026, 11, 1), at(2026, 11, 23), "%~B %Y", range, "fi"),
                    "Marraskuu 2026");
  // Without a range format the last day only
  BOOST_CHECK_EQUAL(chartTitle(at(2026, 10, 24), at(2026, 11, 23), "%~B %Y", std::nullopt, "fi"),
                    "Marraskuu 2026");
  // Years
  BOOST_CHECK_EQUAL(
      chartTitle(at(2025, 12, 1), at(2026, 11, 23), "%Y", std::optional<std::string>("%Y"), "fi"),
      "2025 - 2026");
  BOOST_CHECK_EQUAL(
      chartTitle(at(2026, 1, 1), at(2026, 11, 23), "%Y", std::optional<std::string>("%Y"), "fi"),
      "2026");
}

BOOST_AUTO_TEST_CASE(period_month_start_months_back)
{
  // The first day of the month 11 months back: 12 calendar months with the current one
  const Fmi::Date day(2026, 11, 21);
  const auto first = periodOffset(day, ChartPeriodEnd{true, 0, -11});
  BOOST_CHECK_EQUAL(day + first, Fmi::Date(2025, 12, 1));
  const auto slots =
      chartSlots(day, ChartPeriodEnd{true, 0, -11}, ChartPeriodEnd{false, 0}, ChartStep::Month);
  BOOST_REQUIRE_EQUAL(slots.size(), 12u);
  BOOST_CHECK_EQUAL(day + slots.front().start, Fmi::Date(2025, 12, 1));
  BOOST_CHECK_EQUAL(slots.back().end, 1);
  BOOST_CHECK_EQUAL(day + slots.back().start, Fmi::Date(2026, 11, 1));
  // months 0 is the month of the product day
  BOOST_CHECK_EQUAL(periodOffset(day, ChartPeriodEnd{true, 0, 0}), -20);
  // and a day offset applies after it
  BOOST_CHECK_EQUAL(day + periodOffset(day, ChartPeriodEnd{true, 3, -1}), Fmi::Date(2026, 10, 4));
}

BOOST_AUTO_TEST_CASE(chart_obs_requires_fmisid)
{
  BOOST_CHECK_THROW(requireObservationFmisid(true, std::nullopt), Fmi::Exception);
  BOOST_CHECK_NO_THROW(requireObservationFmisid(true, 101004));
  // A querydata-only chart does not need it
  BOOST_CHECK_NO_THROW(requireObservationFmisid(false, std::nullopt));
}

BOOST_AUTO_TEST_CASE(chart_obs_hash)
{
  // Any observation series disables the product cache
  BOOST_CHECK(!uncacheableHash({false, false}));
  BOOST_CHECK(!uncacheableHash({}));
  BOOST_REQUIRE(uncacheableHash({false, true}));
  BOOST_CHECK_EQUAL(*uncacheableHash({true}), Fmi::bad_hash);
}
