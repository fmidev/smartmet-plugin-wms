#include "press/ChartObservations.h"
#include <cmath>
#include <variant>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
ObservationDays observationDays(const SmartMet::TimeSeries::TimeSeries& theValues)
{
  ObservationDays result;
  for (const auto& tv : theValues)
  {
    const auto& v = static_cast<const SmartMet::TimeSeries::Value_&>(tv.value);
    double value;
    if (const auto* d = std::get_if<double>(&v))
      value = *d;
    else if (const auto* i = std::get_if<int>(&v))
      value = *i;
    else
      continue;
    if (!std::isfinite(value))
      continue;
    result.emplace(tv.time.utc_time().date(), value);  // the first value of a date wins
  }
  return result;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
