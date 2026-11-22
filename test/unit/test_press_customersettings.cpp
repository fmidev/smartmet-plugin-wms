// ======================================================================
// Unit tests for Press::CustomerSettings (the per-customer switches file).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressCustomerSettingsTest
#include <boost/test/unit_test.hpp>

#include "press/CustomerSettings.h"

#include <macgyver/Exception.h>
#include <cstdio>
#include <fstream>
#include <string>
#include <unistd.h>

using namespace SmartMet::Plugin::Dali;
using Press::CustomerSettings;

namespace
{
std::string tempPath(const std::string& theName)
{
  return "/tmp/test_press_customersettings_" + std::to_string(getpid()) + "_" + theName;
}

void write(const std::string& thePath, const std::string& theContent)
{
  std::ofstream out(thePath);
  out << theContent;
}

std::string message(const std::string& thePath)
{
  try
  {
    CustomerSettings::load(thePath);
  }
  catch (const Fmi::Exception& e)
  {
    return e.getStackTrace();
  }
  return "";
}
}  // namespace

BOOST_AUTO_TEST_CASE(settings_file_missing)
{
  const auto path = tempPath("missing.json");
  std::remove(path.c_str());
  const auto s = CustomerSettings::load(path);
  BOOST_CHECK(!s.switchOn("snow_season", Fmi::Date(2026, 1, 1)));
  BOOST_CHECK(!s.switchOn("summer", Fmi::Date(2026, 7, 1)));
  BOOST_CHECK(!s.variable("H"));
  // The built-in winter_time default follows the time zone
  BOOST_CHECK(s.switchOn("winter_time", Fmi::Date(2026, 1, 1), "Europe/Helsinki"));
  BOOST_CHECK(!s.switchOn("winter_time", Fmi::Date(2026, 7, 1), "Europe/Helsinki"));
}

BOOST_AUTO_TEST_CASE(settings_file_values)
{
  const auto path = tempPath("values.json");
  write(path,
        R"({"switches": {"snow_season": {"value": "on"},
                          "summer": {"value": "default", "default_dates": ["0106-3108"]}},
            "variables": {"H": 0.04, "S": 1}})");
  const auto s = CustomerSettings::load(path);
  BOOST_CHECK(s.switchOn("snow_season", Fmi::Date(2026, 7, 1)));
  BOOST_CHECK(s.switchOn("summer", Fmi::Date(2026, 7, 1)));
  BOOST_CHECK(!s.switchOn("summer", Fmi::Date(2026, 9, 1)));
  BOOST_REQUIRE(s.variable("H"));
  BOOST_CHECK_CLOSE(*s.variable("H"), 0.04, 1e-9);
  BOOST_CHECK_CLOSE(*s.variable("S"), 1.0, 1e-9);
  BOOST_CHECK(!s.variable("X"));

  // The hash follows the file contents (size)
  const auto h1 = s.hash_value();
  write(path, R"({"switches": {"snow_season": {"value": "off"}}, "variables": {}})");
  const auto h2 = CustomerSettings::load(path).hash_value();
  BOOST_CHECK_NE(h1, h2);
  std::remove(path.c_str());
  BOOST_CHECK_NE(CustomerSettings::load(path).hash_value(), h2);
}

BOOST_AUTO_TEST_CASE(settings_file_bad)
{
  const auto path = tempPath("bad.json");
  for (const auto* text : {"{not json",
                           R"({"switchez": {}})",
                           R"({"switches": {"a": {"value": "maybe"}}})",
                           R"({"switches": {"a": {"value": "on", "extra": 1}}})",
                           R"({"switches": {"a": {"default_dates": ["3299-0101"]}}})",
                           R"({"variables": {"H": "x"}})"})
  {
    write(path, text);
    const auto msg = message(path);
    BOOST_CHECK_MESSAGE(msg.find(path) != std::string::npos,
                        "error for '" << text << "' does not name the file: " << msg);
  }
  std::remove(path.c_str());
}
