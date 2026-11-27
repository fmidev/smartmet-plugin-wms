// ======================================================================
// Unit tests for the minimum stroke width of screen previews
// (press.preview.min_stroke_width).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressMinStrokeTest
#include <boost/test/unit_test.hpp>

#include "press/MinStroke.h"
#include <string>

using SmartMet::Plugin::Dali::Press::raiseStrokeWidths;

namespace
{
std::string svg(const std::string& theBody)
{
  return R"x(<svg width="100" height="100" viewBox="0 0 100 100" xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink">)x" +
         theBody + "</svg>";
}
}  // namespace

BOOST_AUTO_TEST_CASE(wide_strokes_are_not_changed)
{
  const auto in = svg(R"x(<path d="M0 0L10 10" stroke="#000" stroke-width="1"/>)x");
  BOOST_CHECK_EQUAL(raiseStrokeWidths(in, 0.75), in);
}

BOOST_AUTO_TEST_CASE(thin_attribute_is_raised)
{
  BOOST_CHECK_EQUAL(
      raiseStrokeWidths(svg(R"x(<path d="M0 0" stroke="#000" stroke-width="0.5"/>)x"), 0.75),
      svg(R"x(<path d="M0 0" stroke="#000" stroke-width="0.75"/>)x"));
  // px unit
  BOOST_CHECK_EQUAL(raiseStrokeWidths(svg(R"x(<path d="M0 0" stroke-width="0.5px"/>)x"), 0.75),
                    svg(R"x(<path d="M0 0" stroke-width="0.75"/>)x"));
}

BOOST_AUTO_TEST_CASE(zero_and_other_units_stay)
{
  const auto in = svg(
      R"x(<path d="M0 0" stroke-width="0"/><path d="M0 0" stroke-width="1%"/><path d="M0 0" stroke-width="inherit"/>)x");
  BOOST_CHECK_EQUAL(raiseStrokeWidths(in, 0.75), in);
  // no minimum: unchanged
  const auto thin = svg(R"x(<path d="M0 0" stroke-width="0.1"/>)x");
  BOOST_CHECK_EQUAL(raiseStrokeWidths(thin, 0), thin);
}

BOOST_AUTO_TEST_CASE(the_element_and_ancestor_transforms_count)
{
  // 5 x 0.1 (own matrix) x 0.73 (group scale) = 0.365: raised to 0.75 / 0.073
  const auto out = raiseStrokeWidths(
      svg(R"x(<g transform="translate(5,5) scale(0.73)"><path d="M0 0" stroke="#aaa" stroke-width="5" transform="matrix(0.1, 0, 0, -0.1, 0, 192)"/></g>)x"),
      0.75);
  BOOST_CHECK(out.find(R"x(stroke-width="10.274")x") != std::string::npos);
  // a rotation does not scale
  BOOST_CHECK_EQUAL(
      raiseStrokeWidths(svg(R"x(<g transform="rotate(30)"><path stroke-width="0.8"/></g>)x"), 0.75),
      svg(R"x(<g transform="rotate(30)"><path stroke-width="0.8"/></g>)x"));
  // the thinner direction of a non-uniform scale
  BOOST_CHECK_EQUAL(
      raiseStrokeWidths(svg(R"x(<g transform="scale(2,0.5)"><path stroke-width="1"/></g>)x"), 0.75),
      svg(R"x(<g transform="scale(2,0.5)"><path stroke-width="1.5"/></g>)x"));
}

BOOST_AUTO_TEST_CASE(symbols_through_use)
{
  // the symbol of a converted EPS, used at scale 0.73: the declaration inside the symbol gets
  // the scale of the use site
  const std::string defs =
      R"x(<defs><symbol id="mask" overflow="visible" viewBox="0 -192 112 192"><g transform="translate(0,-192)"><path stroke="#aaa" stroke-width="5" transform="matrix(0.1, 0, 0, -0.1, 0, 192)" d="M0 0"/></g></symbol></defs>)x";
  const auto out = raiseStrokeWidths(
      svg(defs +
          R"x(<use height="192" width="112" transform="translate(0,-45.31) scale(0.7308035714285713,0.73078125)" xlink:href="#mask"/>)x"),
      0.75);
  BOOST_CHECK(out.find(R"x(stroke-width="10.263")x") != std::string::npos);

  // used at two scales: raised for the smaller one
  const auto two = raiseStrokeWidths(
      svg(defs + R"x(<use height="192" width="112" transform="scale(2)" xlink:href="#mask"/>)x" +
          R"x(<use height="192" width="112" transform="scale(0.5)" xlink:href="#mask"/>)x"),
      0.75);
  BOOST_CHECK(two.find(R"x(stroke-width="15")x") != std::string::npos);

  // the use width and height scale the symbol viewBox
  const auto vb =
      raiseStrokeWidths(svg(defs + R"x(<use height="96" width="56" xlink:href="#mask"/>)x"), 0.75);
  BOOST_CHECK(vb.find(R"x(stroke-width="15")x") != std::string::npos);

  // a symbol that is not used is not changed
  const auto unused = svg(defs);
  BOOST_CHECK_EQUAL(raiseStrokeWidths(unused, 0.75), unused);
}

BOOST_AUTO_TEST_CASE(inherited_from_a_group_style)
{
  // the isoline style of a layer group: the paths inherit it
  const auto out = raiseStrokeWidths(
      svg(R"x(<g style="stroke:#ffffff; stroke-linejoin:miter; stroke-width:0.3"><path d="M0 0"/></g>)x"),
      0.75);
  BOOST_CHECK_EQUAL(
      out,
      svg(R"x(<g style="stroke:#ffffff; stroke-linejoin:miter; stroke-width:0.75"><path d="M0 0"/></g>)x"));
  // a group without drawn elements is not changed
  const auto empty = svg(R"x(<g style="stroke-width:0.3"></g>)x");
  BOOST_CHECK_EQUAL(raiseStrokeWidths(empty, 0.75), empty);
  // !important stays
  BOOST_CHECK_EQUAL(
      raiseStrokeWidths(svg(R"x(<path style="stroke-width: 0.5 !important; stroke:red"/>)x"), 0.75),
      svg(R"x(<path style="stroke-width: 0.75 !important; stroke:red"/>)x"));
}

BOOST_AUTO_TEST_CASE(css_rules)
{
  const auto out = raiseStrokeWidths(
      svg(R"x(<defs><style type="text/css"><![CDATA[ .iso { stroke:#000; stroke-width:0.25px } .other { stroke-width: 0.1 } ]]></style></defs><g transform="scale(2)"><path class="a iso" d="M0 0"/></g>)x"),
      0.75);
  BOOST_CHECK(out.find(".iso { stroke:#000; stroke-width:0.375 }") != std::string::npos);
  // a rule of no element stays
  BOOST_CHECK(out.find(".other { stroke-width: 0.1 }") != std::string::npos);
  // the style attribute wins over the rule, the rule over the attribute
  const auto prec = raiseStrokeWidths(
      svg(R"x(<style>.x{stroke-width:0.2}</style><path class="x" stroke-width="0.1" style="stroke-width:2"/><path class="x" stroke-width="0.1"/>)x"),
      0.75);
  BOOST_CHECK_EQUAL(
      prec,
      svg(R"x(<style>.x{stroke-width:0.75}</style><path class="x" stroke-width="0.1" style="stroke-width:2"/><path class="x" stroke-width="0.1"/>)x"));
}

BOOST_AUTO_TEST_CASE(default_width_of_a_stroke)
{
  // a stroke without a width is 1 wide: at scale 0.5 it gets a width attribute
  BOOST_CHECK_EQUAL(
      raiseStrokeWidths(
          svg(R"x(<g transform="scale(0.5)"><rect stroke="#000" width="5"/><rect width="5"/><rect stroke="none" width="5"/></g>)x"),
          0.75),
      svg(R"x(<g transform="scale(0.5)"><rect stroke="#000" width="5" stroke-width="1.5"/><rect width="5"/><rect stroke="none" width="5"/></g>)x"));
}

BOOST_AUTO_TEST_CASE(non_scaling_stroke_and_hidden_content)
{
  const auto in = svg(
      R"x(<g transform="scale(0.1)"><path stroke-width="1" vector-effect="non-scaling-stroke"/></g><clipPath id="c"><rect stroke-width="0.1"/></clipPath><!-- <path stroke-width="0.1"/> -->)x");
  BOOST_CHECK_EQUAL(raiseStrokeWidths(in, 0.75), in);
}

BOOST_AUTO_TEST_CASE(self_referencing_use)
{
  // A use of its own ancestor draws nothing (an SVG reference cycle): no endless walk, the
  // other strokes are still raised
  const auto in = svg(
      R"x(<defs><g id="a"><path d="M0 0L1 1" stroke="#000" stroke-width="0.5"/><use xlink:href="#a"/></g></defs>)x"
      R"x(<use xlink:href="#a"/><use id="b" xlink:href="#b"/>)x");
  const auto out = raiseStrokeWidths(in, 0.75);
  BOOST_CHECK(out.find(R"x(stroke-width="0.75")x") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(fanned_out_uses)
{
  // 16 levels of a group of 8 uses of the level below: 8^16 use sites. The walk stops at its
  // budget and returns the document unchanged instead of hanging.
  std::string defs = R"x(<g id="l0"><path d="M0 0L1 1" stroke="#000" stroke-width="0.1"/></g>)x";
  for (int level = 1; level <= 16; level++)
  {
    defs += "<g id=\"l" + std::to_string(level) + "\">";
    for (int k = 0; k < 8; k++)
      defs += "<use xlink:href=\"#l" + std::to_string(level - 1) + "\"/>";
    defs += "</g>";
  }
  const auto in = svg("<defs>" + defs + R"x(</defs><use xlink:href="#l16"/>)x");
  BOOST_CHECK_EQUAL(raiseStrokeWidths(in, 0.75), in);

  // Two levels of fan-out are walked normally
  std::string small = R"x(<g id="m0"><path d="M0 0L1 1" stroke="#000" stroke-width="0.1"/></g>)x"
                      R"x(<g id="m1"><use xlink:href="#m0"/><use xlink:href="#m0"/></g>)x";
  const auto in2 = svg("<defs>" + small + R"x(</defs><use xlink:href="#m1"/>)x");
  BOOST_CHECK(raiseStrokeWidths(in2, 0.75).find(R"x(stroke-width="0.75")x") != std::string::npos);
}
