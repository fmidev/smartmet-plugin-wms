// ======================================================================
// Unit tests for the press table layer model (geometry, stripes, classes).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressTableTest
#include <boost/test/unit_test.hpp>

#include "press/TableModel.h"
#include <macgyver/Astronomy.h>
#include <macgyver/Exception.h>
#include <macgyver/TimeParser.h>
#include <limits>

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

BOOST_AUTO_TEST_CASE(table_aggregate_window_years_new_year)
{
  // A local day crossing New Year keeps its length: the years are relative to the year of the
  // window midpoint
  const TimeRange range{utc(2025, 12, 31, 22), utc(2026, 1, 1, 21)};

  auto r = adjustWindow(range, false, std::make_pair(1991, 1991));
  BOOST_CHECK_EQUAL(r.start, utc(1990, 12, 31, 22));
  BOOST_CHECK_EQUAL(r.end, utc(1991, 1, 1, 21));

  r = adjustWindow(range, false, std::make_pair(1961, 1990));
  BOOST_CHECK_EQUAL(r.start, utc(1960, 12, 31, 22));
  BOOST_CHECK_EQUAL(r.end, utc(1990, 1, 1, 21));

  // December 31st local day with hours [8,31] in Helsinki (UTC+2): 06Z to 05Z next day
  const TimeRange dec31{utc(2026, 12, 31, 6), utc(2027, 1, 1, 5)};
  r = adjustWindow(dec31, false, std::make_pair(1991, 1991));
  BOOST_CHECK_EQUAL(r.start, utc(1991, 12, 31, 6));
  BOOST_CHECK_EQUAL(r.end, utc(1992, 1, 1, 5));

  r = adjustWindow(dec31, false, std::make_pair(1961, 1990));
  BOOST_CHECK_EQUAL(r.start, utc(1961, 12, 31, 6));
  BOOST_CHECK_EQUAL(r.end, utc(1991, 1, 1, 5));

  // The backup day is applied first: 1.1. local day becomes 31.12.
  const TimeRange jan1{utc(2026, 12, 31, 22), utc(2027, 1, 1, 21)};
  r = adjustWindow(jan1, true, std::make_pair(1991, 1991));
  BOOST_CHECK_EQUAL(r.start, utc(1991, 12, 30, 22));
  BOOST_CHECK_EQUAL(r.end, utc(1991, 12, 31, 21));

  // Years in the wrong order would give an empty window: an error, never a silent 0
  BOOST_CHECK_THROW(adjustWindow(range, false, std::make_pair(1991, 1961)), std::exception);
}

BOOST_AUTO_TEST_CASE(table_aggregate_window_years_leap_day)
{
  // Helsinki 28.2.2028 hours [8,31]: 06Z to 05Z next day (29.2.)
  const TimeRange feb28{utc(2028, 2, 28, 6), utc(2028, 2, 29, 5)};
  auto r = adjustWindow(feb28, false, std::make_pair(1991, 1991));
  BOOST_CHECK_EQUAL(r.start, utc(1991, 2, 28, 6));
  BOOST_CHECK_EQUAL(r.end, utc(1991, 3, 1, 5));

  // The local day 29.2.2028 [0,24] becomes the local day 28.2.1991
  const TimeRange feb29{utc(2028, 2, 28, 22), utc(2028, 2, 29, 22)};
  r = adjustWindow(feb29, false, std::make_pair(1991, 1991));
  BOOST_CHECK_EQUAL(r.start, utc(1991, 2, 27, 22));
  BOOST_CHECK_EQUAL(r.end, utc(1991, 2, 28, 22));
}

BOOST_AUTO_TEST_CASE(table_rotate_angle)
{
  BOOST_CHECK(!rotateAngle(kFloatMissing, 0));
  BOOST_CHECK(!rotateAngle(std::numeric_limits<float>::quiet_NaN(), 0));
  BOOST_REQUIRE(rotateAngle(0, 0));
  BOOST_CHECK_EQUAL(*rotateAngle(0, 0), 0.0);
  BOOST_CHECK_EQUAL(*rotateAngle(90, 180), 270.0);
  BOOST_CHECK_EQUAL(*rotateAngle(350, 20), 370.0);
}

