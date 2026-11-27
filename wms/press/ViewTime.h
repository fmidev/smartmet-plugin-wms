// ======================================================================
/*!
 * \brief The view key 'at' of press products: the valid time of a view
 *        relative to the product day or the run day, or the latest data time
 */
// ======================================================================

#pragma once

#include <json/forwards.h>
#include <set>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class State;

namespace Press
{
// Replace the 'at' key of every top level view of a press product by the absolute valid time
// 'time' it means. Called on the expanded product JSON after the product time is set and the
// day shift is applied, before the product is initialized. Products without a press block are
// not changed. Throws on invalid 'at' blocks.
void resolveViewTimes(Json::Value& theProduct, const State& theState);

// Resolve the contour 'at' of the weathermaps in the layers (the copies of a repeat layer) as
// resolveViewTimes does for the layers of the product JSON. No-op outside press products.
void resolveRepeatTimes(Json::Value& theLayers, const State& theState);

// press.tz of the product being initialised (set by resolveViewTimes), else "UTC"
std::string pressTimeZone(const State& theState);

// The ids the press product defines itself (attributes.id anywhere, defs included)
std::set<std::string> pressProductIds(const State& theState);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
