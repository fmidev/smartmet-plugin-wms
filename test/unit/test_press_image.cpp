// ======================================================================
// Unit tests for the viewBox parsing and transform of the press image layer.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressImageTest
#include <boost/test/unit_test.hpp>

#include "press/ImageLayer.h"

using namespace SmartMet::Plugin::Dali::Press;

BOOST_AUTO_TEST_CASE(parse_viewbox)
{
  auto vb = parseViewBox("<symbol id=\"a\" viewBox=\"0 0 40 20\"><rect/></symbol>");
  BOOST_CHECK_EQUAL(vb.x, 0);
  BOOST_CHECK_EQUAL(vb.y, 0);
  BOOST_CHECK_EQUAL(vb.width, 40);
  BOOST_CHECK_EQUAL(vb.height, 20);

  vb = parseViewBox("<?xml version=\"1.0\"?>\n<svg width=\"1\" viewBox='-5, 2.5,10,4'/>");
  BOOST_CHECK_EQUAL(vb.x, -5);
  BOOST_CHECK_EQUAL(vb.y, 2.5);
  BOOST_CHECK_EQUAL(vb.width, 10);
  BOOST_CHECK_EQUAL(vb.height, 4);
}

BOOST_AUTO_TEST_CASE(parse_viewbox_errors)
{
  BOOST_CHECK_THROW(parseViewBox("<symbol id=\"a\"><rect/></symbol>"), std::exception);
  // Only the root element counts, not a nested svg
  BOOST_CHECK_THROW(parseViewBox("<symbol id=\"a\"><svg viewBox=\"0 0 1 1\"/></symbol>"),
                    std::exception);
  BOOST_CHECK_THROW(parseViewBox("<symbol viewBox=\"0 0 40\"/>"), std::exception);
  BOOST_CHECK_THROW(parseViewBox("<symbol viewBox=\"0 0 0 20\"/>"), std::exception);
  BOOST_CHECK_THROW(parseViewBox("<symbol viewBox=\"0 0 a 20\"/>"), std::exception);
  BOOST_CHECK_THROW(parseViewBox(""), std::exception);
}

BOOST_AUTO_TEST_CASE(transform_width_only)
{
  const ViewBox vb{0, 0, 40, 20};
  BOOST_CHECK_EQUAL(imageTransform(10, 10, 80.0, std::nullopt, 0, vb),
                    "translate(10,10) scale(2,2)");
}

BOOST_AUTO_TEST_CASE(transform_height_only)
{
  const ViewBox vb{0, 0, 40, 20};
  BOOST_CHECK_EQUAL(imageTransform(1.5, 2, std::nullopt, 40.0, 0, vb),
                    "translate(1.5,2) scale(2,2)");
}

BOOST_AUTO_TEST_CASE(transform_both_different_aspect)
{
  const ViewBox vb{0, 0, 40, 20};
  BOOST_CHECK_EQUAL(imageTransform(10, 60, 80.0, 50.0, 0, vb), "translate(10,60) scale(2,2.5)");
}

BOOST_AUTO_TEST_CASE(transform_rotate)
{
  const ViewBox vb{0, 0, 40, 20};
  BOOST_CHECK_EQUAL(imageTransform(150, 20, std::nullopt, 40.0, 90, vb),
                    "translate(150,20) rotate(90) scale(2,2)");
}

// The viewBox of the symbol maps its origin to the <use> origin, the transform must not move it
BOOST_AUTO_TEST_CASE(transform_non_zero_origin)
{
  const ViewBox vb{10, -5, 40, 20};
  BOOST_CHECK_EQUAL(imageTransform(0, 0, 80.0, std::nullopt, 0, vb), "translate(0,0) scale(2,2)");
}

BOOST_AUTO_TEST_CASE(transform_needs_size)
{
  const ViewBox vb{0, 0, 40, 20};
  BOOST_CHECK_THROW(imageTransform(0, 0, std::nullopt, std::nullopt, 0, vb), std::exception);
}
