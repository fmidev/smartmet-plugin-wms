// ======================================================================
// Unit tests for the pointgrid isoline labels (qdpress Equidistance*).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressIsolineLabelTest
#include <boost/test/unit_test.hpp>

#include "press/IsolineLabel.h"
#include <json/json.h>
#include <newbase/NFmiGlobals.h>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
IsolineLabelSpec spec(const char* theText)
{
  Json::Value j;
  Json::Reader().parse(theText, j);
  return IsolineLabelSpec::parse(j);
}

// A sampler giving the values in the directions up, right, down, left
std::function<float(int)> sampler(float up, float right, float down, float left)
{
  const float v[4] = {up, right, down, left};
  return [v](int d) { return v[d]; };
}

const char* adjust = R"({"step": 5, "radius": 8})";
}  // namespace

BOOST_AUTO_TEST_CASE(rounding_truncates_like_qdpress)
{
  BOOST_CHECK_EQUAL(isolineRound(1012.4, 5), 1010);
  BOOST_CHECK_EQUAL(isolineRound(1012.6, 5), 1015);
  BOOST_CHECK_EQUAL(isolineRound(1015, 5), 1015);
  // The cast to long truncates towards zero: -3 .. 2.4 all give 0
  BOOST_CHECK_EQUAL(isolineRound(-3, 5), 0);
  BOOST_CHECK_EQUAL(isolineRound(2.4, 5), 0);
  BOOST_CHECK_EQUAL(isolineRound(-7.6, 5), -5);
  BOOST_CHECK_EQUAL(isolineRound(0.7, 0.5), 0.5);
}

BOOST_AUTO_TEST_CASE(crossing_distance)
{
  // v 1012, plot 1010, the field falls to 1008 at 8 pixels up: |2| / |4| * 8 = 4
  const auto c = isolineCrossing(1012, 1010, {1008, 1012, 1012, 1012}, 8);
  BOOST_REQUIRE(c);
  BOOST_CHECK_EQUAL(c->direction, 0);
  BOOST_CHECK_CLOSE(c->distance, 4.0, 1e-9);
  // Rising to the plot value: v 1008, plot 1010, sampled 1014 -> 2/6*8
  const auto r = isolineCrossing(1008, 1010, {1008, 1014, 1008, 1008}, 8);
  BOOST_REQUIRE(r);
  BOOST_CHECK_EQUAL(r->direction, 1);
  BOOST_CHECK_CLOSE(r->distance, 8.0 * 2 / 6, 1e-9);
}

BOOST_AUTO_TEST_CASE(nearest_direction_wins_and_ties_go_to_the_first)
{
  // up crosses at 4, left at 2: left
  const auto c = isolineCrossing(1012, 1010, {1008, 1012, 1012, 1004}, 8);
  BOOST_REQUIRE(c);
  BOOST_CHECK_EQUAL(c->direction, 3);
  BOOST_CHECK_CLOSE(c->distance, 2.0 * 8 / 8, 1e-9);
  const auto t = isolineCrossing(1012, 1010, {1008, 1008, 1008, 1008}, 8);
  BOOST_REQUIRE(t);
  BOOST_CHECK_EQUAL(t->direction, 0);
}

BOOST_AUTO_TEST_CASE(all_four_directions_move_the_label)
{
  const auto s = spec(adjust);
  // The view y grows downwards: up is negative dy
  auto up = isolineLabel(s, 1012.0F, sampler(1008, 1012, 1012, 1012));
  BOOST_CHECK(up.drawn);
  BOOST_CHECK_EQUAL(up.value, 1010.0F);
  BOOST_CHECK_EQUAL(up.dx, 0);
  BOOST_CHECK_CLOSE(up.dy, -4.0, 1e-9);
  auto right = isolineLabel(s, 1012.0F, sampler(1012, 1008, 1012, 1012));
  BOOST_CHECK_CLOSE(right.dx, 4.0, 1e-9);
  BOOST_CHECK_EQUAL(right.dy, 0);
  auto down = isolineLabel(s, 1012.0F, sampler(1012, 1012, 1008, 1012));
  BOOST_CHECK_EQUAL(down.dx, 0);
  BOOST_CHECK_CLOSE(down.dy, 4.0, 1e-9);
  // qdpress drops the point for down and left, here they are drawn
  auto left = isolineLabel(s, 1012.0F, sampler(1012, 1012, 1012, 1008));
  BOOST_CHECK(left.drawn);
  BOOST_CHECK_CLOSE(left.dx, -4.0, 1e-9);
  BOOST_CHECK_EQUAL(left.dy, 0);
}

