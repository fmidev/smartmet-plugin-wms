// ======================================================================
// Unit tests for the localised press time formatting.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressTimeFormatTest
#include <boost/test/unit_test.hpp>

#include "press/TimeFormat.h"

#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/TimeZoneFactory.h>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
Fmi::LocalDateTime helsinki(const char* iso)
{
  auto tz = Fmi::TimeZoneFactory::instance().time_zone_from_string("Europe/Helsinki");
  return Fmi::LocalDateTime(Fmi::DateTime::from_iso_string(iso), tz);
}
}  // namespace

BOOST_AUTO_TEST_CASE(time_format_fi)
{
  // 12:00 local = 10:00 UTC
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%A %-d.%-m.", "fi"), "sunnuntai 22.11.");
  BOOST_CHECK_EQUAL(formatTime(t, "%^a", "fi"), "SU");
  BOOST_CHECK_EQUAL(formatTime(t, "%-d. %#B %Y", "fi"), "22. marraskuuta 2026");
  BOOST_CHECK_EQUAL(formatTime(t, "%B %y %%", "fi"), "marraskuu 26 %");
  auto k = helsinki("20260615T100000");
  BOOST_CHECK_EQUAL(formatTime(k, "%^B", "fi"), "KESÄKUU");
}

BOOST_AUTO_TEST_CASE(time_format_sv)
{
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%a %-d.%-m.", "sv"), "sö 22.11.");
  BOOST_CHECK_EQUAL(formatTime(t, "%^A", "sv"), "SÖNDAG");
  BOOST_CHECK_EQUAL(formatTime(t, "%#B", "sv"), "november");
}

BOOST_AUTO_TEST_CASE(time_format_en)
{
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%A %a %B", "en"), "Sunday Sun November");
}

BOOST_AUTO_TEST_CASE(time_format_padding)
{
  auto t = helsinki("20260305T050400");  // 07:04 local (EET)
  BOOST_CHECK_EQUAL(formatTime(t, "%d.%m. %H:%M", "fi"), "05.03. 07:04");
  BOOST_CHECK_EQUAL(formatTime(t, "%-H", "fi"), "7");
}

BOOST_AUTO_TEST_CASE(time_format_bad_language)
{
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_THROW(formatTime(t, "%A", "de"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(time_format_bad_tokens)
{
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_THROW(formatTime(t, "%Q", "fi"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "abc%", "fi"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "%^d", "fi"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(time_format_capitalised)
{
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%~a", "fi"), "Su");
  BOOST_CHECK_EQUAL(formatTime(t, "%~A", "fi"), "Sunnuntai");
  BOOST_CHECK_EQUAL(formatTime(t, "%~B", "fi"), "Marraskuu");
  BOOST_CHECK_EQUAL(formatTime(t, "%~#B", "fi"), "Marraskuuta");
  BOOST_CHECK_EQUAL(formatTime(t, "%#~B", "fi"), "Marraskuuta");
  BOOST_CHECK_EQUAL(formatTime(t, "%~A %-d.%-m.", "sv"), "Söndag 22.11.");
  BOOST_CHECK_EQUAL(formatTime(t, "%~a", "sv"), "Sö");
  BOOST_CHECK_EQUAL(formatTime(t, "%~A", "en"), "Sunday");
  // Finnish and Swedish first letters
  auto l = helsinki("20261121T100000");  // Saturday
  BOOST_CHECK_EQUAL(formatTime(l, "%~A", "sv"), "Lördag");
  BOOST_CHECK_EQUAL(formatTime(l, "%~a", "sv"), "Lö");
  auto m = helsinki("20261123T100000");  // Monday
  BOOST_CHECK_EQUAL(formatTime(m, "%~a", "sv"), "Må");
  // ^ wins over ~
  BOOST_CHECK_EQUAL(formatTime(t, "%^~A", "fi"), "SUNNUNTAI");
  BOOST_CHECK_THROW(formatTime(t, "%~d", "fi"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(capitalise_utf8_first_letter)
{
  BOOST_CHECK_EQUAL(capitaliseFirst("äiti"), "Äiti");
  BOOST_CHECK_EQUAL(capitaliseFirst("öljy"), "Öljy");
  BOOST_CHECK_EQUAL(capitaliseFirst("åbo"), "Åbo");
  BOOST_CHECK_EQUAL(capitaliseFirst("élan"), "Élan");
  BOOST_CHECK_EQUAL(capitaliseFirst("söndag"), "Söndag");
  BOOST_CHECK_EQUAL(capitaliseFirst(""), "");
}
