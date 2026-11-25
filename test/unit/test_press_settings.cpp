// ======================================================================
// Unit tests for Press::Settings::init() JSON parsing and the press.enabled gate.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressSettingsTest
#include <boost/test/unit_test.hpp>

#include "Config.h"
#include "press/Settings.h"

#include <json/json.h>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <unistd.h>

using namespace SmartMet::Plugin::Dali;

namespace
{
// Writes a minimal plugin configuration with press.enabled = true to a temporary file
// (root, wms.root, templates and the two attribute lists are the mandatory keys) and removes it on
// destruction.
class EnabledConfig
{
 public:
  EnabledConfig()
  {
    itsPath = "/tmp/test_press_settings_" + std::to_string(getpid()) + ".conf";
    std::ofstream out(itsPath);
    out << "root = \"/tmp\";\n"
           "wms: { root = \"/tmp\"; };\n"
           "templates: { svg = \"svg\"; };\n"
           "regular_attributes = [];\n"
           "presentation_attributes = [];\n"
           "press: { enabled = true; };\n";
    out.close();
    itsConfig = std::make_unique<Config>(itsPath);
  }
  ~EnabledConfig() { std::remove(itsPath.c_str()); }
  const Config& config() const { return *itsConfig; }

 private:
  std::string itsPath;
  std::unique_ptr<Config> itsConfig;
};

const EnabledConfig enabled;

Json::Value parse(const std::string& text)
{
  Json::Value json;
  Json::Reader reader;
  BOOST_REQUIRE_MESSAGE(reader.parse(text, json), "test JSON failed to parse: " << text);
  return json;
}

Press::Settings make(const std::string& text)
{
  Press::Settings settings;
  auto json = parse(text);
  settings.init(json, enabled.config());
  return settings;
}
}  // namespace

BOOST_AUTO_TEST_CASE(settings_defaults_to_rgb)
{
  auto s = make("{}");
  BOOST_CHECK(s.colour_mode == Press::ColourMode::Rgb);
  BOOST_CHECK(s.palette.empty());
  BOOST_CHECK(s.icc_profile.empty());
}

BOOST_AUTO_TEST_CASE(settings_parses_cmyk)
{
  auto s =
      make(R"({"colour_mode":"cmyk","palette":"palettes/hs.json","icc_profile":"icc/coated.icc"})");
  BOOST_CHECK(s.colour_mode == Press::ColourMode::Cmyk);
  BOOST_CHECK_EQUAL(s.palette, "palettes/hs.json");
  BOOST_CHECK_EQUAL(s.icc_profile, "icc/coated.icc");
}

