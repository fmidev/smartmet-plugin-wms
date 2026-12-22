#include "PrecontourQueue.h"
#include <algorithm>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
std::size_t index(PrecontourQueue::Priority thePriority)
{
  return static_cast<std::size_t>(thePriority);
}

// Prune the failure list when it grows beyond this many keys
constexpr std::size_t MaxFailedKeys = 10000;
}  // namespace

PrecontourQueue::PrecontourQueue(const Settings& theSettings) : itsSettings(theSettings) {}

// ----------------------------------------------------------------------
/*!
 * \brief True if the key failed recently. Forgets the failures which have expired.
 */
// ----------------------------------------------------------------------

bool PrecontourQueue::backedOff(std::size_t theKey, Clock::time_point theNow)
{
  auto pos = itsFailed.find(theKey);
  if (pos == itsFailed.end())
    return false;
  if (pos->second > theNow)
    return true;
  itsFailed.erase(pos);
  return false;
}

// ----------------------------------------------------------------------
/*!
 * \brief Queue a job, or move it up if it is already queued with a lower priority
 */
// ----------------------------------------------------------------------

PrecontourQueue::Result PrecontourQueue::push(Job theJob, Clock::time_point theNow)
{
  {
    std::scoped_lock lock(itsMutex);
    if (itsStopped)
      return Result::Stopped;

    if (backedOff(theJob.key, theNow))
      return Result::BackedOff;

    const auto prio = index(theJob.priority);
    const bool requested = (theJob.priority == Priority::Requested);
    const bool full = (requested ? itsJobs[prio].size() >= itsSettings.max_requested
                                 : itsJobs[index(Priority::Forced)].size() +
                                           itsJobs[index(Priority::Selected)].size() >=
                                       itsSettings.max_jobs);

    auto pos = itsKeys.find(theJob.key);
    if (pos != itsKeys.end())
    {
      auto& state = pos->second;
      if (state.running || index(state.priority) <= prio)
        return Result::Duplicate;

      // Move up from the lower priority queue. A promotion to the requested queue
      // obeys its limit, a promotion between the other two never grows their total.
      if (requested && full)
        return Result::Full;

      auto& from = itsJobs[index(state.priority)];
      auto it = std::find_if(
          from.begin(), from.end(), [&theJob](const Job& job) { return job.key == theJob.key; });
      if (it != from.end())
      {
        // Keep the disk setting of the earlier job if it wanted the disk
        theJob.disk = (theJob.disk || it->disk);
        from.erase(it);
      }
      state.priority = theJob.priority;
      itsJobs[prio].push_back(std::move(theJob));
      itsCondition.notify_all();
      return Result::Promoted;
    }

    if (full)
      return Result::Full;

    itsKeys[theJob.key] = State{false, theJob.priority};
    itsJobs[prio].push_back(std::move(theJob));
  }
  itsCondition.notify_all();
  return Result::Queued;
}

// ----------------------------------------------------------------------
/*!
 * \brief Take the job with the highest priority, the mutex must be locked
 */
// ----------------------------------------------------------------------

std::optional<PrecontourQueue::Job> PrecontourQueue::take(bool theRequestedOnly)
{
  const auto requested = index(Priority::Requested);
  const bool others = !itsJobs[index(Priority::Forced)].empty() ||
                      !itsJobs[index(Priority::Selected)].empty();

  // After a run of requested jobs take one of the others, if there are any
  const bool skip_requested = (!theRequestedOnly && others &&
                               itsRequestedRun >= std::max<std::size_t>(1, itsSettings.requested_run));

  for (std::size_t i = 0; i < NumPriorities; i++)
  {
    auto& jobs = itsJobs[i];
    if (jobs.empty() || (i == requested && skip_requested))
      continue;
    if (theRequestedOnly && i != requested)
      break;
    auto job = std::move(jobs.front());
    jobs.pop_front();
    itsKeys[job.key].running = true;
    itsRequestedRun = (i == requested ? itsRequestedRun + 1 : 0);
    return job;
  }
  return {};
}

