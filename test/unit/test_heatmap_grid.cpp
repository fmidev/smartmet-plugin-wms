#define BOOST_TEST_MODULE HeatmapGrid
#include "HeatmapGrid.h"
#include <boost/test/unit_test.hpp>
#include <numeric>

using SmartMet::Plugin::Dali::HeatmapGrid;
using SmartMet::Plugin::Dali::HeatmapStamp;

namespace
{
const HeatmapStamp ones(1, [](float) { return 1.0F; });

float sum(const HeatmapGrid& grid)
{
  return std::accumulate(grid.values().begin(), grid.values().end(), 0.0F);
}
}  // namespace

BOOST_AUTO_TEST_CASE(stamp_values)
{
  const HeatmapStamp stamp(1, [](float d) { return 1 - d; });
  BOOST_CHECK_EQUAL(stamp.size(), 3U);
  BOOST_CHECK_EQUAL(stamp.row(1)[1], 1.0F);
  BOOST_CHECK_EQUAL(stamp.row(1)[0], 0.5F);
  BOOST_CHECK_EQUAL(stamp.row(0)[1], 0.5F);
  BOOST_CHECK_CLOSE(stamp.row(2)[2], 0.2928932F, 0.001);
}

BOOST_AUTO_TEST_CASE(stamp_is_clamped)
{
  BOOST_CHECK_EQUAL(HeatmapStamp(1, [](float) { return 5.0F; }).row(0)[0], 1.0F);
  BOOST_CHECK_EQUAL(HeatmapStamp(1, [](float) { return -5.0F; }).row(0)[0], 0.0F);
}

BOOST_AUTO_TEST_CASE(points_accumulate)
{
  HeatmapGrid grid(5, 4);
  grid.add(2, 1, ones);
  grid.add(3, 1, ones);
  BOOST_CHECK_EQUAL(sum(grid), 18);
  BOOST_CHECK_EQUAL(grid.values()[1 * 5 + 1], 1);
  BOOST_CHECK_EQUAL(grid.values()[1 * 5 + 2], 2);
  BOOST_CHECK_EQUAL(grid.values()[3 * 5 + 2], 0);
}

BOOST_AUTO_TEST_CASE(stamps_are_clipped)
{
  HeatmapGrid grid(5, 4);
  grid.add(0, 0, ones);
  BOOST_CHECK_EQUAL(sum(grid), 4);
  grid.add(4, 3, ones);
  BOOST_CHECK_EQUAL(sum(grid), 8);

  HeatmapGrid small(2, 2);
  small.add(1, 0, HeatmapStamp(10, [](float) { return 1.0F; }));
  BOOST_CHECK_EQUAL(sum(small), 4);
}

BOOST_AUTO_TEST_CASE(points_outside_are_ignored)
{
  HeatmapGrid grid(5, 4);
  grid.add(-1, 0, ones);
  grid.add(0, -1, ones);
  grid.add(5, 0, ones);
  grid.add(0, 4, ones);
  BOOST_CHECK_EQUAL(sum(grid), 0);
  BOOST_CHECK(HeatmapGrid().empty());
}
