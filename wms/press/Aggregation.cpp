#include "Aggregation.h"
#include <macgyver/Exception.h>
#include <newbase/NFmiDataModifierAvg.h>
#include <newbase/NFmiDataModifierExtreme.h>
#include <newbase/NFmiDataModifierMax.h>
#include <newbase/NFmiDataModifierMaxPlace.h>
#include <newbase/NFmiDataModifierMin.h>
#include <newbase/NFmiDataModifierMinPlace.h>
#include <newbase/NFmiDataModifierSum.h>
#include <newbase/NFmiFastQueryInfo.h>
#include <newbase/NFmiLocation.h>
#include <newbase/NFmiMetTime.h>
#include <atomic>
#include <iostream>
#include <memory>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
namespace
{
std::optional<Fmi::DateTime> extremeTime(const NFmiDataModifierExtreme& m)
{
  const NFmiTime& t = m.GetTime();
  if (t.IsMissing())
    return std::nullopt;
  return NFmiMetTime(t).PosixTime();
}

// Point data: at the current location of info. Grid data: interpolated at lonlat.
AggregateResult aggregateHere(NFmiFastQueryInfo& info,
                              const NFmiPoint& lonlat,
                              Modifier m,
                              const TimeRange& range,
                              const Fmi::DateTime& segment_time,
                              const ParamRules& rules)
{
  AggregateResult result{kFloatMissing, std::nullopt};

  const auto par = static_cast<FmiParameterName>(info.Param().GetParamIdent());

  Modifier actual = m;
  if (par == kFmiTotalWindMS)
  {
    // Request threads share the flag, warn only once
    static std::atomic<bool> warned{false};
    if (actual != Modifier::None && !warned.exchange(true))
    {
      std::cerr << "Warning: press: wind speed cannot be aggregated in time, modifier ignored\n";
    }
    actual = Modifier::None;
  }
  if (par == kFmiTemperature && rules.temp_not_mean)
    actual = Modifier::None;

  const bool grid = info.IsGrid();

  const NFmiMetTime start(range.start);
  const NFmiMetTime end(range.end);

  if (actual == Modifier::None)
  {
    const NFmiMetTime t(segment_time);
    if (grid)
      result.value = info.InterpolatedValue(lonlat, t);
    else if (info.Time(t))
      result.value = info.FloatValue();
    return result;
  }

  std::unique_ptr<NFmiDataModifier> modif;
  NFmiDataModifierExtreme* extreme = nullptr;
  switch (actual)
  {
    case Modifier::Min:
      modif.reset(new NFmiDataModifierMin);
      extreme = static_cast<NFmiDataModifierExtreme*>(modif.get());
      break;
    case Modifier::Max:
      modif.reset(new NFmiDataModifierMax);
      extreme = static_cast<NFmiDataModifierExtreme*>(modif.get());
      break;
    case Modifier::Sum:
      modif.reset(new NFmiDataModifierSum);
      break;
    case Modifier::Mean:
      modif.reset(new NFmiDataModifierAvg);
      break;
    case Modifier::None:
      throw Fmi::Exception(BCP, "Internal error: no time aggregation modifier");
  }
  if (!modif)
    throw Fmi::Exception(BCP, "Internal error: unknown time aggregation modifier");
  // As in qdpress, a missing hour makes the result missing unless AllowMissing is declared
  modif->SetMissingAllowed(rules.allow_missing);

  if (grid)
    info.CalcInterpolatedTimeData(modif.get(), start, end, lonlat);
  else if (extreme)
    info.CalcTimeDataWithExtremeTime(extreme, start, end);
  else
    info.CalcTimeData(modif.get(), start, end);

  result.value = modif->CalculationResult();
  if (result.value == kFloatMissing)
    return result;
  // Gridded interpolated time data never records the extreme time in newbase (the modifier
  // keeps its default-constructed, i.e. current, time), so only point data reports one
  if (extreme && !grid)
    result.extreme_time = extremeTime(*extreme);
  return result;
}
}  // namespace

AggregateResult aggregateTime(NFmiFastQueryInfo& info,
                              const NFmiPoint& lonlat,
                              Modifier m,
                              const TimeRange& range,
                              const Fmi::DateTime& segment_time,
                              const ParamRules& rules)
{
  if (!info.IsGrid() && !info.NearestLocation(NFmiLocation(lonlat)))
    return AggregateResult{kFloatMissing, std::nullopt};
  return aggregateHere(info, lonlat, m, range, segment_time, rules);
}

AggregateResult aggregateStationTime(NFmiFastQueryInfo& info,
                                     Modifier m,
                                     const TimeRange& range,
                                     const Fmi::DateTime& segment_time,
                                     const ParamRules& rules)
{
  if (info.IsGrid())
    throw Fmi::Exception(BCP, "aggregateStationTime requires point data");
  return aggregateHere(info, info.LatLon(), m, range, segment_time, rules);
}

bool extremeHasPlace(FmiParameterName theParam, float theValue)
{
  return theParam != kFmiPrecipitationAmount || theValue > 0;
}

bool dataAtTime(NFmiFastQueryInfo& info,
                const Fmi::DateTime& time,
                const std::optional<NFmiPoint>& lonlat,
                DataRequire require)
{
  try
  {
    if (!info.Time(NFmiMetTime(time)))
      return false;
    if (require == DataRequire::Time)
      return true;

    if (lonlat)
    {
      if (info.IsGrid())
        return info.InterpolatedValue(*lonlat) != kFloatMissing;
      return info.NearestLocation(NFmiLocation(*lonlat)) && info.FloatValue() != kFloatMissing;
    }

    // The first valid value is enough
    for (info.ResetLocation(); info.NextLocation();)
      if (info.FloatValue() != kFloatMissing)
        return true;
    return false;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

AreaExtreme areaExtreme(NFmiFastQueryInfo& info, Modifier m, const Fmi::DateTime& time)
{
  if (m != Modifier::Min && m != Modifier::Max)
    throw Fmi::Exception(BCP, "areaExtreme requires a Min or Max modifier");

  AreaExtreme result{kFloatMissing, std::nullopt};

  if (!info.Time(NFmiMetTime(time)))
    return result;

  std::unique_ptr<NFmiDataModifierExtremePlace> modif;
  if (m == Modifier::Min)
    modif.reset(new NFmiDataModifierMinPlace);
  else
    modif.reset(new NFmiDataModifierMaxPlace);
  modif->SetMissingAllowed(true);

  info.CalcLocationDataWithExtremePlace(modif.get());
  result.value = modif->CalculationResult();

  const auto par = static_cast<FmiParameterName>(info.Param().GetParamIdent());
  if (result.value != kFloatMissing && extremeHasPlace(par, result.value))
    result.place = modif->GetLocation();
  return result;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
