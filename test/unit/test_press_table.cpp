// ======================================================================
// Unit tests for the press table layer model (geometry, stripes, classes).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressTableTest
#include <boost/test/unit_test.hpp>

#include "press/TableModel.h"
#include <macgyver/Exception.h>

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

namespace
{
TableLocation makeLocation(double lon, double lat, const char* tz)
{
  TableLocation loc;
  loc.name = "x";
  loc.longitude = lon;
  loc.latitude = lat;
  if (tz)
    loc.tz = tz;
  return loc;
}

Fmi::DateTime utc(int y, int m, int d, int h)
{
  return Fmi::DateTime(Fmi::Date(y, m, d), Fmi::Hours(h));
}
}  // namespace

BOOST_AUTO_TEST_CASE(table_cell_time_local_rules)
{
  const auto day = utc(2026, 11, 22, 0);
  const auto tokyo = makeLocation(139.7, 35.7, "Asia/Tokyo");
  const auto newyork = makeLocation(-74.0, 40.7, "America/New_York");
  const std::string helsinki = "Europe/Helsinki";

  BOOST_CHECK_EQUAL(cellTime(day, 0, 15, tokyo, LocalTimeMode::Station, helsinki),
                    utc(2026, 11, 22, 6));
  BOOST_CHECK_EQUAL(cellTime(day, 0, 15, newyork, LocalTimeMode::Station, helsinki),
                    utc(2026, 11, 22, 20));
  BOOST_CHECK_EQUAL(cellTime(day, 0, 15, tokyo, LocalTimeMode::Legacy, helsinki),
                    utc(2026, 11, 22, 6));
  BOOST_CHECK_EQUAL(cellTime(day, 0, 15, newyork, LocalTimeMode::Legacy, helsinki),
                    utc(2026, 11, 22, 20));
  BOOST_CHECK_EQUAL(cellTime(day, 0, 15, tokyo, LocalTimeMode::Product, helsinki),
                    utc(2026, 11, 22, 13));
  BOOST_CHECK_EQUAL(cellTime(day, 0, 15, tokyo, LocalTimeMode::Utc, helsinki),
                    utc(2026, 11, 22, 15));

  // Day offsets
  BOOST_CHECK_EQUAL(cellTime(day, 2, 15, tokyo, LocalTimeMode::Station, helsinki),
                    utc(2026, 11, 24, 6));
  BOOST_CHECK_EQUAL(cellTime(day, -1, 15, tokyo, LocalTimeMode::Utc, helsinki),
                    utc(2026, 11, 21, 15));

  // Station mode needs a time zone
  BOOST_CHECK_THROW(
      cellTime(day, 0, 15, makeLocation(25, 60, nullptr), LocalTimeMode::Station, helsinki),
      Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(table_cell_time_dst)
{
  const auto hki = makeLocation(24.94, 60.17, "Europe/Helsinki");
  const std::string helsinki = "Europe/Helsinki";

  // Spring forward: 03:00 local does not exist, the instant one hour later is used
  BOOST_CHECK_EQUAL(cellTime(utc(2026, 3, 29, 0), 0, 3, hki, LocalTimeMode::Station, helsinki),
                    utc(2026, 3, 29, 1));
  BOOST_CHECK_EQUAL(cellTime(utc(2026, 3, 29, 0), 0, 3, hki, LocalTimeMode::Product, helsinki),
                    utc(2026, 3, 29, 1));

  // Summer time: Helsinki is UTC+3
  BOOST_CHECK_EQUAL(cellTime(utc(2026, 7, 1, 0), 0, 15, hki, LocalTimeMode::Station, helsinki),
                    utc(2026, 7, 1, 12));

  // Legacy: DST taken from Europe/Helsinki at the product day, lon 24.94 -> 2 + 1
  BOOST_CHECK_EQUAL(cellTime(utc(2026, 7, 1, 0), 0, 15, hki, LocalTimeMode::Legacy, helsinki),
                    utc(2026, 7, 1, 12));
  BOOST_CHECK_EQUAL(cellTime(utc(2026, 11, 22, 0), 0, 15, hki, LocalTimeMode::Legacy, helsinki),
                    utc(2026, 11, 22, 13));
}

BOOST_AUTO_TEST_CASE(table_aggregate_window_adjust)
{
  const TimeRange range{utc(2026, 11, 22, 6), utc(2026, 11, 22, 17)};

  auto r = adjustWindow(range, false, std::nullopt);
  BOOST_CHECK_EQUAL(r.start, range.start);
  BOOST_CHECK_EQUAL(r.end, range.end);

  // Backup day shifts the window back by one day
  r = adjustWindow(range, true, std::nullopt);
  BOOST_CHECK_EQUAL(r.start, utc(2026, 11, 21, 6));
  BOOST_CHECK_EQUAL(r.end, utc(2026, 11, 21, 17));

  // Years set the year of the first and last time, after the backup day shift
  r = adjustWindow(range, true, std::make_pair(1961, 1990));
  BOOST_CHECK_EQUAL(r.start, utc(1961, 11, 21, 6));
  BOOST_CHECK_EQUAL(r.end, utc(1990, 11, 21, 17));

  // February 29th in a non-leap year becomes February 28th
  const TimeRange leap{utc(2028, 2, 29, 6), utc(2028, 2, 29, 17)};
  r = adjustWindow(leap, false, std::make_pair(1961, 1964));
  BOOST_CHECK_EQUAL(r.start, utc(1961, 2, 28, 6));
  BOOST_CHECK_EQUAL(r.end, utc(1964, 2, 29, 17));
}

BOOST_AUTO_TEST_CASE(table_join_classes)
{
  BOOST_CHECK_EQUAL(joinClasses("", std::nullopt), "");
  BOOST_CHECK_EQUAL(joinClasses("base", std::nullopt), "base");
  BOOST_CHECK_EQUAL(joinClasses("", std::string("cold")), "cold");
  BOOST_CHECK_EQUAL(joinClasses("base", std::string("cold")), "base cold");
  BOOST_CHECK_EQUAL(joinClasses("base", std::string("")), "base");
}
