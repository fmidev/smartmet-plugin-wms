// ======================================================================
// Small in-memory querydata for press unit tests.
// ======================================================================

#pragma once

#include <macgyver/DateTime.h>
#include <newbase/NFmiFastQueryInfo.h>
#include <newbase/NFmiGrid.h>
#include <newbase/NFmiLatLonArea.h>
#include <newbase/NFmiLocationBag.h>
#include <newbase/NFmiMetTime.h>
#include <newbase/NFmiParamBag.h>
#include <newbase/NFmiParamDescriptor.h>
#include <newbase/NFmiQueryData.h>
#include <newbase/NFmiQueryDataUtil.h>
#include <newbase/NFmiStation.h>
#include <newbase/NFmiTimeBag.h>
#include <newbase/NFmiTimeDescriptor.h>
#include <newbase/NFmiVPlaceDescriptor.h>
#include <functional>
#include <memory>

namespace SynthData
{
// Holds the data and a fast info over it
struct Data
{
  std::unique_ptr<NFmiQueryData> data;
  std::unique_ptr<NFmiFastQueryInfo> info;
};

// value(paramIndex, hour, locationIndex); return kFloatMissing for missing
using ValueFunction = std::function<float(int hour, unsigned long location)>;

inline Data build(const NFmiHPlaceDescriptor& places, const ValueFunction& f)
{
  const NFmiMetTime t1(Fmi::DateTime(Fmi::Date(2026, 11, 21), Fmi::Hours(0)), 1);
  const NFmiMetTime t2(Fmi::DateTime(Fmi::Date(2026, 11, 21), Fmi::Hours(23)), 1);
  NFmiTimeBag times(t1, t2, NFmiTimePerioid(60));
  NFmiTimeDescriptor tdesc(t1, times);

  FmiParameterName pars[] = {kFmiTemperature, kFmiTotalWindMS, kFmiPrecipitationAmount};
  NFmiParamBag bag(pars, 3);
  NFmiParamDescriptor pdesc(bag);

  NFmiVPlaceDescriptor vdesc;
  NFmiQueryInfo qi(pdesc, tdesc, places, vdesc);

  Data d;
  d.data.reset(NFmiQueryDataUtil::CreateEmptyData(qi));
  d.info.reset(new NFmiFastQueryInfo(d.data.get()));

  auto& info = *d.info;
  for (info.ResetParam(); info.NextParam();)
    for (info.ResetLocation(); info.NextLocation();)
    {
      unsigned long loc = info.LocationIndex();
      for (info.ResetTime(); info.NextTime();)
      {
        int hour = info.Time().GetHour();
        info.FloatValue(f(hour, loc));
      }
    }
  info.FirstParam();
  return d;
}

// 2x2 grid, value constant in space
inline Data grid(const ValueFunction& f)
{
  NFmiLatLonArea area(NFmiPoint(20, 60), NFmiPoint(21, 61));
  NFmiGrid g(&area, 2, 2);
  return build(NFmiHPlaceDescriptor(g), f);
}

// Two stations: station 0 at (25,60), station 1 at (26,61)
inline Data points(const ValueFunction& f)
{
  NFmiStation stations[] = {NFmiStation(1, "A", 25.0, 60.0), NFmiStation(2, "B", 26.0, 61.0)};
  NFmiLocationBag bag(stations, 2);
  return build(NFmiHPlaceDescriptor(bag), f);
}
}  // namespace SynthData

namespace SynthData
{
// Three stations A, B, C (ids 1..3); value given per station index at all hours
inline Data threeStations(const ValueFunction& f)
{
  NFmiStation stations[] = {NFmiStation(1, "A", 25.0, 60.0),
                            NFmiStation(2, "B", 26.0, 61.0),
                            NFmiStation(3, "C", 27.0, 62.0)};
  NFmiLocationBag bag(stations, 3);
  return build(NFmiHPlaceDescriptor(bag), f);
}
}  // namespace SynthData