BOOST_AUTO_TEST_CASE(table_solar_elevation)
{
  // The qdpress sun elevation agrees with the macgyver astronomy to a fraction of a degree
  const std::vector<std::pair<double, double>> points = {
      {24.94, 60.17}, {25.47, 65.01}, {27.0, 69.9}, {-3.7, 40.4}, {139.7, 35.7}};
  const std::vector<std::string> times = {
      "200808050000", "200808051200", "200812210900", "200803200600", "200806211800"};
  for (const auto& p : points)
    for (const auto& t : times)
    {
      const auto utc = Fmi::TimeParser::parse(t);
      const auto expected = Fmi::Astronomy::solar_position(utc, p.first, p.second).elevation;
      BOOST_CHECK_SMALL(solarElevation(p.first, p.second, utc) - expected, 0.5);
    }

  // Noon in Helsinki in August is day, midnight night (multisymbol night limit -0.83)
  BOOST_CHECK_GT(solarElevation(24.94, 60.17, Fmi::TimeParser::parse("200808051000")), 40);
  BOOST_CHECK_LT(solarElevation(24.94, 60.17, Fmi::TimeParser::parse("200808052200")), -0.83);
}

BOOST_AUTO_TEST_CASE(table_join_classes)
{
  BOOST_CHECK_EQUAL(joinClasses("", std::nullopt), "");
  BOOST_CHECK_EQUAL(joinClasses("base", std::nullopt), "base");
  BOOST_CHECK_EQUAL(joinClasses("", std::string("cold")), "cold");
  BOOST_CHECK_EQUAL(joinClasses("base", std::string("cold")), "base cold");
  BOOST_CHECK_EQUAL(joinClasses("base", std::string("")), "base");
}

namespace
{
TextRule textRule(const std::string& theText,
                  std::optional<double> theLo,
                  std::optional<double> theHi)
{
  TextRule r;
  r.lolimit = theLo;
  r.hilimit = theHi;
  r.text["default"] = theText;
  return r;
}
}  // namespace

