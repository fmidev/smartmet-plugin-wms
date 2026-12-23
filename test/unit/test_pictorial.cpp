// ======================================================================
// Unit tests for the pictorial wave and wind layer: path output and
// random numbers (PictorialPaths), the lattice of the drawings and the
// node grid of the data (PictorialLattice), the wave trains
// (PictorialWaves) and the wind marks (PictorialWind).
// ======================================================================

#define BOOST_TEST_MODULE PictorialTest
#include <boost/test/unit_test.hpp>

#include "PictorialLattice.h"
#include "PictorialPaths.h"
#include "PictorialWaves.h"
#include "PictorialWind.h"
#include <macgyver/Exception.h>
#include <cmath>
#include <cstdlib>
#include <limits>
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

// Set every node of a grid from a function of its world pixel; the direction points right
template <typename Function>
void fill(NodeGrid& theGrid, Function theFunction)
{
  for (int iy = 0; iy < theGrid.height(); iy++)
    for (int ix = 0; ix < theGrid.width(); ix++)
      theGrid.set(ix, iy, theFunction(theGrid.x(ix), theGrid.y(iy)), 1, 0);
}

// The node at a world pixel
void set_node(NodeGrid& theGrid, long theX, long theY, double theValue)
{
  theGrid.set(static_cast<int>((theX - theGrid.x(0)) / nodeStep),
              static_cast<int>((theY - theGrid.y(0)) / nodeStep),
              theValue,
              1,
              0);
}

// Is the drawing inside its cell by the margin?
bool inside_cell(const Drawing& theDrawing, const Lattice& theLattice, const Cell& theCell)
{
  const double left = static_cast<double>(theCell.i) * theLattice.spacing + cellMargin;
  const double top = static_cast<double>(theCell.j) * theLattice.spacing + cellMargin;
  const double size = theLattice.spacing - 2 * cellMargin;
  const double eps = 1e-6;
  return theDrawing.xmin() >= left - eps && theDrawing.xmax() <= left + size + eps &&
         theDrawing.ymin() >= top - eps && theDrawing.ymax() <= top + size + eps;
}

