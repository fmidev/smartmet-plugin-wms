// ======================================================================
/*!
 * \brief The job queue of the precontouring threads
 *
 * Jobs are served in the order of their priority:
 *
 *   1. Requested: queued by a request which found nothing stored. A user
 *      is looking at the area now.
 *   2. Forced:    forced layers, precontoured as their data arrives.
 *   3. Selected:  recipes selected by the usage statistics.
 *
 * A key is queued or running only once. A job queued again with a higher
 * priority moves up. A job which failed is not queued again for a while,
 * otherwise every request of a failing field would queue it again.
 *
 * Requested jobs have a small limit of their own: when the threads cannot
 * keep up, requests simply contour their own bounding boxes. A steady stream
 * of requested jobs does not starve the others: after a run of requested
 * jobs one other job is taken.
 *
 * While the server is busy the threads take only requested jobs.
 */
// ======================================================================

#pragma once

#include "ContourUsage.h"
#include <macgyver/DateTime.h>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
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
class PrecontourQueue
{
 public:
  using Clock = std::chrono::steady_clock;

  enum class Priority
  {
    Requested = 0,
    Forced = 1,
    Selected = 2
  };
  static constexpr std::size_t NumPriorities = 3;

  struct Job
  {
    ContourRecipe recipe;
    std::string producer;
    Fmi::DateTime time;
    std::size_t model_hash = 0;  // for removing the jobs of removed data
    std::size_t key = 0;         // identifies the job, see PrecontourWorker
    Priority priority = Priority::Selected;
    bool disk = true;  // write the contours to the disk store, if there is one
  };

  enum class Result
  {
    Queued,     // queued as a new job
    Promoted,   // already queued, moved to a higher priority
    Duplicate,  // already queued with the same or a higher priority, or running
    Full,       // the queue for the priority is full
    BackedOff,  // failed recently
    Stopped     // the queue has been stopped
  };

  struct Settings
  {
    std::size_t max_jobs = 10000;   // forced and selected jobs together
    std::size_t max_requested = 8;  // requested jobs
    Clock::duration failure_backoff = std::chrono::seconds(60);
    std::size_t requested_run = 8;  // requested jobs in a row before another one
  };

  struct Counts
  {
    std::array<std::size_t, NumPriorities> queued{};
    std::size_t running = 0;
    std::size_t backed_off = 0;  // keys failed recently
  };

  explicit PrecontourQueue(const Settings& theSettings);

  PrecontourQueue(const PrecontourQueue&) = delete;
  PrecontourQueue& operator=(const PrecontourQueue&) = delete;
  PrecontourQueue(PrecontourQueue&&) = delete;
  PrecontourQueue& operator=(PrecontourQueue&&) = delete;

  Result push(Job theJob, Clock::time_point theNow = Clock::now());

  // Wait for the job with the highest priority and mark it running. Returns an empty
  // job once the queue has been stopped.
  std::optional<Job> pop();

  // As above, but waits at most the given time and returns an empty job if none was
  // found. With theRequestedOnly only requested jobs are taken.
  std::optional<Job> pop(bool theRequestedOnly, Clock::duration theTimeout);

  // Without waiting, for tests
  std::optional<Job> tryPop(bool theRequestedOnly = false);

  // A popped job has finished. A failed key is not queued again for the backoff period.
  void done(std::size_t theKey, bool theSuccess, Clock::time_point theNow = Clock::now());

  // Drop the queued jobs of the given models, or of all but the given models. Running
  // jobs check their data themselves. Returns the number of jobs dropped.
  std::size_t removeModels(const std::set<std::size_t>& theModels);
  std::size_t retainModels(const std::set<std::size_t>& theModels);

  // Drop all jobs and wake up the waiting threads
  void stop();

  Counts counts(Clock::time_point theNow = Clock::now()) const;

 private:
  struct State
  {
    bool running = false;
    Priority priority = Priority::Selected;  // when queued
  };

  std::optional<Job> take(bool theRequestedOnly);
  bool available(bool theRequestedOnly) const;
  std::size_t dropModels(const std::set<std::size_t>& theModels, bool theListed);
  bool backedOff(std::size_t theKey, Clock::time_point theNow);

  const Settings itsSettings;

  mutable std::mutex itsMutex;
  std::condition_variable itsCondition;
  std::array<std::deque<Job>, NumPriorities> itsJobs;
  std::unordered_map<std::size_t, State> itsKeys;                // queued or running
  std::unordered_map<std::size_t, Clock::time_point> itsFailed;  // key to end of backoff
  std::size_t itsRequestedRun = 0;  // requested jobs taken in a row
  bool itsStopped = false;
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
