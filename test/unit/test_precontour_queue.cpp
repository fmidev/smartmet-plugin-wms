// Unit tests for the job queue of the precontouring threads

#define BOOST_TEST_MODULE PrecontourQueueTest
#include "PrecontourQueue.h"
#include <boost/test/unit_test.hpp>
#include <chrono>
#include <thread>

using SmartMet::Plugin::Dali::PrecontourQueue;
using Priority = PrecontourQueue::Priority;
using Result = PrecontourQueue::Result;

namespace
{
PrecontourQueue::Job job(std::size_t key, Priority priority, std::size_t model = 1)
{
  PrecontourQueue::Job j;
  j.key = key;
  j.priority = priority;
  j.model_hash = model;
  return j;
}

PrecontourQueue::Settings settings(std::size_t max_jobs = 100, std::size_t max_requested = 2)
{
  PrecontourQueue::Settings s;
  s.max_jobs = max_jobs;
  s.max_requested = max_requested;
  s.failure_backoff = std::chrono::seconds(60);
  return s;
}

std::size_t pop_key(PrecontourQueue& queue)
{
  auto j = queue.tryPop();
  BOOST_REQUIRE(j);
  return j->key;
}
}  // namespace

BOOST_AUTO_TEST_CASE(requested_before_forced_before_selected)
{
  PrecontourQueue queue(settings());
  BOOST_CHECK(queue.push(job(1, Priority::Selected)) == Result::Queued);
  BOOST_CHECK(queue.push(job(2, Priority::Forced)) == Result::Queued);
  BOOST_CHECK(queue.push(job(3, Priority::Requested)) == Result::Queued);
  BOOST_CHECK(queue.push(job(4, Priority::Forced)) == Result::Queued);

  BOOST_CHECK_EQUAL(pop_key(queue), 3U);
  BOOST_CHECK_EQUAL(pop_key(queue), 2U);
  BOOST_CHECK_EQUAL(pop_key(queue), 4U);
  BOOST_CHECK_EQUAL(pop_key(queue), 1U);
  BOOST_CHECK(!queue.tryPop());
}

BOOST_AUTO_TEST_CASE(a_key_is_queued_once)
{
  PrecontourQueue queue(settings());
  BOOST_CHECK(queue.push(job(1, Priority::Forced)) == Result::Queued);
  BOOST_CHECK(queue.push(job(1, Priority::Forced)) == Result::Duplicate);
  BOOST_CHECK(queue.push(job(1, Priority::Selected)) == Result::Duplicate);
  BOOST_CHECK_EQUAL(queue.counts().queued[1], 1U);
  BOOST_CHECK_EQUAL(queue.counts().queued[2], 0U);
}

BOOST_AUTO_TEST_CASE(a_request_promotes_a_queued_job)
{
  PrecontourQueue queue(settings());
  BOOST_CHECK(queue.push(job(1, Priority::Selected)) == Result::Queued);
  BOOST_CHECK(queue.push(job(2, Priority::Selected)) == Result::Queued);
  auto requested = job(2, Priority::Requested);
  requested.disk = false;
  BOOST_CHECK(queue.push(requested) == Result::Promoted);

  const auto counts = queue.counts();
  BOOST_CHECK_EQUAL(counts.queued[0], 1U);
  BOOST_CHECK_EQUAL(counts.queued[2], 1U);

  auto first = queue.tryPop();
  BOOST_REQUIRE(first);
  BOOST_CHECK_EQUAL(first->key, 2U);
  BOOST_CHECK(first->disk);  // the precontouring job wanted the disk
  BOOST_CHECK_EQUAL(pop_key(queue), 1U);
}

