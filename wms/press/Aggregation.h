// ======================================================================
/*!
 * \brief Time aggregation over querydata
 *
 * Port of the non-area branches of NFmiParamRect::FloatValue.
 */
// ======================================================================

#pragma once

#include "TimeWindow.h"
#include <macgyver/DateTime.h>
#include <newbase/NFmiLocation.h>
#include <newbase/NFmiPoint.h>
#include <optional>

class NFmiFastQueryInfo;

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
enum class Modifier
{
  None,
  Min,
  Max,
  Mean,
  Sum
};

struct ParamRules
{
  bool temp_not_mean = false;
  bool allow_missing = false;  // qdpress AllowMissing: aggregate despite missing hours
};

struct AggregateResult
{
  float value;
  std::optional<Fmi::DateTime> extreme_time;
};

// info must already have the wanted parameter active. For point data the station nearest to
// lonlat is used.
AggregateResult aggregateTime(NFmiFastQueryInfo& info,
                              const NFmiPoint& lonlat,
                              Modifier m,
                              const TimeRange& range,
                              const Fmi::DateTime& segment_time,
                              const ParamRules& rules);

// As aggregateTime, but for point data at the current location of info (no nearest station
// search, so stations at the same coordinates stay apart). Throws for gridded data.
AggregateResult aggregateStationTime(NFmiFastQueryInfo& info,
                                     Modifier m,
                                     const TimeRange& range,
                                     const Fmi::DateTime& segment_time,
                                     const ParamRules& rules);

struct AreaExtreme
{
  float value;
  std::optional<NFmiLocation> place;
};

// Min/max over all stations of point data at the given time, with the station where it occurs
// (qdpress AreaMaximum/AreaMinimum). info must have the wanted parameter active. m must be Min
// or Max. place is empty if the value is missing or, for precipitation, not positive.
AreaExtreme areaExtreme(NFmiFastQueryInfo& info, Modifier m, const Fmi::DateTime& time);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
