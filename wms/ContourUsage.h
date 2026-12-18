// ======================================================================
/*!
 * \brief Usage statistics of contouring recipes
 *
 * A recipe is everything that defines a contoured field except the time
 * and the bounding box: the data source and producer, the parameter and
 * level, the spatial reference and the contouring options. Precontouring
 * (see docs/precontouring.md) uses the statistics to select the recipes
 * worth contouring over the full grid as soon as new data arrives.
 *
 * The request rate, contouring cost and lead time histogram of each
 * recipe decay exponentially so that the statistics follow changes in
 * usage. The tracker is thread safe and keeps a bounded number of
 * recipes, dropping the least used ones.
 */
// ======================================================================

#pragma once

#include <engines/contour/Options.h>
#include <macgyver/DateTime.h>
#include <array>
#include <ctime>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace SmartMet
{
namespace Spine
{
class Table;
}  // namespace Spine

namespace Plugin
{
namespace Dali
{
namespace GridNative
{
struct Spec;
}  // namespace GridNative

struct ContourRecipe
{
  std::string type;      // isoband or isoline
  std::string source;    // querydata or grid
  std::string producer;  // the resolved producer name
  std::string parameter;
  std::optional<double> level;
  std::string crs;               // for reporting, e.g. EPSG:3857
  std::size_t crs_hash = 0;      // Fmi::SpatialReference::hashValue()
  std::size_t options_hash = 0;  // see ContourRecipe::optionsHash()

  // Why the recipe cannot be precontoured, empty if it can be
  std::string ineligible;

  // Recorded by the internal request of a forced layer. Not part of the hash. Once
  // set the flag sticks, and the recipe is never dropped from the statistics.
  bool forced = false;

  // The contouring options of a request with the time and bounding box
  // cleared, for precontouring the recipe. Not part of the hash.
  std::shared_ptr<const Engine::Contour::Options> options;

  // What the query server must fetch for a grid recipe, see GridNative.h. Not part of
  // the hash, the recipe hash includes its hash.
  std::shared_ptr<const GridNative::Spec> grid;

  std::size_t hash() const;

  // The hash without the spatial reference: recipes differing only by the
  // spatial reference share the request statistics for selecting them
  std::size_t baseHash() const;

  // Hash of the contouring options which do not depend on the bounding box
  // or the time. Subdivision is excluded since the precontoured cache never
  // uses it. A minimum area in pixels depends on the bounding box, hence
  // such options make the recipe ineligible instead.
  static std::size_t optionsHash(const Engine::Contour::Options& theOptions);
};

class ContourUsage
{
 public:
  // Lead time histogram: hourly bins from MinLeadHour to MaxLeadHour, values
  // outside the range are counted in the first or last bin
  static constexpr int MinLeadHour = -72;
  static constexpr int MaxLeadHour = 360;
  static constexpr std::size_t LeadBins = MaxLeadHour - MinLeadHour + 1;

  struct Summary
  {
    ContourRecipe recipe;
    double rate = 0;        // requests per hour
    double cost = 0;        // average contouring time in milliseconds
    double score = 0;       // rate * cost, milliseconds of contouring per hour
    std::size_t count = 0;  // total requests since the recipe was first seen
    std::time_t last_used = 0;
    // Shortest range of lead hours covering the requested fraction of the requests
    int lead_first = 0;
    int lead_last = 0;
  };

  explicit ContourUsage(std::size_t theMaxRecipes = 2000, double theHalfLife = 3600);

  ContourUsage(const ContourUsage&) = delete;
  ContourUsage& operator=(const ContourUsage&) = delete;
  ContourUsage(ContourUsage&&) = delete;
  ContourUsage& operator=(ContourUsage&&) = delete;

  // Record one request of the recipe. The lead time is the valid time
  // minus the origin time of the data in hours. The cost is the time taken
  // by the contouring in milliseconds, or empty if the contours came from the
  // precontoured store. Such requests count in the rate but not in the cost,
  // or precontoured recipes would soon look cheap.
  void record(const ContourRecipe& theRecipe, double theLeadHours, std::optional<double> theCost);

  // Same with the clock given, for tests
  void record(const ContourRecipe& theRecipe,
              double theLeadHours,
              std::optional<double> theCost,
              std::time_t theTime);

  // Recipes sorted by descending score. The lead time range covers the
  // given fraction of the requests.
  std::vector<Summary> summaries(double theCoverage = 0.95) const;
  std::vector<Summary> summaries(double theCoverage, std::time_t theTime) const;

  std::unique_ptr<Spine::Table> table(double theCoverage = 0.95) const;

  std::size_t size() const;

 private:
  struct Entry
  {
    ContourRecipe recipe;
    std::time_t updated = 0;  // time of the last decay
    double requests = 0;      // decayed request count
    double contourings = 0;   // decayed count of the requests with a cost
    double cost = 0;          // decayed sum of contouring times
    std::size_t count = 0;
    std::array<float, LeadBins> leads{};  // decayed lead time histogram
  };

  struct Shard
  {
    mutable std::mutex mutex;
    std::unordered_map<std::size_t, Entry> entries;
  };

  static constexpr std::size_t NumShards = 16;

  double decay(std::time_t theFrom, std::time_t theTo) const;

  std::size_t itsMaxPerShard;
  double itsTau;  // half life / ln 2 in seconds
  std::array<Shard, NumShards> itsShards;
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
