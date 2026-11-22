// ======================================================================
// Unit tests for the local extrema of a grid (press centres layer).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressLocalExtremaTest
#include <boost/test/unit_test.hpp>

#include "press/LocalExtrema.h"

#include <macgyver/Exception.h>
#include <newbase/NFmiGlobals.h>
#include <cmath>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
// 30x30 field, gentle slope plus a high at (10,12) and a low at (22,20)
NFmiDataMatrix<float> synthetic()
{
  NFmiDataMatrix<float> g(30, 30, 1000.0f);
  for (int i = 0; i < 30; i++)
    for (int j = 0; j < 30; j++)
    {
      const double h = 20 * std::exp(-((i - 10) * (i - 10) + (j - 12) * (j - 12)) / 20.0);
      const double l = 15 * std::exp(-((i - 22) * (i - 22) + (j - 20) * (j - 20)) / 20.0);
      g[i][j] = static_cast<float>(1000 + h - l);
    }
  return g;
}
}  // namespace

BOOST_AUTO_TEST_CASE(one_high_one_low)
{
  const auto e = findLocalExtrema(synthetic(), 5, 2);
  BOOST_REQUIRE_EQUAL(e.size(), 2u);
  BOOST_CHECK(e[0].is_max);
  BOOST_CHECK_EQUAL(e[0].i, 10);
  BOOST_CHECK_EQUAL(e[0].j, 12);
  BOOST_CHECK(!e[1].is_max);
  BOOST_CHECK_EQUAL(e[1].i, 22);
  BOOST_CHECK_EQUAL(e[1].j, 20);
  BOOST_CHECK_CLOSE(e[0].value, 1020.0f, 0.01);
}

BOOST_AUTO_TEST_CASE(prominence_filters)
{
  auto g = synthetic();
  // a tiny bump far from the others: window range below the limit
  g[5][25] += 0.5f;
  BOOST_CHECK_EQUAL(findLocalExtrema(g, 2, 2).size(), 2u);
  BOOST_CHECK_GT(findLocalExtrema(g, 2, 0).size(), 2u);
  // the range of the high is about 20, of the low about 15
  BOOST_CHECK_EQUAL(findLocalExtrema(synthetic(), 5, 17).size(), 1u);
  BOOST_CHECK_EQUAL(findLocalExtrema(synthetic(), 5, 100).size(), 0u);
}

BOOST_AUTO_TEST_CASE(plateau_keeps_first_in_row_major_order)
{
  NFmiDataMatrix<float> g(30, 30, 1000.0f);
  for (int i = 10; i <= 12; i++)
    for (int j = 14; j <= 15; j++)
      g[i][j] = 1010.0f;
  const auto e = findLocalExtrema(g, 5, 2);
  BOOST_REQUIRE_EQUAL(e.size(), 1u);
  BOOST_CHECK(e[0].is_max);
  BOOST_CHECK_EQUAL(e[0].i, 10);
  BOOST_CHECK_EQUAL(e[0].j, 14);
}

BOOST_AUTO_TEST_CASE(edges_are_skipped)
{
  NFmiDataMatrix<float> g(30, 30, 1000.0f);
  g[2][15] = 1030.0f;  // within the radius of the edge
  g[15][27] = 970.0f;
  BOOST_CHECK_EQUAL(findLocalExtrema(g, 5, 2).size(), 0u);
  // radius 2: both points are exactly on the first allowed row/column, both count
  BOOST_CHECK_EQUAL(findLocalExtrema(g, 2, 2).size(), 2u);
}

BOOST_AUTO_TEST_CASE(missing_values_are_ignored)
{
  NFmiDataMatrix<float> g(30, 30, 1000.0f);
  g[15][15] = 1010.0f;
  g[16][15] = kFloatMissing;
  g[14][14] = kFloatMissing;
  const auto e = findLocalExtrema(g, 3, 2);
  BOOST_REQUIRE_EQUAL(e.size(), 1u);
  BOOST_CHECK_EQUAL(e[0].i, 15);

  // a missing centre is never an extremum
  g[15][15] = kFloatMissing;
  BOOST_CHECK_EQUAL(findLocalExtrema(g, 3, 2).size(), 0u);
}

BOOST_AUTO_TEST_CASE(negative_radius_throws)
{
  BOOST_CHECK_THROW(findLocalExtrema(synthetic(), -1, 2), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(small_grid)
{
  NFmiDataMatrix<float> g(4, 4, 1.0f);
  BOOST_CHECK_EQUAL(findLocalExtrema(g, 5, 0).size(), 0u);
}
