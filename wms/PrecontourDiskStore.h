// ======================================================================
/*!
 * \brief Disk store of precontoured geometries, see docs/precontouring.md
 *
 * Files are named <path>/<model hash>/<store key>[-f].wkb, where -f marks
 * the contours of forced recipes. Each file holds the WKB of the isobands or
 * isolines of one recipe and time. An index in memory holds the size, the
 * creation time and the access order of each file, since filesystem access
 * times are unreliable.
 *
 * The store reuses its files after a restart if the version string, which
 * identifies the binaries producing the contours, has not changed. Only
 * files and directories named like the store's own are ever deleted.
 */
// ======================================================================

#pragma once

#include "PrecontourStore.h"
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class PrecontourDiskStore
{
 public:
  struct Settings
  {
    std::string path;
    std::size_t max_size = 0;
    unsigned int max_age = 86400;  // seconds
    std::size_t min_free = 0;
    unsigned int grace = 300;  // seconds after opening before data no longer loaded is deleted
  };

  struct Statistics
  {
    bool open = false;
    bool writable = false;
    std::size_t files = 0;
    std::size_t bytes = 0;
    std::size_t models = 0;
    std::size_t reused_files = 0;  // files found when opened
    std::size_t hits = 0;
    std::size_t misses = 0;
    std::size_t writes = 0;
    std::size_t write_failures = 0;
    std::size_t read_failures = 0;
    std::size_t deleted_files = 0;
    std::size_t deleted_bytes = 0;
    std::size_t sweeps = 0;
  };

  PrecontourDiskStore(Settings theSettings, std::string theVersion);

  PrecontourDiskStore(const PrecontourDiskStore&) = delete;
  PrecontourDiskStore& operator=(const PrecontourDiskStore&) = delete;
  PrecontourDiskStore(PrecontourDiskStore&&) = delete;
  PrecontourDiskStore& operator=(PrecontourDiskStore&&) = delete;

  // Scan the directory and rebuild the index. Files of a different version are deleted.
  // Until opened the store finds and writes nothing.
  void open();

  // Returns an empty pointer if not found. The geometries have no spatial reference.
  PrecontourStore::GeometriesPtr find(std::size_t theModelHash, std::size_t theKey);

  bool contains(std::size_t theKey) const;

  // Write the contours unless the free space is too low. Returns true on success.
  bool write(std::size_t theModelHash,
             std::size_t theKey,
             const PrecontourStore::Geometries& theGeometries,
             bool theForced);

  // Delete the files of a model
  void removeModel(std::size_t theModelHash);

  // Delete expired files, the files of models no longer loaded (if known and the grace
  // period after opening has passed), and the least recently used files while the size
  // limit is exceeded. Then check the free space.
  void sweep(const std::optional<std::set<std::size_t>>& theLiveModels);

  Statistics statistics() const;

  // File format, exposed for tests
  static std::string serialize(const PrecontourStore::Geometries& theGeometries);
  static PrecontourStore::Geometries deserialize(const std::string& theData);

 private:
  struct FileInfo
  {
    std::size_t model = 0;
    std::size_t bytes = 0;
    std::time_t created = 0;
    std::uint64_t accessed = 0;  // access sequence number for the LRU order
    bool forced = false;
  };

  std::string modelDir(std::size_t theModelHash) const;
  std::string fileName(std::size_t theModelHash, std::size_t theKey, bool theForced) const;
  void deleteFiles(const std::vector<std::size_t>& theKeys);
  void deleteModelDirectory(std::size_t theModelHash);
  void checkFreeSpace();

  const Settings itsSettings;
  const std::string itsVersion;

  mutable std::mutex itsMutex;
  std::atomic<bool> itsOpen{false};
  std::atomic<bool> itsWritable{false};
  std::time_t itsOpenTime = 0;
  std::uint64_t itsSequence = 0;  // files found at startup are ordered by their age
  std::unordered_map<std::size_t, FileInfo> itsFiles;
  std::map<std::size_t, std::set<std::size_t>> itsModelKeys;
  std::size_t itsBytes = 0;
  Statistics itsCounters;  // the counters only
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
