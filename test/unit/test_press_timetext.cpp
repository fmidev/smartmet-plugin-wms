// ======================================================================
// Unit tests for the sunrise and sunset times of the press timetext layer.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressTimeTextTest
#include <boost/test/unit_test.hpp>

#include "press/TimeTextLayer.h"

#include <macgyver/Astronomy.h>
#include <macgyver/DateTime.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/TimeZoneFactory.h>

using namespace SmartMet::Plugin::Dali::Press;

BOOST_AUTO_TEST_CASE(sun_times_helsinki)
{
  const auto tz = Fmi::TimeZoneFactory::instance().time_zone_from_string("Europe/Helsinki");
  const Fmi::Date date(2008, 8, 5);
  const double lon = 24.94;
  const double lat = 60.17;

  const auto st =
      Fmi::Astronomy::solar_time(Fmi::LocalDateTime(date, Fmi::Hours(12), tz), lon, lat);

  const auto rise = sunEvent("sunrise", date, lon, lat, tz);
  const auto set = sunEvent("sunset", date, lon, lat, tz);
  BOOST_REQUIRE(rise.has_value());
  BOOST_REQUIRE(set.has_value());
  BOOST_CHECK_EQUAL(rise->utc_time(), st.sunrise.utc_time());
  BOOST_CHECK_EQUAL(set->utc_time(), st.sunset.utc_time());
  BOOST_CHECK(*rise < *set);
}

BOOST_AUTO_TEST_CASE(sun_times_polar)
{
  const auto tz = Fmi::TimeZoneFactory::instance().time_zone_from_string("Europe/Helsinki");
  const Fmi::Date winter(2008, 12, 21);
  const Fmi::Date summer(2008, 6, 21);
  BOOST_CHECK(!sunEvent("sunrise", winter, 27.03, 69.91, tz));
  BOOST_CHECK(!sunEvent("sunset", winter, 27.03, 69.91, tz));
  BOOST_CHECK(!sunEvent("sunrise", summer, 27.03, 69.91, tz));
}

BOOST_AUTO_TEST_CASE(sun_times_bad_kind)
{
  const auto tz = Fmi::TimeZoneFactory::instance().time_zone_from_string("UTC");
  BOOST_CHECK_THROW(sunEvent("noon", Fmi::Date(2008, 8, 5), 25, 60, tz), Fmi::Exception);
}

// hour_tz: the hour of a valid time is a wall clock hour in that zone, displayed in another one
BOOST_AUTO_TEST_CASE(valid_text_time_hour_zone)
{
  const auto utc = Fmi::TimeZoneFactory::instance().time_zone_from_string("UTC");
  const auto helsinki = Fmi::TimeZoneFactory::instance().time_zone_from_string("Europe/Helsinki");

  const Fmi::DateTime winter_day(Fmi::Date(2026, 11, 23));
  const Fmi::DateTime summer_day(Fmi::Date(2026, 6, 15));

  // 12 UTC shown in Helsinki: 14 in winter, 15 in summer
  auto t = validTextTime(winter_day, 0, 12, utc);
  BOOST_CHECK_EQUAL(Fmi::LocalDateTime(t, helsinki).local_time().time_of_day().hours(), 14);
  t = validTextTime(summer_day, 0, 12, utc);
  BOOST_CHECK_EQUAL(Fmi::LocalDateTime(t, helsinki).local_time().time_of_day().hours(), 15);

  // Hour in the display zone (the default): 12 local
  t = validTextTime(summer_day, 1, 12, helsinki);
  BOOST_CHECK_EQUAL(t, Fmi::DateTime(Fmi::Date(2026, 6, 16), Fmi::Hours(9)));
  t = validTextTime(winter_day, 0, 12, helsinki);
  BOOST_CHECK_EQUAL(t, Fmi::DateTime(Fmi::Date(2026, 11, 23), Fmi::Hours(10)));
}
