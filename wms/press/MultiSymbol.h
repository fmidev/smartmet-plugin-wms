// ======================================================================
/*!
 * \brief Multi-parameter symbol decision tables (qdpress MultiMapping)
 *
 * A rule lists one range per parameter and a symbol. A value matches a
 * range when lo <= value <= hi (both bounds inclusive, compared in single
 * precision as in qdpress), a null range matches any value including a
 * missing one, and a missing value matches only a null range. The first
 * rule whose ranges all match wins; no matching rule draws nothing.
 *
 * Bounds are numbers or "$name" references to the customer settings
 * variables (qdpress $#name), resolved per request.
 */
// ======================================================================

#pragma once

#include <json/value.h>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// A range bound: a number, or the settings variable named by 'variable' when it is not empty
struct MultiBound
{
  double value = 0;
  std::string variable;
};

struct MultiRange
{
  MultiBound lo;
  MultiBound hi;
};

struct MultiRule
{
  std::vector<std::optional<MultiRange>> when;  // per parameter, nullopt matches any value
  std::optional<std::string> symbol;            // nullopt: the rule matches but draws nothing
};

using MultiRules = std::vector<MultiRule>;

// A rule with the variables resolved
struct ResolvedMultiRule
{
  std::vector<std::optional<std::pair<double, double>>> when;
  std::optional<std::string> symbol;

  std::size_t hash_value() const;
};

using ResolvedMultiRules = std::vector<ResolvedMultiRule>;

// Parse a 'rules' array. Every 'when' must have theParameterCount entries. theContext starts
// the error messages. Throws on an empty array, unknown keys, bad bounds or lo > hi (numbers).
MultiRules parseMultiRules(const Json::Value& theJson,
                           std::size_t theParameterCount,
                           const std::string& theContext);

// Value of a settings variable, nullopt if it is not defined
using VariableLookup = std::function<std::optional<double>(const std::string&)>;

// Resolve the variables of the rules; throws naming an unknown variable or a range whose
// resolved lo > hi
ResolvedMultiRules resolveMultiRules(const MultiRules& theRules,
                                     const VariableLookup& theLookup,
                                     const std::string& theContext);

// Index of the first rule matching the values (one per parameter, kFloatMissing or NaN for a
// missing value), nullopt if no rule matches
std::optional<std::size_t> matchMulti(const ResolvedMultiRules& theRules,
                                      const std::vector<float>& theValues);

// A shared rules file: {"parameters": [...] (optional), "rules": [...]}
struct MultiTable
{
  std::string path;
  long long mtime = 0;
  long long size = 0;
  std::vector<std::string> parameters;  // empty if the file names none
  MultiRules rules;
};

// Load (or take from the cache keyed by path, modification time and size) a rules file. The
// rules must have theParameterCount ranges each, and the file's parameters, if given, must equal
// theParameters. Throws naming the path.
std::shared_ptr<const MultiTable> loadMultiTable(const std::string& thePath,
                                                 const std::vector<std::string>& theParameters);

// The rules file path of a table name relative to the customer directory:
// "mappings/<name>.json". The name may contain subdirectories. Throws for an empty or absolute
// name or one with "..".
std::string multiTablePath(const std::string& theName);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
