// ======================================================================
// Unit tests for press time aggregation over querydata.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressAggregationTest
#include <boost/test/unit_test.hpp>

#include "press/Aggregation.h"
#include "press/SyntheticData.h"

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
Fmi::DateTime T(int h)
{
  return Fmi::DateTime(Fmi::Date(2026, 11, 21), Fmi::Hours(h));
}

TimeRange window(int a, int b)
{
  return TimeRange{T(a), T(b)};
}

const NFmiPoint gridPoint(20.5, 60.5);
const float missing = kFloatMissing;

SynthData::Data hourGrid()
{
  return SynthData::grid([](int h, unsigned long) { return static_cast<float>(h); });
}
}  // namespace

BOOST_AUTO_TEST_CASE(max_over_window)
{
  auto d = hourGrid();
  auto r = aggregateTime(*d.info, gridPoint, Modifier::Max, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(r.value, 17.0f, 1e-3);
  // newbase does not record the extreme time for interpolated grid data
  BOOST_CHECK(!r.extreme_time.has_value());

  auto p = SynthData::points([](int h, unsigned long) { return static_cast<float>(h); });
  auto rp = aggregateTime(*p.info, gridPoint, Modifier::Max, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(rp.value, 17.0f, 1e-3);
  BOOST_REQUIRE(rp.extreme_time.has_value());
  BOOST_CHECK(*rp.extreme_time == T(17));
}

BOOST_AUTO_TEST_CASE(min_over_window)
{
  auto d = hourGrid();
  auto r = aggregateTime(*d.info, gridPoint, Modifier::Min, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(r.value, 6.0f, 1e-3);
  BOOST_CHECK(!r.extreme_time.has_value());

  auto p = SynthData::points([](int h, unsigned long) { return static_cast<float>(h); });
  auto rp = aggregateTime(*p.info, gridPoint, Modifier::Min, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(rp.value, 6.0f, 1e-3);
  BOOST_REQUIRE(rp.extreme_time.has_value());
  BOOST_CHECK(*rp.extreme_time == T(6));
}

BOOST_AUTO_TEST_CASE(mean_over_window)
{
  auto d = hourGrid();
  auto r = aggregateTime(*d.info, gridPoint, Modifier::Mean, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(r.value, 11.5f, 1e-3);
  BOOST_CHECK(!r.extreme_time.has_value());
}

BOOST_AUTO_TEST_CASE(sum_over_window)
{
  auto d = hourGrid();
  auto r = aggregateTime(*d.info, gridPoint, Modifier::Sum, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(r.value, 138.0f, 1e-3);
}

BOOST_AUTO_TEST_CASE(none_uses_segment_time)
{
  auto d = hourGrid();
  auto r = aggregateTime(*d.info, gridPoint, Modifier::None, window(6, 17), T(9), ParamRules());
  BOOST_CHECK_CLOSE(r.value, 9.0f, 1e-3);
}

BOOST_AUTO_TEST_CASE(point_station_selection)
{
  auto d = SynthData::points([](int h, unsigned long loc)
                             { return static_cast<float>(h + (loc == 1 ? 100 : 0)); });
  auto r = aggregateTime(
      *d.info, NFmiPoint(26.0, 61.0), Modifier::Max, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(r.value, 117.0f, 1e-3);
  BOOST_REQUIRE(r.extreme_time.has_value());
  BOOST_CHECK(*r.extreme_time == T(17));

  auto r0 = aggregateTime(
      *d.info, NFmiPoint(25.1, 60.1), Modifier::Max, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(r0.value, 17.0f, 1e-3);

  auto rn = aggregateTime(
      *d.info, NFmiPoint(26.0, 61.0), Modifier::None, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(rn.value, 112.0f, 1e-3);

  auto rm = aggregateTime(
      *d.info, NFmiPoint(26.0, 61.0), Modifier::Mean, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(rm.value, 111.5f, 1e-3);
}

BOOST_AUTO_TEST_CASE(wind_is_never_aggregated)
{
  auto d = hourGrid();
  d.info->Param(kFmiTotalWindMS);
  auto r = aggregateTime(*d.info, gridPoint, Modifier::Max, window(6, 17), T(9), ParamRules());
  BOOST_CHECK_CLOSE(r.value, 9.0f, 1e-3);
  BOOST_CHECK(!r.extreme_time.has_value());
}

BOOST_AUTO_TEST_CASE(temp_not_mean)
{
  auto d = hourGrid();
  d.info->Param(kFmiTemperature);
  ParamRules rules;
  rules.temp_not_mean = true;
  auto r = aggregateTime(*d.info, gridPoint, Modifier::Mean, window(6, 17), T(9), rules);
  BOOST_CHECK_CLOSE(r.value, 9.0f, 1e-3);
  auto r2 = aggregateTime(*d.info, gridPoint, Modifier::Mean, window(6, 17), T(9), ParamRules());
  BOOST_CHECK_CLOSE(r2.value, 11.5f, 1e-3);
}

BOOST_AUTO_TEST_CASE(aggregate_time_skips_missing)
{
  auto g = SynthData::grid([](int h, unsigned long)
                           { return (h == 10 || h == 11) ? missing : static_cast<float>(h); });
  auto r = aggregateTime(*g.info, gridPoint, Modifier::Max, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(r.value, 17.0f, 1e-3);
  auto m = aggregateTime(*g.info, gridPoint, Modifier::Mean, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(m.value, (138.0f - 21.0f) / 10.0f, 1e-3);

  auto p = SynthData::points([](int h, unsigned long)
                             { return (h == 10 || h == 11) ? missing : static_cast<float>(h); });
  auto pm =
      aggregateTime(*p.info, NFmiPoint(25, 60), Modifier::Mean, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(pm.value, (138.0f - 21.0f) / 10.0f, 1e-3);

  auto allmiss = SynthData::grid([](int, unsigned long) { return missing; });
  auto a =
      aggregateTime(*allmiss.info, gridPoint, Modifier::Max, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_EQUAL(a.value, kFloatMissing);
  BOOST_CHECK(!a.extreme_time.has_value());
  auto pa = SynthData::points([](int, unsigned long) { return missing; });
  auto b =
      aggregateTime(*pa.info, NFmiPoint(25, 60), Modifier::Max, window(6, 17), T(12), ParamRules());
  BOOST_CHECK_EQUAL(b.value, kFloatMissing);
  BOOST_CHECK(!b.extreme_time.has_value());
}
