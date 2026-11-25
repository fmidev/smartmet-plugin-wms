// ======================================================================
/*!
 * \brief House-style name overrides of a press product (press.names)
 *
 * press.names is an object {"<tag>": {...}} in the product, or the customer-relative path of a
 * JSON file holding that object. The inline form is parsed with the product; the file is loaded on
 * first use in a request.
 */
// ======================================================================

#pragma once

#include "press/TimeFormat.h"
#include <memory>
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
// The overrides loaded from a file
struct LoadedNames
{
  NameOverridesMap map;
};

// Reads and parses a names file. Throws naming the file if it cannot be read or parsed.
NameOverridesMap loadNameOverrides(const std::string& thePath);

// The overrides of the product of the request: inline, or the file loaded once per request;
// nullptr when the product has none
const NameOverridesMap* nameOverrides(const State& theState);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