BOOST_AUTO_TEST_CASE(a_running_job_is_not_queued_again)
{
  PrecontourQueue queue(settings());
  BOOST_CHECK(queue.push(job(1, Priority::Selected)) == Result::Queued);
  BOOST_CHECK_EQUAL(pop_key(queue), 1U);
  BOOST_CHECK_EQUAL(queue.counts().running, 1U);
  BOOST_CHECK(queue.push(job(1, Priority::Requested)) == Result::Duplicate);

  queue.done(1, true);
  BOOST_CHECK_EQUAL(queue.counts().running, 0U);
  BOOST_CHECK(queue.push(job(1, Priority::Requested)) == Result::Queued);
}

BOOST_AUTO_TEST_CASE(requested_jobs_have_their_own_limit)
{
  PrecontourQueue queue(settings(3, 2));
  BOOST_CHECK(queue.push(job(1, Priority::Requested)) == Result::Queued);
  BOOST_CHECK(queue.push(job(2, Priority::Requested)) == Result::Queued);
  BOOST_CHECK(queue.push(job(3, Priority::Requested)) == Result::Full);

  // The other priorities share the larger limit
  BOOST_CHECK(queue.push(job(4, Priority::Forced)) == Result::Queued);
  BOOST_CHECK(queue.push(job(5, Priority::Selected)) == Result::Queued);
  BOOST_CHECK(queue.push(job(6, Priority::Selected)) == Result::Queued);
  BOOST_CHECK(queue.push(job(7, Priority::Forced)) == Result::Full);

  // Nor can a full requested queue take a promotion
  BOOST_CHECK(queue.push(job(5, Priority::Requested)) == Result::Full);

  // A promotion from selected to forced does not need room
  BOOST_CHECK(queue.push(job(6, Priority::Forced)) == Result::Promoted);
}

BOOST_AUTO_TEST_CASE(failed_jobs_back_off)
{
  PrecontourQueue queue(settings());
  const auto t0 = PrecontourQueue::Clock::now();
  BOOST_CHECK(queue.push(job(1, Priority::Requested), t0) == Result::Queued);
  BOOST_CHECK_EQUAL(pop_key(queue), 1U);
  queue.done(1, false, t0);

  BOOST_CHECK(queue.push(job(1, Priority::Requested), t0 + std::chrono::seconds(59)) ==
              Result::BackedOff);
  BOOST_CHECK(queue.push(job(1, Priority::Selected), t0 + std::chrono::seconds(59)) ==
              Result::BackedOff);
  BOOST_CHECK_EQUAL(queue.counts(t0 + std::chrono::seconds(59)).backed_off, 1U);

  BOOST_CHECK(queue.push(job(1, Priority::Requested), t0 + std::chrono::seconds(61)) ==
              Result::Queued);
  BOOST_CHECK_EQUAL(queue.counts(t0 + std::chrono::seconds(61)).backed_off, 0U);
}

BOOST_AUTO_TEST_CASE(jobs_of_removed_models_are_dropped)
{
  PrecontourQueue queue(settings());
  queue.push(job(1, Priority::Requested, 10));
  queue.push(job(2, Priority::Forced, 20));
  queue.push(job(3, Priority::Selected, 10));
  queue.push(job(4, Priority::Selected, 30));

  BOOST_CHECK_EQUAL(queue.removeModels({10}), 2U);
  BOOST_CHECK_EQUAL(queue.retainModels({20}), 1U);
  BOOST_CHECK_EQUAL(pop_key(queue), 2U);
  BOOST_CHECK(!queue.tryPop());

  // The dropped keys may be queued again
  BOOST_CHECK(queue.push(job(1, Priority::Requested, 11)) == Result::Queued);
}

