#include "PrecontourWorker.h"
#include "GridNative.h"
#include "Precontour.h"
#include <engines/contour/Engine.h>
#include <engines/grid/DataEvent.h>
#include <engines/grid/Engine.h>
#include <engines/querydata/DataEvent.h>
#include <engines/querydata/Engine.h>
#include <fmt/format.h>
#include <gis/SpatialReference.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/TimeParser.h>
#include <spine/Table.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <unistd.h>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
// Seconds between refreshes of the producer aliases
constexpr std::time_t AliasRefreshInterval = 60;

// Maximum number of queued forced and selected jobs. Further jobs are selected in later
// rounds.
constexpr std::size_t MaxQueuedJobs = 10000;

// A failed job is not queued again for this long
constexpr std::chrono::seconds FailureBackoff{60};

PrecontourQueue::Settings queue_settings(const PrecontourSettings& theSettings)
{
  PrecontourQueue::Settings settings;
  settings.max_jobs = MaxQueuedJobs;
  settings.max_requested = theSettings.triggered.queue;
  settings.failure_backoff = FailureBackoff;
  return settings;
}

// Lower the priority of the calling thread
void lower_thread_priority()
{
  // On Linux the nice value is per thread
  const auto tid = static_cast<id_t>(syscall(SYS_gettid));
  if (setpriority(PRIO_PROCESS, tid, 19) != 0)
    std::cerr << "Warning: failed to lower the priority of a precontouring thread\n";
}

