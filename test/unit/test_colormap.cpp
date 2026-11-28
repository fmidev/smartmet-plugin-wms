// Colour map lookups

#define BOOST_TEST_MODULE ColorMap
#include "ColorMap.h"
#include <boost/test/unit_test.hpp>

using SmartMet::Plugin::Dali::ColorMap;

BOOST_AUTO_TEST_CASE(smooth_colour_extends_the_first_and_last_stop)
{
  ColorMap cmap;
  cmap.addColor(0, 0xFF0000FF);
  cmap.addColor(10, 0xFFFF0000);

  // Below the first stop the first colour is used, as above the last stop the last one
  BOOST_CHECK_EQUAL(cmap.getSmoothColor(-5), 0xFF0000FFU);
  BOOST_CHECK_EQUAL(cmap.getSmoothColor(15), 0xFFFF0000U);
  BOOST_CHECK_EQUAL(cmap.getSmoothColor(0), 0xFF0000FFU);
  BOOST_CHECK_EQUAL(cmap.getSmoothColor(10), 0xFFFF0000U);

  // The non-smooth lookup does the same
  BOOST_CHECK_EQUAL(cmap.getColor(-5), 0xFF0000FFU);
  BOOST_CHECK_EQUAL(cmap.getColor(15), 0xFFFF0000U);
}
