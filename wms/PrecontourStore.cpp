#include "PrecontourStore.h"
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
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
void add_envelope(const OGRCurve& theCurve, std::vector<OGREnvelope>& thePaths)
{
  OGREnvelope env;
  theCurve.getEnvelope(&env);
  thePaths.push_back(env);
}

void add_polygon(const OGRPolygon& thePolygon, std::vector<OGREnvelope>& thePaths)
{
  if (thePolygon.getExteriorRing() == nullptr)
    return;
  add_envelope(*thePolygon.getExteriorRing(), thePaths);
  for (int i = 0, n = thePolygon.getNumInteriorRings(); i < n; i++)
    add_envelope(*thePolygon.getInteriorRing(i), thePaths);
}

std::vector<OGREnvelope> path_envelopes(const OGRGeometry* theGeom)
{
  std::vector<OGREnvelope> paths;
  if (theGeom == nullptr)
    return paths;

  switch (wkbFlatten(theGeom->getGeometryType()))
  {
    case wkbPolygon:
      add_polygon(*theGeom->toPolygon(), paths);
      break;
    case wkbMultiPolygon:
      for (const auto* poly : *theGeom->toMultiPolygon())
        add_polygon(*poly, paths);
      break;
    case wkbLineString:
      add_envelope(*theGeom->toLineString(), paths);
      break;
    case wkbMultiLineString:
      for (const auto* line : *theGeom->toMultiLineString())
        add_envelope(*line, paths);
      break;
    default:
      break;
  }
  return paths;
}
}  // namespace

PrecontourStore::Stored::Stored(Geometries theGeometries) : geometries(std::move(theGeometries))
{
  paths.reserve(geometries.size());
  for (const auto& geom : geometries)
    paths.push_back(path_envelopes(geom.get()));
}

std::size_t PrecontourStore::bytes(const Stored& theStored)
{
  // The WKB size is close to the size of the coordinates in memory
  std::size_t n = EntryOverhead;
  for (const auto& geom : theStored.geometries)
    if (geom)
      n += geom->WkbSize() + EntryOverhead;
  for (const auto& paths : theStored.paths)
    n += paths.size() * sizeof(OGREnvelope);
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
