// ======================================================================
/*!
 * \brief Press conditions of layers and views
 *
 * Replaces the qdpress #ifConditionDateDDMM-DDMM, #ifSnowPeriod, #ifConditionHourN,
 * #ifWinterTime and weekday conditions:
 *
 *   "condition": {"weekdays": [2, 4], "dates": ["3103-2909"], "min_run_hour": 14,
 *                 "switch": "snow_season", "not": false, "on": "run",
 *                 "data": {"producer": "pal_skandinavia", "parameter": "Temperature",
 *                          "day": -1, "hour": 18}}
 *
 * All given parts must hold; "not": true negates the result.
 */
// ======================================================================

#pragma once

#include "press/Aggregation.h"
#include "press/CustomerSettings.h"
#include <json/forwards.h>
#include <macgyver/DateTime.h>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// Data availability: the producer's querydata has the exact time and (with require "value") a
// non-missing value of the parameter at the given local time of a day relative to the product day
struct DataCondition
{
  std::string producer;
  std::string parameter;
  int day = 0;                                        // relative to the product day
  int hour = 0;                                       // 0-23 wall clock hour in hour_tz
  std::string hour_tz;                                // zone of hour, empty: press.tz
  std::optional<std::pair<double, double>> location;  // longitude, latitude; default any
  DataRequire require = DataRequire::Value;           // a value, or just the time

  // Throws on unknown keys and bad values
  static DataCondition parse(const Json::Value& theJson);

  std::size_t hash_value() const;
};

// The day the weekdays and dates refer to: the product day (including the day shift) or the run
// day (qdpress evaluates its weekday and date directives on the run day; -s shifts data days only)
enum class ConditionDay
{
  Product,
  Run
};

struct ConditionContext
{
  Fmi::Date product_day;                       // product day including the day shift
  Fmi::Date run_day;                           // day of the run time in the product time zone
  int run_hour = 0;                            // hour of the run time in the product time zone
  const CustomerSettings* settings = nullptr;  // nullptr means empty settings
  std::string tz = "UTC";                      // product time zone (winter_time default)
  std::optional<bool> data_available;          // result of the data condition, if it has one
};

struct Condition
{
  std::optional<std::vector<int>> weekdays;  // 1=Mon..7=Sun
  std::vector<DayRange> dates;               // inclusive, may wrap the year; any matches
  std::optional<int> min_run_hour;           // run hour >= N
  std::optional<std::string> switch_name;    // snow_season, winter_time, summer, ...
  std::optional<DataCondition> data;         // data availability
  bool negate = false;
  ConditionDay on = ConditionDay::Product;   // day of weekdays and dates

  // Throws on unknown keys and bad values
  static Condition parse(const Json::Value& theJson);

  bool holds(const ConditionContext& theContext) const;

  // True if the result depends on the product day
  bool usesDay() const
  {
    return ((weekdays || !dates.empty()) && on == ConditionDay::Product) || switch_name || data;
  }

  // True if the result depends on the run day
  bool usesRunDay() const { return (weekdays || !dates.empty()) && on == ConditionDay::Run; }

  std::size_t hash_value() const;
};

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
