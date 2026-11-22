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

BOOST_AUTO_TEST_CASE(aggregate_time_skips_missing_when_allowed)
{
  ParamRules allow;
  allow.allow_missing = true;

  auto g = SynthData::grid([](int h, unsigned long)
                           { return (h == 10 || h == 11) ? missing : static_cast<float>(h); });
  auto r = aggregateTime(*g.info, gridPoint, Modifier::Max, window(6, 17), T(12), allow);
  BOOST_CHECK_CLOSE(r.value, 17.0f, 1e-3);
  auto m = aggregateTime(*g.info, gridPoint, Modifier::Mean, window(6, 17), T(12), allow);
  BOOST_CHECK_CLOSE(m.value, (138.0f - 21.0f) / 10.0f, 1e-3);

  auto p = SynthData::points([](int h, unsigned long)
                             { return (h == 10 || h == 11) ? missing : static_cast<float>(h); });
  auto pm = aggregateTime(*p.info, NFmiPoint(25, 60), Modifier::Mean, window(6, 17), T(12), allow);
  BOOST_CHECK_CLOSE(pm.value, (138.0f - 21.0f) / 10.0f, 1e-3);
  auto px = aggregateTime(*p.info, NFmiPoint(25, 60), Modifier::Max, window(6, 17), T(12), allow);
  BOOST_CHECK_CLOSE(px.value, 17.0f, 1e-3);
  BOOST_REQUIRE(px.extreme_time.has_value());
  BOOST_CHECK(*px.extreme_time == T(17));

  auto allmiss = SynthData::grid([](int, unsigned long) { return missing; });
  auto a = aggregateTime(*allmiss.info, gridPoint, Modifier::Max, window(6, 17), T(12), allow);
  BOOST_CHECK_EQUAL(a.value, kFloatMissing);
  BOOST_CHECK(!a.extreme_time.has_value());
  auto pa = SynthData::points([](int, unsigned long) { return missing; });
  auto b = aggregateTime(*pa.info, NFmiPoint(25, 60), Modifier::Max, window(6, 17), T(12), allow);
  BOOST_CHECK_EQUAL(b.value, kFloatMissing);
  BOOST_CHECK(!b.extreme_time.has_value());
}

// qdpress (NFmiParamRect::FloatValue) gives a missing result if any hour of the window is
// missing unless AllowMissing is declared. Parity case obs_t_max_0_18_missing: observations
// with missing hours at Rovaniemi_Apukka, qdpress prints "-".
BOOST_AUTO_TEST_CASE(aggregate_time_missing_hour_gives_missing_by_default)
{
  auto g = SynthData::grid([](int h, unsigned long)
                           { return (h == 10 || h == 11) ? missing : static_cast<float>(h); });
  auto p = SynthData::points([](int h, unsigned long)
                             { return (h == 10 || h == 11) ? missing : static_cast<float>(h); });
  for (auto m : {Modifier::Min, Modifier::Max, Modifier::Mean, Modifier::Sum})
  {
    auto r = aggregateTime(*g.info, gridPoint, m, window(6, 17), T(12), ParamRules());
    BOOST_CHECK_EQUAL(r.value, kFloatMissing);
    BOOST_CHECK(!r.extreme_time.has_value());
    auto rp = aggregateTime(*p.info, NFmiPoint(25, 60), m, window(6, 17), T(12), ParamRules());
    BOOST_CHECK_EQUAL(rp.value, kFloatMissing);
    BOOST_CHECK(!rp.extreme_time.has_value());
  }
  // A window clear of the missing hours is not affected
  auto ok =
      aggregateTime(*p.info, NFmiPoint(25, 60), Modifier::Max, window(12, 17), T(12), ParamRules());
  BOOST_CHECK_CLOSE(ok.value, 17.0f, 1e-3);
}

namespace
{
SynthData::Data threeValues(float a, float b, float c)
{
  return SynthData::threeStations([=](int, unsigned long loc)
                                  { return loc == 0 ? a : (loc == 1 ? b : c); });
}
}  // namespace

BOOST_AUTO_TEST_CASE(area_max_with_place)
{
  auto d = threeValues(1, 5, 3);
  auto r = areaExtreme(*d.info, Modifier::Max, T(12));
  BOOST_CHECK_CLOSE(r.value, 5.0f, 1e-3);
  BOOST_REQUIRE(r.place.has_value());
  BOOST_CHECK_EQUAL(r.place->GetIdent(), 2u);
}

BOOST_AUTO_TEST_CASE(area_min_with_place)
{
  auto d = threeValues(4, 2, 3);
  auto r = areaExtreme(*d.info, Modifier::Min, T(12));
  BOOST_CHECK_CLOSE(r.value, 2.0f, 1e-3);
  BOOST_REQUIRE(r.place.has_value());
  BOOST_CHECK_EQUAL(r.place->GetIdent(), 2u);
}

BOOST_AUTO_TEST_CASE(area_extreme_ignores_missing)
{
  auto d = threeValues(1, missing, 3);
  auto r = areaExtreme(*d.info, Modifier::Max, T(12));
  BOOST_CHECK_CLOSE(r.value, 3.0f, 1e-3);
  BOOST_REQUIRE(r.place.has_value());
  BOOST_CHECK_EQUAL(r.place->GetIdent(), 3u);
}

