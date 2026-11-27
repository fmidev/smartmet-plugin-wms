// ======================================================================
/*!
 * \brief The press layer "repeat": copies of its inner layers over times and positions
 *
 * The JSON side of the layer (docs/press-layers.md 8.9): parsing the keys times, count, grid and
 * copies, the expansion of the time generators, the shift of the times inside a copy and the
 * per-copy overrides. Everything works on Json::Value so that it can be unit tested without a
 * server; the layer itself (BlockLayers.cpp) only adds the absolute time shift and the init.
 */
// ======================================================================

#pragma once

#include <json/json.h>
#include <functional>
#include <set>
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
// The wall clock time of a copy in the zone of the times entries
struct RepeatTime
{
  int day = 0;
  int hour = 12;
};

struct RepeatPlan
{
  std::size_t count = 0;
  std::vector<RepeatTime> times;  // empty: position-only copies
  // The zone of the entries: localtime "utc" or "product" (default), or hour_tz (a zone name)
  std::string localtime = "product";
  std::string hour_tz;
  std::vector<double> x;  // the offset of each copy
  std::vector<double> y;
  std::vector<Json::Value> sets;  // per copy: object "<qid>.<path>" -> value, or null
};

// Parse the keys of a repeat layer (any of them may be null). Throws for bad values, naming the
// layer.
RepeatPlan parseRepeat(const Json::Value& theTimes,
                       const Json::Value& theCount,
                       const Json::Value& theGrid,
                       const Json::Value& theCopies,
                       const std::string& theName);

// The times of the entries of 'times' in order (the zone keys are returned in the plan)
std::vector<RepeatTime> expandRepeatTimes(const Json::Value& theTimes,
                                          std::string& theLocaltime,
                                          std::string& theHourTz,
                                          const std::string& theName);

// Shift an absolute time string by a number of wall clock hours (supplied by the layer: it needs
// the time zone of the entries)
using AbsoluteShift = std::function<std::string(const std::string& theTime, int theHours)>;

// Shift every time inside a layer (and its inner layers) by theHours wall clock hours (relative
// day/hour keys, normalised) and theDays days (keys that are whole days only: chart period).
// Absolute 'time' strings are shifted by theShift. A nested repeat throws.
void shiftLayerTimes(Json::Value& theLayer,
                     int theHours,
                     int theDays,
                     const AbsoluteShift& theShift,
                     const std::string& theName);

// Apply one override "<inner qid>.<dotted key path>": value to the layers of a copy. The qid is
// searched in the layers and their nested layers; the path must exist (array indices as numbers).
void applyRepeatSet(Json::Value& theLayers,
                    const std::string& theKey,
                    const Json::Value& theValue,
                    const std::string& theName);

// The inner layers of every copy, in drawing order: shifted, overridden, renamed
// (<qid>.<inner qid>.<i>) and placed (a group translated by the copy offset when it is not 0,0)
// theIds: the ids the product defines itself (defs, attributes): references to them are never
// renamed, also when they look like an inner qid with a suffix ("url(#map_clip)")
Json::Value expandRepeat(const Json::Value& theLayers,
                         const RepeatPlan& thePlan,
                         const std::string& theQid,
                         const AbsoluteShift& theShift,
                         const std::set<std::string>& theIds = {});

// Nested repeats: at most 1000 copies in all (the product of the counts of the repeats being
// initialised). The guard multiplies the count of a repeat in for the time of its init; it throws
// if the product exceeds the limit.
class RepeatNestingGuard
{
 public:
  RepeatNestingGuard(std::size_t theCount, const std::string& theQid);
  ~RepeatNestingGuard();
  RepeatNestingGuard(const RepeatNestingGuard&) = delete;
  RepeatNestingGuard& operator=(const RepeatNestingGuard&) = delete;

 private:
  std::size_t itsSaved;
};

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
