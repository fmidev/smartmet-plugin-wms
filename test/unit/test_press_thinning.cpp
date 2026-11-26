// ======================================================================
// Unit tests for the pointgrid thinning (qdpress DistanceCheck).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressThinningTest
#include <boost/test/unit_test.hpp>

#include "press/PointThinning.h"
#include <json/json.h>
#include <newbase/NFmiGlobals.h>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
PointThinSpec spec(const char* theText)
{
  Json::Value j;
  Json::Reader().parse(theText, j);
  return PointThinSpec::parse(j);
}
}  // namespace

BOOST_AUTO_TEST_CASE(same_value_in_box_is_dropped)
{
  PointThinner t(spec(R"({"dx": 10, "dy": 10})"));
  BOOST_CHECK(t.accept(0, 0, 5.0F));
  BOOST_CHECK(!t.accept(9, -9, 5.0F));
  BOOST_CHECK(t.accept(10, 0, 5.0F));  // the box is open: |dx| < 10
  BOOST_CHECK(t.accept(0, 0.5, 6.0F));  // different value is kept
}

BOOST_AUTO_TEST_CASE(key_is_rounded)
{
  PointThinner t(spec(R"({"dx": 10, "dy": 10})"));
  BOOST_CHECK(t.accept(0, 0, 4.6F));
  BOOST_CHECK(!t.accept(1, 1, 5.4F));  // both 5
  BOOST_CHECK(t.accept(2, 2, 5.6F));   // 6
  PointThinner u(spec(R"({"dx": 10, "dy": 10, "round": 5})"));
  BOOST_CHECK(u.accept(0, 0, 11.0F));  // 10
  BOOST_CHECK(!u.accept(1, 1, 12.0F)); // 10
  BOOST_CHECK(u.accept(2, 2, 13.0F));  // 15
}

BOOST_AUTO_TEST_CASE(order_matters_and_dropped_points_are_not_remembered)
{
  PointThinner t(spec(R"({"dx": 10, "dy": 10})"));
  BOOST_CHECK(t.accept(0, 0, 1.0F));
  BOOST_CHECK(!t.accept(8, 0, 1.0F));  // dropped, not remembered
  BOOST_CHECK(t.accept(16, 0, 1.0F));  // 16 from the accepted one, 8 from the dropped one
  BOOST_CHECK(!t.accept(10, 0, 1.0F));  // 6 from the accepted point at 16
}

BOOST_AUTO_TEST_CASE(missing_is_never_dropped_nor_remembered)
{
  PointThinner t(spec(R"({"dx": 10, "dy": 10})"));
  BOOST_CHECK(t.accept(0, 0, kFloatMissing));
  BOOST_CHECK(t.accept(1, 1, kFloatMissing));
  BOOST_CHECK(t.accept(2, 2, 0.0F));
  BOOST_CHECK(!t.accept(3, 3, 0.0F));
}

BOOST_AUTO_TEST_CASE(by_any_drops_every_point_in_the_box)
{
  PointThinner t(spec(R"({"dx": 10, "dy": 5, "by": "any"})"));
  BOOST_CHECK(t.accept(0, 0, 1.0F));
  BOOST_CHECK(!t.accept(9, 4, 2.0F));
  BOOST_CHECK(t.accept(9, 5, 2.0F));
  BOOST_CHECK(!t.accept(0, 1, kFloatMissing));
}

BOOST_AUTO_TEST_CASE(parse_errors)
{
  BOOST_CHECK_THROW(spec(R"({"dx": 10})"), std::exception);
  BOOST_CHECK_THROW(spec(R"({"dx": 10, "dy": 0})"), std::exception);
  BOOST_CHECK_THROW(spec(R"({"dx": 10, "dy": 1, "by": "x"})"), std::exception);
  BOOST_CHECK_THROW(spec(R"({"dx": 10, "dy": 1, "foo": 1})"), std::exception);
  BOOST_CHECK_THROW(spec(R"({"dx": 10, "dy": 1, "cell": -1})"), std::exception);
  BOOST_CHECK_THROW(spec(R"({"dx": 10, "dy": 1, "round": 0})"), std::exception);
  BOOST_CHECK_THROW(spec("5"), std::exception);
  const auto s = spec(R"({"dx": 10, "dy": 1, "cell": 2})");
  BOOST_CHECK_EQUAL(s.cell, 2U);
  BOOST_CHECK(s.by_value);
  BOOST_CHECK_EQUAL(s.round, 1.0);
}
