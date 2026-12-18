// ======================================================================
/*!
 * \brief Precontoured full grid isobands and isolines
 *
 * The contours of a recipe (see ContourUsage.h) calculated over the full
 * grid of a model for one valid time. Requests clip them with their
 * bounding box instead of contouring the data themselves.
 *
 * The store is an LRU cache with a budget in bytes. The entries of a model
 * can be removed all at once when the model is removed from the engine or
 * replaced by newer data.
 */
// ======================================================================

#pragma once

#include <gis/Types.h>
#include <macgyver/DateTime.h>
#include <cstddef>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <set>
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
class PrecontourDiskStore;

class PrecontourStore
{
 public:
  using Geometries = std::vector<OGRGeometryPtr>;
  using GeometriesPtr = std::shared_ptr<const Geometries>;

  struct Statistics
  {
    std::size_t entries = 0;
    std::size_t bytes = 0;
    std::size_t max_bytes = 0;
    std::size_t models = 0;
    std::size_t hits = 0;
    std::size_t misses = 0;
    std::size_t inserts = 0;
    std::size_t evictions = 0;
  };

  explicit PrecontourStore(std::size_t theMaxBytes);

  PrecontourStore(const PrecontourStore&) = delete;
  PrecontourStore& operator=(const PrecontourStore&) = delete;
  PrecontourStore(PrecontourStore&&) = delete;
  PrecontourStore& operator=(PrecontourStore&&) = delete;

  // The key of the contours of a recipe for the model providing the given time
  static std::size_t key(std::size_t theModelHash,
                         std::size_t theRecipeHash,
                         const Fmi::DateTime& theTime);

  // Returns an empty pointer if not found. Counts hits and misses.
  GeometriesPtr find(std::size_t theKey);

  // Does not count as a hit or miss and does not affect the LRU order
  bool contains(std::size_t theKey) const;

  // Insert, evicting the least recently used entries to fit the budget.
  // Geometries larger than the whole budget are not stored.
  void insert(std::size_t theKey, std::size_t theModelHash, GeometriesPtr theGeometries);

  // Remove all entries of a model
  void removeModel(std::size_t theModelHash);

  // Remove the entries of all models but the given ones
  void retainModels(const std::set<std::size_t>& theModelHashes);

  Statistics statistics() const;

  // Size estimate of the geometries in bytes
  static std::size_t bytes(const Geometries& theGeometries);

  // The optional disk store behind the memory store, set before use
  void setDisk(std::shared_ptr<PrecontourDiskStore> theDisk) { itsDisk = std::move(theDisk); }
  PrecontourDiskStore* disk() const { return itsDisk.get(); }

 private:
  struct Entry
  {
    GeometriesPtr geometries;
    std::size_t model = 0;
    std::size_t bytes = 0;
    std::list<std::size_t>::iterator lru;  // position in itsLRU
  };

  void erase(std::unordered_map<std::size_t, Entry>::iterator theEntry);

  std::shared_ptr<PrecontourDiskStore> itsDisk;
  mutable std::mutex itsMutex;
  std::size_t itsMaxBytes;
  std::size_t itsBytes = 0;
  std::unordered_map<std::size_t, Entry> itsEntries;
  std::list<std::size_t> itsLRU;  // most recently used first
  std::map<std::size_t, std::set<std::size_t>> itsModelKeys;
  std::size_t itsHits = 0;
  std::size_t itsMisses = 0;
  std::size_t itsInserts = 0;
  std::size_t itsEvictions = 0;
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
