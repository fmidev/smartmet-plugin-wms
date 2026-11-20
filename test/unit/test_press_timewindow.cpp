// ======================================================================
// Unit tests for the qdpress-compatible press time windows.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressTimeWindowTest
#include <boost/test/unit_test.hpp>

#include "press/TimeWindow.h"

#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
Fmi::DateTime T(int y, unsigned m, unsigned d, int h)
{
  return Fmi::DateTime(Fmi::Date(y, m, d), Fmi::Hours(h));
}

WindowContext helsinkiLegacy()
{
  WindowContext c;
  c.first_plot_time = c.segment_time = T(2026, 11, 21, 10);
  c.rule = LocalTimeRule::Legacy;
  c.longitude = 24.94;
  c.legacy_dst = false;
  return c;
}

void check(const TimeRange& r, const Fmi::DateTime& a, const Fmi::DateTime& b)
{
  BOOST_CHECK(r.start == a);
  BOOST_CHECK(r.end == b);
}
}  // namespace

BOOST_AUTO_TEST_CASE(legacy_offsets)
{
  BOOST_CHECK_EQUAL(legacyUtcOffsetHours(24.94, false), 2);
  BOOST_CHECK_EQUAL(legacyUtcOffsetHours(19.93, false), 1);
  BOOST_CHECK_EQUAL(legacyUtcOffsetHours(19.93, true), 2);
  BOOST_CHECK_EQUAL(legacyUtcOffsetHours(0, false), 0);
  BOOST_CHECK_EQUAL(legacyUtcOffsetHours(0, true), -1);
  BOOST_CHECK_EQUAL(legacyUtcOffsetHours(-3.70, false), 0);
  BOOST_CHECK_EQUAL(legacyUtcOffsetHours(-3.70, true), -1);
}

BOOST_AUTO_TEST_CASE(absolute_window_helsinki_legacy)
{
  check(resolveWindow({8, 19}, helsinkiLegacy()), T(2026, 11, 21, 6), T(2026, 11, 21, 17));
}

BOOST_AUTO_TEST_CASE(relative_window)
{
  check(resolveWindow({-3, 3, true}, helsinkiLegacy()), T(2026, 11, 21, 7), T(2026, 11, 21, 13));
}

BOOST_AUTO_TEST_CASE(hour_over_24)
{
  check(resolveWindow({27, 30}, helsinkiLegacy()), T(2026, 11, 22, 1), T(2026, 11, 22, 4));
}

BOOST_AUTO_TEST_CASE(negative_hour)
{
  check(resolveWindow({-5, 6}, helsinkiLegacy()), T(2026, 11, 20, 17), T(2026, 11, 21, 4));
}

BOOST_AUTO_TEST_CASE(segment_offset)
{
  auto c = helsinkiLegacy();
  c.segment_time = c.first_plot_time + Fmi::Hours(24);
  check(resolveWindow({8, 19}, c), T(2026, 11, 22, 6), T(2026, 11, 22, 17));
}

BOOST_AUTO_TEST_CASE(timezone_rule_mariehamn)
{
  WindowContext c;
  c.first_plot_time = c.segment_time = T(2026, 11, 21, 10);
  c.rule = LocalTimeRule::TimeZone;
  c.tz = "Europe/Mariehamn";
  check(resolveWindow({8, 19}, c), T(2026, 11, 21, 6), T(2026, 11, 21, 17));

  c.rule = LocalTimeRule::Legacy;
  c.longitude = 19.93;
  check(resolveWindow({8, 19}, c), T(2026, 11, 21, 7), T(2026, 11, 21, 18));
}

BOOST_AUTO_TEST_CASE(timezone_rule_dst_change)
{
  WindowContext c;
  c.first_plot_time = c.segment_time = T(2026, 3, 29, 10);
  c.rule = LocalTimeRule::TimeZone;
  c.tz = "Europe/Helsinki";
  check(resolveWindow({0, 24}, c), T(2026, 3, 28, 22), T(2026, 3, 29, 21));
}

BOOST_AUTO_TEST_CASE(invalid_window_throws)
{
  BOOST_CHECK_THROW(resolveWindow({5, 3}, helsinkiLegacy()), Fmi::Exception);
  BOOST_CHECK_THROW(resolveWindow({-30, 0}, helsinkiLegacy()), Fmi::Exception);
}
