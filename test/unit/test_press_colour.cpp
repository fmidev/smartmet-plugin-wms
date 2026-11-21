// ======================================================================
// Unit tests for the press CMYK palette and colour converter.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressColourTest
#include <boost/test/unit_test.hpp>
#include <cmath>

#include "press/ColourConverter.h"

#include <macgyver/Exception.h>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
const char* ICC = "/usr/share/ghostscript/iccprofiles/default_cmyk.icc";
const char* PALETTE = R"({ "#336699": [70, 40, 0, 10], "#FF8000": [0, 50, 100, 0] })";
}  // namespace

BOOST_AUTO_TEST_CASE(palette_exact_hit)
{
  ColourConverter cc(PALETTE, ICC);
  auto c = cc.convert(0x33 / 255.0, 0x66 / 255.0, 0x99 / 255.0);
  BOOST_CHECK_CLOSE(c.c, 0.7, 1e-9);
  BOOST_CHECK_CLOSE(c.m, 0.4, 1e-9);
  BOOST_CHECK_SMALL(c.y, 1e-12);
  BOOST_CHECK_CLOSE(c.k, 0.1, 1e-9);
  // Upper-case palette keys are normalised
  auto o = cc.convert(1.0, 128 / 255.0, 0.0);
  BOOST_CHECK_CLOSE(o.m, 0.5, 1e-9);
  BOOST_CHECK_CLOSE(o.y, 1.0, 1e-9);
}

BOOST_AUTO_TEST_CASE(palette_matches_after_8bit_rounding)
{
  ColourConverter cc(PALETTE, ICC);
  for (auto c : {cc.convert(0.2, 0.4, 0.6), cc.convert(0.20001, 0.39999, 0.6)})
  {
    BOOST_CHECK_CLOSE(c.c, 0.7, 1e-9);
    BOOST_CHECK_CLOSE(c.m, 0.4, 1e-9);
    BOOST_CHECK_SMALL(c.y, 1e-12);
    BOOST_CHECK_CLOSE(c.k, 0.1, 1e-9);
  }
}

BOOST_AUTO_TEST_CASE(black_is_k_only)
{
  ColourConverter cc("{}", ICC);
  auto c = cc.convert(0, 0, 0);
  BOOST_CHECK_EQUAL(c.c, 0);
  BOOST_CHECK_EQUAL(c.m, 0);
  BOOST_CHECK_EQUAL(c.y, 0);
  BOOST_CHECK_EQUAL(c.k, 1);
}

BOOST_AUTO_TEST_CASE(grey_is_k_only)
{
  ColourConverter cc("{}", ICC);
  auto c = cc.convert(0.5, 0.5, 0.5);
  BOOST_CHECK_EQUAL(c.c, 0);
  BOOST_CHECK_EQUAL(c.m, 0);
  BOOST_CHECK_EQUAL(c.y, 0);
  BOOST_CHECK_SMALL(c.k - 0.498, 0.005);
  auto g = cc.convertGray(0.5);
  BOOST_CHECK_EQUAL(g.c, 0);
  BOOST_CHECK_SMALL(g.k - 0.498, 0.005);
  BOOST_CHECK_EQUAL(cc.convertGray(1.0).k, 0);
}

BOOST_AUTO_TEST_CASE(unmapped_uses_icc)
{
  ColourConverter cc("{}", ICC);
  auto c = cc.convert(1, 0, 0);
  BOOST_CHECK_GT(c.m, 0.8);
  BOOST_CHECK_GT(c.y, 0.8);
  BOOST_CHECK_LT(c.c, 0.1);
}

BOOST_AUTO_TEST_CASE(pixels)
{
  ColourConverter cc(PALETTE, ICC);
  const unsigned char rgb[] = {0x33, 0x66, 0x99, 255, 0, 0, 128, 128, 128, 0, 0, 0};
  unsigned char out[16];
  cc.convertPixels(rgb, out, 4);
  BOOST_CHECK_EQUAL(int(out[0]), 179);  // 0.7*255
  BOOST_CHECK_EQUAL(int(out[1]), 102);
  BOOST_CHECK_EQUAL(int(out[2]), 0);
  BOOST_CHECK_EQUAL(int(out[3]), 26);
  BOOST_CHECK_LT(int(out[4]), 26);  // red: low cyan
  BOOST_CHECK_GT(int(out[5]), 204);
  BOOST_CHECK_EQUAL(int(out[8]), 0);  // grey
  BOOST_CHECK_EQUAL(int(out[11]), 127);
  BOOST_CHECK_EQUAL(int(out[15]), 255);  // black
}

BOOST_AUTO_TEST_CASE(bad_palette_throws)
{
  BOOST_CHECK_THROW(ColourConverter(R"({"336699": [1,2,3,4]})", ICC), Fmi::Exception);
  BOOST_CHECK_THROW(ColourConverter(R"({"#336699": [1,2,3]})", ICC), Fmi::Exception);
  BOOST_CHECK_THROW(ColourConverter(R"({"#336699": [1,2,3,101]})", ICC), Fmi::Exception);
  BOOST_CHECK_THROW(ColourConverter(R"({"#336699": [1,2,3,"x"]})", ICC), Fmi::Exception);
  BOOST_CHECK_THROW(ColourConverter(R"({"#33669": [1,2,3,4]})", ICC), Fmi::Exception);
  BOOST_CHECK_THROW(ColourConverter(R"([1,2])", ICC), Fmi::Exception);
  BOOST_CHECK_THROW(ColourConverter("not json", ICC), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(duplicate_palette_keys_throw)
{
  // Keys differing only by case name the same colour
  BOOST_CHECK_THROW(ColourConverter(R"({"#ffea80": [0,8,56,0], "#FFEA80": [0,9,57,0]})", ICC),
                    Fmi::Exception);
  BOOST_CHECK_THROW(ColourConverter(R"({"#ffea80": [0,8,56,0], "#ffea80": [0,9,57,0]})", ICC),
                    Fmi::Exception);
  BOOST_CHECK_NO_THROW(ColourConverter(R"({"#ffea80": [0,8,56,0], "#FFEA81": [0,9,57,0]})", ICC));
}

BOOST_AUTO_TEST_CASE(nan_component_throws)
{
  ColourConverter conv("{}", ICC);
  BOOST_CHECK_THROW(conv.convert(std::nan(""), 0, 0), Fmi::Exception);
  BOOST_CHECK_THROW(conv.convertGray(std::nan("")), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(missing_profile_throws)
{
  BOOST_CHECK_THROW(ColourConverter("{}", "/nonexistent/x.icc"), Fmi::Exception);
}
