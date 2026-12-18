// ======================================================================
/*!
 * \brief Precontoured full grid isobands and isolines
 *
 * The contours of a recipe (see ContourUsage.h) calculated over the full
 * grid of a model for one valid time. Requests clip them with their
 * bounding box instead of contouring the data themselves.
 *
 * Each stored geometry comes with the envelopes of its paths (the rings of
 * polygons, the linestrings of lines), so that requests can skip the paths
 * outside their bounding box without walking through their points.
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
#include <ogr_core.h>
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

  // Long paths are also divided into chunks of this many points with their own envelopes
  static constexpr std::size_t ChunkSize = 64;

  struct Path
  {
    OGREnvelope envelope;
    std::size_t first_chunk = 0;  // position in Index::chunks
    std::size_t chunk_count = 0;  // zero for short paths
    double area = 0;              // signed area of a long ring, zero otherwise
  };

  // The paths of a geometry in their order: for polygons the exterior ring and then the
  // holes of each polygon, for lines the linestrings. Other geometry types have no paths.
  struct Index
  {
    std::vector<Path> paths;
    std::vector<OGREnvelope> chunks;
  };

  // The geometries and the indexes of their paths
  struct Stored
  {
    explicit Stored(Geometries theGeometries);

    Geometries geometries;
    std::vector<Index> index;  // one per geometry
  };
  using StoredPtr = std::shared_ptr<const Stored>;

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
  StoredPtr find(std::size_t theKey);

  // Does not count as a hit or miss and does not affect the LRU order
  bool contains(std::size_t theKey) const;

  // Insert, evicting the least recently used entries to fit the budget.
  // Geometries larger than the whole budget are not stored.
  void insert(std::size_t theKey, std::size_t theModelHash, StoredPtr theStored);

  // Remove all entries of a model
  void removeModel(std::size_t theModelHash);

  // Remove the entries of all models but the given ones
  void retainModels(const std::set<std::size_t>& theModelHashes);

  Statistics statistics() const;

  // Size estimate of the geometries in bytes
  static std::size_t bytes(const Stored& theStored);

  // The optional disk store behind the memory store, set before use
  void setDisk(std::shared_ptr<PrecontourDiskStore> theDisk) { itsDisk = std::move(theDisk); }
  PrecontourDiskStore* disk() const { return itsDisk.get(); }

 private:
  struct Entry
  {
    StoredPtr geometries;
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
