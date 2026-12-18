// Unit tests for the store of precontoured geometries

#define BOOST_TEST_MODULE PrecontourStoreTest
#include "PrecontourStore.h"
#include <boost/test/unit_test.hpp>
#include <macgyver/DateTime.h>
#include <memory>
#include <ogr_geometry.h>
#include <set>

using SmartMet::Plugin::Dali::PrecontourStore;

namespace
{
// A square polygon with n vertices on each side
PrecontourStore::GeometriesPtr geometries(int n)
{
  auto ring = std::make_unique<OGRLinearRing>();
  for (int i = 0; i < n; i++)
    ring->addPoint(i, 0);
  for (int i = 0; i < n; i++)
    ring->addPoint(n, i);
  for (int i = n; i > 0; i--)
    ring->addPoint(i, n);
  for (int i = n; i >= 0; i--)
    ring->addPoint(0, i);
  auto poly = std::make_shared<OGRPolygon>();
  poly->addRingDirectly(ring.release());

  auto geoms = std::make_shared<PrecontourStore::Geometries>();
  geoms->push_back(poly);
  geoms->push_back(nullptr);
  return geoms;
}

const Fmi::DateTime t1(Fmi::Date(2026, 12, 18), Fmi::TimeDuration(12, 0, 0));
const Fmi::DateTime t2(Fmi::Date(2026, 12, 18), Fmi::TimeDuration(13, 0, 0));
}  // namespace

BOOST_AUTO_TEST_CASE(keys_differ_by_model_recipe_and_time)
{
  const auto k = PrecontourStore::key(1, 2, t1);
  BOOST_CHECK_NE(k, PrecontourStore::key(3, 2, t1));
  BOOST_CHECK_NE(k, PrecontourStore::key(1, 3, t1));
  BOOST_CHECK_NE(k, PrecontourStore::key(1, 2, t2));
  BOOST_CHECK_EQUAL(k, PrecontourStore::key(1, 2, t1));
}

BOOST_AUTO_TEST_CASE(find_insert_and_statistics)
{
  PrecontourStore store(1 << 20);
  BOOST_CHECK(!store.find(1));
  store.insert(1, 100, geometries(10));
  auto found = store.find(1);
  BOOST_REQUIRE(found);
  BOOST_CHECK_EQUAL(found->size(), 2U);
  BOOST_CHECK(store.contains(1));

  const auto s = store.statistics();
  BOOST_CHECK_EQUAL(s.entries, 1U);
  BOOST_CHECK_EQUAL(s.models, 1U);
  BOOST_CHECK_EQUAL(s.hits, 1U);
  BOOST_CHECK_EQUAL(s.misses, 1U);
  BOOST_CHECK_EQUAL(s.bytes, PrecontourStore::bytes(*geometries(10)));
}

BOOST_AUTO_TEST_CASE(least_recently_used_is_evicted)
{
  const auto size = PrecontourStore::bytes(*geometries(100));
  PrecontourStore store(3 * size);
  store.insert(1, 100, geometries(100));
  store.insert(2, 100, geometries(100));
  store.insert(3, 100, geometries(100));
  BOOST_CHECK(store.find(1));  // 2 is now the least recently used
  store.insert(4, 100, geometries(100));

  BOOST_CHECK(store.contains(1));
  BOOST_CHECK(!store.contains(2));
  BOOST_CHECK(store.contains(3));
  BOOST_CHECK(store.contains(4));
  BOOST_CHECK_EQUAL(store.statistics().evictions, 1U);
  BOOST_CHECK_LE(store.statistics().bytes, 3 * size);
}

BOOST_AUTO_TEST_CASE(too_large_is_not_stored)
{
  PrecontourStore store(100);
  store.insert(1, 100, geometries(100));
  BOOST_CHECK(!store.contains(1));
  BOOST_CHECK_EQUAL(store.statistics().bytes, 0U);
}

BOOST_AUTO_TEST_CASE(models_are_removed)
{
  PrecontourStore store(1 << 20);
  store.insert(1, 100, geometries(10));
  store.insert(2, 100, geometries(10));
  store.insert(3, 200, geometries(10));
  store.insert(4, 300, geometries(10));

  store.removeModel(100);
  BOOST_CHECK(!store.contains(1));
  BOOST_CHECK(!store.contains(2));
  BOOST_CHECK(store.contains(3));

  store.retainModels(std::set<std::size_t>{300});
  BOOST_CHECK(!store.contains(3));
  BOOST_CHECK(store.contains(4));

  const auto s = store.statistics();
  BOOST_CHECK_EQUAL(s.entries, 1U);
  BOOST_CHECK_EQUAL(s.models, 1U);
  BOOST_CHECK_EQUAL(s.bytes, PrecontourStore::bytes(*geometries(10)));
}

BOOST_AUTO_TEST_CASE(replacing_an_entry_keeps_the_byte_count)
{
  PrecontourStore store(1 << 20);
  store.insert(1, 100, geometries(10));
  store.insert(1, 100, geometries(20));
  const auto s = store.statistics();
  BOOST_CHECK_EQUAL(s.entries, 1U);
  BOOST_CHECK_EQUAL(s.bytes, PrecontourStore::bytes(*geometries(20)));
}
