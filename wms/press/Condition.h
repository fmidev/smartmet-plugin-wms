// ======================================================================
/*!
 * \brief Press conditions of layers and views
 *
 * Replaces the qdpress #ifConditionDateDDMM-DDMM, #ifSnowPeriod, #ifConditionHourN,
 * #ifWinterTime and weekday conditions:
 *
 *   "condition": {"weekdays": [2, 4], "dates": ["3103-2909"], "min_run_hour": 14,
 *                 "switch": "snow_season", "not": false}
 *
 * All given parts must hold; "not": true negates the result.
 */
// ======================================================================

#pragma once

#include "press/CustomerSettings.h"
#include <json/forwards.h>
#include <macgyver/DateTime.h>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
struct ConditionContext
{
  Fmi::Date product_day;                       // product day including the day shift
  int run_hour = 0;                            // hour of the run time in the product time zone
  const CustomerSettings* settings = nullptr;  // nullptr means empty settings
  std::string tz = "UTC";                      // product time zone (winter_time default)
};

struct Condition
{
  std::optional<std::vector<int>> weekdays;  // 1=Mon..7=Sun
  std::vector<DayRange> dates;               // inclusive, may wrap the year; any matches
  std::optional<int> min_run_hour;           // run hour >= N
  std::optional<std::string> switch_name;    // snow_season, winter_time, summer, ...
  bool negate = false;

  // Throws on unknown keys and bad values
  static Condition parse(const Json::Value& theJson);

  bool holds(const ConditionContext& theContext) const;

  // True if the result depends on the product day
  bool usesDay() const { return weekdays || !dates.empty() || switch_name; }

  std::size_t hash_value() const;
};

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
