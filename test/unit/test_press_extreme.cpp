// ======================================================================
// Unit tests for the press extreme layer selection and text template.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressExtremeTest
#include <boost/test/unit_test.hpp>

#include "press/ExtremeText.h"

#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/TimeZoneFactory.h>
#include <newbase/NFmiGlobals.h>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
ExtremeTextFormat fiFormat()
{
  ExtremeTextFormat f;
  f.value.precision = 1;
  f.value.plus = PlusRule::Always;
  f.value.decimal_separator = ",";
  f.value.minus = "−";
  f.companions["year"] = NumberFormat();
  return f;
}
}  // namespace

BOOST_AUTO_TEST_CASE(pick_extreme)
{
  const float m = kFloatMissing;
  BOOST_CHECK_EQUAL(*pickExtreme({1, 5, 3}, Modifier::Max), 1U);
  BOOST_CHECK_EQUAL(*pickExtreme({1, 5, 3}, Modifier::Min), 0U);
  BOOST_CHECK_EQUAL(*pickExtreme({m, -2, m, -7}, Modifier::Min), 3U);
  BOOST_CHECK_EQUAL(*pickExtreme({m, -2, m, -7}, Modifier::Max), 1U);
  // Ties: the first one wins
  BOOST_CHECK_EQUAL(*pickExtreme({4, 9, 2, 9}, Modifier::Max), 1U);
  BOOST_CHECK_EQUAL(*pickExtreme({2, 9, 2}, Modifier::Min), 0U);
  BOOST_CHECK(!pickExtreme({m, m}, Modifier::Max));
  BOOST_CHECK(!pickExtreme({}, Modifier::Min));
  BOOST_CHECK_THROW(pickExtreme({1}, Modifier::Mean), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(placeholders)
{
  const std::vector<std::string> expected{"value", "place", "year"};
  BOOST_CHECK(templatePlaceholders("{value} °C {place} {year}") == expected);
  BOOST_CHECK(templatePlaceholders("no placeholders").empty());
  BOOST_CHECK_THROW(templatePlaceholders("{value"), Fmi::Exception);
  BOOST_CHECK_THROW(templatePlaceholders("{}"), Fmi::Exception);
  BOOST_CHECK_THROW(templatePlaceholders("{1x}"), Fmi::Exception);
  BOOST_CHECK_THROW(templatePlaceholders("{a b}"), Fmi::Exception);

  BOOST_CHECK_NO_THROW(checkExtremeTemplate("{value} {place} {time} {year}", {"year"}));
  BOOST_CHECK_THROW(checkExtremeTemplate("{value} {year}", {}), Fmi::Exception);
  BOOST_CHECK_THROW(checkExtremeTemplate("{valeu}", {"year"}), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(render_value_place_year)
{
  ExtremeResult r{9.9F, std::string("Maarianhamina"), std::nullopt, {{"year", 1967}}};
  BOOST_CHECK_EQUAL(renderExtremeText("{value} °C {place} {year}", r, fiFormat()),
                    "+9,9 °C Maarianhamina 1967");

  ExtremeResult c{-34.0F, std::string("Utsjoki"), std::nullopt, {{"year", 1965}}};
  BOOST_CHECK_EQUAL(renderExtremeText("{value} °C {place} {year}", c, fiFormat()),
                    "−34,0 °C Utsjoki 1965");
  // A placeholder may repeat, text around it is copied
  BOOST_CHECK_EQUAL(renderExtremeText("({place}/{place})", c, fiFormat()), "(Utsjoki/Utsjoki)");
}

BOOST_AUTO_TEST_CASE(render_missing)
{
  auto f = fiFormat();
  f.missing = "ei tietoa";
  ExtremeResult r{kFloatMissing, std::nullopt, std::nullopt, {}};
  BOOST_CHECK_EQUAL(renderExtremeText("{value} °C {place}", r, f), "ei tietoa");

  // A missing companion prints its own missing text, an unknown place is empty
  ExtremeResult p{0.0F, std::nullopt, std::nullopt, {{"year", kFloatMissing}}};
  BOOST_CHECK_EQUAL(renderExtremeText("{value}|{place}|{year}", p, f), "0||-");
}

BOOST_AUTO_TEST_CASE(render_time)
{
  auto f = fiFormat();
  f.zone = Fmi::TimeZoneFactory::instance().time_zone_from_string("Europe/Helsinki");
  f.time_format = "klo %-H";
  ExtremeResult r{
      12.3F, std::string("Kemi"), Fmi::DateTime::from_iso_string("20080805T130000"), {}};
  BOOST_CHECK_EQUAL(renderExtremeText("{value} {place} {time}", r, f), "+12,3 Kemi klo 16");
  r.time.reset();
  BOOST_CHECK_EQUAL(renderExtremeText("{value} {place} {time}", r, f), "+12,3 Kemi ");

  // No zone: UTC
  f.zone = Fmi::TimeZonePtr();
  r.time = Fmi::DateTime::from_iso_string("20080805T130000");
  BOOST_CHECK_EQUAL(renderExtremeText("{time}", r, f), "klo 13");
}

BOOST_AUTO_TEST_CASE(render_unknown_placeholder_throws)
{
  ExtremeResult r{1.0F, std::string("X"), std::nullopt, {}};
  BOOST_CHECK_THROW(renderExtremeText("{value} {year}", r, ExtremeTextFormat()), Fmi::Exception);
}
