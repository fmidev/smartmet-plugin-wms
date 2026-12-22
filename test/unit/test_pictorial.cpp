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
#include <macgyver/Exception.h>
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

BOOST_AUTO_TEST_SUITE_END()