double load_limit(double theMaxLoad)
{
  if (theMaxLoad > 0)
    return theMaxLoad;
  return std::max(1U, std::thread::hardware_concurrency());
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Producer alias resolution
 */
// ----------------------------------------------------------------------

ProducerAliases::ProducerAliases(const Engine::Querydata::Engine* theEngine) : itsEngine(theEngine)
{
}

void ProducerAliases::refresh() const
{
  std::unique_lock<std::mutex> lock(itsRefreshMutex, std::try_to_lock);
  if (!lock.owns_lock())
    return;  // someone else is refreshing, use the old map meanwhile

  auto aliases = std::make_shared<Aliases>();
  for (const auto& producer : itsEngine->producers())
  {
    const auto config = itsEngine->getProducerConfig(producer);
    for (const auto& alias : config.aliases)
      aliases->emplace(alias, producer);
  }
  // Producer names take precedence over aliases as in the engine
  for (const auto& producer : itsEngine->producers())
    (*aliases)[producer] = producer;

  itsAliases.store(aliases);
  itsUpdateTime = std::time(nullptr);
}

std::string ProducerAliases::resolve(const std::string& theName) const
{
  try
  {
    if (itsEngine == nullptr)
      return theName;

    if (std::time(nullptr) - itsUpdateTime.load() >= AliasRefreshInterval || !itsAliases.load())
      refresh();

    const auto aliases = itsAliases.load();
    if (!aliases)
      return theName;

    auto pos = aliases->find(theName);
    return (pos != aliases->end() ? pos->second : theName);
  }
  catch (...)
  {
    return theName;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Constructor
 */
// ----------------------------------------------------------------------

PrecontourWorker::PrecontourWorker(const PrecontourSettings& theSettings,
                                   Engine::Querydata::Engine& theQEngine,
                                   const Engine::Contour::Engine& theContourEngine,
                                   const ContourUsage* theUsage,
                                   PrecontourHooks theHooks,
                                   Engine::Grid::Engine* theGridEngine)
    : itsSettings(theSettings),
      itsQEngine(theQEngine),
      itsContourEngine(theContourEngine),
      itsUsage(theUsage),
      itsHooks(std::move(theHooks)),
      itsSelectionSettings{theSettings.score_threshold,
                           theSettings.crs_threshold,
                           theSettings.max_recipes_per_producer,
                           theSettings.crs_default},
      itsStore(theSettings.max_memory),
      // Requests contour grid data in the native grid only if enabled, otherwise they
      // would never use the contours
      itsGridEngine(theSettings.native_grid ? theGridEngine : nullptr),
      itsQueue(queue_settings(theSettings))
{
  if (theSettings.disk.enabled)
  {
    PrecontourDiskStore::Settings disk;
    disk.path = theSettings.disk.path;
    disk.max_size = theSettings.disk.max_size;
    disk.max_age = theSettings.disk.max_age;
    disk.min_free = theSettings.disk.min_free;
    disk.grace = theSettings.disk.cleanup_interval;
    itsDisk = std::make_shared<PrecontourDiskStore>(disk, itsHooks.diskVersion);
    itsStore.setDisk(itsDisk);
  }
}

PrecontourWorker::~PrecontourWorker()
{
  try
  {
    stop();
  }
  catch (...)
  {
    Fmi::Exception(BCP, "Failed to stop precontouring", nullptr).printError();
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Start listening to data events and start the threads
 */
// ----------------------------------------------------------------------

void PrecontourWorker::start()
{
  try
  {
    itsScheduler = std::thread([this] { schedulerLoop(); });
    for (unsigned int i = 0; i < itsSettings.threads; i++)
      itsWorkers.emplace_back([this] { workerLoop(); });

    // The replay announces the data already loaded
    itsListenerToken = itsQEngine.addDataListener([this](const Engine::Querydata::DataEvent& event)
                                                  { onEvent(event); });
    itsListening = true;

    if (itsGridEngine != nullptr)
    {
      itsGridListenerToken = itsGridEngine->addDataListener(
          [this](const Engine::Grid::DataEvent& event) { onGridEvent(event); });
      itsGridListening = true;
    }
  }
  catch (...)
  {
    stop();
    throw Fmi::Exception::Trace(BCP, "Failed to start precontouring");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Stop the threads
 */
// ----------------------------------------------------------------------

void PrecontourWorker::stop()
{
  if (itsListening)
  {
    itsQEngine.removeDataListener(itsListenerToken);
    itsListening = false;
  }
  if (itsGridListening)
  {
    itsGridEngine->removeDataListener(itsGridListenerToken);
    itsGridListening = false;
  }

  itsStopping = true;
  {
    std::scoped_lock lock(itsSchedulerMutex);
    itsSchedulerCondition.notify_all();
  }
  itsQueue.stop();

  if (itsScheduler.joinable())
    itsScheduler.join();
  for (auto& worker : itsWorkers)
    if (worker.joinable())
      worker.join();
  itsWorkers.clear();
}

// ----------------------------------------------------------------------
/*!
 * \brief Data event listener: record the event and return immediately
 */
// ----------------------------------------------------------------------

void PrecontourWorker::onEvent(const Engine::Querydata::DataEvent& theEvent)
{
  {
    std::scoped_lock lock(itsSchedulerMutex);
    if (theEvent.type == Engine::Querydata::DataEvent::Type::Added)
      itsPendingProducers.insert(theEvent.producer);
    else
      itsRemovedModels.insert(theEvent.hash);
  }
  {
    std::scoped_lock lock(itsStatisticsMutex);
    ++itsStatistics.events;
  }
  itsSchedulerCondition.notify_one();
}

// ----------------------------------------------------------------------
/*!
 * \brief Grid data event listener: record the event and return immediately
 *
 * Generations still being loaded are scheduled when they are ready. Only
 * producers enabled for precontouring use the native grid path.
 */
// ----------------------------------------------------------------------

void PrecontourWorker::onGridEvent(const Engine::Grid::DataEvent& theEvent)
{
  {
    std::scoped_lock lock(itsSchedulerMutex);
    if (theEvent.type == Engine::Grid::DataEvent::Type::Removed)
      itsRemovedModels.insert(GridNative::modelHash(theEvent.producerId, theEvent.generationId));
    else if (theEvent.status == T::GenerationInfo::Status::Ready &&
             itsSettings.producerEnabled(theEvent.producer))
      itsPendingGridProducers.insert(theEvent.producer);
    else
      return;
  }
  {
    std::scoped_lock lock(itsStatisticsMutex);
    ++itsStatistics.events;
  }
  itsSchedulerCondition.notify_one();
}

// ----------------------------------------------------------------------
/*!
 * \brief The scheduler thread
 *
 * New data is scheduled at once. Every interval all enabled producers are
 * scheduled again, since the usage statistics may have selected new recipes.
 */
// ----------------------------------------------------------------------

void PrecontourWorker::schedulerLoop()
{
  const auto interval = std::chrono::seconds(itsSettings.interval);
  auto next_full_round = std::chrono::steady_clock::now();
  const auto sweep_interval = std::chrono::seconds(itsSettings.disk.cleanup_interval);
  auto next_sweep = std::chrono::steady_clock::now() + sweep_interval;

  // Reuse the files of the previous run. Until opened the disk store is not used.
  if (itsDisk)
  {
    try
    {
      itsDisk->open();
    }
    catch (...)
    {
      Fmi::Exception(BCP, "Precontour disk store disabled", nullptr).printError();
    }
  }

  while (!itsStopping)
  {
    std::set<std::string> producers;
    std::set<std::string> grid_producers;
    std::set<std::size_t> removed;
    bool full_round = false;
    {
      std::unique_lock<std::mutex> lock(itsSchedulerMutex);
      itsSchedulerCondition.wait_until(lock,
                                       next_full_round,
                                       [this]
                                       {
                                         return itsStopping || !itsPendingProducers.empty() ||
                                                !itsPendingGridProducers.empty() ||
                                                !itsRemovedModels.empty();
                                       });
      if (itsStopping)
        break;
      std::swap(producers, itsPendingProducers);
      std::swap(grid_producers, itsPendingGridProducers);
      std::swap(removed, itsRemovedModels);
    }

    try
    {
      for (auto hash : removed)
      {
        itsStore.removeModel(hash);
        if (itsDisk)
          itsDisk->removeModel(hash);
      }
      if (!removed.empty())
      {
        forgetGridModels(removed, false);
        const auto dropped = itsQueue.removeModels(removed);
        if (dropped > 0)
        {
          std::scoped_lock lock(itsStatisticsMutex);
          itsStatistics.cancelled += dropped;
        }
      }

      if (std::chrono::steady_clock::now() >= next_full_round)
      {
        full_round = true;
        next_full_round = std::chrono::steady_clock::now() + interval;
        requestForcedLayers();
        for (const auto& producer : itsQEngine.producers())
          producers.insert(producer);
        gridProducers(grid_producers);
      }

      if (!producers.empty() || !grid_producers.empty())
        selectRound(producers, grid_producers, full_round);

      if (itsDisk && std::chrono::steady_clock::now() >= next_sweep)
      {
        next_sweep = std::chrono::steady_clock::now() + sweep_interval;
        itsDisk->sweep(itsLiveModels);
      }
    }
    catch (...)
    {
      Fmi::Exception(BCP, "Precontouring scheduler round failed", nullptr).printError();
    }
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Select and queue the jobs for the given producers
 */
// ----------------------------------------------------------------------

void PrecontourWorker::selectRound(const std::set<std::string>& theProducers,
                                   const std::set<std::string>& theGridProducers,
                                   bool theFullRound)
{
  const auto summaries = (itsUsage != nullptr ? itsUsage->summaries(itsSettings.leadtime_coverage)
                                               : std::vector<ContourUsage::Summary>{});

  std::set<std::size_t> live_models;
  std::vector<Job> jobs;
  std::size_t recipes = 0;

  for (const auto& producer : theProducers)
  {
    if (itsStopping)
      return;
    auto new_jobs = selectJobs(producer, summaries, live_models, recipes);
    for (auto& job : new_jobs)
      jobs.push_back(std::move(job));
  }

  for (const auto& producer : theGridProducers)
  {
    if (itsStopping)
      return;
    auto new_jobs = selectGridJobs(producer, summaries, live_models, recipes);
    for (auto& job : new_jobs)
      jobs.push_back(std::move(job));
  }

  // Drop the contours of data which is no longer the newest. Only full rounds see the
  // data of all producers. Requests may have queued or stored the contours of grid
  // producers not enabled for precontouring, hence all grid generations are live.
  std::size_t cancelled = 0;
  if (theFullRound && gridLiveModels(live_models))
  {
    itsStore.retainModels(live_models);
    forgetGridModels(live_models, true);
    cancelled = itsQueue.retainModels(live_models);
    itsLiveModels = live_models;
  }

  std::size_t queued = 0;
  std::size_t backed_off = 0;
  for (auto& job : jobs)
  {
    job.priority = (job.recipe.forced ? PrecontourQueue::Priority::Forced
                                      : PrecontourQueue::Priority::Selected);
    const auto result = itsQueue.push(std::move(job));
    if (result == PrecontourQueue::Result::Queued || result == PrecontourQueue::Result::Promoted)
      ++queued;
    else if (result == PrecontourQueue::Result::BackedOff)
      ++backed_off;
    else if (result == PrecontourQueue::Result::Full || result == PrecontourQueue::Result::Stopped)
      break;
  }

  std::scoped_lock lock(itsStatisticsMutex);
  ++itsStatistics.rounds;
  itsStatistics.queued += queued;
  itsStatistics.backed_off += backed_off;
  itsStatistics.cancelled += cancelled;
  if (theFullRound)
    itsStatistics.recipes = recipes;
}

// ----------------------------------------------------------------------
/*!
 * \brief Select the jobs for the newest data of a producer
 *
 * Forced recipes come first with all their time steps, then the recipes
 * selected by the statistics in order of descending score with the time
 * steps within the lead time range covering most requests.
 */
// ----------------------------------------------------------------------

std::vector<PrecontourWorker::Job> PrecontourWorker::selectJobs(
    const std::string& theProducer,
    const std::vector<ContourUsage::Summary>& theSummaries,
    std::set<std::size_t>& theLiveModels,
    std::size_t& theRecipeCount)
{
  std::vector<Job> jobs;

  Engine::Querydata::Q q;
  try
  {
    q = itsQEngine.get(theProducer);
  }
  catch (...)
  {
    return jobs;  // no data
  }
  if (!q || !q->isGrid())
    return jobs;

  const auto validtimes = q->validTimes();
  const auto origintime = q->originTime().EpochTime();

  for (const auto& t : *validtimes)
    theLiveModels.insert(q->modelHashValue(t));

  const auto selections =
      selectRecipes(theSummaries,
                    theProducer,
                    itsSettings.producerEnabled(theProducer),
                    itsSelectionSettings,
                    [this](const std::string& name) { return resolveCRS(name); });
  theRecipeCount += selections.size();

  for (const auto& selection : selections)
  {
    for (const auto& t : *validtimes)
    {
      if (!selection.all_times)
      {
        const auto lead = static_cast<double>(t.as_time_t() - origintime) / 3600.0;
        if (lead < selection.lead_first || lead >= selection.lead_last + 1)
          continue;
      }

      const auto key = Precontour::storeKey(selection.recipe, q, t);
      if (!key || itsStore.contains(*key) || (itsDisk && itsDisk->contains(*key)))
        continue;

      Job job;
      job.recipe = selection.recipe;
      job.producer = theProducer;
      job.time = t;
      job.model_hash = q->modelHashValue(t);
      job.key = *key;
      jobs.push_back(std::move(job));
    }
  }
  return jobs;
}

// ----------------------------------------------------------------------
/*!
 * \brief The grid producers enabled for precontouring
 */
// ----------------------------------------------------------------------

void PrecontourWorker::gridProducers(std::set<std::string>& theProducers) const
{
  if (itsGridEngine == nullptr)
    return;

  try
  {
    auto contentServer = itsGridEngine->getContentServer_sptr();
    T::ProducerInfoList producers;
    if (!contentServer || contentServer->getProducerInfoList(0, producers) != 0)
      return;
    for (uint i = 0; i < producers.getLength(); i++)
    {
      const auto* info = producers.getProducerInfoByIndex(i);
      if (info != nullptr && itsSettings.producerEnabled(info->mName))
        theProducers.insert(info->mName);
    }
  }
  catch (...)
  {
    Fmi::Exception(BCP, "Failed to list the grid producers", nullptr).printError();
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Add the models of all grid generations, enabled for precontouring or not
 *
 * Returns false if the generations could not be listed. The caller then keeps all
 * contours rather than drop those of the grid data.
 */
// ----------------------------------------------------------------------

bool PrecontourWorker::gridLiveModels(std::set<std::size_t>& theModels) const
{
  if (itsGridEngine == nullptr)
    return true;

  try
  {
    auto contentServer = itsGridEngine->getContentServer_sptr();
    T::GenerationInfoList generations;
    if (!contentServer || contentServer->getGenerationInfoList(0, generations) != 0)
      throw Fmi::Exception(BCP, "Failed to list the grid generations");
    for (uint i = 0; i < generations.getLength(); i++)
    {
      const auto* info = generations.getGenerationInfoByIndex(i);
      if (info != nullptr)
        theModels.insert(GridNative::modelHash(info->mProducerId, info->mGenerationId));
    }
    return true;
  }
  catch (...)
  {
    Fmi::Exception(BCP, "Failed to list the live grid models", nullptr).printError();
    return false;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Queue a job for a request which found nothing stored
 */
// ----------------------------------------------------------------------

PrecontourQueue::Result PrecontourWorker::queueRequested(Job theJob)
{
  theJob.priority = PrecontourQueue::Priority::Requested;
  const auto result = itsQueue.push(std::move(theJob));

  std::scoped_lock lock(itsStatisticsMutex);
  if (result == PrecontourQueue::Result::Queued || result == PrecontourQueue::Result::Promoted)
    ++itsStatistics.requested;
  else if (result == PrecontourQueue::Result::Full)
    ++itsStatistics.requested_full;
  else if (result == PrecontourQueue::Result::BackedOff)
    ++itsStatistics.backed_off;
  return result;
}

// ----------------------------------------------------------------------
/*!
 * \brief Select the jobs for the newest ready generation of a grid producer
 *
 * The store key depends on the values, which are fetched only when running
 * the job. The jobs are identified by the recipe, the generation and the time
 * instead, and the jobs done are remembered until the generation goes away.
 */
// ----------------------------------------------------------------------

std::vector<PrecontourWorker::Job> PrecontourWorker::selectGridJobs(
    const std::string& theProducer,
    const std::vector<ContourUsage::Summary>& theSummaries,
    std::set<std::size_t>& theLiveModels,
    std::size_t& theRecipeCount)
{
  std::vector<Job> jobs;
  if (itsGridEngine == nullptr)
    return jobs;

  auto contentServer = itsGridEngine->getContentServer_sptr();
  T::GenerationInfoList generations;
  if (!contentServer ||
      contentServer->getGenerationInfoListByProducerName(0, theProducer, generations) != 0)
    return jobs;

  // Requests may use any generation, keep the contours of all of them
  const T::GenerationInfo* newest = nullptr;
  for (uint i = 0; i < generations.getLength(); i++)
  {
    const auto* info = generations.getGenerationInfoByIndex(i);
    if (info == nullptr)
      continue;
    theLiveModels.insert(GridNative::modelHash(info->mProducerId, info->mGenerationId));
    if (info->mStatus == T::GenerationInfo::Status::Ready &&
        (newest == nullptr || info->mAnalysisTime > newest->mAnalysisTime))
      newest = info;
  }
  if (newest == nullptr)
    return jobs;

  std::set<std::string> times;
  if (contentServer->getContentTimeListByGenerationId(0, newest->mGenerationId, times) != 0)
    return jobs;

  const auto model = GridNative::modelHash(newest->mProducerId, newest->mGenerationId);
  const auto origintime = Fmi::TimeParser::parse_iso(newest->mAnalysisTime).as_time_t();

  const auto selections = selectRecipes(
      theSummaries,
      theProducer,
      itsSettings.producerEnabled(theProducer),
      itsSelectionSettings,
      [this](const std::string& name) { return resolveCRS(name); },
      "grid");
  theRecipeCount += selections.size();

  for (const auto& selection : selections)
  {
    for (const auto& timestr : times)
    {
      const auto t = Fmi::TimeParser::parse_iso(timestr);
      if (!selection.all_times)
      {
        const auto lead = static_cast<double>(t.as_time_t() - origintime) / 3600.0;
        if (lead < selection.lead_first || lead >= selection.lead_last + 1)
          continue;
      }

      const auto key = Precontour::gridJobKey(selection.recipe, model, t);
      if (gridDone(key))
        continue;

      Job job;
      job.recipe = selection.recipe;
      job.producer = theProducer;
      job.time = t;
      job.model_hash = model;
      job.key = key;
      jobs.push_back(std::move(job));
    }
  }
  return jobs;
}

// ----------------------------------------------------------------------
/*!
 * \brief True if a grid job has been done and its contours are still stored
 *
 * The memory store evicts contours when it is full. A job whose contours have
 * been evicted is forgotten, so that it can be done again.
 */
// ----------------------------------------------------------------------

bool PrecontourWorker::gridDone(std::size_t theJobKey)
{
  std::scoped_lock lock(itsGridDoneMutex);
  auto pos = itsGridDone.find(theJobKey);
  if (pos == itsGridDone.end())
    return false;
  const auto key = pos->second.store_key;
  if (itsStore.contains(key) || (itsDisk && itsDisk->contains(key)))
    return true;
  itsGridDone.erase(pos);
  return false;
}

// ----------------------------------------------------------------------
/*!
 * \brief Write contours stored only in memory to the disk if the job wants it
 *
 * A request may have contoured the field for memory only before precontouring
 * got to it.
 */
// ----------------------------------------------------------------------

void PrecontourWorker::persist(const Job& theJob, std::size_t theKey, std::size_t theModelHash)
{
  if (!itsDisk || !theJob.disk || itsDisk->contains(theKey))
    return;
  if (auto stored = itsStore.find(theKey))
    itsDisk->write(theModelHash, theKey, stored->geometries, theJob.recipe.forced);
}

// ----------------------------------------------------------------------
/*!
 * \brief Forget the grid jobs done for the given models, or for all but them
 */
// ----------------------------------------------------------------------

void PrecontourWorker::forgetGridModels(const std::set<std::size_t>& theModels, bool theKeep)
{
  std::scoped_lock lock(itsGridDoneMutex);
  for (auto it = itsGridDone.begin(); it != itsGridDone.end();)
  {
    const bool listed = (theModels.find(it->second.model_hash) != theModels.end());
    if (listed != theKeep)
      it = itsGridDone.erase(it);
    else
      ++it;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The definition and hash of a spatial reference as requests see them
 */
// ----------------------------------------------------------------------

std::optional<CrsVariant> PrecontourWorker::resolveCRS(const std::string& theName)
{
  auto pos = itsCrsCache.find(theName);
  if (pos != itsCrsCache.end())
    return pos->second;

  std::optional<CrsVariant> variant;
  try
  {
    if (itsHooks.resolveCRS)
      variant = itsHooks.resolveCRS(theName);
  }
  catch (...)
  {
    Fmi::Exception(BCP, "Unknown precontouring spatial reference", nullptr)
        .addParameter("CRS", theName)
        .printError();
  }
  itsCrsCache[theName] = variant;
  return variant;
}

// ----------------------------------------------------------------------
/*!
 * \brief Make the internal requests which record the recipes of forced layers
 *
 * A request is repeated hourly in case the product definition has changed,
 * and after a failure, such as missing data, in 5 minutes.
 */
// ----------------------------------------------------------------------

void PrecontourWorker::requestForcedLayers()
{
  if (!itsHooks.requestForced)
    return;

  const auto now = std::chrono::steady_clock::now();
  for (const auto& forced : itsSettings.force)
  {
    const auto& crslist = (forced.crs.empty() ? itsSettings.crs_default : forced.crs);
    for (const auto& crs : crslist)
    {
      if (itsStopping)
        return;

      const auto name = forced.layer + " " + crs;
      auto pos = itsNextForcedRequest.find(name);
      if (pos != itsNextForcedRequest.end() && pos->second > now)
        continue;

      bool ok = false;
      try
      {
        ok = itsHooks.requestForced(forced.layer, crs);
      }
      catch (...)
      {
        Fmi::Exception(BCP, "Precontouring request for a forced layer failed", nullptr)
            .addParameter("Layer", forced.layer)
            .addParameter("CRS", crs)
            .printError();
      }

      itsNextForcedRequest[name] = now + (ok ? std::chrono::hours(1) : std::chrono::minutes(5));

      std::scoped_lock lock(itsStatisticsMutex);
      ++itsStatistics.forced_requests;
      if (!ok)
        ++itsStatistics.forced_failures;
    }
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief True if the load is too high for jobs other than requested ones
 */
// ----------------------------------------------------------------------

bool PrecontourWorker::busy() const
{
  const double limit = load_limit(itsSettings.max_load);
  double load[1] = {0};
  return (getloadavg(load, 1) == 1 && load[0] > limit);
}

// ----------------------------------------------------------------------
/*!
 * \brief A contouring thread
 */
// ----------------------------------------------------------------------

void PrecontourWorker::workerLoop()
{
  lower_thread_priority();

  // Requested jobs do not wait for the load to go down: a user is waiting for the area.
  // While the server is busy only they are taken, the load is checked again every second.
  while (!itsStopping)
  {
    const bool requested_only = busy();
    auto job = itsQueue.pop(requested_only, std::chrono::seconds(1));
    if (!job)
    {
      if (requested_only && !itsStopping)
      {
        std::scoped_lock lock(itsStatisticsMutex);
        ++itsStatistics.busy_waits;
      }
      continue;
    }

    const bool ok = run(*job);
    itsQueue.done(job->key, ok);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Contour the full grid for one recipe and time
 */
// ----------------------------------------------------------------------

bool PrecontourWorker::run(const Job& theJob)
{
  if (theJob.recipe.source == "grid")
    return runGrid(theJob);

  try
  {
    // Cancel the job if the data has been replaced or removed meanwhile
    auto q = itsQEngine.get(theJob.producer);
    if (!q || q->modelHashValue(theJob.time) != theJob.model_hash)
    {
      std::scoped_lock lock(itsStatisticsMutex);
      ++itsStatistics.cancelled;
      return true;
    }

    if (itsStore.contains(theJob.key) || (itsDisk && itsDisk->contains(theJob.key)))
    {
      persist(theJob, theJob.key, theJob.model_hash);
      return true;
    }

    const auto start = std::chrono::steady_clock::now();

    if (!q->firstLevel())
      throw Fmi::Exception(BCP, "Unable to set first level in querydata");
    if (theJob.recipe.level && !q->selectLevel(*theJob.recipe.level))
      throw Fmi::Exception(BCP, "Level is not available")
          .addParameter("Level", fmt::format("{}", *theJob.recipe.level));

    const Fmi::SpatialReference crs(theJob.recipe.crs);

    auto options = *theJob.recipe.options;
    options.time = theJob.time;

    auto valueshash = theJob.model_hash;
    Fmi::hash_combine(valueshash, options.data_hash_value());

    auto matrix = itsQEngine.getValues(q, options.parameter, valueshash, options.time);
    auto coords = itsQEngine.getWorldCoordinates(q, crs);
    if (!matrix || !coords)
      throw Fmi::Exception(BCP, "Failed to get the values or the coordinates");

    auto geoms = itsContourEngine.contour(theJob.model_hash, crs, *matrix, *coords, options);

    auto stored = std::make_shared<const PrecontourStore::Stored>(std::move(geoms));
    itsStore.insert(theJob.key, theJob.model_hash, stored);
    if (itsDisk && theJob.disk)
      itsDisk->write(theJob.model_hash, theJob.key, stored->geometries, theJob.recipe.forced);

    const auto seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::scoped_lock lock(itsStatisticsMutex);
    ++itsStatistics.done;
    itsStatistics.contour_seconds += seconds;
    return true;
  }
  catch (...)
  {
    {
      std::scoped_lock lock(itsStatisticsMutex);
      ++itsStatistics.failed;
    }
    Fmi::Exception(BCP, "Precontouring failed", nullptr)
        .addParameter("Producer", theJob.producer)
        .addParameter("Parameter", theJob.recipe.parameter)
        .addParameter("CRS", theJob.recipe.crs)
        .addParameter("Time", Fmi::date_time::to_iso_string(theJob.time))
        .printError();
    return false;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Contour the full native grid for one grid recipe and time
 *
 * The values are fetched as requests fetch them, so the store key matches
 * that of the requests even if a newer generation has arrived meanwhile.
 */
// ----------------------------------------------------------------------

bool PrecontourWorker::runGrid(const Job& theJob)
{
  try
  {
    if (gridDone(theJob.key))
      return true;

    const auto start = std::chrono::steady_clock::now();

    auto values = GridNative::fetch(*itsGridEngine, *theJob.recipe.grid, theJob.time);
    // The values are those of the newest generation, which may have changed meanwhile
    if (!values || values->model != theJob.model_hash)
    {
      // Not loaded yet, already removed or replaced. A later round tries again if still listed.
      std::scoped_lock lock(itsStatisticsMutex);
      ++itsStatistics.cancelled;
      return true;
    }

    const auto key = Precontour::fullGridKey(theJob.recipe, values->hash, theJob.time);
    bool contoured = false;
    if (!itsStore.contains(key) && !(itsDisk && itsDisk->contains(key)))
    {
      const Fmi::SpatialReference crs(theJob.recipe.crs);
      auto options = *theJob.recipe.options;
      options.time = theJob.time;

      auto coords = GridNative::coordinates(*values, crs);
      auto geoms = itsContourEngine.contour(
          values->hash, crs, *GridNative::matrix(*values), *coords, options);

      auto stored = std::make_shared<const PrecontourStore::Stored>(std::move(geoms));
      itsStore.insert(key, values->model, stored);
      if (itsDisk && theJob.disk)
        itsDisk->write(values->model, key, stored->geometries, theJob.recipe.forced);
      contoured = true;
    }
    else
      persist(theJob, key, values->model);

    {
      std::scoped_lock lock(itsGridDoneMutex);
      itsGridDone[theJob.key] = GridDone{theJob.model_hash, key};
    }

    if (contoured)
    {
      const auto seconds =
          std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
      std::scoped_lock lock(itsStatisticsMutex);
      ++itsStatistics.done;
      itsStatistics.contour_seconds += seconds;
    }
    return true;
  }
  catch (...)
  {
    {
      std::scoped_lock lock(itsStatisticsMutex);
      ++itsStatistics.failed;
    }
    Fmi::Exception(BCP, "Grid precontouring failed", nullptr)
        .addParameter("Producer", theJob.producer)
        .addParameter("Parameter", theJob.recipe.parameter)
        .addParameter("CRS", theJob.recipe.crs)
        .addParameter("Time", Fmi::date_time::to_iso_string(theJob.time))
        .printError();
    return false;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Statistics for the admin report
 */
// ----------------------------------------------------------------------

PrecontourWorker::Statistics PrecontourWorker::statistics() const
{
  Statistics s;
  {
    std::scoped_lock lock(itsStatisticsMutex);
    s = itsStatistics;
  }
  s.queue = itsQueue.counts();
  s.queue_length = 0;
  for (auto n : s.queue.queued)
    s.queue_length += n;
  return s;
}

std::unique_ptr<Spine::Table> PrecontourWorker::table() const
{
  try
  {
    const auto s = statistics();
    const auto store = itsStore.statistics();

    auto table = std::make_unique<Spine::Table>();
    table->setTitle("Precontouring");
    table->setNames({"Name", "Value"});

    std::size_t row = 0;
    auto add = [&table, &row](const std::string& name, const std::string& value)
    {
      table->set(0, row, name);
      table->set(1, row, value);
      ++row;
    };

    add("Data events", fmt::format("{}", s.events));
    add("Selection rounds", fmt::format("{}", s.rounds));
    add("Selected recipes", fmt::format("{}", s.recipes));
    add("Forced layer requests", fmt::format("{}", s.forced_requests));
    add("Forced layer failures", fmt::format("{}", s.forced_failures));
    add("Queued jobs", fmt::format("{}", s.queued));
    add("Queue length", fmt::format("{}", s.queue_length));
    add("Queued requested jobs",
        fmt::format("{}", s.queue.queued[static_cast<int>(PrecontourQueue::Priority::Requested)]));
    add("Queued forced jobs",
        fmt::format("{}", s.queue.queued[static_cast<int>(PrecontourQueue::Priority::Forced)]));
    add("Queued selected jobs",
        fmt::format("{}", s.queue.queued[static_cast<int>(PrecontourQueue::Priority::Selected)]));
    add("Running jobs", fmt::format("{}", s.queue.running));
    add("Requested jobs", fmt::format("{}", s.requested));
    add("Requests with a full queue", fmt::format("{}", s.requested_full));
    add("Jobs backed off after failures", fmt::format("{}", s.backed_off));
    add("Keys backed off now", fmt::format("{}", s.queue.backed_off));
    add("Jobs done", fmt::format("{}", s.done));
    add("Jobs cancelled", fmt::format("{}", s.cancelled));
    add("Jobs failed", fmt::format("{}", s.failed));
    add("Contouring seconds", fmt::format("{:.1f}", s.contour_seconds));
    add("Busy waits", fmt::format("{}", s.busy_waits));
    add("Store entries", fmt::format("{}", store.entries));
    add("Store models", fmt::format("{}", store.models));
    add("Store bytes", fmt::format("{}", store.bytes));
    add("Store max bytes", fmt::format("{}", store.max_bytes));
    add("Store hits", fmt::format("{}", store.hits));
    add("Store misses", fmt::format("{}", store.misses));
    add("Store inserts", fmt::format("{}", store.inserts));
    add("Store evictions", fmt::format("{}", store.evictions));
    if (itsDisk)
    {
      const auto d = itsDisk->statistics();
      add("Disk store", d.open ? (d.writable ? "open" : "open, free space low") : "not open");
      add("Disk files", fmt::format("{}", d.files));
      add("Disk models", fmt::format("{}", d.models));
      add("Disk bytes", fmt::format("{}", d.bytes));
      add("Disk max bytes", fmt::format("{}", itsSettings.disk.max_size));
      add("Disk files reused", fmt::format("{}", d.reused_files));
      add("Disk hits", fmt::format("{}", d.hits));
      add("Disk misses", fmt::format("{}", d.misses));
      add("Disk writes", fmt::format("{}", d.writes));
      add("Disk write failures", fmt::format("{}", d.write_failures));
      add("Disk read failures", fmt::format("{}", d.read_failures));
      add("Disk sweeps", fmt::format("{}", d.sweeps));
      add("Disk deleted files", fmt::format("{}", d.deleted_files));
      add("Disk deleted bytes", fmt::format("{}", d.deleted_bytes));
    }
    return table;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to report precontouring statistics");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