double degrees(double theDegrees)
{
  return theDegrees * M_PI / 180;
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

// ----------------------------------------------------------------------
// The lattice of the drawings and the node grid of the data
// ----------------------------------------------------------------------

BOOST_AUTO_TEST_SUITE(lattice)

BOOST_AUTO_TEST_CASE(pattern_uses_mathematical_modulo)
{
  Lattice lattice;
  lattice.pattern = {"x.", ".x"};
  BOOST_CHECK(lattice.used(0, 0));
  BOOST_CHECK(lattice.used(1, 1));
  BOOST_CHECK(lattice.used(-1, -1));
  BOOST_CHECK(lattice.used(-2, 0));
  BOOST_CHECK(!lattice.used(-1, 0));
  BOOST_CHECK(!lattice.used(1, 0));
  BOOST_CHECK(!lattice.used(0, -1));
}

BOOST_AUTO_TEST_CASE(cells_touching_rectangle)
{
  Lattice lattice;
  lattice.spacing = 112;
  auto cells = lattice.cells(-10, 0, 230, 112);
  BOOST_REQUIRE_EQUAL(cells.size(), 4U);
  BOOST_CHECK_EQUAL(cells[0].i, -1);
  BOOST_CHECK_EQUAL(cells[1].i, 0);
  BOOST_CHECK_EQUAL(cells[2].i, 1);
  BOOST_CHECK_EQUAL(cells[3].i, 2);
  for (const auto& cell : cells)
    BOOST_CHECK_EQUAL(cell.j, 0);

  lattice.pattern = {"x.", ".x"};
  cells = lattice.cells(-10, 0, 230, 112);
  BOOST_REQUIRE_EQUAL(cells.size(), 2U);
  BOOST_CHECK_EQUAL(cells[0].i, 0);
  BOOST_CHECK_EQUAL(cells[1].i, 2);

  // Rows come in order, and a rectangle ending at a cell border does not touch the next cell
  cells = lattice.cells(0, -112, 112, 112);
  BOOST_REQUIRE_EQUAL(cells.size(), 1U);
  BOOST_CHECK_EQUAL(cells[0].i, 0);
  BOOST_CHECK_EQUAL(cells[0].j, 0);
}

BOOST_AUTO_TEST_CASE(default_patterns_never_share_a_square)
{
  // Waves take the dark squares of a chessboard of 112 pixels, wind three quarters of the
  // light ones on a lattice of 56 pixels
  Lattice waves;
  waves.spacing = 112;
  waves.pattern = {"x.", ".x"};
  Lattice wind;
  wind.spacing = 56;
  wind.pattern = {"..xx", "..x.", "xx..", ".x.."};
  int places = 0;
  for (long j = -8; j < 8; j++)
    for (long i = -8; i < 8; i++)
      if (wind.used(i, j))
      {
        ++places;
        const long ci = (i >= 0 ? i / 2 : -((-i + 1) / 2));
        const long cj = (j >= 0 ? j / 2 : -((-j + 1) / 2));
        BOOST_CHECK_MESSAGE(!waves.used(ci, cj), "wind cell " << i << "," << j);
      }
  // 16 x 16 small cells are 64 squares: 32 for the waves, and three wind places in each of
  // the other 32
  BOOST_CHECK_EQUAL(places, 96);
}

BOOST_AUTO_TEST_CASE(validate_rejects_bad_settings)
{
  Lattice lattice;
  BOOST_CHECK_NO_THROW(lattice.validate());
  lattice.spacing = 23;
  BOOST_CHECK_THROW(lattice.validate(), Fmi::Exception);
  lattice.spacing = 1025;
  BOOST_CHECK_THROW(lattice.validate(), Fmi::Exception);
  lattice.spacing = 24;
  BOOST_CHECK_NO_THROW(lattice.validate());
  lattice.pattern = {};
  BOOST_CHECK_THROW(lattice.validate(), Fmi::Exception);
  lattice.pattern = {"x.", "x"};
  BOOST_CHECK_THROW(lattice.validate(), Fmi::Exception);
  lattice.pattern = {""};
  BOOST_CHECK_THROW(lattice.validate(), Fmi::Exception);
  lattice.pattern = {"..", ".."};
  BOOST_CHECK_THROW(lattice.validate(), Fmi::Exception);
  lattice.pattern = {std::string(65, 'x')};
  BOOST_CHECK_THROW(lattice.validate(), Fmi::Exception);
  lattice.pattern = {"x.", ".x"};
  BOOST_CHECK_NO_THROW(lattice.validate());
}

BOOST_AUTO_TEST_CASE(nodes_are_world_anchored)
{
  NodeGrid grid(-13, 5, 20, 30, 0);
  BOOST_CHECK_EQUAL(grid.x(0), -16);
  BOOST_CHECK_EQUAL(grid.y(0), 0);
  BOOST_CHECK_EQUAL(grid.width(), 6);
  BOOST_CHECK_EQUAL(grid.height(), 5);
  BOOST_CHECK_EQUAL(grid.x(grid.width() - 1), 24);
  BOOST_CHECK_EQUAL(grid.y(grid.height() - 1), 32);

  // The reach widens the grid on every side
  NodeGrid wide(-13, 5, 20, 30, 32);
  BOOST_CHECK_EQUAL(wide.x(0), -48);
  BOOST_CHECK_EQUAL(wide.y(0), -32);
  BOOST_CHECK_EQUAL(wide.x(wide.width() - 1), 56);
  BOOST_CHECK_EQUAL(wide.y(wide.height() - 1), 64);

  // Every node is a multiple of the step, whatever the rectangle
  NodeGrid other(3, -21, 77, 9, 0);
  for (int ix = 0; ix < other.width(); ix++)
    BOOST_CHECK_EQUAL(other.x(ix) % nodeStep, 0);
  for (int iy = 0; iy < other.height(); iy++)
    BOOST_CHECK_EQUAL(other.y(iy) % nodeStep, 0);
}

BOOST_AUTO_TEST_CASE(bilinear_and_missing)
{
  NodeGrid grid(0, 0, 64, 64, 0);
  // Nothing is known before the nodes are set
  BOOST_CHECK(!grid.value(10, 10));
  fill(grid, [](long x, long y) { return x + 2.0 * y; });
  auto v = grid.value(3.5, 9.25);
  BOOST_REQUIRE(v);
  BOOST_CHECK_CLOSE(*v, 3.5 + 2 * 9.25, 1e-9);
  // The corners and the edges belong to the grid
  BOOST_CHECK(grid.value(0, 0));
  BOOST_CHECK(grid.value(64, 64));
  BOOST_CHECK_CLOSE(*grid.value(64, 64), 64 + 128.0, 1e-9);
  // Outside there is nothing
  BOOST_CHECK(!grid.value(-0.1, 10));
  BOOST_CHECK(!grid.value(10, 64.1));
  BOOST_CHECK(!grid.value(std::nan(""), 10));

  // A missing node takes the four squares around it with it
  set_node(grid, 32, 32, std::nan(""));
  BOOST_CHECK(!grid.value(28, 28));
  BOOST_CHECK(!grid.value(36, 28));
  BOOST_CHECK(!grid.value(28, 36));
  BOOST_CHECK(!grid.value(36, 36));
  BOOST_CHECK(grid.value(20, 28));
  BOOST_CHECK(grid.value(44, 36));
  BOOST_CHECK(grid.value(28, 44));
  BOOST_CHECK(grid.value(36, 20));
}

BOOST_AUTO_TEST_CASE(direction_is_unit_vector)
{
  NodeGrid grid(0, 0, 16, 8, 0);
  for (int iy = 0; iy < grid.height(); iy++)
    for (int ix = 0; ix < grid.width(); ix++)
      grid.set(ix, iy, 5, ix == 0 ? 1 : 0, ix == 0 ? 0 : 1);
  auto d = grid.direction(4, 4);
  BOOST_REQUIRE(d);
  BOOST_CHECK_CLOSE(std::hypot(d->x, d->y), 1.0, 1e-9);
  BOOST_CHECK_CLOSE(d->x, d->y, 1e-9);
  d = grid.direction(0, 4);
  BOOST_REQUIRE(d);
  BOOST_CHECK_CLOSE(d->x, 1.0, 1e-9);
  BOOST_CHECK_SMALL(d->y, 1e-9);

  // No direction where there is no data, and none where the vectors cancel out
  BOOST_CHECK(!grid.direction(40, 4));
  NodeGrid calm(0, 0, 8, 8, 0);
  for (int iy = 0; iy < calm.height(); iy++)
    for (int ix = 0; ix < calm.width(); ix++)
      calm.set(ix, iy, 5, 0, 0);
  BOOST_CHECK(!calm.direction(4, 4));
}

BOOST_AUTO_TEST_CASE(place_is_highest_node_of_the_middle)
{
  Lattice lattice;
  lattice.spacing = 112;
  const Cell cell{0, 0};
  NodeGrid grid(0, 0, 112, 112, 0);

  // Nothing is known
  BOOST_CHECK(!grid.place(lattice, cell, 1));

  fill(grid, [](long, long) { return 2.0; });
  set_node(grid, 56, 48, 7);
  set_node(grid, 8, 8, 9);  // outside the middle half
  auto place = grid.place(lattice, cell, 1);
  BOOST_REQUIRE(place);
  BOOST_CHECK_EQUAL(place->x, 56);
  BOOST_CHECK_EQUAL(place->y, 48);
  BOOST_CHECK_EQUAL(place->value, 7);

  // Equal values: the first node in row order, and noise in the last digits does not count
  fill(grid, [](long, long) { return 2.0; });
  place = grid.place(lattice, cell, 1);
  BOOST_REQUIRE(place);
  BOOST_CHECK_EQUAL(place->x, 32);
  BOOST_CHECK_EQUAL(place->y, 32);
  set_node(grid, 64, 64, 2.0 + 1e-7);
  place = grid.place(lattice, cell, 1);
  BOOST_REQUIRE(place);
  BOOST_CHECK_EQUAL(place->x, 32);
  BOOST_CHECK_EQUAL(place->y, 32);

  // The last node of the middle half counts too
  set_node(grid, 80, 80, 3);
  place = grid.place(lattice, cell, 1);
  BOOST_REQUIRE(place);
  BOOST_CHECK_EQUAL(place->x, 80);
  BOOST_CHECK_EQUAL(place->y, 80);

  // Everything is below the limit
  BOOST_CHECK(!grid.place(lattice, cell, 3.5));

  // A cell the grid does not cover
  BOOST_CHECK(!grid.place(lattice, Cell{5, 5}, 1));
}

BOOST_AUTO_TEST_CASE(place_works_in_cells_of_negative_indices)
{
  Lattice lattice;
  lattice.spacing = 56;
  NodeGrid grid(-112, -112, 0, 0, 0);
  fill(grid, [](long, long) { return 1.0; });
  set_node(grid, -80, -32, 4);  // cell (-2, -1): offsets 32 and 24
  auto place = grid.place(lattice, Cell{-2, -1}, 2);
  BOOST_REQUIRE(place);
  BOOST_CHECK_EQUAL(place->x, -80);
  BOOST_CHECK_EQUAL(place->y, -32);
  BOOST_CHECK(!grid.place(lattice, Cell{-1, -1}, 2));
}

BOOST_AUTO_TEST_CASE(place_on_land_takes_lighter_values)
{
  Lattice lattice;
  lattice.spacing = 112;
  const Cell cell{0, 0};
  NodeGrid grid(0, 0, 112, 112, 0);
  fill(grid, [](long, long) { return 6.0; });

  BOOST_CHECK(!grid.place(lattice, cell, 10.8));
  // No land yet
  BOOST_CHECK(!grid.place(lattice, cell, 10.8, 3.4));

  grid.setLand(40 / nodeStep, 64 / nodeStep, true);
  auto place = grid.place(lattice, cell, 10.8, 3.4);
  BOOST_REQUIRE(place);
  BOOST_CHECK_EQUAL(place->x, 40);
  BOOST_CHECK_EQUAL(place->y, 64);
  BOOST_CHECK_EQUAL(place->value, 6);
  // Without a land limit the land is like the sea
  BOOST_CHECK(!grid.place(lattice, cell, 10.8));

  // A strong wind at sea wins
  set_node(grid, 72, 72, 12);
  place = grid.place(lattice, cell, 10.8, 3.4);
  BOOST_REQUIRE(place);
  BOOST_CHECK_EQUAL(place->x, 72);
  BOOST_CHECK_EQUAL(place->value, 12);

  // A land node below the land limit does not count
  NodeGrid calm(0, 0, 112, 112, 0);
  fill(calm, [](long, long) { return 2.0; });
  calm.setLand(40 / nodeStep, 64 / nodeStep, true);
  BOOST_CHECK(!calm.place(lattice, cell, 10.8, 3.4));
}

BOOST_AUTO_TEST_CASE(images_begin_at_whole_world_pixels)
{
  BOOST_CHECK_EQUAL(worldPixel(0), 0);
  BOOST_CHECK_EQUAL(worldPixel(0.4), 0);
  BOOST_CHECK_EQUAL(worldPixel(-0.4), 0);
  BOOST_CHECK_EQUAL(worldPixel(7.6), 8);
  BOOST_CHECK_EQUAL(worldPixel(-7.6), -8);

  // An edge at half a pixel, as in the ETRS-TM35FIN tile matrix: an image and its neighbour
  // 256 pixels away must round the same way on both sides of the origin
  BOOST_CHECK_EQUAL(worldPixel(-123.5), -123);
  BOOST_CHECK_EQUAL(worldPixel(132.5), 133);
  BOOST_CHECK_EQUAL(worldPixel(132.5) - worldPixel(-123.5), 256);
  // also when the divisions that gave the numbers were not exact
  BOOST_CHECK_EQUAL(worldPixel(132.5 - 1e-9), 133);
  BOOST_CHECK_EQUAL(worldPixel(-123.5 - 1e-9), -123);
  BOOST_CHECK_EQUAL(worldPixel(-123.5 + 1e-9), -123);
}

BOOST_AUTO_TEST_CASE(wanted_nodes_surround_their_cells)
{
  // A value between two nodes needs both of them, so a cell whose edges fall between nodes
  // wants the nodes beyond its edges too
  Lattice lattice;
  lattice.spacing = 50;
  const std::vector<Cell> cells{{1, 1}};  // world pixels 50 to 100
  const NodeGrid grid(0, 0, 160, 160, 0);
  const auto flag = [&grid](const std::vector<char>& theWanted, long theX, long theY)
  { return theWanted[(theY / nodeStep) * grid.width() + theX / nodeStep] != 0; };

  const auto between = grid.wanted(lattice, cells, 0);
  BOOST_REQUIRE_EQUAL(between.size(), static_cast<std::size_t>(grid.width()) * grid.height());
  BOOST_CHECK(flag(between, 48, 48));
  BOOST_CHECK(flag(between, 104, 104));
  BOOST_CHECK(flag(between, 72, 72));
  BOOST_CHECK(!flag(between, 40, 72));
  BOOST_CHECK(!flag(between, 112, 72));
  BOOST_CHECK(!flag(between, 72, 40));
  BOOST_CHECK(!flag(between, 72, 112));

  // Edges on the nodes: the nodes of the cell and no others
  lattice.spacing = 56;  // world pixels 56 to 112
  const auto exact = grid.wanted(lattice, cells, 0);
  BOOST_CHECK(flag(exact, 56, 56));
  BOOST_CHECK(flag(exact, 112, 112));
  BOOST_CHECK(!flag(exact, 48, 56));
  BOOST_CHECK(!flag(exact, 120, 112));

  // The reach of the drawings widens the range: world pixels 24 to 144
  const auto wide = grid.wanted(lattice, cells, 32);
  BOOST_CHECK(flag(wide, 24, 24));
  BOOST_CHECK(flag(wide, 144, 144));
  BOOST_CHECK(!flag(wide, 16, 24));
  BOOST_CHECK(!flag(wide, 152, 144));

  // The grid of the cells reaches the nodes beyond their edges
  lattice.spacing = 50;
  const auto covering = NodeGrid::covering(lattice, {{-1, 0}, {4, 5}}, 0);
  BOOST_CHECK_EQUAL(covering.x(0), -56);
  BOOST_CHECK_EQUAL(covering.y(0), 0);
  BOOST_CHECK_EQUAL(covering.x(covering.width() - 1), 256);
  BOOST_CHECK_EQUAL(covering.y(covering.height() - 1), 304);
  BOOST_CHECK_NO_THROW(NodeGrid::covering(lattice, {}, 0));
}

BOOST_AUTO_TEST_CASE(numbers_that_cannot_be_data_are_no_data)
{
  Lattice lattice;
  lattice.spacing = 112;
  const Cell cell{0, 0};
  const double infinity = std::numeric_limits<double>::infinity();
  for (const double bad : {infinity, -infinity, 9.999e20, -1e30})
  {
    NodeGrid grid(0, 0, 112, 112, 0);
    fill(grid, [](long, long) { return 2.0; });
    set_node(grid, 56, 56, bad);
    // Like a node without data: nothing is known around it and it is not the place of the cell
    BOOST_CHECK_MESSAGE(!grid.value(52, 52), "value " << bad);
    BOOST_CHECK_MESSAGE(!grid.value(60, 60), "value " << bad);
    BOOST_CHECK(grid.value(44, 44));
    const auto place = grid.place(lattice, cell, 1);
    BOOST_REQUIRE(place);
    BOOST_CHECK_EQUAL(place->value, 2);
  }
}

BOOST_AUTO_TEST_CASE(cells_move_their_drawings_within_their_room)
{
  Lattice lattice;
  lattice.spacing = 56;
  // A drawing of 20 x 10 pixels in the middle of its cell: room on every side
  const auto middle = [&lattice](long theI, long theJ)
  {
    const double x = 56.0 * theI + 28;
    const double y = 56.0 * theJ + 28;
    return lattice.offset({theI, theJ}, x - 10, y - 5, x + 10, y + 5);
  };

  // Without the jitter a drawing stays where it is
  for (long j = -3; j < 3; j++)
    for (long i = -3; i < 3; i++)
    {
      const auto offset = middle(i, j);
      BOOST_CHECK_EQUAL(offset.x, 0);
      BOOST_CHECK_EQUAL(offset.y, 0);
    }

  // With it every cell moves its drawing by an offset of its own, the same whenever the cell
  // is drawn: at most that part of the spacing sideways and vertically, and all such offsets
  // are as likely
  lattice.jitter = 0.25;
  const double limit = 0.25 * 56;
  int cells = 0;
  int left = 0;
  int up = 0;
  int far_sideways = 0;
  int far_vertically = 0;
  int like_the_neighbour = 0;
  for (long j = -20; j < 20; j++)
    for (long i = -20; i < 20; i++)
    {
      const auto offset = middle(i, j);
      const auto again = middle(i, j);
      BOOST_CHECK_EQUAL(offset.x, again.x);
      BOOST_CHECK_EQUAL(offset.y, again.y);
      BOOST_CHECK_MESSAGE(std::abs(offset.x) <= limit && std::abs(offset.y) <= limit,
                          "cell " << i << "," << j << " moves " << offset.x << "," << offset.y);
      ++cells;
      if (offset.x < 0)
        ++left;
      if (offset.y < 0)
        ++up;
      if (std::abs(offset.x) > limit / 2)
        ++far_sideways;
      if (std::abs(offset.y) > limit / 2)
        ++far_vertically;
      const auto beside = middle(i - 1, j);
      const auto above = middle(i, j - 1);
      if (std::hypot(offset.x - beside.x, offset.y - beside.y) < 2 ||
          std::hypot(offset.x - above.x, offset.y - above.y) < 2)
        ++like_the_neighbour;
    }
  BOOST_REQUIRE_EQUAL(cells, 1600);
  BOOST_CHECK_MESSAGE(left > 640 && left < 960, left << " cells move left");
  BOOST_CHECK_MESSAGE(up > 640 && up < 960, up << " cells move up");
  BOOST_CHECK_MESSAGE(far_sideways > 640 && far_sideways < 960,
                      far_sideways << " cells move far sideways");
  BOOST_CHECK_MESSAGE(far_vertically > 640 && far_vertically < 960,
                      far_vertically << " cells move far vertically");
  BOOST_CHECK_MESSAGE(like_the_neighbour < 160,
                      like_the_neighbour << " cells move as a neighbour does");

  // A drawing that stands against the left and the top edge of its cell has room only to the
  // right and downwards. It is moved there, and where it stood is no likelier than the rest.
  int moved = 0;
  int far = 0;
  for (long j = -20; j < 20; j++)
    for (long i = -20; i < 20; i++)
    {
      const double x = 56.0 * i + cellMargin;
      const double y = 56.0 * j + cellMargin;
      // 18 pixels of room to the right and 36 downwards: the jitter allows 14 of them
      const auto offset = lattice.offset({i, j}, x, y, x + 30, y + 12);
      BOOST_CHECK_MESSAGE(offset.x >= 0 && offset.x <= limit && offset.y >= 0 && offset.y <= limit,
                          "cell " << i << "," << j << " moves " << offset.x << "," << offset.y);
      if (offset.x > 2 && offset.y > 2)
        ++moved;
      if (offset.x > limit / 2)
        ++far;
    }
  BOOST_CHECK_MESSAGE(moved > 1000, moved << " cells are moved off the edges");
  BOOST_CHECK_MESSAGE(far > 640 && far < 960, far << " cells move far from the edge");

  // Little room allows little: here 3 pixels to the left, 2 to the right, 1 up and 5 down
  for (long i = 0; i < 100; i++)
  {
    const double x = 56.0 * i + cellMargin + 3;
    const double y = 56.0 * 7 + cellMargin + 1;
    const auto offset = lattice.offset({i, 7}, x, y, x + 43, y + 42);
    BOOST_CHECK_MESSAGE(offset.x >= -3 && offset.x <= 2 && offset.y >= -1 && offset.y <= 5,
                        "cell " << i << " moves " << offset.x << "," << offset.y);
  }

  // A drawing that fills its cell cannot be moved
  const auto none = lattice.offset({2, 3}, 2 * 56 + 4, 3 * 56 + 4, 3 * 56 - 4, 4 * 56 - 4);
  BOOST_CHECK_EQUAL(none.x, 0);
  BOOST_CHECK_EQUAL(none.y, 0);

  // A small jitter moves little
  lattice.jitter = 0.05;
  for (long i = 0; i < 100; i++)
  {
    const auto offset = middle(i, -4);
    BOOST_CHECK_MESSAGE(std::abs(offset.x) <= 2.8 + 1e-9 && std::abs(offset.y) <= 2.8 + 1e-9,
                        "cell " << i << " moves " << offset.x << "," << offset.y);
  }
}

BOOST_AUTO_TEST_CASE(jitter_is_at_most_a_quarter_of_the_spacing)
{
  Lattice lattice;
  BOOST_CHECK_EQUAL(lattice.jitter, 0);
  lattice.jitter = 0.25;
  BOOST_CHECK_NO_THROW(lattice.validate());
  lattice.jitter = 0.26;
  BOOST_CHECK_THROW(lattice.validate(), Fmi::Exception);
  lattice.jitter = -0.01;
  BOOST_CHECK_THROW(lattice.validate(), Fmi::Exception);
  lattice.jitter = std::nan("");
  BOOST_CHECK_THROW(lattice.validate(), Fmi::Exception);
}

BOOST_AUTO_TEST_SUITE_END()

// ----------------------------------------------------------------------
// Wave trains
// ----------------------------------------------------------------------

BOOST_AUTO_TEST_SUITE(waves)

BOOST_AUTO_TEST_CASE(classes_by_limits)
{
  WaveSettings settings;
  BOOST_CHECK_EQUAL(waveCrests(2.99, settings), 0);
  BOOST_CHECK_EQUAL(waveCrests(3, settings), 2);
  BOOST_CHECK_EQUAL(waveCrests(3.99, settings), 2);
  BOOST_CHECK_EQUAL(waveCrests(4, settings), 3);
  BOOST_CHECK_EQUAL(waveCrests(5, settings), 4);
  BOOST_CHECK_EQUAL(waveCrests(9, settings), 4);
  BOOST_CHECK_EQUAL(waveCrests(std::nan(""), settings), 0);
  settings.classes = {2};
  BOOST_CHECK_EQUAL(waveCrests(7, settings), 2);
  BOOST_CHECK_EQUAL(waveCrests(1.9, settings), 0);
}

BOOST_AUTO_TEST_CASE(crest_height_is_clamped)
{
  WaveSettings settings;
  BOOST_CHECK_CLOSE(crestHeight(3, settings), 8.5, 1e-9);
  BOOST_CHECK_CLOSE(crestHeight(5, settings), 13.0, 1e-9);
  BOOST_CHECK_CLOSE(crestHeight(9, settings), 16.5, 1e-9);
}

BOOST_AUTO_TEST_CASE(settings_are_validated)
{
  WaveSettings settings;
  BOOST_CHECK_NO_THROW(settings.validate());
  auto bad = settings;
  bad.classes = {};
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.classes = {1, 2, 3, 4};
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.classes = {5, 4};
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.classes = {4, 4};
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.classes = {3, std::nan("")};
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad = settings;
  bad.scale = 0;
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad = settings;
  bad.minheight = 20;
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad = settings;
  bad.minheight = 0;
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad = settings;
  bad.maxheight = 500;
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad = settings;
  bad.skew = -1;
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.skew = 46;
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.skew = 45;
  BOOST_CHECK_NO_THROW(bad.validate());
}

BOOST_AUTO_TEST_CASE(train_has_one_lip_per_crest)
{
  for (int crests = 2; crests <= 4; crests++)
    for (long seed = 0; seed < 20; seed++)
    {
      const double height = 14;
      Random random(seed, 3, 1);
      const auto train = waveTrain(height, 1, crests, 0, random);
      // One stroke for each crest from the trough before it over the lip, and the last face
      BOOST_CHECK_EQUAL(train.drawing.subpaths(Pen::Outline), static_cast<std::size_t>(crests + 1));
      BOOST_CHECK(train.drawing.finite());
      const double top = train.base - train.drawing.ymin();
      BOOST_CHECK_MESSAGE(top >= 0.95 * height && top <= 1.25 * height, "top " << top);
      BOOST_CHECK(train.drawing.ymax() - train.base <= 0.6 * height);
      // The high crests get shade, spray and water lines
      BOOST_CHECK(train.drawing.subpaths(Pen::Shade) >= 3U);
      BOOST_CHECK(train.drawing.subpaths(Pen::Detail) >= 1U);
      // Everything lies between the ends of the water line
      BOOST_CHECK(train.drawing.xmin() >= train.xmin - 1e-9);
      BOOST_CHECK(train.drawing.xmax() <= train.xmax + 1e-9);
    }
}

BOOST_AUTO_TEST_CASE(train_widths_step_up)
{
  for (long seed = 0; seed < 20; seed++)
  {
    double previous = 0;
    for (int crests = 2; crests <= 4; crests++)
    {
      Random random(seed, 0, 1);
      const auto train = waveTrain(12, 1, crests, 0, random);
      const double width = train.xmax - train.xmin;
      BOOST_CHECK_MESSAGE(width >= previous + 8, crests << " crests are " << width << " px wide");
      previous = width;
    }
  }
}

BOOST_AUTO_TEST_CASE(small_trains_are_plain)
{
  // No streaks or spray on low crests, and the numbers stay finite however small the train
  Random random(1, 1, 1);
  const auto low = waveTrain(8.5, 1, 2, 0, random);
  BOOST_CHECK(low.drawing.finite());
  Random random2(1, 1, 1);
  const auto tiny = waveTrain(1.5, 1, 4, 0, random2);
  BOOST_CHECK(tiny.drawing.finite());
  BOOST_CHECK_EQUAL(tiny.drawing.subpaths(Pen::Outline), 5U);
  BOOST_CHECK(tiny.xmax - tiny.xmin < 12);
}

BOOST_AUTO_TEST_CASE(facing_mirrors)
{
  Random a(4, 5, 1);
  Random b(4, 5, 1);
  const auto right = waveTrain(13, 1, 3, 0, a);
  const auto left = waveTrain(13, -1, 3, 0, b);
  BOOST_CHECK_CLOSE(left.xmin, -right.xmax, 1e-9);
  BOOST_CHECK_CLOSE(left.xmax, -right.xmin, 1e-9);
  BOOST_CHECK_CLOSE(left.drawing.xmin(), -right.drawing.xmax(), 1e-9);
  BOOST_CHECK_CLOSE(left.drawing.ymin(), right.drawing.ymin(), 1e-9);
  BOOST_CHECK_EQUAL(left.facing, -1);
}

BOOST_AUTO_TEST_CASE(slope_follows_travel_up_to_the_skew)
{
  BOOST_CHECK_SMALL(waveSlope({1, 0}, 30), 1e-12);
  // 20 degrees up the screen: y grows downwards
  const Point up{std::cos(degrees(20)), -std::sin(degrees(20))};
  BOOST_CHECK_CLOSE(waveSlope(up, 30), std::tan(degrees(20)), 1e-9);
  BOOST_CHECK_CLOSE(waveSlope(up, 10), std::tan(degrees(10)), 1e-9);
  BOOST_CHECK_CLOSE(waveSlope({0, -1}, 30), std::tan(degrees(30)), 1e-9);
  BOOST_CHECK_CLOSE(waveSlope({0, 1}, 30), -std::tan(degrees(30)), 1e-9);
  // Travelling left and up climbs forwards just the same
  const Point left{-std::cos(degrees(20)), -std::sin(degrees(20))};
  BOOST_CHECK_CLOSE(waveSlope(left, 30), std::tan(degrees(20)), 1e-9);
  const Point down{std::cos(degrees(20)), std::sin(degrees(20))};
  BOOST_CHECK_CLOSE(waveSlope(down, 30), -std::tan(degrees(20)), 1e-9);
  // The skew is optional
  BOOST_CHECK_EQUAL(waveSlope(up, 0), 0);
  BOOST_CHECK_EQUAL(waveSlope({0, -1}, 0), 0);
  BOOST_CHECK_EQUAL(waveSlope({0, 0}, 30), 0);
}

BOOST_AUTO_TEST_CASE(skewed_train_keeps_its_crests_upright)
{
  const double slope = std::tan(degrees(30));
  for (int facing = -1; facing <= 1; facing += 2)
  {
    Random a(7, 7, 1);
    Random b(7, 7, 1);
    const auto flat = waveTrain(13, facing, 3, 0, a);
    const auto skewed = waveTrain(13, facing, 3, slope, b);

    // Shearing moves the points up and down only
    const auto& c1 = flat.drawing.commands(Pen::Outline);
    const auto& c2 = skewed.drawing.commands(Pen::Outline);
    BOOST_REQUIRE_EQUAL(c1.size(), c2.size());
    for (std::size_t k = 0; k < c1.size(); k++)
    {
      BOOST_CHECK_CLOSE(c1[k].p1.x, c2[k].p1.x, 1e-9);
      BOOST_CHECK_CLOSE(c1[k].p3.x, c2[k].p3.x, 1e-9);
      // by the slope times the distance forwards
      BOOST_CHECK_SMALL(c2[k].p1.y - (c1[k].p1.y - slope * facing * c1[k].p1.x), 1e-9);
    }
    BOOST_CHECK_CLOSE(skewed.xmin, flat.xmin, 1e-9);
    BOOST_CHECK_CLOSE(skewed.xmax, flat.xmax, 1e-9);

    // The water line climbs forwards: y grows downwards
    const double front = (facing > 0 ? skewed.xmax : skewed.xmin);
    const double rear = (facing > 0 ? skewed.xmin : skewed.xmax);
    BOOST_CHECK(skewed.waterline(front) < skewed.waterline(rear));
    BOOST_CHECK_CLOSE(skewed.waterline(rear) - skewed.waterline(front),
                      slope * (skewed.xmax - skewed.xmin),
                      1e-9);
    BOOST_CHECK_CLOSE(flat.waterline(front), flat.waterline(rear), 1e-9);

    // and the train is taller
    BOOST_CHECK(skewed.drawing.ymax() - skewed.drawing.ymin() >
                flat.drawing.ymax() - flat.drawing.ymin() + 20);
  }
}

BOOST_AUTO_TEST_CASE(wave_drawings_respect_cells_and_land)
{
  Lattice lattice;
  lattice.spacing = 112;
  lattice.pattern = {"x.", ".x"};
  WaveSettings settings;
  const auto cells = lattice.cells(0, 0, 448, 448);
  BOOST_REQUIRE_EQUAL(cells.size(), 8U);

  NodeGrid grid(0, 0, 448, 448, 0);
  fill(grid, [](long, long) { return 4.5; });
  for (const auto& cell : cells)
  {
    const auto drawing = waveDrawing(grid, lattice, cell, settings);
    BOOST_REQUIRE_MESSAGE(drawing, "cell " << cell.i << "," << cell.j);
    BOOST_CHECK(drawing->finite());
    BOOST_CHECK_MESSAGE(inside_cell(*drawing, lattice, cell), "cell " << cell.i << "," << cell.j);
    // 4.5 metres are three crests
    BOOST_CHECK_EQUAL(drawing->subpaths(Pen::Outline), 4U);
  }

  // No wave data on the right half: nothing is drawn over it
  NodeGrid coast(0, 0, 448, 448, 0);
  fill(coast, [](long x, long) { return x <= 224 ? 4.5 : std::nan(""); });
  int drawn = 0;
  for (const auto& cell : cells)
  {
    const auto drawing = waveDrawing(coast, lattice, cell, settings);
    if (!drawing)
      continue;
    ++drawn;
    BOOST_CHECK_MESSAGE(drawing->xmax() <= 224 + 1e-6, "cell " << cell.i << "," << cell.j);
    BOOST_CHECK(inside_cell(*drawing, lattice, cell));
  }
  // the four cells of the left half
  BOOST_CHECK_EQUAL(drawn, 4);

  // A calm sea
  NodeGrid calm(0, 0, 448, 448, 0);
  fill(calm, [](long, long) { return 2.5; });
  Ink ink(0, 0);
  drawWaves(ink, calm, lattice, cells, settings);
  BOOST_CHECK(ink.empty());
  drawWaves(ink, grid, lattice, cells, settings);
  BOOST_CHECK(!ink.empty());
}

BOOST_AUTO_TEST_CASE(train_near_the_coast_is_moved_or_shortened)
{
  // The sea ends in the middle of the cell: the train must still fit on the water
  Lattice lattice;
  lattice.spacing = 112;
  WaveSettings settings;
  const Cell cell{0, 0};
  for (long coast = 60; coast <= 104; coast += 8)
  {
    NodeGrid grid(0, 0, 112, 112, 0);
    fill(grid, [coast](long x, long) { return x <= coast ? 6.0 : std::nan(""); });
    const auto drawing = waveDrawing(grid, lattice, cell, settings);
    if (drawing)
    {
      BOOST_CHECK_MESSAGE(drawing->xmax() <= coast + 1e-6, "coast at " << coast);
      BOOST_CHECK(inside_cell(*drawing, lattice, cell));
      // 6 metres are four crests in open water: five strokes
      BOOST_CHECK(drawing->subpaths(Pen::Outline) <= 5U);
      BOOST_CHECK(drawing->subpaths(Pen::Outline) >= 3U);
    }
  }
  // With the coast far to the right the whole train is drawn
  NodeGrid open(0, 0, 112, 112, 0);
  fill(open, [](long, long) { return 6.0; });
  const auto whole = waveDrawing(open, lattice, cell, settings);
  BOOST_REQUIRE(whole);
  BOOST_CHECK_EQUAL(whole->subpaths(Pen::Outline), 5U);
  // and with only a strip of water a shorter train or none
  NodeGrid strip(0, 0, 112, 112, 0);
  fill(strip, [](long x, long) { return x <= 64 ? 6.0 : std::nan(""); });
  const auto shorter = waveDrawing(strip, lattice, cell, settings);
  if (shorter)
    BOOST_CHECK(shorter->subpaths(Pen::Outline) < 5U);
}

BOOST_AUTO_TEST_CASE(train_too_large_for_its_cell_is_drawn_smaller)
{
  Lattice lattice;
  lattice.spacing = 48;
  WaveSettings settings;
  NodeGrid grid(0, 0, 96, 96, 0);
  fill(grid, [](long, long) { return 8.0; });
  for (const auto& cell : lattice.cells(0, 0, 96, 96))
  {
    const auto drawing = waveDrawing(grid, lattice, cell, settings);
    BOOST_REQUIRE(drawing);
    BOOST_CHECK(inside_cell(*drawing, lattice, cell));
    BOOST_CHECK_EQUAL(drawing->subpaths(Pen::Outline), 5U);
  }
}

BOOST_AUTO_TEST_CASE(waves_face_the_way_they_travel)
{
  Lattice lattice;
  lattice.spacing = 112;
  WaveSettings settings;
  const Cell cell{0, 0};
  NodeGrid east(0, 0, 112, 112, 0);
  NodeGrid west(0, 0, 112, 112, 0);
  NodeGrid none(0, 0, 112, 112, 0);
  for (int iy = 0; iy < east.height(); iy++)
    for (int ix = 0; ix < east.width(); ix++)
    {
      east.set(ix, iy, 4.5, 1, 0);
      west.set(ix, iy, 4.5, -1, 0);
      none.set(ix, iy, 4.5, 0, 0);
    }
  const auto a = waveDrawing(east, lattice, cell, settings);
  const auto b = waveDrawing(west, lattice, cell, settings);
  const auto c = waveDrawing(none, lattice, cell, settings);
  BOOST_REQUIRE(a && b && c);
  // The lip of the first stroke ends ahead of the start of the stroke
  const auto& ca = a->commands(Pen::Outline);
  const auto& cb = b->commands(Pen::Outline);
  const auto& cc = c->commands(Pen::Outline);
  BOOST_CHECK(ca[1].p1.x > ca[0].p1.x);
  BOOST_CHECK(cb[1].p1.x < cb[0].p1.x);
  // Without a direction the waves face right
  BOOST_CHECK(cc[1].p1.x > cc[0].p1.x);
}

BOOST_AUTO_TEST_CASE(wave_drawings_are_tile_independent)
{
  Lattice lattice;
  lattice.spacing = 112;
  lattice.pattern = {"x.", ".x"};
  WaveSettings settings;
  // The steepest skew: the train fills its cell from top to bottom
  settings.skew = 45;
  const Cell cell{1, 1};
  const auto field = [](long x, long y) { return 4.0 + 0.004 * x + 0.002 * y; };

  // One image shows the cell in its middle, the other one nothing but the cell
  NodeGrid wide(0, 0, 448, 448, 0);
  NodeGrid narrow(112, 112, 224, 224, 0);
  for (auto* grid : {&wide, &narrow})
    for (int iy = 0; iy < grid->height(); iy++)
      for (int ix = 0; ix < grid->width(); ix++)
        grid->set(ix, iy, field(grid->x(ix), grid->y(iy)), 0.1, -0.995);

  Ink one(0, 0);
  Ink two(100, 100);
  drawWaves(one, wide, lattice, {cell}, settings);
  drawWaves(two, narrow, lattice, {cell}, settings);
  const auto a = path_numbers(one.svg());
  const auto b = path_numbers(two.svg());
  BOOST_REQUIRE(!a.empty());
  BOOST_REQUIRE_EQUAL(a.size(), b.size());
  for (std::size_t k = 0; k < a.size(); k++)
    BOOST_CHECK_SMALL(a[k] - b[k] - 100, 1e-9);
}

BOOST_AUTO_TEST_CASE(skewed_trains_stay_in_their_cells)
{
  Lattice lattice;
  lattice.spacing = 112;
  lattice.pattern = {"x.", ".x"};
  WaveSettings settings;
  settings.skew = 45;
  NodeGrid grid(-224, -224, 224, 224, 0);
  // Travelling straight up the screen: the steepest skew
  for (int iy = 0; iy < grid.height(); iy++)
    for (int ix = 0; ix < grid.width(); ix++)
      grid.set(ix, iy, 7.0, 0, -1);
  int drawn = 0;
  for (const auto& cell : lattice.cells(-224, -224, 224, 224))
  {
    const auto drawing = waveDrawing(grid, lattice, cell, settings);
    BOOST_REQUIRE(drawing);
    ++drawn;
    BOOST_CHECK(drawing->finite());
    BOOST_CHECK_MESSAGE(inside_cell(*drawing, lattice, cell), "cell " << cell.i << "," << cell.j);
    // Really skewed: much taller than an upright train of 16.5 pixels
    BOOST_CHECK(drawing->ymax() - drawing->ymin() > 50);
  }
  BOOST_CHECK_EQUAL(drawn, 8);
}

BOOST_AUTO_TEST_CASE(classes_are_counted_in_thousandths)
{
  // The place of a cell is chosen by comparing thousandths, and the class of the place must be
  // counted the same way. A limit with more decimals, say one converted from feet, would
  // otherwise leave a place without a class.
  WaveSettings settings;
  settings.classes = {3.0004, 4.0004};
  BOOST_CHECK_EQUAL(waveCrests(3.0, settings), 2);
  BOOST_CHECK_EQUAL(waveCrests(2.999, settings), 0);
  BOOST_CHECK_EQUAL(waveCrests(4.0, settings), 3);
}

BOOST_AUTO_TEST_CASE(class_limits_must_be_of_a_sensible_size)
{
  WaveSettings settings;
  settings.classes = {1e300};
  BOOST_CHECK_THROW(settings.validate(), Fmi::Exception);
  settings.classes = {-1e300, 3};
  BOOST_CHECK_THROW(settings.validate(), Fmi::Exception);
  settings.classes = {3, 1e11};
  BOOST_CHECK_NO_THROW(settings.validate());
}

BOOST_AUTO_TEST_CASE(train_next_to_missing_data_keeps_its_direction)
{
  // The waves travel left. The highest node of the cell has a node without data on its right,
  // as next to a coast: the train must still face left.
  Lattice lattice;
  lattice.spacing = 112;
  WaveSettings settings;
  const Cell cell{0, 0};
  NodeGrid grid(0, 0, 112, 112, 0);
  for (int iy = 0; iy < grid.height(); iy++)
    for (int ix = 0; ix < grid.width(); ix++)
      grid.set(ix, iy, 4.5, -1, 0);
  grid.set(80 / nodeStep, 56 / nodeStep, 5.0, -1, 0);
  grid.set(88 / nodeStep, 56 / nodeStep, std::nan(""), 0, 0);

  const auto place = grid.place(lattice, cell, 3);
  BOOST_REQUIRE(place);
  BOOST_CHECK_EQUAL(place->x, 80);
  BOOST_CHECK_EQUAL(place->y, 56);

  const auto drawing = waveDrawing(grid, lattice, cell, settings);
  BOOST_REQUIRE(drawing);
  // The lip of the first stroke ends behind the start of the stroke when the train faces left
  const auto& commands = drawing->commands(Pen::Outline);
  BOOST_CHECK(commands[1].p1.x < commands[0].p1.x);
  // and the train keeps off the missing node
  BOOST_CHECK(drawing->xmax() <= 80 + 1e-6);
}

BOOST_AUTO_TEST_CASE(wave_drawings_need_only_the_wanted_nodes)
{
  // An image reads the data of the nodes which its cells want and of no others. The drawing
  // of a cell must not notice: it has to be the one drawn when every node has data, whatever
  // the spacing and whichever image shows the cell.
  WaveSettings settings;
  settings.skew = 30;
  const auto set = [](NodeGrid& theGrid, int theIx, int theIy)
  {
    const long x = theGrid.x(theIx);
    const long y = theGrid.y(theIy);
    // No data in a band across the images, as along a coast
    const double height =
        (std::abs(x + y - 150) < 30 ? std::nan("")
                                    : 4.4 + 1.6 * std::sin(x / 70.0) + 1.2 * std::cos(y / 90.0));
    const double angle = 0.01 * x + 0.02 * y;
    theGrid.set(theIx, theIy, height, std::cos(angle), std::sin(angle));
  };

  for (const int spacing : {24, 30, 50, 56, 70, 75, 90, 112, 117, 200})
    for (const auto& pattern :
         {std::vector<std::string>{"x"}, std::vector<std::string>{"x.", ".x"}})
    {
      Lattice lattice;
      lattice.spacing = spacing;
      lattice.pattern = pattern;
      // The largest jitter with the lattice of every cell, none with the other
      lattice.jitter = (pattern.size() == 1 ? 0.25 : 0);

      NodeGrid all(-300 - 2 * spacing, -100 - 2 * spacing, 212 + 2 * spacing, 156 + 2 * spacing, 0);
      for (int iy = 0; iy < all.height(); iy++)
        for (int ix = 0; ix < all.width(); ix++)
          set(all, ix, iy);

      // Two adjoining images. Their common edge at -44 is not an edge of the cells of any of
      // the spacings, so both images show the cells along it.
      int cells_drawn = 0;
      int cells_differing = 0;
      int cells_shared = 0;
      std::vector<Cell> west;
      for (const long left : {-300L, -44L})
      {
        const auto cells = lattice.cells(left, -100, left + 256, 156);
        auto grid = NodeGrid::covering(lattice, cells, 0);
        const auto wanted = grid.wanted(lattice, cells, 0);
        for (int iy = 0; iy < grid.height(); iy++)
          for (int ix = 0; ix < grid.width(); ix++)
            if (wanted[static_cast<std::size_t>(iy) * grid.width() + ix] != 0)
              set(grid, ix, iy);

        for (const auto& cell : cells)
        {
          Ink expected(0, 0);
          Ink got(0, 0);
          drawWaves(expected, all, lattice, {cell}, settings);
          drawWaves(got, grid, lattice, {cell}, settings);
          if (!expected.empty())
            ++cells_drawn;
          if (got.svg() != expected.svg())
            ++cells_differing;
          for (const auto& other : west)
            if (other.i == cell.i && other.j == cell.j)
              ++cells_shared;
        }
        if (west.empty())
          west = cells;
      }
      const auto what = "spacing " + std::to_string(spacing) + ", pattern of " +
                        std::to_string(pattern.size()) + " rows";
      BOOST_CHECK_MESSAGE(cells_differing == 0, what << ": " << cells_differing << " cells differ");
      BOOST_CHECK_MESSAGE(cells_drawn > 0, what << ": nothing was drawn");
      BOOST_CHECK_MESSAGE(cells_shared > 0, what << ": the images share no cell");
    }
}

BOOST_AUTO_TEST_CASE(trains_of_a_high_sea_do_not_stand_in_rows)
{
  // On a wide high sea every cell has a train, each at the same spot of its cell. With the
  // jitter every train is moved by the offset of its cell, in the room which the train has in
  // the cell.
  Lattice plain;
  plain.spacing = 112;
  plain.pattern = {"x.", ".x"};
  Lattice jittered = plain;
  jittered.jitter = 0.25;
  WaveSettings settings;
  const auto cells = plain.cells(0, 0, 1120, 1120);
  BOOST_REQUIRE_EQUAL(cells.size(), 50U);

  // Two, three and four crests
  for (const double height : {3.5, 4.5, 6.0})
  {
    NodeGrid grid(0, 0, 1120, 1120, 0);
    fill(grid, [height](long, long) { return height; });
    int moved_sideways = 0;
    int moved_vertically = 0;
    for (const auto& cell : cells)
    {
      const auto at_place = waveDrawing(grid, plain, cell, settings);
      const auto drawing = waveDrawing(grid, jittered, cell, settings);
      BOOST_REQUIRE_MESSAGE(at_place && drawing, "cell " << cell.i << "," << cell.j);
      BOOST_CHECK_MESSAGE(inside_cell(*drawing, jittered, cell),
                          "cell " << cell.i << "," << cell.j << ", " << height << " m");
      // The same train moved by the offset of its cell
      BOOST_CHECK_EQUAL(drawing->subpaths(Pen::Outline), at_place->subpaths(Pen::Outline));
      const auto offset = jittered.offset(
          cell, at_place->xmin(), at_place->ymin(), at_place->xmax(), at_place->ymax());
      BOOST_CHECK_SMALL(drawing->xmin() - at_place->xmin() - offset.x, 1e-6);
      BOOST_CHECK_SMALL(drawing->xmax() - at_place->xmax() - offset.x, 1e-6);
      BOOST_CHECK_SMALL(drawing->ymin() - at_place->ymin() - offset.y, 1e-6);
      BOOST_CHECK_SMALL(drawing->ymax() - at_place->ymax() - offset.y, 1e-6);
      if (std::abs(offset.x) > 3)
        ++moved_sideways;
      if (std::abs(offset.y) > 3)
        ++moved_vertically;
    }
    // A train of four crests is as wide as its cell and can only move up and down
    BOOST_CHECK_MESSAGE(moved_vertically >= 35,
                        moved_vertically << " trains of " << height << " m move vertically");
    if (height < 5)
      BOOST_CHECK_MESSAGE(moved_sideways >= 30,
                          moved_sideways << " trains of " << height << " m move sideways");
  }
}

BOOST_AUTO_TEST_CASE(jitter_costs_no_train_and_no_crest)
{
  // Near a coast the moved train may not float. Then it stands where it stood without the
  // jitter: a cell that has a train keeps it, with all its crests, and on the water.
  Lattice plain;
  plain.spacing = 112;
  Lattice jittered = plain;
  jittered.jitter = 0.25;
  WaveSettings settings;
  for (long coast = 144; coast <= 328; coast += 8)
  {
    NodeGrid grid(0, 0, 448, 448, 0);
    fill(grid, [coast](long x, long) { return x <= coast ? 6.0 : std::nan(""); });
    for (const auto& cell : plain.cells(0, 0, 448, 448))
    {
      const auto before = waveDrawing(grid, plain, cell, settings);
      const auto after = waveDrawing(grid, jittered, cell, settings);
      if (!before)
        continue;
      const auto what = "cell " + std::to_string(cell.i) + "," + std::to_string(cell.j) +
                        ", coast at " + std::to_string(coast);
      BOOST_REQUIRE_MESSAGE(after, what);
      BOOST_CHECK_MESSAGE(after->subpaths(Pen::Outline) >= before->subpaths(Pen::Outline), what);
      BOOST_CHECK_MESSAGE(after->xmax() <= coast + 1e-6, what);
      BOOST_CHECK_MESSAGE(inside_cell(*after, jittered, cell), what);
    }
  }
}

BOOST_AUTO_TEST_SUITE_END()

// ----------------------------------------------------------------------
// Wind marks
// ----------------------------------------------------------------------

namespace
{
// A wind of one speed blowing in one direction on the screen
NodeGrid steady_wind(long theSize, double theSpeed, double theDx, double theDy)
{
  NodeGrid grid(0, 0, theSize, theSize, 32);
  for (int iy = 0; iy < grid.height(); iy++)
    for (int ix = 0; ix < grid.width(); ix++)
      grid.set(ix, iy, theSpeed, theDx, theDy);
  return grid;
}
}  // namespace

BOOST_AUTO_TEST_SUITE(wind)

BOOST_AUTO_TEST_CASE(classes_by_limits)
{
  WindSettings settings;
  BOOST_CHECK_EQUAL(windLines(10.7, settings), 0);
  BOOST_CHECK_EQUAL(windLines(10.8, settings), 1);
  BOOST_CHECK_EQUAL(windLines(13.9, settings), 2);
  BOOST_CHECK_EQUAL(windLines(17.2, settings), 3);
  BOOST_CHECK_EQUAL(windLines(20.8, settings), 4);
  BOOST_CHECK_EQUAL(windLines(40, settings), 4);
  BOOST_CHECK_EQUAL(windLines(std::nan(""), settings), 0);
  settings.classes = {5, 10};
  BOOST_CHECK_EQUAL(windLines(12, settings), 2);
}

BOOST_AUTO_TEST_CASE(settings_are_validated)
{
  WindSettings settings;
  BOOST_CHECK_NO_THROW(settings.validate());
  auto bad = settings;
  bad.classes = {};
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.classes = {1, 2, 3, 4, 5};
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.classes = {14, 11};
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  // The land settings count only when the land marks are wanted
  bad = settings;
  bad.landLimit = 12;
  BOOST_CHECK_NO_THROW(bad.validate());
  bad.land = true;
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.landLimit = 0;
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.landLimit = 3.4;
  BOOST_CHECK_NO_THROW(bad.validate());
  bad.landScale = 0.4;
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.landScale = 1.1;
  BOOST_CHECK_THROW(bad.validate(), Fmi::Exception);
  bad.landScale = 1;
  BOOST_CHECK_NO_THROW(bad.validate());
}

BOOST_AUTO_TEST_CASE(mark_has_one_curled_line_per_class)
{
  const auto grid = steady_wind(200, 15, 1, 0);
  const Place place{96, 96, 15};
  for (int lines = 1; lines <= 4; lines++)
  {
    Random random(lines, 0, 2);
    const auto mark = windMark(grid, place, {lines, 1, 1, true, true}, random);
    BOOST_REQUIRE(mark);
    BOOST_CHECK(mark->finite());
    BOOST_CHECK_EQUAL(mark->subpaths(Pen::Outline), static_cast<std::size_t>(lines));
    // the thin stroke on the back of the first line and the dash behind it
    BOOST_CHECK_EQUAL(mark->subpaths(Pen::Detail), 2U);
    BOOST_CHECK_EQUAL(mark->subpaths(Pen::Shade), 0U);

    Random again(lines, 0, 2);
    const auto plain = windMark(grid, place, {lines, 1, 1, false, true}, again);
    BOOST_REQUIRE(plain);
    BOOST_CHECK_EQUAL(plain->subpaths(Pen::Outline), static_cast<std::size_t>(lines));
    BOOST_CHECK_EQUAL(plain->subpaths(Pen::Detail), 1U);
  }
}

BOOST_AUTO_TEST_CASE(mark_is_short)
{
  const auto grid = steady_wind(200, 15, 1, 0);
  const Place place{96, 96, 15};
  for (int lines = 1; lines <= 4; lines++)
    for (long seed = 0; seed < 10; seed++)
    {
      Random random(seed, lines, 2);
      const auto mark = windMark(grid, place, {lines, 1, 1, true, true}, random);
      BOOST_REQUIRE(mark);
      const double along = mark->xmax() - mark->xmin();
      const double across = mark->ymax() - mark->ymin();
      BOOST_CHECK_MESSAGE(along <= 16.5 + 3.5 * lines + 12,
                          lines << " lines are " << along << " px long");
      BOOST_CHECK_MESSAGE(along >= 16.5 + 3.5 * lines - 2,
                          lines << " lines are " << along << " px long");
      BOOST_CHECK_MESSAGE(across <= 3.2 * lines + 12,
                          lines << " lines are " << across << " px wide");
      // The mark lies around its place
      BOOST_CHECK(mark->xmin() < place.x && mark->xmax() > place.x);
    }
}

BOOST_AUTO_TEST_CASE(mark_follows_the_wind)
{
  const Place place{96, 96, 15};
  const auto up = steady_wind(200, 15, 0, -1);
  Random a(1, 1, 2);
  auto mark = windMark(up, place, {2, 1, 1, true, true}, a);
  BOOST_REQUIRE(mark);
  BOOST_CHECK(mark->ymax() - mark->ymin() > mark->xmax() - mark->xmin() + 8);

  // The curl is at the end the wind blows to: the dash is behind the line
  const auto right = steady_wind(200, 15, 1, 0);
  Random b(1, 1, 2);
  mark = windMark(right, place, {1, 1, 1, true, true}, b);
  BOOST_REQUIRE(mark);
  const auto& dash = mark->commands(Pen::Detail);
  const auto& line = mark->commands(Pen::Outline);
  BOOST_CHECK(dash.back().p1.x < line.front().p1.x);
  const auto left = steady_wind(200, 15, -1, 0);
  Random c(1, 1, 2);
  mark = windMark(left, place, {1, 1, 1, true, true}, c);
  BOOST_REQUIRE(mark);
  BOOST_CHECK(mark->commands(Pen::Detail).back().p1.x > mark->commands(Pen::Outline).front().p1.x);
}

BOOST_AUTO_TEST_CASE(mark_keeps_its_lines_when_shortened)
{
  const auto grid = steady_wind(200, 25, 0.6, 0.8);
  const Place place{96, 96, 25};
  for (int lines = 1; lines <= 4; lines++)
  {
    Random random(3, lines, 2);
    const auto mark = windMark(grid, place, {lines, 1, 0.5, true, true}, random);
    BOOST_REQUIRE(mark);
    BOOST_CHECK(mark->finite());
    BOOST_CHECK_EQUAL(mark->subpaths(Pen::Outline), static_cast<std::size_t>(lines));
  }
}

BOOST_AUTO_TEST_CASE(no_mark_where_data_ends)
{
  // The wind is known up to x = 96 only
  NodeGrid grid(0, 0, 200, 200, 0);
  for (int iy = 0; iy < grid.height(); iy++)
    for (int ix = 0; ix < grid.width(); ix++)
      if (grid.x(ix) <= 96)
        grid.set(ix, iy, 15, 1, 0);
  Random a(1, 1, 2);
  BOOST_CHECK(!windMark(grid, Place{96, 96, 15}, {1, 1, 1, true, true}, a));
  // Half of the line downstream is missing
  Random b(1, 1, 2);
  BOOST_CHECK(!windMark(grid, Place{92, 96, 15}, {1, 1, 1, true, true}, b));
  // Far enough from the edge the mark is whole
  Random c(1, 1, 2);
  BOOST_CHECK(windMark(grid, Place{64, 96, 15}, {1, 1, 1, true, true}, c));
  // No data at all
  NodeGrid empty(0, 0, 200, 200, 0);
  Random d(1, 1, 2);
  BOOST_CHECK(!windMark(empty, Place{96, 96, 15}, {2, 1, 1, true, true}, d));
}

BOOST_AUTO_TEST_CASE(land_mark_is_small)
{
  const auto grid = steady_wind(200, 6, 1, 0);
  const Place place{96, 96, 6};
  for (long seed = 0; seed < 10; seed++)
  {
    Random random(seed, 9, 2);
    const auto mark = windMark(grid, place, {1, 0.75, 1, true, false}, random);
    BOOST_REQUIRE(mark);
    BOOST_CHECK_EQUAL(mark->subpaths(Pen::Outline), 1U);
    BOOST_CHECK_EQUAL(mark->subpaths(Pen::Detail), 1U);  // the dash
    const double length = mark->xmax() - mark->xmin();
    BOOST_CHECK_MESSAGE(length <= 24 && length >= 14, "the land mark is " << length << " px long");
    BOOST_CHECK(mark->ymax() - mark->ymin() <= 9);
  }
}

BOOST_AUTO_TEST_CASE(wind_drawings_respect_cells)
{
  Lattice lattice;
  lattice.spacing = 56;
  lattice.pattern = {"..xx", "..x.", "xx..", ".x.."};
  WindSettings settings;
  const auto cells = lattice.cells(0, 0, 448, 448);
  BOOST_REQUIRE_EQUAL(cells.size(), 24U);

  for (const double angle : {0.0, 40.0, 90.0, 135.0, 200.0, 290.0})
    for (const double speed : {11.0, 15.0, 18.0, 30.0})
    {
      const auto grid = steady_wind(448, speed, std::cos(degrees(angle)), std::sin(degrees(angle)));
      for (const auto& cell : cells)
      {
        const auto drawing = windDrawing(grid, lattice, cell, settings);
        BOOST_REQUIRE_MESSAGE(drawing, "cell " << cell.i << "," << cell.j << " angle " << angle);
        BOOST_CHECK(drawing->finite());
        BOOST_CHECK_MESSAGE(
            inside_cell(*drawing, lattice, cell),
            "cell " << cell.i << "," << cell.j << " angle " << angle << " speed " << speed);
        BOOST_CHECK_EQUAL(drawing->subpaths(Pen::Outline),
                          static_cast<std::size_t>(windLines(speed, settings)));
      }
    }

  // A light wind draws nothing
  const auto calm = steady_wind(448, 5, 1, 0);
  Ink ink(0, 0);
  drawWind(ink, calm, lattice, cells, settings);
  BOOST_CHECK(ink.empty());
  drawWind(ink, steady_wind(448, 15, 1, 0), lattice, cells, settings);
  BOOST_CHECK(!ink.empty());
}

BOOST_AUTO_TEST_CASE(scaled_mark_keeps_its_parts)
{
  const auto grid = steady_wind(200, 25, 1, 0);
  const Place place{96, 96, 25};
  Random a(2, 2, 2);
  Random b(2, 2, 2);
  const auto whole = windMark(grid, place, {4, 1, 1, true, true}, a);
  const auto half = windMark(grid, place, {4, 0.5, 1, true, true}, b);
  BOOST_REQUIRE(whole && half);
  BOOST_CHECK_EQUAL(half->subpaths(Pen::Outline), 4U);
  BOOST_CHECK_EQUAL(half->subpaths(Pen::Detail), 2U);
  const double ratio = (half->xmax() - half->xmin()) / (whole->xmax() - whole->xmin());
  BOOST_CHECK_MESSAGE(ratio > 0.4 && ratio < 0.65, "ratio " << ratio);
}

BOOST_AUTO_TEST_CASE(wind_drawings_fit_small_cells)
{
  // The marks are shortened, then drawn without the dash and at last smaller to fit a cell
  Lattice lattice;
  lattice.spacing = 40;
  WindSettings settings;
  const auto grid = steady_wind(160, 30, 0.8, 0.6);
  int drawn = 0;
  for (const auto& cell : lattice.cells(0, 0, 160, 160))
  {
    const auto drawing = windDrawing(grid, lattice, cell, settings);
    if (!drawing)
      continue;
    ++drawn;
    BOOST_CHECK(inside_cell(*drawing, lattice, cell));
    BOOST_CHECK_EQUAL(drawing->subpaths(Pen::Outline), 4U);
  }
  BOOST_CHECK_EQUAL(drawn, 16);

  // In the smallest cells a mark is left out rather than drawn too small to be read
  lattice.spacing = 24;
  for (const auto& cell : lattice.cells(0, 0, 160, 160))
  {
    const auto drawing = windDrawing(grid, lattice, cell, settings);
    if (drawing)
      BOOST_CHECK(inside_cell(*drawing, lattice, cell));
  }
}

BOOST_AUTO_TEST_CASE(wind_drawings_mark_the_land)
{
  Lattice lattice;
  lattice.spacing = 56;
  lattice.pattern = {"..xx", "..x.", "xx..", ".x.."};
  const auto cells = lattice.cells(0, 0, 448, 448);

  // A moderate wind everywhere, land on the left half
  auto grid = steady_wind(448, 6, 0.6, -0.8);
  for (int iy = 0; iy < grid.height(); iy++)
    for (int ix = 0; ix < grid.width(); ix++)
      grid.setLand(ix, iy, grid.x(ix) <= 224);

  WindSettings settings;
  for (const auto& cell : cells)
    BOOST_CHECK(!windDrawing(grid, lattice, cell, settings));

  settings.land = true;
  int drawn = 0;
  for (const auto& cell : cells)
  {
    const auto drawing = windDrawing(grid, lattice, cell, settings);
    // The middle of cell 3 is still on land, the middle of cell 4 is at sea
    BOOST_CHECK_EQUAL(static_cast<bool>(drawing), cell.i <= 3);
    if (!drawing)
      continue;
    ++drawn;
    BOOST_CHECK(inside_cell(*drawing, lattice, cell));
    BOOST_CHECK_EQUAL(drawing->subpaths(Pen::Outline), 1U);
    BOOST_CHECK_EQUAL(drawing->subpaths(Pen::Detail), 1U);
    BOOST_CHECK(std::hypot(drawing->xmax() - drawing->xmin(), drawing->ymax() - drawing->ymin()) <=
                26);
  }
  BOOST_CHECK_EQUAL(drawn, 12);

  // Winds below the land limit draw nothing on land either
  auto light = steady_wind(448, 3, 1, 0);
  for (int iy = 0; iy < light.height(); iy++)
    for (int ix = 0; ix < light.width(); ix++)
      light.setLand(ix, iy, true);
  for (const auto& cell : cells)
    BOOST_CHECK(!windDrawing(light, lattice, cell, settings));

  // A strong wind on land gets the full mark of its class
  auto gale = steady_wind(448, 15, 1, 0);
  for (int iy = 0; iy < gale.height(); iy++)
    for (int ix = 0; ix < gale.width(); ix++)
      gale.setLand(ix, iy, true);
  const auto full = windDrawing(gale, lattice, cells.front(), settings);
  BOOST_REQUIRE(full);
  BOOST_CHECK_EQUAL(full->subpaths(Pen::Outline), 2U);
  BOOST_CHECK_EQUAL(full->subpaths(Pen::Detail), 2U);
}

BOOST_AUTO_TEST_CASE(wind_drawings_are_tile_independent)
{
  Lattice lattice;
  lattice.spacing = 56;
  lattice.pattern = {"..xx", "..x.", "xx..", ".x.."};
  WindSettings settings;
  settings.land = true;
  // A wind that turns and grows over the map, land in the lower part
  const auto fill_wind = [](NodeGrid& theGrid)
  {
    for (int iy = 0; iy < theGrid.height(); iy++)
      for (int ix = 0; ix < theGrid.width(); ix++)
      {
        const double x = static_cast<double>(theGrid.x(ix));
        const double y = static_cast<double>(theGrid.y(iy));
        const double angle = 0.011 * x - 0.007 * y;
        theGrid.set(ix, iy, 6 + 0.03 * x, std::cos(angle), std::sin(angle));
        theGrid.setLand(ix, iy, y > 150);
      }
  };
  // One image shows many cells, the others just one cell each
  NodeGrid wide(-112, -112, 560, 560, 32);
  fill_wind(wide);
  int drawn = 0;
  for (const auto& cell : lattice.cells(0, 0, 448, 448))
  {
    NodeGrid narrow(cell.i * 56, cell.j * 56, (cell.i + 1) * 56, (cell.j + 1) * 56, 32);
    fill_wind(narrow);
    Ink one(0, 0);
    Ink two(cell.i * 56 - 7, cell.j * 56 + 300);
    drawWind(one, wide, lattice, {cell}, settings);
    drawWind(two, narrow, lattice, {cell}, settings);
    const auto a = path_numbers(one.svg());
    const auto b = path_numbers(two.svg());
    BOOST_REQUIRE_EQUAL(a.size(), b.size());
    if (!a.empty())
      ++drawn;
    for (std::size_t k = 0; k < a.size(); k += 2)
    {
      BOOST_CHECK_SMALL(a[k] - b[k] - (cell.i * 56 - 7), 1e-9);
      BOOST_CHECK_SMALL(a[k + 1] - b[k + 1] - (cell.j * 56 + 300), 1e-9);
    }
  }
  BOOST_CHECK(drawn >= 12);
}

BOOST_AUTO_TEST_CASE(marks_in_a_whirl_stay_whole)
{
  // The wind turns sharply around a point: the marks must stay finite and in their cells
  Lattice lattice;
  lattice.spacing = 56;
  WindSettings settings;
  NodeGrid grid(0, 0, 224, 224, 32);
  for (int iy = 0; iy < grid.height(); iy++)
    for (int ix = 0; ix < grid.width(); ix++)
    {
      const double dx = static_cast<double>(grid.x(ix)) - 110;
      const double dy = static_cast<double>(grid.y(iy)) - 115;
      const double r = std::hypot(dx, dy);
      grid.set(ix, iy, 22, r > 0 ? -dy / r : 0, r > 0 ? dx / r : 0);
    }
  for (const auto& cell : lattice.cells(0, 0, 224, 224))
  {
    const auto drawing = windDrawing(grid, lattice, cell, settings);
    if (!drawing)
      continue;
    BOOST_CHECK(drawing->finite());
    BOOST_CHECK(inside_cell(*drawing, lattice, cell));
  }
}

BOOST_AUTO_TEST_CASE(classes_are_counted_in_thousandths)
{
  // As for the waves: a place chosen in thousandths must get its class in thousandths, or a
  // limit with more decimals, say one converted from knots, makes a sea mark a land mark
  WindSettings settings;
  settings.classes = {10.8004, 13.9};
  BOOST_CHECK_EQUAL(windLines(10.8, settings), 1);
  BOOST_CHECK_EQUAL(windLines(10.799, settings), 0);
  BOOST_CHECK_EQUAL(windLines(13.9, settings), 2);
}

BOOST_AUTO_TEST_CASE(class_limits_must_be_of_a_sensible_size)
{
  WindSettings settings;
  settings.classes = {1e300};
  BOOST_CHECK_THROW(settings.validate(), Fmi::Exception);
  settings.classes = {10.8, 1e11};
  BOOST_CHECK_NO_THROW(settings.validate());
}

BOOST_AUTO_TEST_CASE(wind_drawings_need_only_the_wanted_nodes)
{
  // As for the waves: the mark of a cell is the same whether every node has data or only the
  // nodes which the cells of an image want, widened by the reach of the marks
  const int reach = 32;
  WindSettings settings;
  settings.land = true;
  const auto set = [](NodeGrid& theGrid, int theIx, int theIy)
  {
    const long x = theGrid.x(theIx);
    const long y = theGrid.y(theIy);
    // No data in one corner, as beyond the edge of a model area
    const double speed =
        (x + y > 330 ? std::nan("") : 13 + 8 * std::sin(x / 60.0) + 5 * std::cos(y / 80.0));
    const double angle = 0.012 * x - 0.008 * y;
    theGrid.set(theIx, theIy, speed, std::cos(angle), std::sin(angle));
    theGrid.setLand(theIx, theIy, std::sin(x / 45.0 + y / 65.0) > 0.3);
  };

  for (const int spacing : {24, 30, 50, 56, 70, 75, 90, 112, 117, 200})
    for (const auto& pattern :
         {std::vector<std::string>{"x"}, std::vector<std::string>{"..xx", "..x.", "xx..", ".x.."}})
    {
      Lattice lattice;
      lattice.spacing = spacing;
      lattice.pattern = pattern;
      // The largest jitter with the lattice of every cell, none with the other
      lattice.jitter = (pattern.size() == 1 ? 0.25 : 0);

      NodeGrid all(
          -300 - 2 * spacing, -100 - 2 * spacing, 212 + 2 * spacing, 156 + 2 * spacing, reach);
      for (int iy = 0; iy < all.height(); iy++)
        for (int ix = 0; ix < all.width(); ix++)
          set(all, ix, iy);

      int cells_drawn = 0;
      int cells_differing = 0;
      for (const long left : {-300L, -44L})
      {
        const auto cells = lattice.cells(left, -100, left + 256, 156);
        auto grid = NodeGrid::covering(lattice, cells, reach);
        const auto wanted = grid.wanted(lattice, cells, reach);
        for (int iy = 0; iy < grid.height(); iy++)
          for (int ix = 0; ix < grid.width(); ix++)
            if (wanted[static_cast<std::size_t>(iy) * grid.width() + ix] != 0)
              set(grid, ix, iy);

        for (const auto& cell : cells)
        {
          Ink expected(0, 0);
          Ink got(0, 0);
          drawWind(expected, all, lattice, {cell}, settings);
          drawWind(got, grid, lattice, {cell}, settings);
          if (!expected.empty())
            ++cells_drawn;
          if (got.svg() != expected.svg())
            ++cells_differing;
        }
      }
      const auto what = "spacing " + std::to_string(spacing) + ", pattern of " +
                        std::to_string(pattern.size()) + " rows";
      BOOST_CHECK_MESSAGE(cells_differing == 0, what << ": " << cells_differing << " cells differ");
      BOOST_CHECK_MESSAGE(cells_drawn > 0, what << ": nothing was drawn");
    }
}

BOOST_AUTO_TEST_CASE(marks_of_a_wide_gale_do_not_stand_in_rows)
{
  // In a steady gale the place of every cell is at the same spot of the cell, and so are the
  // marks. With the jitter every mark is moved by the offset of its cell, in the room which
  // the mark has in the cell.
  Lattice plain;
  plain.spacing = 56;
  plain.pattern = {"..xx", "..x.", "xx..", ".x.."};
  Lattice jittered = plain;
  jittered.jitter = 0.25;
  WindSettings settings;
  const auto cells = plain.cells(0, 0, 896, 896);
  BOOST_REQUIRE_EQUAL(cells.size(), 96U);

  // One, three and four lines
  for (const double speed : {12.0, 19.0, 30.0})
    for (const double angle : {20.0, 250.0})
    {
      const auto grid = steady_wind(896, speed, std::cos(degrees(angle)), std::sin(degrees(angle)));
      int moved_sideways = 0;
      int moved_vertically = 0;
      for (const auto& cell : cells)
      {
        const auto at_place = windDrawing(grid, plain, cell, settings);
        const auto drawing = windDrawing(grid, jittered, cell, settings);
        const auto what = "cell " + std::to_string(cell.i) + "," + std::to_string(cell.j) + ", " +
                          std::to_string(speed) + " m/s, " + std::to_string(angle) + " degrees";
        BOOST_REQUIRE_MESSAGE(at_place && drawing, what);
        BOOST_CHECK_MESSAGE(inside_cell(*drawing, jittered, cell), what);
        // The wind is the same everywhere, so the mark is the same one moved by the offset of
        // its cell
        BOOST_CHECK_EQUAL(drawing->subpaths(Pen::Outline), at_place->subpaths(Pen::Outline));
        const auto offset = jittered.offset(
            cell, at_place->xmin(), at_place->ymin(), at_place->xmax(), at_place->ymax());
        BOOST_CHECK_SMALL(drawing->xmin() - at_place->xmin() - offset.x, 1e-6);
        BOOST_CHECK_SMALL(drawing->xmax() - at_place->xmax() - offset.x, 1e-6);
        BOOST_CHECK_SMALL(drawing->ymin() - at_place->ymin() - offset.y, 1e-6);
        BOOST_CHECK_SMALL(drawing->ymax() - at_place->ymax() - offset.y, 1e-6);
        if (std::abs(offset.x) > 2)
          ++moved_sideways;
        if (std::abs(offset.y) > 2)
          ++moved_vertically;
      }
      // Most marks are moved, also those that stand against an edge of their cell
      const auto what = std::to_string(speed) + " m/s, " + std::to_string(angle) + " degrees";
      BOOST_CHECK_MESSAGE(moved_sideways >= 60, moved_sideways << " marks move sideways, " << what);
      BOOST_CHECK_MESSAGE(moved_vertically >= 60,
                          moved_vertically << " marks move vertically, " << what);
    }
}

BOOST_AUTO_TEST_CASE(jitter_costs_no_mark)
{
  // Where the wind is not known around the moved mark, the mark stands where it stood without
  // the jitter: a cell that has a mark keeps it, with all its lines
  Lattice plain;
  plain.spacing = 56;
  Lattice jittered = plain;
  jittered.jitter = 0.25;
  WindSettings settings;
  settings.land = true;
  for (const long edge : {200L, 230L, 260L, 300L, 340L})
  {
    // No data beyond a slanted edge, as outside the area of a model
    NodeGrid grid(0, 0, 448, 448, 32);
    for (int iy = 0; iy < grid.height(); iy++)
      for (int ix = 0; ix < grid.width(); ix++)
      {
        const long x = grid.x(ix);
        const long y = grid.y(iy);
        const double speed = (x + y / 3 > edge ? std::nan("") : 9 + 0.03 * x + 0.02 * y);
        const double angle = 0.01 * x - 0.007 * y;
        grid.set(ix, iy, speed, std::cos(angle), std::sin(angle));
        grid.setLand(ix, iy, y < 150);
      }
    int kept = 0;
    for (const auto& cell : plain.cells(0, 0, 448, 448))
    {
      const auto before = windDrawing(grid, plain, cell, settings);
      const auto after = windDrawing(grid, jittered, cell, settings);
      if (!before)
        continue;
      ++kept;
      const auto what = "cell " + std::to_string(cell.i) + "," + std::to_string(cell.j) +
                        ", edge at " + std::to_string(edge);
      BOOST_REQUIRE_MESSAGE(after, what);
      BOOST_CHECK_MESSAGE(after->finite(), what);
      BOOST_CHECK_MESSAGE(inside_cell(*after, jittered, cell), what);
      BOOST_CHECK_EQUAL(after->subpaths(Pen::Outline), before->subpaths(Pen::Outline));
    }
    BOOST_CHECK_MESSAGE(kept >= 8, kept << " marks with the edge at " << edge);
  }
}

BOOST_AUTO_TEST_SUITE_END()
