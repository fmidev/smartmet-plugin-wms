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
  auto s = make(
      R"({"colour_mode":"cmyk","palette":"palettes/hs.json","icc_profile":"icc/coated.icc"})");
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
