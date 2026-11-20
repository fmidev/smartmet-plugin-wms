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

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
