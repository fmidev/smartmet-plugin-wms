// ======================================================================
// Unit tests for the press chart model: nice axes, polylines split at
// missing values and the chart period.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressChartTest
#include <boost/test/unit_test.hpp>

#include "press/ChartModel.h"

#include <macgyver/Exception.h>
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
