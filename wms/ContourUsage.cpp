#include "ContourUsage.h"
#include <fmt/chrono.h>
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <spine/Table.h>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <utility>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
std::size_t lead_bin(double theLeadHours)
{
  const auto hour = static_cast<int>(std::floor(theLeadHours));
  const auto clamped = std::clamp(hour, ContourUsage::MinLeadHour, ContourUsage::MaxLeadHour);
  return static_cast<std::size_t>(clamped - ContourUsage::MinLeadHour);
}

// Shortest range of bins covering the given fraction of the total
std::pair<int, int> covering_range(const std::array<float, ContourUsage::LeadBins>& theLeads,
                                   double theCoverage)
{
  double total = 0;
  for (auto v : theLeads)
    total += v;

  if (total <= 0)
    return {0, 0};

  const double needed = std::clamp(theCoverage, 0.0, 1.0) * total;

  std::size_t best_first = 0;
  std::size_t best_last = theLeads.size() - 1;
  double sum = 0;
  std::size_t first = 0;
  for (std::size_t last = 0; last < theLeads.size(); ++last)
  {
    sum += theLeads[last];
    // Drop bins from the start while the rest still covers enough
    while (first < last && sum - theLeads[first] >= needed)
      sum -= theLeads[first++];
    if (sum >= needed && last - first < best_last - best_first)
    {
      best_first = first;
      best_last = last;
    }
  }

  return {static_cast<int>(best_first) + ContourUsage::MinLeadHour,
          static_cast<int>(best_last) + ContourUsage::MinLeadHour};
}

std::string format_time(std::time_t theTime)
{
  if (theTime == 0)
    return "-";
  std::tm tm{};
  gmtime_r(&theTime, &tm);
  return fmt::format("{:%Y-%m-%dT%H:%M:%SZ}", tm);
}

}  // namespace

// ----------------------------------------------------------------------

std::size_t ContourRecipe::baseHash() const
{
  auto seed = Fmi::hash_value(type);
  Fmi::hash_combine(seed, Fmi::hash_value(source));
  Fmi::hash_combine(seed, Fmi::hash_value(producer));
  Fmi::hash_combine(seed, Fmi::hash_value(parameter));
  Fmi::hash_combine(seed, Fmi::hash_value(level));
  Fmi::hash_combine(seed, options_hash);
  return seed;
}

std::size_t ContourRecipe::hash() const
{
  auto seed = baseHash();
  Fmi::hash_combine(seed, crs_hash);
  return seed;
}

std::size_t ContourRecipe::optionsHash(const Engine::Contour::Options& theOptions)
{
  try
  {
    // Not included: time, bbox, subdivide and threads
    auto seed = theOptions.parameter.hashValue();
    Fmi::hash_combine(seed, Fmi::hash_value(theOptions.level));
    Fmi::hash_combine(seed, Fmi::hash_value(static_cast<int>(theOptions.interpolation)));
    Fmi::hash_combine(seed, Fmi::hash_value(theOptions.extrapolation));
    Fmi::hash_combine(seed, Fmi::hash_value(theOptions.multiplier));
    Fmi::hash_combine(seed, Fmi::hash_value(theOptions.offset));
    Fmi::hash_combine(seed, Fmi::hash_value(theOptions.filter_size));
    Fmi::hash_combine(seed, Fmi::hash_value(theOptions.filter_degree));
    if (theOptions.smoother)
      Fmi::hash_combine(seed, theOptions.smoother->hash());
    Fmi::hash_combine(seed, Fmi::hash_value(theOptions.minarea));
    Fmi::hash_combine(seed, Fmi::hash_value(theOptions.closed_range));
    Fmi::hash_combine(seed, Fmi::hash_value(theOptions.validate));
    Fmi::hash_combine(seed, Fmi::hash_value(theOptions.strict));
    Fmi::hash_combine(seed, Fmi::hash_value(theOptions.desliver));
    for (auto value : theOptions.isovalues)
      Fmi::hash_combine(seed, Fmi::hash_value(value));
    for (const auto& range : theOptions.limits)
    {
      Fmi::hash_combine(seed, Fmi::hash_value(range.lolimit));
      Fmi::hash_combine(seed, Fmi::hash_value(range.hilimit));
    }
    return seed;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to hash contour recipe options");
  }
}

// ----------------------------------------------------------------------

ContourUsage::ContourUsage(std::size_t theMaxRecipes, double theHalfLife)
    : itsMaxPerShard(std::max<std::size_t>(1, (theMaxRecipes + NumShards - 1) / NumShards)),
      itsTau(std::max(1.0, theHalfLife) / std::log(2.0))
{
}

double ContourUsage::decay(std::time_t theFrom, std::time_t theTo) const
{
  if (theTo <= theFrom)
    return 1.0;
  return std::exp(-static_cast<double>(theTo - theFrom) / itsTau);
}

void ContourUsage::record(const ContourRecipe& theRecipe,
                          double theLeadHours,
                          std::optional<double> theCost)
{
  record(theRecipe, theLeadHours, theCost, std::time(nullptr));
}

