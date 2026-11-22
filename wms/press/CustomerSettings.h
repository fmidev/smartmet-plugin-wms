// ======================================================================
/*!
 * \brief Per-customer press switches and variables
 *
 * The file named by press.settings (relative to the customer directory) replaces the global
 * qdpress inc/season_status.txt:
 *
 *   {"switches": {"snow_season": {"value": "on", "default_dates": ["0111-3004"]}},
 *    "variables": {"H": 0.04}}
 */
// ======================================================================

#pragma once

#include <macgyver/DateTime.h>
#include <cstddef>
#include <map>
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
// A ddmm-ddmm range as month*100+day pairs, inclusive, may wrap the year
using DayRange = std::pair<int, int>;

// Parse "ddmm-ddmm". Throws on bad syntax or impossible dates.
DayRange parseDayRange(const std::string& theRange);

// True if the date is in any of the ranges
bool inDayRanges(const std::vector<DayRange>& theRanges, const Fmi::Date& theDay);

class CustomerSettings
{
 public:
  // Missing file means empty settings. Throws naming the file if it cannot be parsed.
  static CustomerSettings load(const std::string& thePath);

  // The value of the switch on the given day. "on" and "off" are used as is; "default" or no
  // value means the switch's default_dates, if given, else off. The built-in default of
  // "winter_time" without default_dates is "no daylight saving time on the day in theTz".
  bool switchOn(const std::string& theName,
                const Fmi::Date& theDay,
                const std::string& theTz = "UTC") const;

  // qdpress $# variables
  std::optional<double> variable(const std::string& theName) const;

  // Includes the path and the modification time and size of the file
  std::size_t hash_value() const;

 private:
  enum class Value
  {
    On,
    Off,
    Default
  };

  struct Switch
  {
    Value value = Value::Default;
    std::vector<DayRange> default_dates;
  };

  std::map<std::string, Switch> itsSwitches;
  std::map<std::string, double> itsVariables;
  std::string itsPath;
  bool itsExists = false;
  long long itsMtime = 0;
  long long itsSize = 0;
};

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
