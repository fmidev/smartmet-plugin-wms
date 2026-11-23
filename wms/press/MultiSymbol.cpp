#include "press/MultiSymbol.h"
#include <fmt/format.h>
#include <json/reader.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <newbase/NFmiGlobals.h>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <set>
#include <tuple>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
namespace
{
void checkKeys(const Json::Value& theJson,
               const std::vector<std::string>& theAllowed,
               const std::string& theContext)
{
  if (!theJson.isObject())
    throw Fmi::Exception(BCP, theContext + " must be an object");
  for (const auto& name : theJson.getMemberNames())
  {
    bool ok = false;
    for (const auto& allowed : theAllowed)
      ok |= (name == allowed);
    if (!ok)
      throw Fmi::Exception(BCP, theContext + ": unknown key '" + name + "'");
  }
}

MultiBound parseBound(const Json::Value& theJson, const std::string& theContext)
{
  MultiBound bound;
  if (theJson.isNumeric())
    bound.value = theJson.asDouble();
  else if (theJson.isString() && theJson.asString().size() > 1 && theJson.asString()[0] == '$')
    bound.variable = theJson.asString().substr(1);
  else
    throw Fmi::Exception(BCP,
                         theContext + ": a range bound must be a number or a \"$name\" variable");
  return bound;
}

// With theCount empty the count is taken from the first rule
MultiRules parseRules(const Json::Value& theJson,
                      std::optional<std::size_t> theCount,
                      const std::string& theContext)
{
  if (!theJson.isArray() || theJson.empty())
    throw Fmi::Exception(BCP, theContext + ": 'rules' must be a non-empty array");

  MultiRules rules;
  for (const auto& r : theJson)
  {
    const auto ctx = theContext + " rule " + std::to_string(rules.size() + 1);
    checkKeys(r, {"when", "symbol"}, ctx);
    const auto& when = r["when"];
    if (!when.isArray() || when.empty())
      throw Fmi::Exception(BCP, ctx + ": 'when' must be a non-empty array");
    if (!theCount)
      theCount = when.size();
    if (when.size() != *theCount)
      throw Fmi::Exception(BCP,
                           ctx + ": 'when' has " + std::to_string(when.size()) +
                               " ranges, expected one per parameter (" + std::to_string(*theCount) +
                               ")");
    if (!r.isMember("symbol"))
      throw Fmi::Exception(BCP, ctx + ": 'symbol' is required (null draws nothing)");

    MultiRule rule;
    for (const auto& w : when)
    {
      if (w.isNull())
      {
        rule.when.emplace_back();
        continue;
      }
      if (!w.isArray() || w.size() != 2)
        throw Fmi::Exception(BCP, ctx + ": a range must be [lo, hi] or null");
      // lo > hi is accepted, the rule never matches (warned when resolved)
      rule.when.emplace_back(MultiRange{parseBound(w[0], ctx), parseBound(w[1], ctx)});
    }

    const auto& symbol = r["symbol"];
    if (symbol.isString() && !symbol.asString().empty())
      rule.symbol = symbol.asString();
    else if (!symbol.isNull())
      throw Fmi::Exception(BCP, ctx + ": 'symbol' must be a non-empty string or null");

    rules.push_back(rule);
  }
  return rules;
}

// Log a warning once per process
void warnOnce(const std::string& theMessage)
{
  static std::mutex mutex;
  static std::set<std::string> warned;
  {
    std::lock_guard<std::mutex> lock(mutex);
    if (!warned.insert(theMessage).second)
      return;
  }
  std::cerr << "Warning: press: " << theMessage << '\n';
}

double resolve(const MultiBound& theBound,
               const VariableLookup& theLookup,
               const std::string& theContext)
{
  if (theBound.variable.empty())
    return theBound.value;
  const auto value = theLookup ? theLookup(theBound.variable) : std::nullopt;
  if (!value)
    throw Fmi::Exception(BCP,
                         theContext + ": unknown settings variable '$" + theBound.variable + "'");
  return *value;
}

std::pair<long long, long long> stamp(const std::string& thePath)
{
  std::error_code ec;
  const auto mtime = std::filesystem::last_write_time(thePath, ec);
  if (ec)
    throw Fmi::Exception(BCP, "Multisymbol rules file not found or not readable")
        .addParameter("Path", thePath);
  const auto size = std::filesystem::file_size(thePath, ec);
  if (ec)
    throw Fmi::Exception(BCP, "Multisymbol rules file not found or not readable")
        .addParameter("Path", thePath);
  return {static_cast<long long>(mtime.time_since_epoch().count()), static_cast<long long>(size)};
}

std::shared_ptr<MultiTable> readTable(const std::string& thePath)
{
  std::ifstream in(thePath, std::ios::binary);
  if (!in)
    throw Fmi::Exception(BCP, "Failed to open multisymbol rules file")
        .addParameter("Path", thePath);

  Json::CharReaderBuilder builder;
  Json::Value json;
  std::string errors;
  if (!Json::parseFromStream(builder, in, &json, &errors))
    throw Fmi::Exception(BCP, "Failed to parse multisymbol rules file: " + errors)
        .addParameter("Path", thePath);

  const std::string ctx = "Multisymbol rules file";
  checkKeys(json, {"parameters", "rules"}, ctx);

  auto table = std::make_shared<MultiTable>();
  table->path = thePath;
  std::optional<std::size_t> count;
  if (json.isMember("parameters"))
  {
    const auto& params = json["parameters"];
    if (!params.isArray() || params.empty())
      throw Fmi::Exception(BCP, ctx + ": 'parameters' must be a non-empty array of names");
    for (const auto& p : params)
    {
      if (!p.isString() || p.asString().empty())
        throw Fmi::Exception(BCP, ctx + ": 'parameters' must be a non-empty array of names");
      table->parameters.push_back(p.asString());
    }
    count = table->parameters.size();
  }
  table->rules = parseRules(json["rules"], count, ctx);
  return table;
}

}  // namespace

