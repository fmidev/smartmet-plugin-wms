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
PrecontourStore::StoredPtr geometries(int n)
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

  PrecontourStore::Geometries geoms;
  geoms.push_back(poly);
  geoms.push_back(nullptr);
  return std::make_shared<const PrecontourStore::Stored>(std::move(geoms));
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
  BOOST_CHECK_EQUAL(found->geometries.size(), 2U);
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

BOOST_AUTO_TEST_CASE(path_envelopes)
{
  // A polygon with a hole, an empty slot and two lines
  auto exterior = std::make_unique<OGRLinearRing>();
  exterior->addPoint(0, 0);
  exterior->addPoint(10, 0);
  exterior->addPoint(10, 10);
  exterior->addPoint(0, 10);
  exterior->addPoint(0, 0);
  auto hole = std::make_unique<OGRLinearRing>();
  hole->addPoint(2, 2);
  hole->addPoint(2, 3);
  hole->addPoint(3, 3);
  hole->addPoint(2, 2);
  auto poly = std::make_shared<OGRPolygon>();
  poly->addRingDirectly(exterior.release());
  poly->addRingDirectly(hole.release());

  auto lines = std::make_shared<OGRMultiLineString>();
  OGRLineString a;
  a.addPoint(0, 0);
  a.addPoint(1, 1);
  OGRLineString b;
  b.addPoint(5, 6);
  b.addPoint(7, 8);
  lines->addGeometry(&a);
  lines->addGeometry(&b);

  const PrecontourStore::Stored stored(PrecontourStore::Geometries{poly, nullptr, lines});
  BOOST_REQUIRE_EQUAL(stored.index.size(), 3U);
  const auto& p = stored.index[0].paths;
  BOOST_REQUIRE_EQUAL(p.size(), 2U);
  BOOST_CHECK_EQUAL(p[0].envelope.MaxX, 10);
  BOOST_CHECK_EQUAL(p[1].envelope.MinX, 2);
  BOOST_CHECK_EQUAL(p[1].envelope.MaxY, 3);
  BOOST_CHECK_EQUAL(p[0].chunk_count, 0U);  // short paths have no chunks
  BOOST_CHECK(stored.index[1].paths.empty());
  const auto& l = stored.index[2].paths;
  BOOST_REQUIRE_EQUAL(l.size(), 2U);
  BOOST_CHECK_EQUAL(l[1].envelope.MinX, 5);
  BOOST_CHECK_EQUAL(l[1].envelope.MaxY, 8);
}

BOOST_AUTO_TEST_CASE(long_rings_have_chunks)
{
  // A counter-clockwise square with 1000 points on each side
  auto ring = std::make_unique<OGRLinearRing>();
  const int n = 1000;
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

  const PrecontourStore::Stored stored(PrecontourStore::Geometries{poly});
  const auto& index = stored.index.at(0);
  const auto& path = index.paths.at(0);
  const auto npoints = static_cast<std::size_t>(4 * n + 1);
  const auto nchunks = (npoints + PrecontourStore::ChunkSize - 1) / PrecontourStore::ChunkSize;
  BOOST_CHECK_EQUAL(path.chunk_count, nchunks);
  BOOST_CHECK_EQUAL(index.chunks.size(), nchunks);
  BOOST_CHECK_CLOSE(path.area, 1.0 * n * n, 1e-9);  // counter-clockwise is positive

  // The first chunk is on the bottom edge
  BOOST_CHECK_EQUAL(index.chunks[0].MinY, 0);
  BOOST_CHECK_EQUAL(index.chunks[0].MaxY, 0);
  BOOST_CHECK_EQUAL(index.chunks[0].MaxX, PrecontourStore::ChunkSize - 1);
}
