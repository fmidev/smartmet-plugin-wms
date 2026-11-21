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
