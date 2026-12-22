// ======================================================================
// Unit tests for the pictorial wave and wind layer: path output and
// random numbers (PictorialPaths), the lattice of the drawings and the
// node grid of the data (PictorialLattice), the wave trains
// (PictorialWaves) and the wind marks (PictorialWind).
// ======================================================================

#define BOOST_TEST_MODULE PictorialTest
#include <boost/test/unit_test.hpp>

#include "PictorialPaths.h"
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

using namespace SmartMet::Plugin::Dali::Pictorial;

namespace
{
// All numbers of the path data of an SVG fragment, in order
std::vector<double> path_numbers(const std::string& theSvg)
{
  std::vector<double> ret;
  std::size_t pos = 0;
  while ((pos = theSvg.find(" d=\"", pos)) != std::string::npos)
  {
    pos += 4;
    const auto end = theSvg.find('"', pos);
    const std::string data = theSvg.substr(pos, end - pos);
    const char* ptr = data.c_str();
    while (*ptr != '\0')
    {
      if ((*ptr >= '0' && *ptr <= '9') || *ptr == '-' || *ptr == '.')
      {
        char* next = nullptr;
        ret.push_back(std::strtod(ptr, &next));
        ptr = next;
      }
      else
        ++ptr;
    }
    pos = end;
  }
  return ret;
}

std::size_t count(const std::string& theText, const std::string& theWord)
{
  std::size_t n = 0;
  for (auto pos = theText.find(theWord); pos != std::string::npos;
       pos = theText.find(theWord, pos + 1))
    ++n;
  return n;
}
}  // namespace

// ----------------------------------------------------------------------
// Paths
// ----------------------------------------------------------------------

BOOST_AUTO_TEST_SUITE(paths)

BOOST_AUTO_TEST_CASE(random_is_repeatable)
{
  Random a(3, -7, 1);
  Random b(3, -7, 1);
  Random c(3, -7, 2);
  double first = 0;
  for (int k = 0; k < 5; k++)
  {
    const double x = a.uniform();
    const double y = b.uniform();
    BOOST_CHECK_EQUAL(x, y);
    BOOST_CHECK(x >= 0 && x < 1);
    if (k == 0)
      first = x;
  }
  BOOST_CHECK(c.uniform() != first);

  Random d(0, 0, 0);
  for (int k = 0; k < 100; k++)
  {
    const double x = d.uniform(-1, 1);
    BOOST_CHECK(x >= -1 && x < 1);
  }
}

BOOST_AUTO_TEST_CASE(random_differs_between_neighbouring_cells)
{
  // The numbers of a cell must not be the numbers of its neighbour shifted by one
  Random a(10, 4, 1);
  Random b(11, 4, 1);
  a.uniform();
  BOOST_CHECK(a.uniform() != b.uniform());
  Random c(10, 4, 1);
  Random d(11, 4, 1);
  d.uniform();
  BOOST_CHECK(c.uniform() != d.uniform());
}

