// ======================================================================
// Unit tests for the cell "factor" (qdpress ValueFactor) in cellValue / cellValues.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressCellFactorTest
#include <boost/test/unit_test.hpp>

#include "press/CellEval.h"
#include "press/SyntheticData.h"

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
Fmi::DateTime T(int h)
{
  return Fmi::DateTime(Fmi::Date(2026, 11, 21), Fmi::Hours(h));
}

TableLocation location()
{
  TableLocation loc;
  loc.name = "A";
  loc.longitude = 25.0;
  loc.latitude = 60.0;
  return loc;
}

// Temperature = hour, missing at hour 5
SynthData::Data data()
{
  return SynthData::points([](int h, unsigned long) { return h == 5 ? kFloatMissing : float(h); });
}

CellContext context(SynthData::Data& d)
{
  CellContext ctx;
  ctx.layer = "Table layer";
  ctx.localtime = LocalTimeMode::Utc;
  ctx.product_day = T(0);
  ctx.info = std::shared_ptr<NFmiFastQueryInfo>(d.info.get(), [](NFmiFastQueryInfo*) {});
  return ctx;
}

Cell temperatureCell(double factor)
{
  Cell cell;
  cell.type = "number";
  cell.parameter = "Temperature";
  cell.param = kFmiTemperature;
  cell.factor = factor;
  return cell;
}
}  // namespace

BOOST_AUTO_TEST_CASE(momentary_value_is_multiplied)
{
  auto d = data();
  auto ctx = context(d);
  BOOST_CHECK_CLOSE(cellValue(temperatureCell(1), location(), T(10), ctx), 10.0f, 1e-4);
  BOOST_CHECK_CLOSE(cellValue(temperatureCell(1.944), location(), T(10), ctx), 19.44f, 1e-3);
  BOOST_CHECK_CLOSE(cellValue(temperatureCell(-2), location(), T(10), ctx), -20.0f, 1e-4);
}

BOOST_AUTO_TEST_CASE(missing_stays_missing)
{
  auto d = data();
  auto ctx = context(d);
  BOOST_CHECK_EQUAL(cellValue(temperatureCell(1.944), location(), T(5), ctx), kFloatMissing);
}

BOOST_AUTO_TEST_CASE(aggregate_is_multiplied_after_aggregation)
{
  auto d = data();
  auto ctx = context(d);
  auto cell = temperatureCell(2);
  CellAggregate agg;
  agg.function = Modifier::Max;
  agg.hours = HourWindow{6, 12, false};
  cell.aggregate = agg;
  BOOST_CHECK_CLOSE(cellValue(cell, location(), T(8), ctx), 24.0f, 1e-3);
}

BOOST_AUTO_TEST_CASE(solar_elevation_is_multiplied)
{
  auto d = data();
  auto ctx = context(d);
  Cell cell;
  cell.type = "number";
  cell.parameter = "SolarElevation";
  cell.param = kFmiSolarElevation;
  const float plain = cellValue(cell, location(), T(10), ctx);
  cell.factor = 2;
  BOOST_CHECK_CLOSE(cellValue(cell, location(), T(10), ctx), 2 * plain, 1e-3);
}

BOOST_AUTO_TEST_CASE(multisymbol_values_all_multiplied)
{
  auto d = data();
  auto ctx = context(d);
  Cell cell;
  cell.type = "multisymbol";
  cell.parameters = {"Temperature", "Precipitation1h"};
  cell.params = {kFmiTemperature, kFmiTemperature};
  cell.factor = 3;
  auto v = cellValues(cell, location(), T(10), ctx);
  BOOST_REQUIRE_EQUAL(v.size(), 2u);
  BOOST_CHECK_CLOSE(v[0], 30.0f, 1e-3);
  BOOST_CHECK_CLOSE(v[1], 30.0f, 1e-3);
  auto m = cellValues(cell, location(), T(5), ctx);
  BOOST_CHECK_EQUAL(m[0], kFloatMissing);
}

BOOST_AUTO_TEST_CASE(rotation_direction_is_not_multiplied)
{
  auto d = data();
  auto ctx = context(d);
  auto cell = temperatureCell(3);
  CellRotate rotate;
  rotate.parameter = "Temperature";
  rotate.param = kFmiTemperature;
  cell.rotate = rotate;
  BOOST_CHECK_CLOSE(cellDirection(cell, location(), T(10), ctx), 10.0f, 1e-4);
  BOOST_CHECK_CLOSE(cellData(cell, 0, location(), T(10), ctx).value, 30.0f, 1e-3);
}
