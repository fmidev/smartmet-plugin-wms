// ======================================================================
/*!
 * \brief The view key 'at' of press products: the valid time of a view
 *        relative to the product day or the run day, or the latest data time
 */
// ======================================================================

#pragma once

#include <json/forwards.h>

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

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