BOOST_AUTO_TEST_CASE(no_crossing_is_not_drawn)
{
  const auto s = spec(adjust);
  // A hill: every neighbour is above the plot value 1010, value 1012
  BOOST_CHECK(!isolineLabel(s, 1012.0F, sampler(1013, 1014, 1013, 1012)).drawn);
  // The value on the multiple: no strict crossing
  BOOST_CHECK(!isolineLabel(s, 1010.0F, sampler(1008, 1012, 1008, 1012)).drawn);
  // Missing samples are skipped, missing value is not drawn
  BOOST_CHECK(!isolineLabel(s, 1012.0F,
                            sampler(kFloatMissing, kFloatMissing, kFloatMissing, kFloatMissing))
                   .drawn);
  BOOST_CHECK(!isolineLabel(s, kFloatMissing, sampler(1008, 1008, 1008, 1008)).drawn);
  const auto m = isolineLabel(s, 1012.0F, sampler(kFloatMissing, 1008, 1012, 1012));
  BOOST_CHECK(m.drawn);
  BOOST_CHECK_CLOSE(m.dx, 4.0, 1e-9);
}

BOOST_AUTO_TEST_CASE(snap_mode)
{
  const auto s = spec(R"({"step": 5, "mode": "snap", "tolerance": 0.35})");
  auto sample = [](int) -> float
  {
    BOOST_FAIL("snap does not sample");
    return 0;
  };
  auto near = isolineLabel(s, 1010.3F, sample);
  BOOST_CHECK(near.drawn);
  BOOST_CHECK_EQUAL(near.value, 1010.0F);
  BOOST_CHECK_EQUAL(near.dx, 0);
  BOOST_CHECK_EQUAL(near.dy, 0);
  BOOST_CHECK(!isolineLabel(s, 1011.0F, sample).drawn);
  BOOST_CHECK(!isolineLabel(s, 1009.5F, sample).drawn);
  BOOST_CHECK(isolineLabel(s, 1014.8F, sample).drawn);
  BOOST_CHECK(!isolineLabel(s, kFloatMissing, sample).drawn);
}

BOOST_AUTO_TEST_CASE(parse_errors)
{
  BOOST_CHECK_THROW(spec(R"({"radius": 8})"), std::exception);
  BOOST_CHECK_THROW(spec(R"({"step": 5})"), std::exception);                // adjust needs radius
  BOOST_CHECK_THROW(spec(R"({"step": 5, "mode": "snap"})"), std::exception);
  BOOST_CHECK_THROW(spec(R"({"step": 0, "radius": 8})"), std::exception);
  BOOST_CHECK_THROW(spec(R"({"step": 5, "radius": -1})"), std::exception);
  BOOST_CHECK_THROW(spec(R"({"step": 5, "radius": 8, "mode": "x"})"), std::exception);
  BOOST_CHECK_THROW(spec(R"({"step": 5, "radius": 8, "foo": 1})"), std::exception);
  BOOST_CHECK_THROW(spec("5"), std::exception);
  const auto s = spec(adjust);
  BOOST_CHECK(!s.snap);
  BOOST_CHECK_EQUAL(s.radius, 8);
  BOOST_CHECK(s.hash_value() != spec(R"({"step": 5, "radius": 9})").hash_value());
}
