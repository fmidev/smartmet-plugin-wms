// ======================================================================
// Unit tests for Press::Condition (layer/view conditions) and the product day.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressConditionTest
#include <boost/test/unit_test.hpp>

#include "press/Condition.h"
#include "press/CustomerSettings.h"
#include "press/Settings.h"

#include <json/json.h>
#include <macgyver/Exception.h>
#include <cstdio>
#include <fstream>
#include <string>
#include <unistd.h>

using namespace SmartMet::Plugin::Dali;
using Press::Condition;
using Press::ConditionContext;
using Press::CustomerSettings;
using Press::DataRequire;

namespace
{
Json::Value parse(const std::string& text)
{
  Json::Value json;
  Json::Reader reader;
  BOOST_REQUIRE_MESSAGE(reader.parse(text, json), "test JSON failed to parse: " << text);
  return json;
}

Condition cond(const std::string& text)
{
  return Condition::parse(parse(text));
}

ConditionContext context(int year,
                         unsigned month,
                         unsigned day,
                         int hour = 12,
                         const CustomerSettings* settings = nullptr)
{
  ConditionContext ctx;
  ctx.product_day = Fmi::Date(year, month, day);
  ctx.run_day = ctx.product_day;
  ctx.run_hour = hour;
  ctx.settings = settings;
  return ctx;
}

// A settings file in /tmp, removed on destruction
class TempFile
{
 public:
  explicit TempFile(const std::string& theContent)
  {
    itsPath = "/tmp/test_press_condition_" + std::to_string(getpid()) + "_" +
              std::to_string(counter++) + ".json";
    std::ofstream out(itsPath);
    out << theContent;
  }
  ~TempFile() { std::remove(itsPath.c_str()); }
  const std::string& path() const { return itsPath; }

 private:
  static int counter;
  std::string itsPath;
};
int TempFile::counter = 0;
}  // namespace

