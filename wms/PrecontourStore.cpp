#include "PrecontourStore.h"
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <algorithm>
#include <ogr_geometry.h>
#include <utility>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
// Rough per-entry overhead of the containers and the OGR objects besides the vertices
constexpr std::size_t EntryOverhead = 256;

PrecontourStore::PrecontourStore(std::size_t theMaxBytes) : itsMaxBytes(theMaxBytes) {}

std::size_t PrecontourStore::key(std::size_t theModelHash,
                                 std::size_t theRecipeHash,
                                 const Fmi::DateTime& theTime)
{
  auto seed = theModelHash;
  Fmi::hash_combine(seed, theRecipeHash);
  Fmi::hash_combine(seed, Fmi::hash_value(theTime));
  return seed;
}

namespace
{
void add_path(const OGRSimpleCurve& theCurve, bool theRing, PrecontourStore::Index& theIndex)
{
  PrecontourStore::Path path;
  theCurve.getEnvelope(&path.envelope);

  const std::size_t n = theCurve.getNumPoints();
  const std::size_t chunk = PrecontourStore::ChunkSize;
  if (n >= 4 * chunk)
  {
    path.first_chunk = theIndex.chunks.size();
    for (std::size_t start = 0; start < n; start += chunk)
    {
      const std::size_t end = std::min(n, start + chunk);
      OGREnvelope env;
      for (std::size_t i = start; i < end; i++)
      {
        const double x = theCurve.getX(static_cast<int>(i));
        const double y = theCurve.getY(static_cast<int>(i));
        if (i == start)
        {
          env.MinX = env.MaxX = x;
          env.MinY = env.MaxY = y;
        }
        else
        {
          env.MinX = std::min(env.MinX, x);
          env.MaxX = std::max(env.MaxX, x);
          env.MinY = std::min(env.MinY, y);
          env.MaxY = std::max(env.MaxY, y);
        }
      }
      theIndex.chunks.push_back(env);
      ++path.chunk_count;
    }

    if (theRing)
    {
      double area = 0;
      for (std::size_t i = 0; i + 1 < n; i++)
        area += theCurve.getX(static_cast<int>(i)) * theCurve.getY(static_cast<int>(i + 1)) -
                theCurve.getX(static_cast<int>(i + 1)) * theCurve.getY(static_cast<int>(i));
      path.area = 0.5 * area;
    }
  }
  theIndex.paths.push_back(path);
}

void add_polygon(const OGRPolygon& thePolygon, PrecontourStore::Index& theIndex)
{
  if (thePolygon.getExteriorRing() == nullptr)
    return;
  add_path(*thePolygon.getExteriorRing(), true, theIndex);
  for (int i = 0, n = thePolygon.getNumInteriorRings(); i < n; i++)
    add_path(*thePolygon.getInteriorRing(i), true, theIndex);
}

PrecontourStore::Index make_index(const OGRGeometry* theGeom)
{
  PrecontourStore::Index index;
  if (theGeom == nullptr)
    return index;

  switch (wkbFlatten(theGeom->getGeometryType()))
  {
    case wkbPolygon:
      add_polygon(*theGeom->toPolygon(), index);
      break;
    case wkbMultiPolygon:
      for (const auto* poly : *theGeom->toMultiPolygon())
        add_polygon(*poly, index);
      break;
    case wkbLineString:
      add_path(*theGeom->toLineString(), false, index);
      break;
    case wkbMultiLineString:
      for (const auto* line : *theGeom->toMultiLineString())
        add_path(*line, false, index);
      break;
    default:
      break;
  }
  return index;
}
}  // namespace

PrecontourStore::Stored::Stored(Geometries theGeometries) : geometries(std::move(theGeometries))
{
  index.reserve(geometries.size());
  for (const auto& geom : geometries)
    index.push_back(make_index(geom.get()));
}

std::size_t PrecontourStore::bytes(const Stored& theStored)
{
  // The WKB size is close to the size of the coordinates in memory
  std::size_t n = EntryOverhead;
  for (const auto& geom : theStored.geometries)
    if (geom)
      n += geom->WkbSize() + EntryOverhead;
  for (const auto& index : theStored.index)
    n += index.paths.size() * sizeof(Path) + index.chunks.size() * sizeof(OGREnvelope);
  return n;
}

PrecontourStore::StoredPtr PrecontourStore::find(std::size_t theKey)
{
  std::scoped_lock lock(itsMutex);
  auto pos = itsEntries.find(theKey);
  if (pos == itsEntries.end())
  {
    ++itsMisses;
    return {};
  }
  ++itsHits;
  itsLRU.splice(itsLRU.begin(), itsLRU, pos->second.lru);
  return pos->second.geometries;
}

bool PrecontourStore::contains(std::size_t theKey) const
{
  std::scoped_lock lock(itsMutex);
  return itsEntries.find(theKey) != itsEntries.end();
}

void PrecontourStore::erase(std::unordered_map<std::size_t, Entry>::iterator theEntry)
{
  auto& entry = theEntry->second;
  itsBytes -= entry.bytes;
  itsLRU.erase(entry.lru);

  auto model = itsModelKeys.find(entry.model);
  if (model != itsModelKeys.end())
  {
    model->second.erase(theEntry->first);
    if (model->second.empty())
      itsModelKeys.erase(model);
  }
  itsEntries.erase(theEntry);
}

void PrecontourStore::insert(std::size_t theKey, std::size_t theModelHash, StoredPtr theStored)
{
  try
  {
    if (!theStored)
      return;

    const auto size = bytes(*theStored);

    std::scoped_lock lock(itsMutex);

    if (size > itsMaxBytes)
      return;

    auto old = itsEntries.find(theKey);
    if (old != itsEntries.end())
      erase(old);

    while (itsBytes + size > itsMaxBytes && !itsLRU.empty())
    {
      erase(itsEntries.find(itsLRU.back()));
      ++itsEvictions;
    }

    itsLRU.push_front(theKey);
    Entry entry;
    entry.geometries = std::move(theStored);
    entry.model = theModelHash;
    entry.bytes = size;
    entry.lru = itsLRU.begin();
    itsEntries.emplace(theKey, std::move(entry));
    itsModelKeys[theModelHash].insert(theKey);
    itsBytes += size;
    ++itsInserts;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to store precontoured geometries");
  }
}

void PrecontourStore::removeModel(std::size_t theModelHash)
{
  std::scoped_lock lock(itsMutex);
  auto model = itsModelKeys.find(theModelHash);
  if (model == itsModelKeys.end())
    return;

  // erase() modifies the set, hence take a copy
  const auto keys = model->second;
  for (auto k : keys)
  {
    auto pos = itsEntries.find(k);
    if (pos != itsEntries.end())
      erase(pos);
  }
}

void PrecontourStore::retainModels(const std::set<std::size_t>& theModelHashes)
{
  std::set<std::size_t> obsolete;
  {
    std::scoped_lock lock(itsMutex);
    for (const auto& model_keys : itsModelKeys)
      if (theModelHashes.find(model_keys.first) == theModelHashes.end())
        obsolete.insert(model_keys.first);
  }
  for (auto model : obsolete)
    removeModel(model);
}

PrecontourStore::Statistics PrecontourStore::statistics() const
{
  std::scoped_lock lock(itsMutex);
  Statistics s;
  s.entries = itsEntries.size();
  s.bytes = itsBytes;
  s.max_bytes = itsMaxBytes;
  s.models = itsModelKeys.size();
  s.hits = itsHits;
  s.misses = itsMisses;
  s.inserts = itsInserts;
  s.evictions = itsEvictions;
  return s;
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
