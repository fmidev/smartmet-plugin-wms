// ======================================================================
/*!
 * \brief Evaluating press conditions of layers and views in a request
 */
// ======================================================================

#pragma once

#include "press/Condition.h"
#include <json/forwards.h>
#include <cstddef>
#include <optional>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class Config;
class Properties;
class State;

namespace Press
{
class CustomerSettings;

// The customer settings of the request (press.settings), loaded on first use. Without
// press.settings the settings are empty.
const CustomerSettings& customerSettings(const State& theState);

// Parse an optional "condition" value; throws if press is disabled in the plugin configuration
std::optional<Condition> parseCondition(const Json::Value& theJson, const Config& theConfig);

// The context of a layer or view: the product day is that of its valid time (which includes the
// dayshift, or the run time plus the dayshift if it has none) in press.tz, the run day and hour
// are those of the run time in press.tz (no dayshift)
ConditionContext conditionContext(const Condition& theCondition,
                                  const Properties& theProperties,
                                  const State& theState);

// True if the producer's querydata has a non-missing value of the parameter at the given local
// time (day relative to the product day, hour in press.tz): at the given location or, without
// one, at any location or grid point. A time not in the data or only missing values gives false;
// an unknown producer or parameter throws.
bool dataAvailable(const State& theState,
                   const DataCondition& theCondition,
                   Fmi::Date theProductDay);

// True if there is no condition or it holds
bool conditionHolds(const std::optional<Condition>& theCondition,
                    const Properties& theProperties,
                    const State& theState);

// Hash of the condition and the context values it reads, 0 without a condition
std::size_t conditionHash(const std::optional<Condition>& theCondition,
                          const Properties& theProperties,
                          const State& theState);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