std::size_t ResolvedMultiRule::hash_value() const
{
  std::size_t hash = Fmi::hash_value(symbol);
  for (const auto& w : when)
  {
    Fmi::hash_combine(hash, Fmi::hash_value(w.has_value()));
    if (w)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(w->first));
      Fmi::hash_combine(hash, Fmi::hash_value(w->second));
    }
  }
  return hash;
}

MultiRules parseMultiRules(const Json::Value& theJson,
                           std::size_t theParameterCount,
                           const std::string& theContext)
{
  return parseRules(theJson, theParameterCount, theContext);
}

ResolvedMultiRules resolveMultiRules(const MultiRules& theRules,
                                     const VariableLookup& theLookup,
                                     const std::string& theContext,
                                     bool theWarn)
{
  ResolvedMultiRules ret;
  ret.reserve(theRules.size());
  for (std::size_t i = 0; i < theRules.size(); i++)
  {
    const auto& rule = theRules[i];
    const auto ctx = theContext + " rule " + std::to_string(i + 1);
    ResolvedMultiRule r;
    r.symbol = rule.symbol;
    for (const auto& w : rule.when)
    {
      if (!w)
      {
        r.when.emplace_back();
        continue;
      }
      const double lo = resolve(w->lo, theLookup, ctx);
      const double hi = resolve(w->hi, theLookup, ctx);
      if (lo > hi && theWarn)
        warnOnce(ctx + ": range lo " + fmt::format("{}", lo) + " > hi " + fmt::format("{}", hi) +
                 ", the rule never matches");
      r.when.emplace_back(std::make_pair(lo, hi));
    }
    ret.push_back(std::move(r));
  }
  return ret;
}

std::optional<std::size_t> matchMulti(const ResolvedMultiRules& theRules,
                                      const std::vector<float>& theValues,
                                      bool* theMissingFound)
{
  bool missing_found = false;
  for (std::size_t j = 0; j < theRules.size(); j++)
  {
    const auto& when = theRules[j].when;
    bool ok = (when.size() == theValues.size());
    for (std::size_t i = 0; ok && i < when.size(); i++)
    {
      const float v = theValues[i];
      const bool missing = (v == kFloatMissing || !std::isfinite(v));
      missing_found |= missing;
      if (!when[i])
        continue;  // any value, also a missing one
      if (missing)
        ok = false;
      // qdpress NFmiMultiParamMapping::Map: inclusive bounds compared as floats, so lo > hi
      // never matches
      else if (v < static_cast<float>(when[i]->first) || v > static_cast<float>(when[i]->second))
        ok = false;
    }
    if (ok)
    {
      if (theMissingFound)
        *theMissingFound = false;
      return j;
    }
  }
  if (theMissingFound)
    *theMissingFound = missing_found;
  return {};
}

std::string multiTablePath(const std::string& theName)
{
  if (theName.empty())
    throw Fmi::Exception(BCP, "Multisymbol 'table' must not be empty");
  const std::filesystem::path path(theName);
  if (path.is_absolute() || theName.front() == '/')
    throw Fmi::Exception(BCP, "Multisymbol 'table' must be relative to the customer mappings")
        .addParameter("table", theName);
  for (const auto& part : path)
    if (part == "..")
      throw Fmi::Exception(BCP, "Multisymbol 'table' must not contain '..'")
          .addParameter("table", theName);
  return "mappings/" + theName + ".json";
}

std::shared_ptr<const MultiTable> loadMultiTable(const std::string& thePath,
                                                 const std::vector<std::string>& theParameters)
{
  try
  {
    using Key = std::tuple<std::string, long long, long long>;
    static std::mutex mutex;
    static std::map<Key, std::shared_ptr<const MultiTable>> cache;

    const auto s = stamp(thePath);
    const Key key{thePath, s.first, s.second};

    std::shared_ptr<const MultiTable> table;
    {
      std::lock_guard<std::mutex> lock(mutex);
      auto it = cache.find(key);
      if (it != cache.end())
        table = it->second;
    }
    if (!table)
    {
      auto t = readTable(thePath);
      t->mtime = s.first;
      t->size = s.second;
      table = t;
      std::lock_guard<std::mutex> lock(mutex);
      // Drop older versions of the same file
      for (auto it = cache.begin(); it != cache.end();)
      {
        if (std::get<0>(it->first) == thePath)
          it = cache.erase(it);
        else
          ++it;
      }
      cache[key] = table;
    }

    if (!table->parameters.empty() && table->parameters != theParameters)
      throw Fmi::Exception(BCP,
                           "Multisymbol rules file parameters differ from the cell parameters");
    if (table->rules.front().when.size() != theParameters.size())
      throw Fmi::Exception(BCP,
                           "Multisymbol rules file has " +
                               std::to_string(table->rules.front().when.size()) +
                               " ranges per rule, the cell has " +
                               std::to_string(theParameters.size()) + " parameters");
    return table;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to load multisymbol rules")
        .addParameter("Path", thePath);
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
