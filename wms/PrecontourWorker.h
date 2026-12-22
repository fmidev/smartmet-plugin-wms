// ======================================================================
/*!
 * \brief Precontours querydata as it arrives, see docs/precontouring.md
 *
 * A listener registered to the querydata engine merely records which
 * producers have new data and wakes up the scheduler thread, so that the
 * engine can continue immediately. The scheduler selects the recipes worth
 * precontouring from the usage statistics and queues a job for each
 * (recipe, time) whose contours are not yet stored. A small pool of low
 * priority threads contours the full grids into the memory store.
 *
 * Requests never wait for precontouring: until the contours are stored
 * requests contour their own bounding boxes as usual.
 */
// ======================================================================

#pragma once

#include "Config.h"
#include "ContourUsage.h"
#include "PrecontourDiskStore.h"
#include "PrecontourQueue.h"
#include "PrecontourSelection.h"
#include "PrecontourStore.h"
#include <macgyver/AtomicSharedPtr.h>
#include <macgyver/DateTime.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace SmartMet
{
namespace Engine
{
namespace Contour
{
class Engine;
}
namespace Querydata
{
class Engine;
struct DataEvent;
}  // namespace Querydata
namespace Grid
{
class Engine;
struct DataEvent;
}  // namespace Grid
}  // namespace Engine

namespace Spine
{
class Table;
}

namespace Plugin
{
namespace Dali
{
// Resolves producer aliases to the producer names used by the querydata engine
class ProducerAliases
{
 public:
  explicit ProducerAliases(const Engine::Querydata::Engine* theEngine);

  // The producer name for the name or alias, or the name itself if unknown. Never throws.
  std::string resolve(const std::string& theName) const;

 private:
  using Aliases = std::map<std::string, std::string>;

  void refresh() const;

  const Engine::Querydata::Engine* itsEngine;
  mutable Fmi::AtomicSharedPtr<const Aliases> itsAliases;
  mutable std::atomic<std::time_t> itsUpdateTime{0};
  mutable std::mutex itsRefreshMutex;
};

// Services of the plugin used by the worker
struct PrecontourHooks
{
  // The definition and hash of a WMS spatial reference name
  CrsResolver resolveCRS;

  // Make the internal request which records the recipes of a forced layer.
  // Returns false on failure.
  std::function<bool(const std::string& theLayer, const std::string& theCRS)> requestForced;

  // Identifies the binaries producing the contours, the disk store is emptied if it changes
  std::string diskVersion;
};

class PrecontourWorker
{
 public:
  struct Statistics
  {
    std::size_t events = 0;           // data events received
    std::size_t rounds = 0;           // selection rounds
    std::size_t queued = 0;           // jobs queued
    std::size_t done = 0;             // jobs contoured and stored
    std::size_t cancelled = 0;        // jobs dropped since the data changed
    std::size_t failed = 0;           // jobs failed
    std::size_t busy_waits = 0;       // seconds waited for the load to go down
    double contour_seconds = 0;       // total time used for contouring
    std::size_t queue_length = 0;     // all priorities
    std::size_t requested = 0;        // jobs queued or promoted by requests
    std::size_t requested_full = 0;   // requests not queued since the queue was full
    std::size_t backed_off = 0;       // jobs not queued since they failed recently
    PrecontourQueue::Counts queue;    // current state of the queue
    std::size_t recipes = 0;          // recipes selected in the last round
    std::size_t forced_requests = 0;  // internal requests for forced layers
    std::size_t forced_failures = 0;
  };

  PrecontourWorker(const PrecontourSettings& theSettings,
                   Engine::Querydata::Engine& theQEngine,
                   const Engine::Contour::Engine& theContourEngine,
                   const ContourUsage* theUsage,
                   PrecontourHooks theHooks,
                   Engine::Grid::Engine* theGridEngine = nullptr);

  ~PrecontourWorker();

  PrecontourWorker(const PrecontourWorker&) = delete;
  PrecontourWorker& operator=(const PrecontourWorker&) = delete;
  PrecontourWorker(PrecontourWorker&&) = delete;
  PrecontourWorker& operator=(PrecontourWorker&&) = delete;

  // Register the data listener and start the threads
  void start();

  // Remove the listener, cancel the queued jobs and join the threads
  void stop();

  PrecontourStore& store() { return itsStore; }

  using Job = PrecontourQueue::Job;

  // Queue a job for a request which found nothing stored. The priority of the job is
  // set to Requested. Never blocks: when the queue is full the request contours its own
  // bounding box. The key is the store key of querydata (Precontour::storeKey) and the
  // job key of grid data (Precontour::gridJobKey), as in the jobs of precontouring.
  PrecontourQueue::Result queueRequested(Job theJob);

  Statistics statistics() const;

  std::unique_ptr<Spine::Table> table() const;

 private:
  void onEvent(const Engine::Querydata::DataEvent& theEvent);
  void onGridEvent(const Engine::Grid::DataEvent& theEvent);
  std::vector<Job> selectGridJobs(const std::string& theProducer,
                                  const std::vector<ContourUsage::Summary>& theSummaries,
                                  std::set<std::size_t>& theLiveModels,
                                  std::size_t& theRecipeCount);
  void gridProducers(std::set<std::string>& theProducers) const;
  bool gridLiveModels(std::set<std::size_t>& theModels) const;
  bool runGrid(const Job& theJob);
  void forgetGridModels(const std::set<std::size_t>& theModels, bool theKeep);
  void schedulerLoop();
  void workerLoop();
  void selectRound(const std::set<std::string>& theProducers,
                   const std::set<std::string>& theGridProducers,
                   bool theFullRound);
  std::vector<Job> selectJobs(const std::string& theProducer,
                              const std::vector<ContourUsage::Summary>& theSummaries,
                              std::set<std::size_t>& theLiveModels,
                              std::size_t& theRecipeCount);
  void requestForcedLayers();
  std::optional<CrsVariant> resolveCRS(const std::string& theName);
  bool run(const Job& theJob);
  bool busy() const;
  bool gridDone(std::size_t theJobKey);
  void persist(const Job& theJob, std::size_t theKey, std::size_t theModelHash);

  const PrecontourSettings itsSettings;
  Engine::Querydata::Engine& itsQEngine;
  const Engine::Contour::Engine& itsContourEngine;
  const ContourUsage* itsUsage;  // null if the statistics are disabled
  const PrecontourHooks itsHooks;
  const PrecontourSelectionSettings itsSelectionSettings;

  // Used only by the scheduler thread
  std::map<std::string, std::optional<CrsVariant>> itsCrsCache;
  std::map<std::string, std::chrono::steady_clock::time_point> itsNextForcedRequest;
  std::optional<std::set<std::size_t>> itsLiveModels;  // from the last full round
  std::shared_ptr<PrecontourDiskStore> itsDisk;

  PrecontourStore itsStore;

  std::size_t itsListenerToken = 0;
  bool itsListening = false;

  Engine::Grid::Engine* itsGridEngine = nullptr;
  std::size_t itsGridListenerToken = 0;
  bool itsGridListening = false;

  // Grid jobs done, by the job key. The store keys of grid data are known only after
  // fetching the values, these keys avoid fetching them again while the contours are
  // still stored.
  struct GridDone
  {
    std::size_t model_hash = 0;
    std::size_t store_key = 0;
  };
  std::mutex itsGridDoneMutex;
  std::unordered_map<std::size_t, GridDone> itsGridDone;

  // Producers with new data, guarded by itsSchedulerMutex
  mutable std::mutex itsSchedulerMutex;
  std::condition_variable itsSchedulerCondition;
  std::set<std::string> itsPendingProducers;
  std::set<std::string> itsPendingGridProducers;
  std::set<std::size_t> itsRemovedModels;

  // Jobs of all priorities. For querydata the key of a job is its store key. For grid
  // data selected jobs use a key for the generation, since the values are not known yet,
  // while requested jobs use the store key of the values the request fetched.
  PrecontourQueue itsQueue;

  std::atomic<bool> itsStopping{false};
  std::thread itsScheduler;
  std::vector<std::thread> itsWorkers;

  mutable std::mutex itsStatisticsMutex;
  Statistics itsStatistics;
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
