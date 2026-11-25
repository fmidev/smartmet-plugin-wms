// ======================================================================
// Unit tests for the qdpress-compatible press number formatting.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressNumberFormatTest
#include <boost/test/unit_test.hpp>

#include "press/NumberFormat.h"
#include "press/Settings.h"

#include <json/json.h>
#include <macgyver/Exception.h>
#include <newbase/NFmiGlobals.h>
#include <cmath>
#include <limits>

using namespace SmartMet::Plugin::Dali::Press;

BOOST_AUTO_TEST_CASE(number_format_zero_cases)
{
  NumberFormat f;
  BOOST_CHECK_EQUAL(format(-0.0, f), "-0");
  BOOST_CHECK_EQUAL(format(0.0, f), "0");
  NumberFormat a;
  a.plus = PlusRule::Always;
  BOOST_CHECK_EQUAL(format(0.0, a), "0");
  BOOST_CHECK_EQUAL(format(-0.3, f), "-0");
  BOOST_CHECK_EQUAL(format(0.3, a), "+0");
  NumberFormat n;
  n.zero_sign = false;
  BOOST_CHECK_EQUAL(format(-0.0, n), "0");
  BOOST_CHECK_EQUAL(format(-0.3, n), "0");
}

BOOST_AUTO_TEST_CASE(number_format_plus_below_ten)
{
  NumberFormat f;
  f.plus = PlusRule::BelowTen;
  BOOST_CHECK_EQUAL(format(9.4, f), "+9");
  BOOST_CHECK_EQUAL(format(9.5, f), "10");
  BOOST_CHECK_EQUAL(format(-12.0, f), "-12");
  BOOST_CHECK_EQUAL(format(3.0, f), "+3");
}

BOOST_AUTO_TEST_CASE(number_format_decimals)
{
  NumberFormat f;
  f.precision = 1;
  f.decimal_separator = ",";
  BOOST_CHECK_EQUAL(format(-34.0, f), "-34,0");

  NumberFormat w;
  w.precision = 1;
  w.whole_from = 0.95;
  BOOST_CHECK_EQUAL(format(0.5, w), "0.5");
  BOOST_CHECK_EQUAL(format(0.95, w), "1");
  BOOST_CHECK_EQUAL(format(-2.3, w), "-2");
}

BOOST_AUTO_TEST_CASE(number_format_minus_and_affixes)
{
  NumberFormat f;
  f.minus = "\xE2\x88\x92";
  f.suffix = "\xC2\xB0";
  BOOST_CHECK_EQUAL(format(-5.0, f),
                    "\xE2\x88\x92"
                    "5\xC2\xB0");
  BOOST_CHECK_EQUAL(format(5.0, f), "5\xC2\xB0");
}

BOOST_AUTO_TEST_CASE(number_format_missing)
{
  NumberFormat f;
  f.suffix = "x";
  BOOST_CHECK_EQUAL(format(std::numeric_limits<double>::quiet_NaN(), f), "-");
  BOOST_CHECK_EQUAL(format(std::numeric_limits<double>::infinity(), f), "-");
  BOOST_CHECK_EQUAL(format(32700.0, f), "-");
  BOOST_CHECK_EQUAL(format(static_cast<double>(kFloatMissing), f), "-");
  BOOST_CHECK(!printsNegative(32700.0, f));
  BOOST_CHECK(printsNegative(-0.0, f));
  BOOST_CHECK(!printsNegative(0.0, f));
  BOOST_CHECK(printsNegative(-0.3, f));
  BOOST_CHECK(!printsNegative(0.3, f));
  NumberFormat n;
  n.zero_sign = false;
  BOOST_CHECK(!printsNegative(-0.3, n));
  BOOST_CHECK(printsNegative(-3.0, n));
}

BOOST_AUTO_TEST_CASE(number_format_init)
{
  Settings page;
  page.zero_sign = false;
  page.decimal_separator = ",";

  NumberFormat f;
  Json::Value empty(Json::objectValue);
  f.init(empty, &page);
  BOOST_CHECK(!f.zero_sign);
  BOOST_CHECK_EQUAL(f.decimal_separator, ",");

  NumberFormat d;
  d.init(empty, nullptr);
  BOOST_CHECK(d.zero_sign);
  BOOST_CHECK_EQUAL(d.decimal_separator, ".");

  Json::Value j(Json::objectValue);
  j["precision"] = 2;
  j["whole_from"] = 0.95;
  j["plus"] = "below_ten";
  j["zero_sign"] = true;
  j["decimal_separator"] = ".";
  j["minus"] = "m";
  j["missing"] = "n/a";
  j["prefix"] = "<";
  j["suffix"] = ">";
  NumberFormat g;
  g.init(j, &page);
  BOOST_CHECK_EQUAL(g.precision, 2);
  BOOST_CHECK(g.whole_from && *g.whole_from == 0.95);
  BOOST_CHECK(g.plus == PlusRule::BelowTen);
  BOOST_CHECK(g.zero_sign);
  BOOST_CHECK_EQUAL(g.decimal_separator, ".");
  BOOST_CHECK_EQUAL(format(-0.5, g), "<m0.50>");
  BOOST_CHECK_EQUAL(format(32700.0, g), "n/a");

  Json::Value bad(Json::objectValue);
  bad["plus"] = "sometimes";
  NumberFormat b;
  BOOST_CHECK_THROW(b.init(bad, nullptr), Fmi::Exception);

  NumberFormat h1, h2;
  BOOST_CHECK_EQUAL(h1.hash_value(), h2.hash_value());
  h2.precision = 1;
  BOOST_CHECK_NE(h1.hash_value(), h2.hash_value());
}

