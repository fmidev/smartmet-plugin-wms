// ======================================================================
// Unit tests for the lengths and areas with units of the product JSON
// (JsonTools::parse_length, parse_area, parse_length_km, parse_area_km2
// and remove_contour_minarea)
// ======================================================================

#define BOOST_TEST_MODULE DistanceUnitsTest
#include <boost/test/unit_test.hpp>

#include "JsonTools.h"
#include <json/json.h>
#include <cmath>
#include <optional>
#include <string>

using namespace SmartMet::Plugin::Dali;

namespace
{
const double km_per_degree = 6371.0088 * M_PI / 180.0;

Json::Value str(const char* theValue)
{
  return Json::Value(theValue);
}
}  // namespace

BOOST_AUTO_TEST_CASE(plain_numbers_keep_the_default_unit)
{
  auto q = JsonTools::parse_length(Json::Value(0.01), "x");
  BOOST_CHECK(q.unit == JsonTools::QuantityUnit::None);
  BOOST_CHECK_EQUAL(q.value, 0.01);

  // A number in a string, for example from the query string
  q = JsonTools::parse_length(str(" 5 "), "x");
  BOOST_CHECK(q.unit == JsonTools::QuantityUnit::None);
  BOOST_CHECK_EQUAL(q.value, 5);

  BOOST_CHECK_EQUAL(JsonTools::parse_length_km(Json::Value(3), "x"), 3);
  BOOST_CHECK_EQUAL(JsonTools::parse_area_km2(Json::Value(2), "x"), 2);
}

BOOST_AUTO_TEST_CASE(lengths_with_units)
{
  auto q = JsonTools::parse_length(str("5000m"), "x");
  BOOST_CHECK(q.unit == JsonTools::QuantityUnit::Metre);
  BOOST_CHECK_EQUAL(q.value, 5000);

  q = JsonTools::parse_length(str("5km"), "x");
  BOOST_CHECK(q.unit == JsonTools::QuantityUnit::Metre);
  BOOST_CHECK_EQUAL(q.value, 5000);

  q = JsonTools::parse_length(str("0.01deg"), "x");
  BOOST_CHECK(q.unit == JsonTools::QuantityUnit::Degree);
  BOOST_CHECK_EQUAL(q.value, 0.01);

  q = JsonTools::parse_length(str("0.5 \u00b0"), "x");
  BOOST_CHECK(q.unit == JsonTools::QuantityUnit::Degree);
  BOOST_CHECK_EQUAL(q.value, 0.5);

  q = JsonTools::parse_length(str("1e3 m"), "x");
  BOOST_CHECK(q.unit == JsonTools::QuantityUnit::Metre);
  BOOST_CHECK_EQUAL(q.value, 1000);

  BOOST_CHECK_CLOSE(JsonTools::parse_length_km(str("5000m"), "x"), 5, 1e-9);
  BOOST_CHECK_CLOSE(JsonTools::parse_length_km(str("5km"), "x"), 5, 1e-9);
  BOOST_CHECK_CLOSE(JsonTools::parse_length_km(str("1deg"), "x"), km_per_degree, 1e-9);
}

BOOST_AUTO_TEST_CASE(areas_with_units)
{
  BOOST_CHECK_CLOSE(JsonTools::parse_area_km2(str("2km2"), "x"), 2, 1e-9);
  BOOST_CHECK_CLOSE(JsonTools::parse_area_km2(str("2 km^2"), "x"), 2, 1e-9);
  BOOST_CHECK_CLOSE(JsonTools::parse_area_km2(str("2000000m2"), "x"), 2, 1e-9);
  BOOST_CHECK_CLOSE(
      JsonTools::parse_area_km2(str("1deg2"), "x"), km_per_degree * km_per_degree, 1e-9);

  auto q = JsonTools::parse_area(str("0.0005deg^2"), "x");
  BOOST_CHECK(q.unit == JsonTools::QuantityUnit::Degree);
  BOOST_CHECK_EQUAL(q.value, 0.0005);

  q = JsonTools::parse_area(str("1.5km2"), "x");
  BOOST_CHECK(q.unit == JsonTools::QuantityUnit::Metre);
  BOOST_CHECK_CLOSE(q.value, 1.5e6, 1e-9);
}

BOOST_AUTO_TEST_CASE(invalid_values_are_refused)
{
  BOOST_CHECK_THROW(JsonTools::parse_length(str("5 miles"), "x"), std::exception);
  BOOST_CHECK_THROW(JsonTools::parse_length(str("km"), "x"), std::exception);
  BOOST_CHECK_THROW(JsonTools::parse_length(str("5km2"), "x"), std::exception);
  BOOST_CHECK_THROW(JsonTools::parse_area(str("5km"), "x"), std::exception);
  BOOST_CHECK_THROW(JsonTools::parse_length(Json::Value(true), "x"), std::exception);
  BOOST_CHECK_THROW(JsonTools::parse_length(str(""), "x"), std::exception);
}

BOOST_AUTO_TEST_CASE(contour_minarea)
{
  auto parse = [](const Json::Value& theJson, std::optional<double>& minarea, std::string& unit)
  {
    Json::Value json = theJson;
    unit = "km^2";
    minarea.reset();
    JsonTools::remove_contour_minarea(minarea, unit, json);
  };

  std::optional<double> minarea;
  std::string unit;

  Json::Value json(Json::objectValue);
  json["minarea"] = 10;
  parse(json, minarea, unit);
  BOOST_CHECK_EQUAL(*minarea, 10);
  BOOST_CHECK_EQUAL(unit, "km^2");

  json["minarea"] = "10px2";
  parse(json, minarea, unit);
  BOOST_CHECK_EQUAL(*minarea, 10);
  BOOST_CHECK_EQUAL(unit, "px^2");

  json["minarea"] = "500000m2";
  parse(json, minarea, unit);
  BOOST_CHECK_CLOSE(*minarea, 0.5, 1e-9);
  BOOST_CHECK_EQUAL(unit, "km^2");

  json["minarea"] = 10;
  json["areaunit"] = "px^2";
  parse(json, minarea, unit);
  BOOST_CHECK_EQUAL(*minarea, 10);
  BOOST_CHECK_EQUAL(unit, "px^2");

  // A geographic unit contradicts areaunit px^2
  json["minarea"] = "2km2";
  BOOST_CHECK_THROW(parse(json, minarea, unit), std::exception);

  json["areaunit"] = "km^2";
  json["minarea"] = "4px^2";
  BOOST_CHECK_THROW(parse(json, minarea, unit), std::exception);
}
