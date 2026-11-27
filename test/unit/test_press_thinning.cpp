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

BOOST_AUTO_TEST_CASE(group_shares_the_accepted_points_in_order)
{
  // two time steps of one qdpress segment: one list of accepted points
  const auto s = spec(R"({"dx": 90, "dy": 90, "group": "segment_2"})");
  BOOST_CHECK_EQUAL(s.group, "segment_2");
  ThinMemory memory;
  PointThinner step1(s, &memory);
  PointThinner step2(s, &memory);
  BOOST_CHECK(step1.accept(0, 0, 5.0F));
  BOOST_CHECK(step2.accept(241.8, 0, 5.0F));    // far from the first step's point
  BOOST_CHECK(!step2.accept(160, 20, 5.0F));    // within 90 of the first step's point at 241.8
  BOOST_CHECK(!step1.accept(80, 0, 5.0F));      // the first layer sees the second one's points
  BOOST_CHECK(step2.accept(160, 20, 6.0F));     // another value
  BOOST_CHECK_EQUAL(memory.points.size(), 3u);

  // without a group each layer has its own memory
  PointThinner a(spec(R"({"dx": 90, "dy": 90})"));
  PointThinner b(spec(R"({"dx": 90, "dy": 90})"));
  BOOST_CHECK(a.accept(0, 0, 5.0F));
  BOOST_CHECK(b.accept(0, 0, 5.0F));
}

BOOST_AUTO_TEST_CASE(group_of_value_and_any_layers)
{
  ThinMemory memory;
  PointThinner any(spec(R"({"dx": 10, "dy": 10, "by": "any", "group": "g"})"), &memory);
  PointThinner value(spec(R"({"dx": 10, "dy": 10, "group": "g"})"), &memory);
  BOOST_CHECK(any.accept(0, 0, 1.0F));
  BOOST_CHECK(value.accept(1, 1, 1.0F));   // the "any" point has no key
  BOOST_CHECK(!value.accept(2, 2, 1.0F));  // the keyed point
  BOOST_CHECK(!any.accept(3, 3, 7.0F));    // "any" compares with all points
}

BOOST_AUTO_TEST_CASE(group_hash)
{
  // no group: the hash of the layers without one does not change; a group changes it
  BOOST_CHECK_EQUAL(spec(R"({"dx": 10, "dy": 10})").hash_value(),
                    spec(R"({"dx": 10, "dy": 10})").hash_value());
  BOOST_CHECK(spec(R"({"dx": 10, "dy": 10})").hash_value() !=
              spec(R"({"dx": 10, "dy": 10, "group": "g"})").hash_value());
  BOOST_CHECK(spec(R"({"dx": 10, "dy": 10, "group": "a"})").hash_value() !=
              spec(R"({"dx": 10, "dy": 10, "group": "g"})").hash_value());
}

BOOST_AUTO_TEST_CASE(parse_errors)
{
  BOOST_CHECK_THROW(spec(R"({"dx": 10, "dy": 1, "group": ""})"), std::exception);
  BOOST_CHECK_THROW(spec(R"({"dx": 10, "dy": 1, "group": 3})"), std::exception);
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