void ContourUsage::record(const ContourRecipe& theRecipe,
                          double theLeadHours,
                          std::optional<double> theCost,
                          std::time_t theTime)
{
  try
  {
    const auto key = theRecipe.hash();
    auto& shard = itsShards[key % NumShards];
    std::scoped_lock lock(shard.mutex);

    auto pos = shard.entries.find(key);
    if (pos == shard.entries.end())
    {
      // Make room by dropping the least used recipe which is not forced. If all
      // of them are forced the shard grows.
      if (shard.entries.size() >= itsMaxPerShard)
      {
        auto victim = shard.entries.end();
        double lowest = 0;
        for (auto it = shard.entries.begin(); it != shard.entries.end(); ++it)
        {
          if (it->second.recipe.forced)
            continue;
          const double value = it->second.requests * decay(it->second.updated, theTime);
          if (victim == shard.entries.end() || value < lowest)
          {
            lowest = value;
            victim = it;
          }
        }
        if (victim != shard.entries.end())
          shard.entries.erase(victim);
      }

      Entry entry;
      entry.recipe = theRecipe;
      entry.updated = theTime;
      pos = shard.entries.emplace(key, std::move(entry)).first;
    }

    auto& entry = pos->second;
    const double factor = decay(entry.updated, theTime);
    if (factor < 1.0)
    {
      entry.requests *= factor;
      entry.contourings *= factor;
      entry.cost *= factor;
      for (auto& v : entry.leads)
        v = static_cast<float>(v * factor);
    }
    entry.updated = std::max(entry.updated, theTime);
    entry.requests += 1;
    if (theCost)
    {
      entry.contourings += 1;
      entry.cost += *theCost;
    }
    // Keep the latest options, they may change with configuration updates
    if (theRecipe.options)
      entry.recipe.options = theRecipe.options;
    if (theRecipe.forced)
      entry.recipe.forced = true;
    if (theRecipe.grid)
      entry.recipe.grid = theRecipe.grid;
    entry.leads[lead_bin(theLeadHours)] += 1;
    ++entry.count;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to record contour usage");
  }
}

std::vector<ContourUsage::Summary> ContourUsage::summaries(double theCoverage) const
{
  return summaries(theCoverage, std::time(nullptr));
}

std::vector<ContourUsage::Summary> ContourUsage::summaries(double theCoverage,
                                                           std::time_t theTime) const
{
  try
  {
    std::vector<Summary> result;
    const double tau_hours = itsTau / 3600.0;

    for (const auto& shard : itsShards)
    {
      std::scoped_lock lock(shard.mutex);
      for (const auto& key_entry : shard.entries)
      {
        const auto& entry = key_entry.second;
        const double factor = decay(entry.updated, theTime);

        Summary s;
        s.recipe = entry.recipe;
        // A steady rate r per hour accumulates r * tau_hours decayed requests
        s.rate = entry.requests * factor / tau_hours;
        s.cost = (entry.contourings > 0 ? entry.cost / entry.contourings : 0);
        s.score = s.rate * s.cost;
        s.count = entry.count;
        s.last_used = entry.updated;
        std::tie(s.lead_first, s.lead_last) = covering_range(entry.leads, theCoverage);
        result.push_back(std::move(s));
      }
    }

    std::sort(result.begin(),
              result.end(),
              [](const Summary& a, const Summary& b) { return a.score > b.score; });
    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to summarize contour usage");
  }
}

std::size_t ContourUsage::size() const
{
  std::size_t n = 0;
  for (const auto& shard : itsShards)
  {
    std::scoped_lock lock(shard.mutex);
    n += shard.entries.size();
  }
  return n;
}

std::unique_ptr<Spine::Table> ContourUsage::table(double theCoverage) const
{
  try
  {
    auto table = std::make_unique<Spine::Table>();
    table->setTitle("Contouring usage");
    table->setNames({"Score",
                     "Rate/h",
                     "Cost ms",
                     "Count",
                     "Type",
                     "Source",
                     "Producer",
                     "Parameter",
                     "Level",
                     "CRS",
                     fmt::format("Lead hours ({:.0f}%)", 100 * theCoverage),
                     "Eligible",
                     "Forced",
                     "Last used",
                     "Recipe"});

    std::size_t row = 0;
    for (const auto& s : summaries(theCoverage))
    {
      std::size_t col = 0;
      table->set(col++, row, fmt::format("{:.0f}", s.score));
      table->set(col++, row, fmt::format("{:.2f}", s.rate));
      table->set(col++, row, fmt::format("{:.1f}", s.cost));
      table->set(col++, row, fmt::format("{}", s.count));
      table->set(col++, row, s.recipe.type);
      table->set(col++, row, s.recipe.source);
      table->set(col++, row, s.recipe.producer);
      table->set(col++, row, s.recipe.parameter);
      table->set(col++, row, s.recipe.level ? fmt::format("{}", *s.recipe.level) : "-");
      table->set(col++, row, s.recipe.crs);
      table->set(col++, row, fmt::format("{}..{}", s.lead_first, s.lead_last));
      table->set(col++, row, s.recipe.ineligible.empty() ? "yes" : s.recipe.ineligible);
      table->set(col++, row, s.recipe.forced ? "yes" : "");
      table->set(col++, row, format_time(s.last_used));
      table->set(col++, row, fmt::format("{:x}", s.recipe.hash()));
      ++row;
    }
    return table;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to build contour usage table");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