BOOST_AUTO_TEST_CASE(number_format_unknown_key)
{
  Json::Value typo(Json::objectValue);
  typo["precison"] = 1;
  NumberFormat f;
  BOOST_CHECK_THROW(f.init(typo, nullptr), Fmi::Exception);
  try
  {
    NumberFormat g;
    g.init(typo, nullptr);
  }
  catch (const Fmi::Exception& e)
  {
    // The message names the key (in the innermost exception)
    const Fmi::Exception* p = &e;
    bool found = false;
    for (; p != nullptr; p = p->getPrevException())
      found = found || std::string(p->what()).find("precison") != std::string::npos;
    BOOST_CHECK(found);
  }
}

BOOST_AUTO_TEST_CASE(number_format_locale)
{
  Json::Value json(Json::objectValue);
  json["precision"] = 1;
  json["locale"] = true;

  // German: decimal comma, ASCII digits
  NumberFormat de;
  de.init(json, nullptr, "de");
  BOOST_CHECK_EQUAL(format(-3.26, de), "-3,3");
  BOOST_CHECK_EQUAL(format(12.5, de), "12,5");

  // Arabic digits through the -u-nu- extension
  NumberFormat ar;
  ar.init(json, nullptr, "ar-u-nu-arab");
  const auto text = format(12.5, ar);
  BOOST_CHECK_EQUAL(text, "١٢٫٥");
  BOOST_CHECK(printsNegative(-1.0, ar));

  // Without locale nothing changes
  Json::Value plain(Json::objectValue);
  plain["precision"] = 1;
  NumberFormat n;
  n.init(plain, nullptr, "de");
  BOOST_CHECK_EQUAL(format(12.5, n), "12.5");

  // Explicit decimal_separator and minus win
  Json::Value explicit_json = json;
  explicit_json["decimal_separator"] = "|";
  explicit_json["minus"] = "~";
  NumberFormat e;
  e.init(explicit_json, nullptr, "de");
  BOOST_CHECK_EQUAL(format(-3.26, e), "~3|3");

  // The hash follows the symbols
  NumberFormat fi, de2;
  fi.init(json, nullptr, "en");
  de2.init(json, nullptr, "de");
  BOOST_CHECK_NE(fi.hash_value(), de2.hash_value());

  // locale must be a bool
  Json::Value bad(Json::objectValue);
  bad["locale"] = "yes";
  NumberFormat b;
  BOOST_CHECK_THROW(b.init(bad, nullptr, "de"), Fmi::Exception);

  // Without a language the locale is not applied (init time validation)
  NumberFormat v;
  BOOST_CHECK_NO_THROW(v.init(json, nullptr));
  BOOST_CHECK_EQUAL(format(12.5, v), "12.5");
}

BOOST_AUTO_TEST_CASE(number_format_hash_unchanged)
{
  // The values of the code before locale existed (commit 2b276358)
  NumberFormat n;
  BOOST_CHECK_EQUAL(n.hash_value(), 1932013641524309283ull);
  n.precision = 2;
  n.plus = PlusRule::Always;
  n.decimal_separator = ",";
  n.prefix = "x";
  n.whole_from = 10;
  BOOST_CHECK_EQUAL(n.hash_value(), 16072646930213459336ull);
}

BOOST_AUTO_TEST_CASE(number_format_page_locale_without_format)
{
  // press.number_locale applies also to a number without a format object
  Settings page;
  page.number_locale = true;
  NumberFormat f;
  f.init(Json::Value(), &page, "ar-u-nu-arab");
  BOOST_CHECK_EQUAL(format(12.5, f), "١٢");  // precision 0: 12.5 -> "12" (banker's) or "13"
}

BOOST_AUTO_TEST_CASE(number_format_locale_unknown_language)
{
  Json::Value json(Json::objectValue);
  json["locale"] = true;
  NumberFormat f;
  BOOST_CHECK_THROW(f.init(json, nullptr, "xx"), Fmi::Exception);
}