bool PrecontourQueue::available(bool theRequestedOnly) const
{
  if (theRequestedOnly)
    return !itsJobs[index(Priority::Requested)].empty();
  return std::any_of(
      itsJobs.begin(), itsJobs.end(), [](const auto& jobs) { return !jobs.empty(); });
}

std::optional<PrecontourQueue::Job> PrecontourQueue::pop()
{
  std::unique_lock<std::mutex> lock(itsMutex);
  itsCondition.wait(lock, [this] { return itsStopped || available(false); });
  if (itsStopped)
    return {};
  return take(false);
}

std::optional<PrecontourQueue::Job> PrecontourQueue::pop(bool theRequestedOnly,
                                                         Clock::duration theTimeout)
{
  std::unique_lock<std::mutex> lock(itsMutex);
  if (!itsCondition.wait_for(lock,
                             theTimeout,
                             [this, theRequestedOnly]
                             { return itsStopped || available(theRequestedOnly); }))
    return {};
  if (itsStopped)
    return {};
  return take(theRequestedOnly);
}

std::optional<PrecontourQueue::Job> PrecontourQueue::tryPop(bool theRequestedOnly)
{
  std::scoped_lock lock(itsMutex);
  if (itsStopped)
    return {};
  return take(theRequestedOnly);
}

// ----------------------------------------------------------------------
/*!
 * \brief A job has finished
 */
// ----------------------------------------------------------------------

void PrecontourQueue::done(std::size_t theKey, bool theSuccess, Clock::time_point theNow)
{
  std::scoped_lock lock(itsMutex);
  itsKeys.erase(theKey);
  if (theSuccess)
    return;

  if (itsFailed.size() >= MaxFailedKeys)
  {
    for (auto it = itsFailed.begin(); it != itsFailed.end();)
    {
      if (it->second <= theNow)
        it = itsFailed.erase(it);
      else
        ++it;
    }
    if (itsFailed.size() >= MaxFailedKeys)
      itsFailed.clear();
  }
  itsFailed[theKey] = theNow + itsSettings.failure_backoff;
}

// ----------------------------------------------------------------------
/*!
 * \brief Drop the queued jobs of models
 */
// ----------------------------------------------------------------------

std::size_t PrecontourQueue::dropModels(const std::set<std::size_t>& theModels, bool theListed)
{
  std::scoped_lock lock(itsMutex);
  std::size_t count = 0;
  for (auto& jobs : itsJobs)
  {
    for (auto it = jobs.begin(); it != jobs.end();)
    {
      const bool listed = (theModels.find(it->model_hash) != theModels.end());
      if (listed == theListed)
      {
        itsKeys.erase(it->key);
        it = jobs.erase(it);
        ++count;
      }
      else
        ++it;
    }
  }
  return count;
}

std::size_t PrecontourQueue::removeModels(const std::set<std::size_t>& theModels)
{
  if (theModels.empty())
    return 0;
  return dropModels(theModels, true);
}

std::size_t PrecontourQueue::retainModels(const std::set<std::size_t>& theModels)
{
  return dropModels(theModels, false);
}

void PrecontourQueue::stop()
{
  {
    std::scoped_lock lock(itsMutex);
    itsStopped = true;
    for (auto& jobs : itsJobs)
      jobs.clear();
  }
  itsCondition.notify_all();
}

PrecontourQueue::Counts PrecontourQueue::counts(Clock::time_point theNow) const
{
  std::scoped_lock lock(itsMutex);
  Counts counts;
  for (std::size_t i = 0; i < NumPriorities; i++)
    counts.queued[i] = itsJobs[i].size();
  for (const auto& key : itsKeys)
    if (key.second.running)
      ++counts.running;
  for (const auto& failed : itsFailed)
    if (failed.second > theNow)
      ++counts.backed_off;
  return counts;
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