BOOST_AUTO_TEST_CASE(settings_rejects_unknown_key)
{
  BOOST_CHECK_THROW(make(R"({"colour":"cmyk"})"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(settings_rejects_bad_mode)
{
  BOOST_CHECK_THROW(make(R"({"colour_mode":"cmyk2"})"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(hash_differs_by_mode)
{
  auto rgb = make(R"({"colour_mode":"rgb"})");
  auto cmyk = make(R"({"colour_mode":"cmyk"})");
  BOOST_CHECK_NE(rgb.hash_value(), cmyk.hash_value());
  BOOST_CHECK_EQUAL(rgb.hash_value(), make("{}").hash_value());
}

BOOST_AUTO_TEST_CASE(settings_rejected_when_disabled)
{
  const Config disabled("");
  BOOST_CHECK(!disabled.pressEnabled());
  Press::Settings settings;
  auto json = parse("{}");
  try
  {
    settings.init(json, disabled);
    BOOST_FAIL("expected an exception");
  }
  catch (const Fmi::Exception& e)
  {
    BOOST_CHECK(std::string(e.what()).find("Press products are disabled on this server") !=
                std::string::npos);
  }
}

BOOST_AUTO_TEST_CASE(settings_defaults)
{
  auto s = make("{}");
  BOOST_CHECK(s.zero_sign);
  BOOST_CHECK(s.compat == Press::Compat::None);
  BOOST_CHECK_EQUAL(s.tz, "UTC");
  BOOST_CHECK_EQUAL(s.decimal_separator, ".");
}

BOOST_AUTO_TEST_CASE(settings_parse_all)
{
  auto s = make(
      R"({"zero_sign":false,"compat":"qdpress","tz":"Europe/Helsinki","decimal_separator":","})");
  BOOST_CHECK(!s.zero_sign);
  BOOST_CHECK(s.compat == Press::Compat::Qdpress);
  BOOST_CHECK_EQUAL(s.tz, "Europe/Helsinki");
  BOOST_CHECK_EQUAL(s.decimal_separator, ",");
  BOOST_CHECK_NE(s.hash_value(), make("{}").hash_value());
}

BOOST_AUTO_TEST_CASE(settings_bad_compat)
{
  BOOST_CHECK_THROW(make(R"({"compat":"x"})"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(require_enabled_throws)
{
  const Config disabled("");
  try
  {
    Press::requireEnabled(disabled, "table");
    BOOST_FAIL("expected an exception");
  }
  catch (const Fmi::Exception& e)
  {
    BOOST_CHECK(std::string(e.what()).find("Press layer 'table' requires press.enabled") !=
                std::string::npos);
  }
  BOOST_CHECK_NO_THROW(Press::requireEnabled(enabled.config(), "table"));
}

BOOST_AUTO_TEST_CASE(default_product_time_truncates)
{
  const auto t = Press::defaultProductTime(Fmi::DateTime::from_iso_string("20261122T134712"));
  BOOST_CHECK_EQUAL(Fmi::date_time::to_iso_string(t), "20261122T130000");
  BOOST_CHECK_EQUAL(Fmi::date_time::to_iso_string(Press::defaultProductTime(t)), "20261122T130000");
}

BOOST_AUTO_TEST_CASE(shift_days_keeps_the_local_wall_clock)
{
  const auto t = [](const char* s) { return Fmi::DateTime::from_iso_string(s); };
  const std::string hki = "Europe/Helsinki";
  BOOST_CHECK_EQUAL(Press::shiftDays(t("20080805T120000"), 0, hki), t("20080805T120000"));
  BOOST_CHECK_EQUAL(Press::shiftDays(t("20080805T120000"), 1, hki), t("20080806T120000"));
  BOOST_CHECK_EQUAL(Press::shiftDays(t("20080805T120000"), -2, "UTC"), t("20080803T120000"));
  // Saturday 28.3.2026 23:30 EET is Sunday 29.3. 23:30 EEST a day later (23 hours), not Monday
  BOOST_CHECK_EQUAL(Press::shiftDays(t("20260328T213000"), 1, hki), t("20260329T203000"));
  BOOST_CHECK_EQUAL(Press::shiftDays(t("20260329T203000"), -1, hki), t("20260328T213000"));
  // A nonexistent local hour moves one hour forward: 29.3.2026 03:00 local is 04:00 EEST
  BOOST_CHECK_EQUAL(Press::shiftDays(t("20260328T010000"), 1, hki), t("20260329T010000"));
}

BOOST_AUTO_TEST_CASE(settings_names_inline_and_file)
{
  auto s = make(R"({"names":{"ru":{"months_abbr":["a","b","c","d","e","f","g","h","i","j","k","l"]}}})");
  BOOST_CHECK_EQUAL(s.names.size(), 1u);
  BOOST_CHECK(s.names_file.empty());
  BOOST_CHECK_NE(s.hash_value(), make("{}").hash_value());

  // A different name gives a different hash
  auto t = make(R"({"names":{"ru":{"months_abbr":["A","b","c","d","e","f","g","h","i","j","k","l"]}}})");
  BOOST_CHECK_NE(s.hash_value(), t.hash_value());

  auto f = make(R"({"names":"press/names.json"})");
  BOOST_CHECK_EQUAL(f.names_file, "press/names.json");
  BOOST_CHECK(f.names.empty());
  BOOST_CHECK_NE(f.hash_value(), make("{}").hash_value());

  BOOST_CHECK_THROW(make(R"({"names":""})"), Fmi::Exception);
  BOOST_CHECK_THROW(make(R"({"names":5})"), Fmi::Exception);
  BOOST_CHECK_THROW(make(R"({"names":{"ru":{"months":["a"]}}})"), Fmi::Exception);
  BOOST_CHECK_THROW(make(R"({"names":{"ru":{"nonsense":[]}}})"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(settings_number_locale)
{
  BOOST_CHECK(!make("{}").number_locale);
  BOOST_CHECK(make(R"({"number_locale":true})").number_locale);
  BOOST_CHECK_NE(make(R"({"number_locale":true})").hash_value(), make("{}").hash_value());
  BOOST_CHECK_THROW(make(R"({"number_locale":"yes"})"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(hash_of_default_settings_is_unchanged)
{
  // The values of the code before names and number_locale existed (commit 2b276358)
  Press::Settings s;
  BOOST_CHECK_EQUAL(s.hash_value(), 7492542379784632559ull);
  s.tz = "Europe/Helsinki";
  s.zero_sign = false;
  s.decimal_separator = ",";
  s.compat = Press::Compat::Qdpress;
  s.settings = "press/settings.json";
  s.palette = "p.json";
  BOOST_CHECK_EQUAL(s.hash_value(), 4052467207257344840ull);
}