BOOST_AUTO_TEST_CASE(stop_wakes_up_waiting_threads)
{
  PrecontourQueue queue(settings());
  bool empty = false;
  std::thread waiter([&queue, &empty] { empty = !queue.pop(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  queue.stop();
  waiter.join();
  BOOST_CHECK(empty);
  BOOST_CHECK(queue.push(job(1, Priority::Requested)) == Result::Stopped);
}

BOOST_AUTO_TEST_CASE(pop_waits_for_a_job)
{
  PrecontourQueue queue(settings());
  std::size_t key = 0;
  std::thread waiter(
      [&queue, &key]
      {
        auto j = queue.pop();
        if (j)
          key = j->key;
      });
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  queue.push(job(7, Priority::Selected));
  waiter.join();
  BOOST_CHECK_EQUAL(key, 7U);
}

BOOST_AUTO_TEST_CASE(busy_threads_take_only_requested_jobs)
{
  PrecontourQueue queue(settings());
  BOOST_CHECK(queue.push(job(1, Priority::Selected)) == Result::Queued);
  BOOST_CHECK(queue.push(job(2, Priority::Forced)) == Result::Queued);
  BOOST_CHECK(!queue.tryPop(true));
  BOOST_CHECK(!queue.pop(true, std::chrono::milliseconds(10)));

  BOOST_CHECK(queue.push(job(3, Priority::Requested)) == Result::Queued);
  auto j = queue.pop(true, std::chrono::milliseconds(10));
  BOOST_REQUIRE(j);
  BOOST_CHECK_EQUAL(j->key, 3U);
  BOOST_CHECK_EQUAL(pop_key(queue), 2U);
}

BOOST_AUTO_TEST_CASE(a_request_wakes_a_busy_thread)
{
  PrecontourQueue queue(settings());
  BOOST_CHECK(queue.push(job(1, Priority::Selected)) == Result::Queued);
  std::size_t key = 0;
  std::thread waiter(
      [&queue, &key]
      {
        auto j = queue.pop(true, std::chrono::seconds(10));
        if (j)
          key = j->key;
      });
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  const auto start = std::chrono::steady_clock::now();
  BOOST_CHECK(queue.push(job(2, Priority::Requested)) == Result::Queued);
  waiter.join();
  BOOST_CHECK_EQUAL(key, 2U);
  BOOST_CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(5));
}

BOOST_AUTO_TEST_CASE(timed_pop_returns_when_stopped)
{
  PrecontourQueue queue(settings());
  bool empty = false;
  std::thread waiter([&queue, &empty] { empty = !queue.pop(false, std::chrono::seconds(10)); });
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  const auto start = std::chrono::steady_clock::now();
  queue.stop();
  waiter.join();
  BOOST_CHECK(empty);
  BOOST_CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(5));
}

BOOST_AUTO_TEST_CASE(requests_do_not_starve_the_other_jobs)
{
  auto s = settings(100, 100);
  s.requested_run = 3;
  PrecontourQueue queue(s);
  BOOST_CHECK(queue.push(job(100, Priority::Forced)) == Result::Queued);
  for (std::size_t i = 1; i <= 5; i++)
    BOOST_CHECK(queue.push(job(i, Priority::Requested)) == Result::Queued);

  BOOST_CHECK_EQUAL(pop_key(queue), 1U);
  BOOST_CHECK_EQUAL(pop_key(queue), 2U);
  BOOST_CHECK_EQUAL(pop_key(queue), 3U);
  BOOST_CHECK_EQUAL(pop_key(queue), 100U);
  BOOST_CHECK_EQUAL(pop_key(queue), 4U);
  BOOST_CHECK_EQUAL(pop_key(queue), 5U);

  // A busy thread never takes the other jobs
  BOOST_CHECK(queue.push(job(101, Priority::Selected)) == Result::Queued);
  for (std::size_t i = 6; i <= 9; i++)
    BOOST_CHECK(queue.push(job(i, Priority::Requested)) == Result::Queued);
  for (std::size_t i = 6; i <= 9; i++)
  {
    auto j = queue.tryPop(true);
    BOOST_REQUIRE(j);
    BOOST_CHECK_EQUAL(j->key, i);
  }
  BOOST_CHECK_EQUAL(pop_key(queue), 101U);
}
