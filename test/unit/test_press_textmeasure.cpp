// ======================================================================
// Unit tests for the font size parsing and text measuring of the press textblock layer.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressTextMeasureTest
#include <boost/test/unit_test.hpp>

#include "press/TextMeasure.h"
#include <macgyver/Exception.h>

using namespace SmartMet::Plugin::Dali::Press;

BOOST_AUTO_TEST_CASE(font_size_units)
{
  BOOST_CHECK_EQUAL(parseFontSize("10"), 10.0);
  BOOST_CHECK_EQUAL(parseFontSize("10px"), 10.0);
  BOOST_CHECK_EQUAL(parseFontSize("10.5px"), 10.5);
  BOOST_CHECK_EQUAL(parseFontSize(" 10.5 "), 10.5);
  BOOST_CHECK_EQUAL(parseFontSize("12pt"), 16.0);
  BOOST_CHECK_EQUAL(parseFontSize("7.5pt"), 10.0);
}

BOOST_AUTO_TEST_CASE(font_size_errors)
{
  BOOST_CHECK_THROW(parseFontSize(""), Fmi::Exception);
  BOOST_CHECK_THROW(parseFontSize("px"), Fmi::Exception);
  BOOST_CHECK_THROW(parseFontSize("1em"), Fmi::Exception);
  BOOST_CHECK_THROW(parseFontSize("120%"), Fmi::Exception);
  BOOST_CHECK_THROW(parseFontSize("large"), Fmi::Exception);
  BOOST_CHECK_THROW(parseFontSize("0"), Fmi::Exception);
  BOOST_CHECK_THROW(parseFontSize("-3px"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(measure_fractional_size)
{
  const std::string s = "Huomenna on pilvistä";
  const double w10 = measureText(s, "Roboto", 10, "normal", "normal").width;
  const double w105 = measureText(s, "Roboto", 10.5, "normal", "normal").width;
  const double w11 = measureText(s, "Roboto", 11, "normal", "normal").width;
  BOOST_CHECK(w10 > 0);
  BOOST_CHECK(w10 < w105);
  BOOST_CHECK(w105 < w11);
  // Text width scales about linearly with the size (hinting may differ a little)
  BOOST_CHECK_CLOSE(w105, 1.05 * w10, 3.0);
  BOOST_CHECK(measureText("Ag", "Roboto", 10, "normal", "normal").height > 0);
}
