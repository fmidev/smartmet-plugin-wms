// ======================================================================
// Unit tests for the press table layer model (geometry, stripes, classes).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressTableTest
#include <boost/test/unit_test.hpp>

#include "press/TableModel.h"

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
TableGeometry makeGeometry(bool transpose)
{
  TableGeometry g;
  g.x = 10;
  g.y = 5;
  g.row_height = 20;
  g.column_width = 30;
  g.header_column_width = 100;
  g.header_row_height = 16;
  g.transpose = transpose;
  return g;
}

void checkRect(const CellRect& r, double x, double y, double w, double h)
{
  BOOST_CHECK_CLOSE(r.x, x, 1e-9);
  BOOST_CHECK_CLOSE(r.y, y, 1e-9);
  BOOST_CHECK_CLOSE(r.width, w, 1e-9);
  BOOST_CHECK_CLOSE(r.height, h, 1e-9);
}
}  // namespace

BOOST_AUTO_TEST_CASE(table_geometry)
{
  const auto g = makeGeometry(false);
  checkRect(g.cell(0, 0), 110, 21, 30, 20);
  checkRect(g.cell(2, 1), 140, 61, 30, 20);
  checkRect(g.rowHeader(2), 10, 61, 100, 20);
  checkRect(g.columnHeader(1), 140, 5, 30, 16);
}

BOOST_AUTO_TEST_CASE(table_geometry_transposed)
{
  const auto g = makeGeometry(true);
  // Rows are times and columns locations: location 1, time 2 is row 2, column 1
  checkRect(g.cell(1, 2), 140, 61, 30, 20);
  checkRect(g.cell(0, 0), 110, 21, 30, 20);
  // Header rectangles stay positional
  checkRect(g.rowHeader(2), 10, 61, 100, 20);
  checkRect(g.columnHeader(1), 140, 5, 30, 16);
}

BOOST_AUTO_TEST_CASE(table_stripes)
{
  BOOST_CHECK(isStriped(0, 2, 0));
  BOOST_CHECK(!isStriped(1, 2, 0));
  BOOST_CHECK(isStriped(2, 2, 0));
  BOOST_CHECK(!isStriped(0, 2, 1));
  BOOST_CHECK(isStriped(1, 2, 1));
  BOOST_CHECK(isStriped(3, 2, 1));
  BOOST_CHECK(!isStriped(0, 0, 0));  // disabled
}

BOOST_AUTO_TEST_CASE(table_cell_classes)
{
  std::vector<ClassRule> rules(2);
  rules[0].negative = true;
  rules[0].css_class = "cold";
  rules[1].lolimit = 20;
  rules[1].css_class = "hot";

  BOOST_CHECK_EQUAL(cellClass(rules, -3, true).value_or("none"), "cold");
  BOOST_CHECK_EQUAL(cellClass(rules, -0.2, false).value_or("none"), "none");  // prints "0"
  BOOST_CHECK_EQUAL(cellClass(rules, 15, false).value_or("none"), "none");
  BOOST_CHECK_EQUAL(cellClass(rules, 20, false).value_or("none"), "hot");
  BOOST_CHECK_EQUAL(cellClass(rules, 25, false).value_or("none"), "hot");

  // Range with both limits: lolimit <= v < hilimit; first match wins
  std::vector<ClassRule> range(2);
  range[0].lolimit = 0;
  range[0].hilimit = 10;
  range[0].css_class = "a";
  range[1].lolimit = 5;
  range[1].css_class = "b";
  BOOST_CHECK_EQUAL(cellClass(range, 0, false).value_or("none"), "a");
  BOOST_CHECK_EQUAL(cellClass(range, 7, false).value_or("none"), "a");
  BOOST_CHECK_EQUAL(cellClass(range, 10, false).value_or("none"), "b");
  BOOST_CHECK_EQUAL(cellClass(range, -1, false).value_or("none"), "none");

  // negative=false matches values printed without a minus sign
  std::vector<ClassRule> warm(1);
  warm[0].negative = false;
  warm[0].css_class = "warm";
  BOOST_CHECK_EQUAL(cellClass(warm, -0.2, false).value_or("none"), "warm");
  BOOST_CHECK_EQUAL(cellClass(warm, -3, true).value_or("none"), "none");
}
