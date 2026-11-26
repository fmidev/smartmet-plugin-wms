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

// tz "location": the zone of the longitude and latitude from the lookup
BOOST_AUTO_TEST_CASE(location_zone)
{
  auto lookup = [](double lon, double lat) -> std::string
  {
    if (lon > 100)
      return "Asia/Tokyo";
    if (lat < -50)
      return "America/Argentina/Ushuaia";
    if (lon < -150)
      return "Pacific/Honolulu";
    return lon == 0 ? "" : "No/Such_Zone";
  };
  BOOST_CHECK_EQUAL(locationZone(lookup, 139.7, 35.7)->name(), "Asia/Tokyo");
  BOOST_CHECK_EQUAL(locationZone(lookup, -68.3, -54.8)->name(), "America/Argentina/Ushuaia");
  BOOST_CHECK_EQUAL(locationZone(lookup, -157.9, 21.3)->name(), "Pacific/Honolulu");
  BOOST_CHECK_THROW(locationZone(lookup, 0, 0), Fmi::Exception);   // no name
  BOOST_CHECK_THROW(locationZone(lookup, 1, 1), std::exception);   // unknown zone
}

// Polar day and night by the elevation at local noon, both hemispheres, all seasons
BOOST_AUTO_TEST_CASE(polar_state_both_hemispheres)
{
  const auto utc = Fmi::TimeZoneFactory::instance().time_zone_from_string("UTC");
  const Fmi::Date june(2026, 6, 21);
  const Fmi::Date december(2026, 12, 21);

  // Utsjoki: sun does not set in June, does not rise in December
  BOOST_CHECK(polarState(june, 27.0, 69.9, utc) == PolarState::Day);
  BOOST_CHECK(polarState(december, 27.0, 69.9, utc) == PolarState::Night);
  // Longyearbyen
  BOOST_CHECK(polarState(june, 15.6, 78.2, utc) == PolarState::Day);
  BOOST_CHECK(polarState(december, 15.6, 78.2, utc) == PolarState::Night);
  // South hemisphere is the other way round (McMurdo, the South Pole region)
  BOOST_CHECK(polarState(june, 166.7, -77.85, utc) == PolarState::Night);
  BOOST_CHECK(polarState(december, 166.7, -77.85, utc) == PolarState::Day);
  BOOST_CHECK(polarState(june, 0, -85, utc) == PolarState::Night);
  BOOST_CHECK(polarState(december, 0, -85, utc) == PolarState::Day);
  // The same through sunEvent: no event on those dates
  BOOST_CHECK(!sunEvent("sunrise", june, 166.7, -77.85, utc));
  BOOST_CHECK(!sunEvent("sunset", december, 166.7, -77.85, utc));

  // Ushuaia (54.8 S) never has polar day, the sun times exist at the summer solstice
  const auto ushuaia = Fmi::TimeZoneFactory::instance().time_zone_from_string("America/Argentina/Ushuaia");
  const auto rise = sunEvent("sunrise", december, -68.3, -54.8, ushuaia);
  const auto set = sunEvent("sunset", december, -68.3, -54.8, ushuaia);
  BOOST_REQUIRE(rise && set);
  BOOST_CHECK(*set - *rise > Fmi::Hours(17));

  // The date of the event is the local date in the zone of the location
  const auto honolulu = Fmi::TimeZoneFactory::instance().time_zone_from_string("Pacific/Honolulu");
  const auto h = sunEvent("sunset", Fmi::Date(2026, 11, 26), -157.86, 21.31, honolulu);
  BOOST_REQUIRE(h);
  BOOST_CHECK(h->local_time().date() == Fmi::Date(2026, 11, 26));
}

// An event that exists but falls on another local date is returned (printed), not a polar text
BOOST_AUTO_TEST_CASE(sun_event_on_other_local_date)
{
  const auto hki = Fmi::TimeZoneFactory::instance().time_zone_from_string("Europe/Helsinki");
  const Fmi::Date midsummer(2026, 6, 21);
  // Oulu: the sun sets after midnight, on the next local date
  const auto set = sunEvent("sunset", midsummer, 25.47, 65.01, hki);
  BOOST_REQUIRE(set.has_value());
  BOOST_CHECK(set->local_time().date() == Fmi::Date(2026, 6, 22));
  BOOST_CHECK_EQUAL(set->local_time().time_of_day().hours(), 0);
  const auto rise = sunEvent("sunrise", midsummer, 25.47, 65.01, hki);
  BOOST_REQUIRE(rise.has_value());
  BOOST_CHECK(rise->local_time().date() == midsummer);
  // The sun truly does not set in Utsjoki: still no event, polar day
  BOOST_CHECK(!sunEvent("sunset", midsummer, 27.0, 69.9, hki));
  BOOST_CHECK(polarState(midsummer, 27.0, 69.9, hki) == PolarState::Day);
  // Helsinki unchanged: both on the date
  const auto hs = sunEvent("sunset", midsummer, 24.94, 60.17, hki);
  BOOST_REQUIRE(hs);
  BOOST_CHECK(hs->local_time().date() == midsummer);

  // Southern hemisphere: Ushuaia at the December solstice, sunset late the same date
  const auto ush = Fmi::TimeZoneFactory::instance().time_zone_from_string("America/Argentina/Ushuaia");
  const auto us = sunEvent("sunset", Fmi::Date(2026, 12, 21), -68.3, -54.8, ush);
  BOOST_REQUIRE(us);
  BOOST_CHECK(us->local_time().date() == Fmi::Date(2026, 12, 21));
  // Rothera (67.6 S) in November: both events exist; in late December the sun does not set
  const auto sr = sunEvent("sunrise", Fmi::Date(2026, 11, 5), -68.1, -67.6, ush);
  const auto ss = sunEvent("sunset", Fmi::Date(2026, 11, 5), -68.1, -67.6, ush);
  BOOST_CHECK(sr && ss);
  BOOST_CHECK(!sunEvent("sunset", Fmi::Date(2026, 12, 21), -68.1, -67.6, ush));
  BOOST_CHECK(polarState(Fmi::Date(2026, 12, 21), -68.1, -67.6, ush) == PolarState::Day);
  // Kemi: the sun just stays above the horizon at midsummer (next sunset days away)
  BOOST_CHECK(!sunEvent("sunset", midsummer, 24.56, 65.74, hki));
  BOOST_CHECK(polarState(midsummer, 24.56, 65.74, hki) == PolarState::Day);
}
