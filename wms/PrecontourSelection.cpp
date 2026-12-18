#include "PrecontourSelection.h"
#include <macgyver/Exception.h>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
// Recipes which differ only by the spatial reference
struct Group
{
  std::vector<const ContourUsage::Summary*> members;  // by descending score
  double score = 0;
  int lead_first = 0;
  int lead_last = 0;
};

bool candidate(const ContourUsage::Summary& theSummary,
               const std::string& theProducer,
               const std::string& theSource)
{
  const auto& recipe = theSummary.recipe;
  return (recipe.producer == theProducer && recipe.source == theSource &&
          recipe.ineligible.empty() && recipe.options && (theSource != "grid" || recipe.grid));
}

}  // namespace

std::vector<PrecontourSelection> selectRecipes(
    const std::vector<ContourUsage::Summary>& theSummaries,
    const std::string& theProducer,
    bool theProducerEnabled,
    const PrecontourSelectionSettings& theSettings,
    const CrsResolver& theResolver,
    const std::string& theSource)
{
  try
  {
    // Group the candidates by the recipe without the spatial reference

    std::vector<Group> groups;
    std::unordered_map<std::size_t, std::size_t> group_index;

    for (const auto& summary : theSummaries)
    {
      if (!candidate(summary, theProducer, theSource))
        continue;

      const auto base = summary.recipe.baseHash();
      auto pos = group_index.find(base);
      if (pos == group_index.end())
      {
        pos = group_index.emplace(base, groups.size()).first;
        groups.emplace_back();
        groups.back().lead_first = summary.lead_first;
        groups.back().lead_last = summary.lead_last;
      }

      auto& group = groups[pos->second];
      group.members.push_back(&summary);
      group.score += summary.score;
      group.lead_first = std::min(group.lead_first, summary.lead_first);
      group.lead_last = std::max(group.lead_last, summary.lead_last);
    }

    std::stable_sort(groups.begin(),
                     groups.end(),
                     [](const Group& a, const Group& b) { return a.score > b.score; });

    std::vector<PrecontourSelection> ret;
    std::unordered_set<std::size_t> selected;

    auto add = [&ret, &selected](const ContourRecipe& recipe, bool all_times, const Group& group)
    {
      if (!selected.insert(recipe.hash()).second)
        return;
      PrecontourSelection s;
      s.recipe = recipe;
      s.all_times = all_times;
      s.lead_first = group.lead_first;
      s.lead_last = group.lead_last;
      ret.push_back(std::move(s));
    };

    // Forced recipes first

    for (const auto& group : groups)
      for (const auto* member : group.members)
        if (member->recipe.forced)
          add(member->recipe, true, group);

    if (!theProducerEnabled)
      return ret;

    // Then the groups by score

    std::size_t ngroups = 0;
    for (const auto& group : groups)
    {
      // The scores are in milliseconds of contouring per hour, the thresholds in seconds
      if (group.score < 1000 * theSettings.score_threshold)
        break;  // sorted by score
      if (++ngroups > theSettings.max_recipes)
        break;

      // The default spatial references, using the options of the most used variant
      const auto& best = group.members.front()->recipe;
      for (const auto& name : theSettings.crs_default)
      {
        const auto variant = (theResolver ? theResolver(name) : std::nullopt);
        if (!variant)
          continue;
        auto recipe = best;
        recipe.crs = variant->crs;
        recipe.crs_hash = variant->hash;
        recipe.forced = false;
        add(recipe, false, group);
      }

      // Other spatial references used often enough
      for (const auto* member : group.members)
        if (member->score >= 1000 * theSettings.crs_threshold)
          add(member->recipe, false, group);
    }

    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to select the recipes to precontour");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
