// Unit tests for the disk store of precontoured geometries

#define BOOST_TEST_MODULE PrecontourDiskStoreTest
#include "PrecontourDiskStore.h"
#include <boost/test/unit_test.hpp>
#include <filesystem>
#include <fstream>
#include <memory>
#include <ogr_geometry.h>
#include <set>
#include <string>
#include <unistd.h>

using SmartMet::Plugin::Dali::PrecontourDiskStore;
using SmartMet::Plugin::Dali::PrecontourStore;
namespace fs = std::filesystem;

namespace
{
PrecontourStore::Geometries geometries(int n)
{
  auto ring = std::make_unique<OGRLinearRing>();
  ring->addPoint(0, 0);
  ring->addPoint(n, 0);
  ring->addPoint(n, n);
  ring->addPoint(0, n);
  ring->addPoint(0, 0);
  auto poly = std::make_shared<OGRPolygon>();
  poly->addRingDirectly(ring.release());

  auto line = std::make_shared<OGRLineString>();
  line->addPoint(0.5, 0.25);
  line->addPoint(n, 1.75);

  PrecontourStore::Geometries geoms;
  geoms.push_back(poly);
  geoms.push_back(nullptr);
  geoms.push_back(line);
  return geoms;
}

// A fresh directory for each test
struct Fixture
{
  fs::path dir;
  Fixture()
  {
    dir = fs::temp_directory_path() /
          ("precontour-disk-test-" + std::to_string(getpid()) + "-" + std::to_string(counter++));
    fs::remove_all(dir);
  }
  ~Fixture() { fs::remove_all(dir); }

  PrecontourDiskStore::Settings settings(std::size_t max_size = 1000000) const
  {
    PrecontourDiskStore::Settings s;
    s.path = dir.string();
    s.max_size = max_size;
    s.max_age = 3600;
    s.min_free = 0;
    s.grace = 0;
    return s;
  }
  static int counter;
};
int Fixture::counter = 0;

std::size_t count_files(const fs::path& dir)
{
  std::size_t n = 0;
  for (const auto& f : fs::recursive_directory_iterator(dir))
    if (f.is_regular_file() && f.path().extension() == ".wkb")
      ++n;
  return n;
}
}  // namespace

BOOST_AUTO_TEST_CASE(serialize_round_trip)
{
  const auto geoms = geometries(10);
  const auto data = PrecontourDiskStore::serialize(geoms);
  const auto back = PrecontourDiskStore::deserialize(data);
  BOOST_REQUIRE_EQUAL(back.size(), 3);
  BOOST_CHECK(back[1] == nullptr);
  BOOST_CHECK(back[0]->Equals(geoms[0].get()));
  BOOST_CHECK(back[2]->Equals(geoms[2].get()));

  BOOST_CHECK_THROW(PrecontourDiskStore::deserialize(data.substr(0, data.size() - 3)),
                    std::exception);
  BOOST_CHECK_THROW(PrecontourDiskStore::deserialize("XXXX"), std::exception);
}

BOOST_FIXTURE_TEST_CASE(write_find_and_reuse, Fixture)
{
  {
    PrecontourDiskStore store(settings(), "v1");
    BOOST_CHECK(!store.write(1, 100, geometries(5), false));  // not open
    store.open();
    BOOST_CHECK(store.write(1, 100, geometries(5), false));
    BOOST_CHECK(store.write(2, 200, geometries(6), true));
    BOOST_CHECK(store.contains(100));
    BOOST_CHECK(store.find(2, 100) == nullptr);  // wrong model
    auto found = store.find(1, 100);
    BOOST_REQUIRE(found);
    BOOST_CHECK_EQUAL(found->geometries.size(), 3);
  }

  // Same version: files are reused
  {
    PrecontourDiskStore store(settings(), "v1");
    store.open();
    BOOST_CHECK_EQUAL(store.statistics().reused_files, 2);
    BOOST_CHECK(store.find(2, 200) != nullptr);
  }

  // New version: files are deleted
  {
    PrecontourDiskStore store(settings(), "v2");
    store.open();
    BOOST_CHECK_EQUAL(store.statistics().reused_files, 0);
    BOOST_CHECK_EQUAL(store.statistics().deleted_files, 2);
    BOOST_CHECK(store.find(1, 100) == nullptr);
    BOOST_CHECK_EQUAL(count_files(dir), 0);
  }
}

BOOST_FIXTURE_TEST_CASE(foreign_files_are_kept, Fixture)
{
  fs::create_directories(dir / "0000000000000001");
  fs::create_directories(dir / "notes");
  std::ofstream(dir / "0000000000000001" / "readme.txt") << "keep";
  std::ofstream(dir / "notes" / "0000000000000064.wkb") << "keep";
  std::ofstream(dir / "0000000000000001" / "0000000000000064.wkb.1a.tmp") << "partial";

  PrecontourDiskStore store(settings(), "v1");
  store.open();
  BOOST_CHECK(fs::exists(dir / "0000000000000001" / "readme.txt"));
  BOOST_CHECK(fs::exists(dir / "notes" / "0000000000000064.wkb"));
  BOOST_CHECK(!fs::exists(dir / "0000000000000001" / "0000000000000064.wkb.1a.tmp"));
}

BOOST_FIXTURE_TEST_CASE(corrupted_file_is_a_miss, Fixture)
{
  PrecontourDiskStore store(settings(), "v1");
  store.open();
  BOOST_CHECK(store.write(1, 100, geometries(5), false));
  std::ofstream(dir / "0000000000000001" / "0000000000000064.wkb") << "garbage";
  BOOST_CHECK(store.find(1, 100) == nullptr);
  BOOST_CHECK(!store.contains(100));
  BOOST_CHECK_EQUAL(store.statistics().read_failures, 1);
}

BOOST_FIXTURE_TEST_CASE(sweep_removes_dead_models_and_keeps_forced, Fixture)
{
  const auto size = PrecontourDiskStore::serialize(geometries(5)).size();
  PrecontourDiskStore store(settings(3 * size), "v1");
  store.open();
  BOOST_CHECK(store.write(1, 101, geometries(5), true));
  BOOST_CHECK(store.write(1, 102, geometries(5), false));
  BOOST_CHECK(store.write(2, 201, geometries(5), false));
  BOOST_CHECK(store.write(3, 301, geometries(5), false));

  // Too large by one file: the least recently used non-forced file goes
  store.find(1, 102);
  store.sweep(std::nullopt);
  BOOST_CHECK(store.contains(101));
  BOOST_CHECK(store.contains(102));
  BOOST_CHECK(!store.contains(201));
  BOOST_CHECK(store.contains(301));
  BOOST_CHECK_EQUAL(count_files(dir), 3);

  // Model 3 is no longer loaded
  store.sweep(std::set<std::size_t>{1});
  BOOST_CHECK(!store.contains(301));
  BOOST_CHECK(!fs::exists(dir / "0000000000000003"));

  store.removeModel(1);
  BOOST_CHECK_EQUAL(store.statistics().files, 0);
  BOOST_CHECK_EQUAL(store.statistics().bytes, 0);
  BOOST_CHECK_EQUAL(count_files(dir), 0);
}

BOOST_FIXTURE_TEST_CASE(low_free_space_stops_writes, Fixture)
{
  auto s = settings();
  s.min_free = std::numeric_limits<std::size_t>::max();
  PrecontourDiskStore store(s, "v1");
  store.open();
  BOOST_CHECK(!store.write(1, 100, geometries(5), false));
  BOOST_CHECK(!store.statistics().writable);
}