BOOST_AUTO_TEST_CASE(text_rule_first_match)
{
  std::vector<TextRule> rules;
  rules.push_back(textRule("a", 0, 10));
  rules.push_back(textRule("b", 5, 20));
  rules.push_back(textRule("c", {}, {}));  // catch-all
  TextRule exact;
  exact.value = 30;
  exact.text["fi"] = "kolmekymmentä";
  rules.push_back(exact);

  BOOST_CHECK_EQUAL(*matchText(3, rules, {}), 0u);
  BOOST_CHECK_EQUAL(*matchText(7, rules, {}), 0u);   // first wins
  BOOST_CHECK_EQUAL(*matchText(10, rules, {}), 1u);  // hilimit exclusive
  BOOST_CHECK_EQUAL(*matchText(20, rules, {}), 2u);
  BOOST_CHECK_EQUAL(*matchText(-5, rules, {}), 2u);

  rules.pop_back();
  rules.pop_back();
  BOOST_CHECK(!matchText(20, rules, {}));  // no match
  BOOST_CHECK(!matchText(-1, rules, {}));

  BOOST_CHECK_EQUAL(ruleText(exact, "sv", "fi"), "kolmekymmentä");
  BOOST_CHECK_EQUAL(ruleText(rules[0], "sv", "fi"), "a");
  BOOST_CHECK_THROW(ruleText(exact, "sv", "en"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(text_rule_circular)
{
  std::vector<TextRule> rules;
  rules.push_back(textRule("N", 337.5, 22.5));
  rules.push_back(textRule("NE", 22.5, 67.5));
  rules.push_back(textRule("rest", 67.5, 337.5));

  BOOST_CHECK_EQUAL(*matchText(350, rules, 360.0), 0u);
  BOOST_CHECK_EQUAL(*matchText(10, rules, 360.0), 0u);
  BOOST_CHECK_EQUAL(*matchText(337.5, rules, 360.0), 0u);
  BOOST_CHECK_EQUAL(*matchText(22.5, rules, 360.0), 1u);
  BOOST_CHECK_EQUAL(*matchText(360, rules, 360.0), 0u);  // normalised
  BOOST_CHECK_EQUAL(*matchText(-10, rules, 360.0), 0u);
  BOOST_CHECK_EQUAL(*matchText(370, rules, 360.0), 0u);
  BOOST_CHECK_EQUAL(*matchText(100, rules, 360.0), 2u);

  // Exact value is normalised too
  TextRule exact;
  exact.value = 0;
  exact.text["default"] = "zero";
  BOOST_CHECK_EQUAL(*matchText(360, {exact}, 360.0), 0u);
  BOOST_CHECK(!matchText(360, {exact}, {}));
}

BOOST_AUTO_TEST_CASE(table_symbol_transform)
{
  // No rotation: the transform is as before
  BOOST_CHECK_EQUAL(symbolTransform(10, 20, 1, std::nullopt), "translate(10,20)");
  BOOST_CHECK_EQUAL(symbolTransform(10.5, 20.123, 0.3, std::nullopt),
                    "translate(10.5,20.12) scale(0.3)");
  // Rotation about the anchor: translate, rotate, scale
  BOOST_CHECK_EQUAL(symbolTransform(10, 20, 1, 0.0f), "translate(10,20) rotate(0)");
  BOOST_CHECK_EQUAL(symbolTransform(10, 20, 0.5, 90.0f), "translate(10,20) rotate(90) scale(0.5)");
  BOOST_CHECK_EQUAL(symbolTransform(10, 20, 1, 44.1f), "translate(10,20) rotate(44.1)");
  // Direction 80 + offset 180
  BOOST_CHECK_EQUAL(symbolTransform(-5, 0, 2, static_cast<float>(80.0f + 180.0)),
                    "translate(-5,0) rotate(260) scale(2)");
  BOOST_CHECK_EQUAL(symbolTransform(1, 2, 1, -0.0f), "translate(1,2) rotate(0)");
}

BOOST_AUTO_TEST_CASE(table_active_indexes)
{
  BOOST_CHECK(isActive({}, 0));
  BOOST_CHECK(isActive({}, 7));
  BOOST_CHECK(isActive({0, 2}, 0));
  BOOST_CHECK(!isActive({0, 2}, 1));
  BOOST_CHECK(isActive({0, 2}, 2));
  BOOST_CHECK(!isActive({0, 2}, 3));
}

BOOST_AUTO_TEST_CASE(table_column_hours)
{
  // Without per column hours every column has the scalar hour
  BOOST_CHECK_EQUAL(columnHour({}, 12, 0), 12);
  BOOST_CHECK_EQUAL(columnHour({}, 12, 5), 12);
  BOOST_CHECK_EQUAL(columnHour({12, 20, 4, 12}, 6, 1), 20);
  BOOST_CHECK_EQUAL(columnHour({12, 20, 4, 12}, 6, 2), 4);
  BOOST_CHECK_THROW(columnHour({12, 20}, 6, 2), std::out_of_range);
}

BOOST_AUTO_TEST_CASE(table_location_offset)
{
  const auto g = makeGeometry(false);
  // Location 2 moved right by 5 and up by 3: cells and the row header move together
  checkRect(offsetRect(g.cell(2, 1), 5, -3), 145, 58, 30, 20);
  checkRect(offsetRect(g.rowHeader(2), 5, -3), 15, 58, 100, 20);
  checkRect(offsetRect(g.rowHeader(2), 0, 0), 10, 61, 100, 20);
}

BOOST_AUTO_TEST_CASE(table_header_display_time)
{
  const auto winter = utc(2026, 11, 22, 0);
  const auto summer = utc(2026, 7, 1, 0);
  const auto oulu = makeLocation(25.47, 65.01, nullptr);
  const auto vaasa = makeLocation(21.6, 63.1, nullptr);  // longitude rule would give UTC+1
  const auto tokyo = makeLocation(139.7, 35.7, nullptr);
  const auto newyork = makeLocation(-74.0, 40.7, nullptr);

  auto hour = [](const Fmi::LocalDateTime& t)
  { return static_cast<int>(t.local_time().time_of_day().hours()); };

  // A zone name shows the instant in that zone
  BOOST_CHECK_EQUAL(hour(headerDisplayTime(utc(2026, 11, 22, 10), "Europe/Helsinki", oulu, winter)),
                    12);
  BOOST_CHECK_EQUAL(hour(headerDisplayTime(utc(2026, 11, 22, 10), "UTC", oulu, winter)), 10);
  BOOST_CHECK_THROW(headerDisplayTime(utc(2026, 11, 22, 10), "No/Such_Zone", oulu, winter),
                    Fmi::Exception);

  // Legacy inside the qdpress Finland box: Finnish time with the DST of the instant
  BOOST_CHECK_EQUAL(hour(headerDisplayTime(utc(2026, 11, 22, 10), "legacy", vaasa, winter)), 12);
  BOOST_CHECK_EQUAL(hour(headerDisplayTime(utc(2026, 7, 1, 10), "legacy", vaasa, summer)), 13);

  // Legacy elsewhere: the longitude offset with the product day DST flag
  BOOST_CHECK_EQUAL(hour(headerDisplayTime(utc(2026, 11, 22, 3), "legacy", tokyo, winter)), 12);
  BOOST_CHECK_EQUAL(hour(headerDisplayTime(utc(2026, 7, 1, 3), "legacy", tokyo, summer)), 13);
  BOOST_CHECK_EQUAL(hour(headerDisplayTime(utc(2026, 11, 22, 17), "legacy", newyork, winter)), 12);
  // The date follows the shifted clock
  const auto t = headerDisplayTime(utc(2026, 11, 22, 20), "legacy", tokyo, winter);
  BOOST_CHECK_EQUAL(t.local_time().date(), Fmi::Date(2026, 11, 23));
  BOOST_CHECK_EQUAL(hour(t), 5);

  BOOST_CHECK(!legacyDst(winter));
  BOOST_CHECK(legacyDst(summer));
}

BOOST_AUTO_TEST_CASE(time_cell_text)
{
  const auto winter = utc(2026, 11, 22, 0);
  const auto summer = utc(2026, 7, 1, 0);
  const auto vaasa = makeLocation(21.6, 63.1, nullptr);
  const auto tokyo = makeLocation(139.7, 35.7, nullptr);

  // Zone name, format and language
  BOOST_CHECK_EQUAL(
      timeCellText(utc(2026, 11, 22, 10), "Europe/Helsinki", "%H:%M", "fi", vaasa, winter),
      "12:00");
  BOOST_CHECK_EQUAL(timeCellText(utc(2026, 11, 22, 10), "UTC", "%A %-d.%-m.", "sv", vaasa, winter),
                    "s\u00f6ndag 22.11.");
  // Legacy: Finnish time in the Finland box, the longitude offset elsewhere (cell's location)
  BOOST_CHECK_EQUAL(timeCellText(utc(2026, 7, 1, 10), "legacy", "%H", "fi", vaasa, summer), "13");
  BOOST_CHECK_EQUAL(timeCellText(utc(2026, 7, 1, 3), "legacy", "%H", "fi", tokyo, summer), "13");
  BOOST_CHECK_EQUAL(timeCellText(utc(2026, 11, 22, 3), "legacy", "%H", "fi", tokyo, winter), "12");
  BOOST_CHECK_THROW(timeCellText(utc(2026, 11, 22, 3), "No/Such_Zone", "%H", "fi", tokyo, winter),
                    Fmi::Exception);
}
