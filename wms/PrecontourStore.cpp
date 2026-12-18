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

std::size_t PrecontourStore::bytes(const Geometries& theGeometries)
{
  // The WKB size is close to the size of the coordinates in memory
  std::size_t n = EntryOverhead;
  for (const auto& geom : theGeometries)
    if (geom)
      n += geom->WkbSize() + EntryOverhead;
  return n;
}

PrecontourStore::GeometriesPtr PrecontourStore::find(std::size_t theKey)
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

void PrecontourStore::insert(std::size_t theKey,
                             std::size_t theModelHash,
                             GeometriesPtr theGeometries)
{
  try
  {
    if (!theGeometries)
      return;

    const auto size = bytes(*theGeometries);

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
    entry.geometries = std::move(theGeometries);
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