BOOST_AUTO_TEST_CASE(condition_weekdays)
{
  auto c = cond(R"({"weekdays": [2, 4]})");
  // 2026-11-24 is a Tuesday, 2026-11-26 a Thursday, 2026-11-25 a Wednesday
  BOOST_CHECK(c.holds(context(2026, 11, 24)));
  BOOST_CHECK(c.holds(context(2026, 11, 26)));
  BOOST_CHECK(!c.holds(context(2026, 11, 25)));
  // Sunday is 7
  BOOST_CHECK(cond(R"({"weekdays": [7]})").holds(context(2026, 11, 22)));
  BOOST_CHECK_THROW(cond(R"({"weekdays": [0]})"), Fmi::Exception);
  BOOST_CHECK_THROW(cond(R"({"weekdays": [8]})"), Fmi::Exception);
  BOOST_CHECK_THROW(cond(R"({"weekdays": []})"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(condition_dates_wrap_year)
{
  auto c = cond(R"({"dates": ["0112-2802"]})");
  BOOST_CHECK(c.holds(context(2027, 1, 15)));
  BOOST_CHECK(c.holds(context(2026, 12, 20)));
  BOOST_CHECK(c.holds(context(2026, 12, 1)));  // inclusive start
  BOOST_CHECK(c.holds(context(2027, 2, 28)));  // inclusive end
  BOOST_CHECK(!c.holds(context(2027, 3, 1)));
  BOOST_CHECK(!c.holds(context(2026, 11, 30)));

  // Non-wrapping range, several ranges match if any does
  auto summer = cond(R"({"dates": ["3103-2909", "1512-1512"]})");
  BOOST_CHECK(summer.holds(context(2026, 3, 31)));
  BOOST_CHECK(summer.holds(context(2026, 9, 29)));
  BOOST_CHECK(!summer.holds(context(2026, 9, 30)));
  BOOST_CHECK(summer.holds(context(2026, 12, 15)));

  BOOST_CHECK_THROW(cond(R"({"dates": ["3202-0103"]})"), Fmi::Exception);
  BOOST_CHECK_THROW(cond(R"({"dates": ["0101"]})"), Fmi::Exception);
  BOOST_CHECK_THROW(cond(R"({"dates": ["0113-0101"]})"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(condition_min_run_hour)
{
  auto c = cond(R"({"min_run_hour": 14})");
  BOOST_CHECK(!c.holds(context(2026, 11, 22, 13)));
  BOOST_CHECK(c.holds(context(2026, 11, 22, 14)));
  BOOST_CHECK(c.holds(context(2026, 11, 22, 23)));
  BOOST_CHECK_THROW(cond(R"({"min_run_hour": 24})"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(condition_switch_default_dates)
{
  TempFile file(R"({"switches": {
      "snow_season": {"value": "default", "default_dates": ["0111-3004"]},
      "pollen_season": {"value": "on"},
      "summer": {"value": "off", "default_dates": ["0106-3108"]},
      "lumi2": {"default_dates": ["0111-3004"]}
    }})");
  const auto settings = CustomerSettings::load(file.path());

  auto snow = cond(R"({"switch": "snow_season"})");
  BOOST_CHECK(snow.holds(context(2026, 11, 1, 12, &settings)));
  BOOST_CHECK(snow.holds(context(2027, 4, 30, 12, &settings)));
  BOOST_CHECK(!snow.holds(context(2027, 5, 1, 12, &settings)));

  // Absent value means default
  BOOST_CHECK(cond(R"({"switch": "lumi2"})").holds(context(2027, 1, 1, 12, &settings)));

  // Explicit values override the default dates
  BOOST_CHECK(cond(R"({"switch": "pollen_season"})").holds(context(2026, 1, 1, 12, &settings)));
  BOOST_CHECK(!cond(R"({"switch": "summer"})").holds(context(2026, 7, 1, 12, &settings)));

  // Unknown switches and missing settings are off
  BOOST_CHECK(!cond(R"({"switch": "nosuch"})").holds(context(2026, 7, 1, 12, &settings)));
  BOOST_CHECK(!snow.holds(context(2026, 12, 1)));
}

BOOST_AUTO_TEST_CASE(condition_winter_time_default)
{
  const CustomerSettings empty;
  auto c = cond(R"({"switch": "winter_time"})");
  auto ctx = context(2026, 1, 15, 12, &empty);
  ctx.tz = "Europe/Helsinki";
  BOOST_CHECK(c.holds(ctx));
  ctx.product_day = Fmi::Date(2026, 7, 15);
  BOOST_CHECK(!c.holds(ctx));

  // Explicit value overrides the time zone
  TempFile file(R"({"switches": {"winter_time": {"value": "on"}}})");
  const auto settings = CustomerSettings::load(file.path());
  ctx.settings = &settings;
  BOOST_CHECK(c.holds(ctx));
}

BOOST_AUTO_TEST_CASE(condition_not)
{
  auto c = cond(R"({"weekdays": [2], "min_run_hour": 14, "not": true})");
  BOOST_CHECK(!c.holds(context(2026, 11, 24, 15)));  // Tuesday after 14: inner true
  BOOST_CHECK(c.holds(context(2026, 11, 24, 10)));   // inner false
  BOOST_CHECK(c.holds(context(2026, 11, 25, 15)));   // inner false
  BOOST_CHECK(cond(R"({"not": false})").holds(context(2026, 11, 25)));
  BOOST_CHECK(!cond(R"({"not": true})").holds(context(2026, 11, 25)));
}

BOOST_AUTO_TEST_CASE(condition_weekday_product_tz)
{
  Press::Settings settings;
  settings.tz = "Europe/Helsinki";
  const auto t = Fmi::DateTime(Fmi::Date(2026, 11, 22), Fmi::Hours(23) + Fmi::Minutes(30));
  const auto day = Press::productDay(t, settings);
  BOOST_CHECK(day == Fmi::Date(2026, 11, 23));
  BOOST_CHECK(cond(R"({"weekdays": [1]})").holds(context(2026, 11, 23)));

  // In UTC the same time is still Sunday; the day shift moves the valid time and so the day
  Press::Settings utc;
  BOOST_CHECK(Press::productDay(t, utc) == Fmi::Date(2026, 11, 22));
  BOOST_CHECK(Press::productDay(Press::shiftDays(t, 1, settings.tz), settings) ==
              Fmi::Date(2026, 11, 24));
  BOOST_CHECK(Press::productDay(Press::shiftDays(t, -2, settings.tz), settings) ==
              Fmi::Date(2026, 11, 21));
}

BOOST_AUTO_TEST_CASE(condition_on_run_day)
{
  // Product day Wednesday 25.11. (dayshift 1), run day Tuesday 24.11.
  auto ctx = context(2026, 11, 25);
  ctx.run_day = Fmi::Date(2026, 11, 24);

  BOOST_CHECK(cond(R"({"weekdays": [3]})").holds(ctx));
  BOOST_CHECK(cond(R"({"weekdays": [3], "on": "product"})").holds(ctx));
  BOOST_CHECK(!cond(R"({"weekdays": [3], "on": "run"})").holds(ctx));
  BOOST_CHECK(cond(R"({"weekdays": [2], "on": "run"})").holds(ctx));
  BOOST_CHECK(!cond(R"({"weekdays": [2], "on": "run", "not": true})").holds(ctx));

  BOOST_CHECK(cond(R"({"dates": ["2511-2511"]})").holds(ctx));
  BOOST_CHECK(!cond(R"({"dates": ["2511-2511"], "on": "run"})").holds(ctx));
  BOOST_CHECK(cond(R"({"dates": ["2411-2411"], "on": "run"})").holds(ctx));

  BOOST_CHECK_THROW(cond(R"({"on": "valid"})"), Fmi::Exception);
  BOOST_CHECK_THROW(cond(R"({"on": 1})"), Fmi::Exception);

  BOOST_CHECK(cond(R"({"weekdays": [2], "on": "run"})").usesRunDay());
  BOOST_CHECK(!cond(R"({"weekdays": [2], "on": "run"})").usesDay());
  BOOST_CHECK(!cond(R"({"switch": "summer", "on": "run"})").usesRunDay());
  BOOST_CHECK_EQUAL(cond(R"({"weekdays": [2]})").hash_value(),
                    cond(R"({"weekdays": [2], "on": "product"})").hash_value());
  BOOST_CHECK_NE(cond(R"({"weekdays": [2]})").hash_value(),
                 cond(R"({"weekdays": [2], "on": "run"})").hash_value());
}

BOOST_AUTO_TEST_CASE(condition_unknown_key)
{
  BOOST_CHECK_THROW(cond(R"({"weekday": [1]})"), Fmi::Exception);
  BOOST_CHECK_THROW(cond(R"({"switch": 1})"), Fmi::Exception);
  BOOST_CHECK_THROW(cond(R"({"not": "yes"})"), Fmi::Exception);
  BOOST_CHECK_THROW(cond(R"([1])"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(condition_hash)
{
  BOOST_CHECK_NE(cond(R"({"weekdays": [2]})").hash_value(),
                 cond(R"({"weekdays": [3]})").hash_value());
  BOOST_CHECK_NE(cond(R"({"weekdays": [2]})").hash_value(),
                 cond(R"({"weekdays": [2], "not": true})").hash_value());
  BOOST_CHECK_EQUAL(cond(R"({"switch": "summer"})").hash_value(),
                    cond(R"({"switch": "summer"})").hash_value());
}

BOOST_AUTO_TEST_CASE(condition_data_require)
{
  const std::string base = R"("producer": "p", "parameter": "Temperature", "day": 0, "hour": 12)";
  BOOST_CHECK(cond("{\"data\": {" + base + "}}").data->require == DataRequire::Value);
  BOOST_CHECK(cond("{\"data\": {" + base + R"(, "require": "value"}})").data->require ==
              DataRequire::Value);
  BOOST_CHECK(cond("{\"data\": {" + base + R"(, "require": "time"}})").data->require ==
              DataRequire::Time);
  BOOST_CHECK_THROW(cond("{\"data\": {" + base + R"(, "require": "values"}})"), Fmi::Exception);
  BOOST_CHECK_THROW(cond("{\"data\": {" + base + R"(, "require": 1}})"), Fmi::Exception);
  BOOST_CHECK_NE(cond("{\"data\": {" + base + "}}").hash_value(),
                 cond("{\"data\": {" + base + R"(, "require": "time"}})").hash_value());
}

BOOST_AUTO_TEST_CASE(condition_data_hour_tz)
{
  const std::string base = R"("producer": "p", "parameter": "Temperature", "day": 0, "hour": 12)";
  BOOST_CHECK(cond("{\"data\": {" + base + "}}").data->hour_tz.empty());
  BOOST_CHECK_EQUAL(cond("{\"data\": {" + base + R"(, "hour_tz": "UTC"}})").data->hour_tz, "UTC");
  BOOST_CHECK_THROW(cond("{\"data\": {" + base + R"(, "hour_tz": ""}})"), Fmi::Exception);
  BOOST_CHECK_THROW(cond("{\"data\": {" + base + R"(, "hour_tz": 3}})"), Fmi::Exception);
  BOOST_CHECK_THROW(cond("{\"data\": {" + base + R"(, "hour_tz": "Nowhere/Nothing"}})"),
                    Fmi::Exception);
  BOOST_CHECK_NE(cond("{\"data\": {" + base + "}}").hash_value(),
                 cond("{\"data\": {" + base + R"(, "hour_tz": "UTC"}})").hash_value());
}

BOOST_AUTO_TEST_CASE(condition_data_parameter_optional_for_time)
{
  const std::string base = R"("producer": "p", "day": 0, "hour": 12)";
  BOOST_CHECK_THROW(cond("{\"data\": {" + base + "}}"), Fmi::Exception);
  BOOST_CHECK_THROW(cond("{\"data\": {" + base + R"(, "require": "value"}})"), Fmi::Exception);
  const auto c = cond("{\"data\": {" + base + R"(, "require": "time"}})");
  BOOST_CHECK(c.data->parameter.empty());
  BOOST_CHECK_THROW(cond("{\"data\": {" + base + R"(, "parameter": "", "require": "time"}})"),
                    Fmi::Exception);
}
