#define BOOST_TEST_MODULE AnimationMemoryTest
#include <boost/test/unit_test.hpp>

#include "AnimationMemory.h"

#include <cstdint>
#include <limits>

using SmartMet::Plugin::Dali::animationMemoryEstimate;

BOOST_AUTO_TEST_CASE(ordinary_animation_fits_default_budget)
{
  const auto estimate = animationMemoryEstimate(500, 500, 6, 100000, 7);
  BOOST_REQUIRE(estimate.has_value());
  BOOST_CHECK(*estimate < 512ULL * 1024 * 1024);
}

BOOST_AUTO_TEST_CASE(maximum_independent_limits_exceed_budget)
{
  const auto estimate = animationMemoryEstimate(20ULL * 1024 * 1024, 1, 400, 0, 0);
  BOOST_REQUIRE(estimate.has_value());
  BOOST_CHECK(*estimate > 512ULL * 1024 * 1024);
}

BOOST_AUTO_TEST_CASE(svg_copies_are_included)
{
  const auto withoutSvg = animationMemoryEstimate(500, 500, 6, 0, 0);
  const auto withSvg = animationMemoryEstimate(500, 500, 6, 100000, 7);
  BOOST_REQUIRE(withoutSvg.has_value());
  BOOST_REQUIRE(withSvg.has_value());
  BOOST_CHECK(*withSvg - *withoutSvg == 700000);
}

BOOST_AUTO_TEST_CASE(arithmetic_overflow_is_rejected)
{
  const auto estimate = animationMemoryEstimate(
      std::numeric_limits<std::uint64_t>::max(), 2, 1, 0, 0);
  BOOST_CHECK(!estimate);
}
