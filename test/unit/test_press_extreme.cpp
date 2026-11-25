// ======================================================================
// Unit tests for the press extreme layer selection and text template.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressExtremeTest
#include <boost/test/unit_test.hpp>

#include "press/ExtremeText.h"
#include <vector>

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

BOOST_AUTO_TEST_CASE(split_template_parts)
{
  const auto parts = splitExtremeTemplate("{value} °C {place} {year}");
  BOOST_REQUIRE_EQUAL(parts.size(), 5U);
  BOOST_CHECK_EQUAL(parts[0].name, "value");
  BOOST_CHECK_EQUAL(parts[1].name, "");
  BOOST_CHECK_EQUAL(parts[1].text, " °C ");
  BOOST_CHECK_EQUAL(parts[2].name, "place");
  BOOST_CHECK_EQUAL(parts[3].name, "");
  BOOST_CHECK_EQUAL(parts[3].text, " ");
  BOOST_CHECK_EQUAL(parts[4].name, "year");
}

BOOST_AUTO_TEST_CASE(split_template_edges)
{
  // No empty literals, adjacent placeholders, leading and trailing literal
  auto parts = splitExtremeTemplate("{value}{place}");
  BOOST_REQUIRE_EQUAL(parts.size(), 2U);
  BOOST_CHECK_EQUAL(parts[0].name, "value");
  BOOST_CHECK_EQUAL(parts[1].name, "place");

  parts = splitExtremeTemplate("a{value}b");
  BOOST_REQUIRE_EQUAL(parts.size(), 3U);
  BOOST_CHECK_EQUAL(parts[0].text, "a");
  BOOST_CHECK_EQUAL(parts[1].name, "value");
  BOOST_CHECK_EQUAL(parts[2].text, "b");

  BOOST_CHECK(splitExtremeTemplate("").empty());
  BOOST_CHECK_THROW(splitExtremeTemplate("{value"), std::exception);
}

BOOST_AUTO_TEST_CASE(render_parts)
{
  ExtremeResult r{9.9F, std::string("Maarianhamina"), std::nullopt, {{"year", 1967}}};
  const auto parts = renderExtremeParts("{value} °C {place} {year}", r, fiFormat());
  BOOST_REQUIRE_EQUAL(parts.size(), 5U);
  BOOST_CHECK_EQUAL(parts[0].text, "+9,9");
  BOOST_CHECK_EQUAL(parts[2].text, "Maarianhamina");
  BOOST_CHECK_EQUAL(parts[4].text, "1967");

  // The concatenation is the plain text
  std::string all;
  for (const auto& p : parts)
    all += p.text;
  BOOST_CHECK_EQUAL(all, renderExtremeText("{value} °C {place} {year}", r, fiFormat()));

  // A missing value is one literal part
  ExtremeResult m{kFloatMissing, std::nullopt, std::nullopt, {}};
  const auto missing = renderExtremeParts("{value} {place}", m, fiFormat());
  BOOST_REQUIRE_EQUAL(missing.size(), 1U);
  BOOST_CHECK_EQUAL(missing[0].name, "");
  BOOST_CHECK_EQUAL(missing[0].text, "-");
}

BOOST_AUTO_TEST_CASE(value_class)
{
  const std::vector<ClassRule> rules{ClassRule{std::nullopt, std::nullopt, true, "cold"},
                                     ClassRule{std::nullopt, std::nullopt, std::nullopt, "warm"}};
  NumberFormat f;
  f.precision = 0;

  BOOST_CHECK_EQUAL(*extremeValueClass(rules, -5.0F, f), "cold");
  BOOST_CHECK_EQUAL(*extremeValueClass(rules, 5.0F, f), "warm");
  // -0.0 and -0.2 at precision 0 print "-0": negative
  BOOST_CHECK_EQUAL(*extremeValueClass(rules, -0.0F, f), "cold");
  BOOST_CHECK_EQUAL(*extremeValueClass(rules, -0.2F, f), "cold");
  // not with a format that never prints "-0"
  f.zero_sign = false;
  BOOST_CHECK_EQUAL(*extremeValueClass(rules, -0.2F, f), "warm");

  // Limits, first match wins; missing value: no class
  const std::vector<ClassRule> limits{ClassRule{std::nullopt, 0.0, std::nullopt, "below"},
                                      ClassRule{0.0, 10.0, std::nullopt, "mid"}};
  BOOST_CHECK_EQUAL(*extremeValueClass(limits, -1.0F, NumberFormat()), "below");
  BOOST_CHECK_EQUAL(*extremeValueClass(limits, 0.0F, NumberFormat()), "mid");
  BOOST_CHECK(!extremeValueClass(limits, 10.0F, NumberFormat()));
  BOOST_CHECK(!extremeValueClass(rules, kFloatMissing, NumberFormat()));
  BOOST_CHECK(!extremeValueClass({}, 1.0F, NumberFormat()));
}

// {place}: MaxLength, Capitalize and FillWithUnderScore of the qdpress #ExtremePlace
BOOST_AUTO_TEST_CASE(extreme_place_format)
{
  ExtremePlaceFormat f;
  BOOST_CHECK(f.Default());
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("Utsjoki"), f), "Utsjoki");
  BOOST_CHECK_EQUAL(formatExtremePlace(std::nullopt, f), "");

  // NFmiPressProduct::CutOffString: at the last comma or space that leaves a short enough text
  f.max_length = 21;
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("Maarianhamina, Ahvenanmaa"), f), "Maarianhamina");
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("Helsinki Kaisaniemi Kumpula"), f),
                    "Helsinki Kaisaniemi");
  // short texts stay
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("Vaasa"), f), "Vaasa");
  // no separator: cut and a dot (one over the maximum)
  f.max_length = 5;
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("Ylimmäinen"), f), "Ylimm.");
  // the characters count, not the bytes of UTF-8
  f.max_length = 8;
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("Älvdalen kommun"), f), "Älvdalen");
  f.max_length = 3;
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("ÄÖÅÄÖ"), f), "ÄÖÅ.");
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("ÄÖÅ"), f), "ÄÖÅ");

  // fill and the text without a place
  f.max_length = 5;
  f.fill = "_";
  f.none = "-";
  BOOST_CHECK_EQUAL(formatExtremePlace(std::nullopt, f), "-____");
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("Oulu"), f), "Oulu_");
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("Åbo"), f), "Åbo__");

  // FirstInWordToUpper: lower case, a capital after a space
  ExtremePlaceFormat c;
  c.capitalize = true;
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("KEMI-TORNIO ÄÄNEKOSKI"), c),
                    "Kemi-tornio Äänekoski");
  BOOST_CHECK_EQUAL(formatExtremePlace(std::string("kuusamo"), c), "Kuusamo");
  BOOST_CHECK_EQUAL(formatExtremePlace(std::nullopt, c), "");
}
