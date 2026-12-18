// ======================================================================
/*!
 * \brief Selection of the recipes to precontour, see docs/precontouring.md
 *
 * Recipes differing only by the spatial reference are grouped. Forced
 * recipes are always selected, for all time steps. Otherwise a group whose
 * combined score exceeds the score threshold is selected in the default
 * spatial references, and in any other spatial reference whose own score
 * exceeds the CRS threshold.
 */
// ======================================================================

#pragma once

#include "ContourUsage.h"
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
struct PrecontourSelection
{
  ContourRecipe recipe;
  bool all_times = false;  // forced recipes are precontoured for all time steps
  int lead_first = 0;      // otherwise the lead hours to precontour
  int lead_last = 0;
};

struct PrecontourSelectionSettings
{
  double score_threshold = 1.0;  // seconds of contouring per hour
  double crs_threshold = 1.0;    // seconds of contouring per hour
  std::size_t max_recipes = 50;  // statistics based recipe groups per producer
  std::vector<std::string> crs_default;
};

// The definition and hash of a spatial reference name as requests see them, or empty
// if the name is not known
struct CrsVariant
{
  std::string crs;
  std::size_t hash = 0;
};
using CrsResolver = std::function<std::optional<CrsVariant>(const std::string& theName)>;

// Select the recipes of a producer. Statistics based recipes are selected only if
// the producer is enabled, forced ones always. The summaries must be sorted by
// descending score, as ContourUsage::summaries() returns them. Only recipes of the given
// data source are selected, and grid recipes only with their grid specification.
std::vector<PrecontourSelection> selectRecipes(
    const std::vector<ContourUsage::Summary>& theSummaries,
    const std::string& theProducer,
    bool theProducerEnabled,
    const PrecontourSelectionSettings& theSettings,
    const CrsResolver& theResolver,
    const std::string& theSource = "querydata");

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