BOOST_AUTO_TEST_CASE(ink_prints_image_coordinates)
{
  Drawing drawing;
  drawing.move(Pen::Outline, {1000.26, 2000.04});
  drawing.line(Pen::Outline, {1010, 2000.5});
  Ink ink(1000, 2000);
  BOOST_CHECK(ink.empty());
  ink.add(drawing);
  BOOST_CHECK(!ink.empty());
  const auto svg = ink.svg();
  BOOST_CHECK_MESSAGE(svg.find("d=\"M0.3 0L10 0.5\"") != std::string::npos, svg);
  // Only the outline was drawn: no detail path and no shade
  BOOST_CHECK_EQUAL(count(svg, "<path"), 1U);
  BOOST_CHECK(svg.find("stroke-width=\"1.1\"") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(ink_prints_negative_numbers_and_curves)
{
  Drawing drawing;
  drawing.move(Pen::Detail, {-0.04, -1.25});
  drawing.curve(Pen::Detail, {1, 2}, {3, 4}, {5.55, -6});
  drawing.line(Pen::Detail, {7, 8});
  drawing.line(Pen::Detail, {9, 10});
  Ink ink(0, 0);
  ink.add(drawing);
  const auto svg = ink.svg();
  // No minus zero, repeated commands share their letter
  BOOST_CHECK_MESSAGE(svg.find("d=\"M0 -1.3C1 2 3 4 5.6 -6L7 8 9 10\"") != std::string::npos, svg);
  BOOST_CHECK(svg.find("stroke-width=\".76\"") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(empty_ink_prints_nothing)
{
  Ink ink(5, 5);
  BOOST_CHECK(ink.empty());
  BOOST_CHECK_EQUAL(ink.svg(), "");
  ink.add(Drawing());
  BOOST_CHECK(ink.empty());
  BOOST_CHECK_EQUAL(ink.svg(), "");
}

BOOST_AUTO_TEST_CASE(ink_is_tile_independent)
{
  Drawing drawing;
  drawing.move(Pen::Outline, {1003.249, 2010.951});
  drawing.curve(Pen::Outline, {1010.05, 2001.15}, {1020.449, 2030.35}, {1031.7, 2044.44});
  drawing.line(Pen::Outline, {1100.123, 2100.987});
  drawing.move(Pen::Shade, {1005.55, 2005.55});
  drawing.line(Pen::Shade, {1006.65, 2009.95});
  drawing.line(Pen::Shade, {1002.25, 2008.85});
  drawing.close(Pen::Shade);

  Ink one(1000, 2000);
  Ink two(744, 1744);
  one.add(drawing);
  two.add(drawing);
  const auto a = path_numbers(one.svg());
  const auto b = path_numbers(two.svg());
  BOOST_REQUIRE_EQUAL(a.size(), 16U);
  BOOST_REQUIRE_EQUAL(a.size(), b.size());
  for (std::size_t k = 0; k < a.size(); k++)
    BOOST_CHECK_SMALL(b[k] - a[k] - 256, 1e-9);
}

BOOST_AUTO_TEST_CASE(shade_adds_third_path)
{
  Drawing drawing;
  drawing.move(Pen::Outline, {0, 0});
  drawing.line(Pen::Outline, {5, 5});
  drawing.move(Pen::Detail, {1, 0});
  drawing.line(Pen::Detail, {6, 5});
  drawing.move(Pen::Shade, {0, 0});
  drawing.line(Pen::Shade, {4, 0});
  drawing.line(Pen::Shade, {2, 3});
  drawing.close(Pen::Shade);
  Ink ink(0, 0);
  ink.add(drawing);
  const auto svg = ink.svg();
  BOOST_CHECK_EQUAL(count(svg, "<path"), 3U);
  BOOST_CHECK(svg.find("<path stroke=\"none\" d=\"M") != std::string::npos);
  BOOST_CHECK_EQUAL(svg.substr(svg.size() - 4), "Z\"/>");
  BOOST_CHECK_EQUAL(
      svg.find("<g fill=\"none\" stroke-linecap=\"round\" stroke-linejoin=\"round\"><path"), 0U);
}

BOOST_AUTO_TEST_CASE(bounding_box_and_translate)
{
  Drawing drawing;
  BOOST_CHECK(drawing.empty());
  drawing.move(Pen::Outline, {0, 0});
  drawing.curve(Pen::Outline, {-3, 8}, {14, -5}, {10, 2});
  BOOST_CHECK(!drawing.empty());
  BOOST_CHECK_EQUAL(drawing.xmin(), -3);
  BOOST_CHECK_EQUAL(drawing.xmax(), 14);
  BOOST_CHECK_EQUAL(drawing.ymin(), -5);
  BOOST_CHECK_EQUAL(drawing.ymax(), 8);
  drawing.translate(5, -3);
  BOOST_CHECK_EQUAL(drawing.xmin(), 2);
  BOOST_CHECK_EQUAL(drawing.xmax(), 19);
  BOOST_CHECK_EQUAL(drawing.ymin(), -8);
  BOOST_CHECK_EQUAL(drawing.ymax(), 5);
}

BOOST_AUTO_TEST_CASE(subpaths_are_counted_by_pen)
{
  Drawing drawing;
  drawing.polyline(Pen::Outline, {{0, 0}, {1, 1}, {2, 0}});
  drawing.polyline(Pen::Outline, {{5, 0}, {6, 1}});
  drawing.polyline(Pen::Detail, {{0, 3}, {4, 3}});
  BOOST_CHECK_EQUAL(drawing.subpaths(Pen::Outline), 2U);
  BOOST_CHECK_EQUAL(drawing.subpaths(Pen::Detail), 1U);
  BOOST_CHECK_EQUAL(drawing.subpaths(Pen::Shade), 0U);
  BOOST_CHECK(drawing.finite());
  drawing.line(Pen::Detail, {std::nan(""), 1});
  BOOST_CHECK(!drawing.finite());
}

BOOST_AUTO_TEST_CASE(smooth_passes_through_the_points)
{
  Drawing drawing;
  drawing.smooth(Pen::Outline, {{0, 0}, {10, 0}, {20, 10}, {30, 10}});
  Ink ink(0, 0);
  ink.add(drawing);
  const auto n = path_numbers(ink.svg());
  // M x y and three curves of six numbers
  BOOST_REQUIRE_EQUAL(n.size(), 20U);
  BOOST_CHECK_EQUAL(n[0], 0);
  BOOST_CHECK_EQUAL(n[1], 0);
  BOOST_CHECK_EQUAL(n[6], 10);
  BOOST_CHECK_EQUAL(n[7], 0);
  BOOST_CHECK_EQUAL(n[12], 20);
  BOOST_CHECK_EQUAL(n[13], 10);
  BOOST_CHECK_EQUAL(n[18], 30);
  BOOST_CHECK_EQUAL(n[19], 10);

  // Two points make a straight line, one point nothing
  Drawing line;
  line.smooth(Pen::Outline, {{0, 0}, {10, 0}});
  Ink ink2(0, 0);
  ink2.add(line);
  BOOST_CHECK(ink2.svg().find("d=\"M0 0L10 0\"") != std::string::npos);
  Drawing dot;
  dot.smooth(Pen::Outline, {{1, 1}});
  BOOST_CHECK(dot.empty());
}

BOOST_AUTO_TEST_CASE(sub_cubic_matches_curve)
{
  const Point p0{0, 0};
  const Point c1{4, 9};
  const Point c2{11, -3};
  const Point p3{15, 6};
  const auto part = subCubic(p0, c1, c2, p3, 0.25, 0.75);
  const auto a = cubicPoint(p0, c1, c2, p3, 0.25);
  const auto b = cubicPoint(p0, c1, c2, p3, 0.75);
  BOOST_CHECK_SMALL(part[0].x - a.x, 1e-9);
  BOOST_CHECK_SMALL(part[0].y - a.y, 1e-9);
  BOOST_CHECK_SMALL(part[3].x - b.x, 1e-9);
  BOOST_CHECK_SMALL(part[3].y - b.y, 1e-9);
  // The middle of the part is the middle of the curve
  const auto m = cubicPoint(part[0], part[1], part[2], part[3], 0.5);
  const auto mid = cubicPoint(p0, c1, c2, p3, 0.5);
  BOOST_CHECK_SMALL(m.x - mid.x, 1e-9);
  BOOST_CHECK_SMALL(m.y - mid.y, 1e-9);
}

BOOST_AUTO_TEST_SUITE_END()