BOOST_AUTO_TEST_CASE(area_extreme_all_missing_has_no_place)
{
  auto d = threeValues(missing, missing, missing);
  auto r = areaExtreme(*d.info, Modifier::Max, T(12));
  BOOST_CHECK(r.value == kFloatMissing);
  BOOST_CHECK(!r.place.has_value());
}

BOOST_AUTO_TEST_CASE(area_extreme_rejects_other_modifiers)
{
  auto d = threeValues(1, 2, 3);
  BOOST_CHECK_THROW(areaExtreme(*d.info, Modifier::Mean, T(12)), std::exception);
  BOOST_CHECK_THROW(areaExtreme(*d.info, Modifier::None, T(12)), std::exception);
}

BOOST_AUTO_TEST_CASE(precip_zero_has_no_place)
{
  auto d = threeValues(0, 0, 0);
  BOOST_REQUIRE(d.info->Param(kFmiPrecipitationAmount));
  auto r = areaExtreme(*d.info, Modifier::Max, T(12));
  BOOST_CHECK_SMALL(r.value, 1e-6f);
  BOOST_CHECK(!r.place.has_value());

  auto d2 = threeValues(0, 2, 1);
  BOOST_REQUIRE(d2.info->Param(kFmiPrecipitationAmount));
  auto r2 = areaExtreme(*d2.info, Modifier::Max, T(12));
  BOOST_CHECK_CLOSE(r2.value, 2.0f, 1e-3);
  BOOST_CHECK(r2.place.has_value());
}

BOOST_AUTO_TEST_CASE(station_time_uses_current_location)
{
  // Value = 10 * station index + hour
  auto d = SynthData::threeStations([](int h, unsigned long loc)
                                    { return static_cast<float>(10 * loc + h); });
  BOOST_REQUIRE(d.info->LocationIndex(2));
  auto r = aggregateStationTime(*d.info, Modifier::Max, window(6, 9), T(6), {});
  BOOST_CHECK_CLOSE(r.value, 29.0f, 1e-3);
  BOOST_REQUIRE(r.extreme_time.has_value());
  BOOST_CHECK(*r.extreme_time == T(9));

  BOOST_REQUIRE(d.info->LocationIndex(1));
  auto m = aggregateStationTime(*d.info, Modifier::None, window(7, 7), T(7), {});
  BOOST_CHECK_CLOSE(m.value, 17.0f, 1e-3);

  auto g = SynthData::grid([](int, unsigned long) { return 1.0f; });
  BOOST_CHECK_THROW(aggregateStationTime(*g.info, Modifier::Max, window(6, 9), T(6), {}),
                    std::exception);
}

BOOST_AUTO_TEST_CASE(data_at_time_require_time_or_value)
{
  // Values missing at 12 everywhere, present at other hours
  const auto f = [](int h, unsigned long) { return h == 12 ? kFloatMissing : 1.0f; };
  auto g = SynthData::grid(f);
  auto p = SynthData::points(f);
  const std::optional<NFmiPoint> any;
  const std::optional<NFmiPoint> at(gridPoint);

  for (auto* info : {g.info.get(), p.info.get()})
  {
    // The time exists but the values are missing
    BOOST_CHECK(dataAtTime(*info, T(12), any, DataRequire::Time));
    BOOST_CHECK(!dataAtTime(*info, T(12), any, DataRequire::Value));
    BOOST_CHECK(dataAtTime(*info, T(12), at, DataRequire::Time));
    BOOST_CHECK(!dataAtTime(*info, T(12), at, DataRequire::Value));

    // Time and values exist
    BOOST_CHECK(dataAtTime(*info, T(11), any, DataRequire::Value));
    BOOST_CHECK(dataAtTime(*info, T(11), at, DataRequire::Value));

    // A time between the time steps is not in the data: no time interpolation, also for a
    // location
    const auto between = T(11) + Fmi::Minutes(30);
    BOOST_CHECK(!dataAtTime(*info, between, any, DataRequire::Time));
    BOOST_CHECK(!dataAtTime(*info, between, at, DataRequire::Value));

    // A time outside the data
    BOOST_CHECK(!dataAtTime(*info, T(24 * 3), any, DataRequire::Time));
  }

  // A location outside the grid has no value
  BOOST_CHECK(!dataAtTime(*g.info, T(11), NFmiPoint(0, 0), DataRequire::Value));
}

BOOST_AUTO_TEST_CASE(extreme_has_place_rule)
{
  // As qdpress AreaMaximum: a precipitation extreme has a place only when positive
  BOOST_CHECK(extremeHasPlace(kFmiPrecipitationAmount, 0.1f));
  BOOST_CHECK(!extremeHasPlace(kFmiPrecipitationAmount, 0.0f));
  BOOST_CHECK(!extremeHasPlace(kFmiPrecipitationAmount, -1.0f));
  BOOST_CHECK(extremeHasPlace(kFmiTemperature, 0.0f));
  BOOST_CHECK(extremeHasPlace(kFmiTemperature, -30.0f));
}
