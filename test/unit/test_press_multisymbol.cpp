// ======================================================================
// Unit tests for the multi-parameter symbol rules (qdpress MultiMapping).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressMultiSymbolTest
#include <boost/test/unit_test.hpp>

#include "press/MultiSymbol.h"

#include <json/reader.h>
#include <macgyver/Exception.h>
#include <newbase/NFmiGlobals.h>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <unistd.h>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
Json::Value parse(const std::string& theText)
{
  Json::CharReaderBuilder builder;
  Json::Value json;
  std::string errors;
  std::istringstream in(theText);
  if (!Json::parseFromStream(builder, in, &json, &errors))
    throw std::runtime_error("bad test JSON: " + errors);
  return json;
}

std::map<std::string, double> variables = {{"H", 0.04}, {"k", 0.4}};

std::optional<double> lookup(const std::string& theName)
{
  auto it = variables.find(theName);
  if (it == variables.end())
    return {};
  return it->second;
}

ResolvedMultiRules rules(const std::string& theText, std::size_t theCount)
{
  return resolveMultiRules(parseMultiRules(parse(theText), theCount, "test"), lookup, "test");
}

std::string match(const ResolvedMultiRules& theRules, const std::vector<float>& theValues)
{
  const auto index = matchMulti(theRules, theValues);
  if (!index)
    return "<none>";
  return theRules[*index].symbol.value_or("<null>");
}

std::string error(const std::string& theText, std::size_t theCount)
{
  try
  {
    rules(theText, theCount);
  }
  catch (const Fmi::Exception& e)
  {
    return e.what();
  }
  return "";
}

// Cloudiness, precipitation form, precipitation (as moniMuunnosSymbolit28.inc)
const char* table = R"([
  { "when": [[85, 110], null, [0, "$H"]], "symbol": "pilvinen" },
  { "when": [[0, 85], null, [0, "$H"]], "symbol": "selkea" },
  { "when": [[0, 110], [3, 3], ["$H", "$k"]], "symbol": "heikkolumisade" },
  { "when": [[0, 110], [3, 3], ["$k", 99]], "symbol": "lumisade" },
  { "when": [[0, 110], null, ["$H", 99]], "symbol": "vesisade" },
  { "when": [null, null, null], "symbol": null }
])";
}  // namespace

BOOST_AUTO_TEST_CASE(bounds_are_inclusive)
{
  const auto r = rules(table, 3);
  // Exactly on the upper bound of the first rule
  BOOST_CHECK_EQUAL(match(r, {110, 0, 0.04f}), "pilvinen");
  // Exactly on the lower bound of the first rule wins over the upper bound of the second
  BOOST_CHECK_EQUAL(match(r, {85, 0, 0}), "pilvinen");
  BOOST_CHECK_EQUAL(match(r, {84.9f, 0, 0}), "selkea");
  // Above the upper bound
  BOOST_CHECK_EQUAL(match(r, {50, 0, 0.041f}), "vesisade");
}

BOOST_AUTO_TEST_CASE(bounds_compare_as_float)
{
  // 0.04f < 0.04 in double precision, qdpress compares floats so 0.04f is on the bound
  const auto r = rules(R"([{ "when": [[0.04, 1]], "symbol": "a" }])", 1);
  BOOST_CHECK_EQUAL(match(r, {0.04f}), "a");
}

BOOST_AUTO_TEST_CASE(exact_value_range)
{
  // A single qdpress value (high = low) is written as [v, v]
  const auto r = rules(table, 3);
  BOOST_CHECK_EQUAL(match(r, {50, 3, 0.1f}), "heikkolumisade");
  BOOST_CHECK_EQUAL(match(r, {50, 2, 0.1f}), "vesisade");
}

BOOST_AUTO_TEST_CASE(null_matches_any_value)
{
  const auto r = rules(table, 3);
  BOOST_CHECK_EQUAL(match(r, {90, 1234, 0}), "pilvinen");
  // A missing value matches a null range
  BOOST_CHECK_EQUAL(match(r, {90, kFloatMissing, 0}), "pilvinen");
}

BOOST_AUTO_TEST_CASE(missing_matches_only_null)
{
  const auto r = rules(table, 3);
  // Missing cloudiness: only the catch-all row (symbol null) matches
  const auto index = matchMulti(r, {kFloatMissing, 0, 0});
  BOOST_REQUIRE(index);
  BOOST_CHECK_EQUAL(*index, 5U);
  BOOST_CHECK(!r[*index].symbol);
  BOOST_CHECK_EQUAL(match(r, {NAN, 0, 0}), "<null>");
}

BOOST_AUTO_TEST_CASE(first_match_wins)
{
  const auto r = rules(R"([
    { "when": [[0, 10], null], "symbol": "first" },
    { "when": [[0, 10], [0, 1]], "symbol": "second" }
  ])",
                       2);
  BOOST_CHECK_EQUAL(match(r, {5, 0.5f}), "first");
}

BOOST_AUTO_TEST_CASE(no_match)
{
  const auto r = rules(R"([{ "when": [[0, 10], [0, 1]], "symbol": "a" }])", 2);
  BOOST_CHECK_EQUAL(match(r, {11, 0.5f}), "<none>");
  BOOST_CHECK_EQUAL(match(r, {5, 1.5f}), "<none>");
  BOOST_CHECK_EQUAL(match(r, {5, kFloatMissing}), "<none>");
}

BOOST_AUTO_TEST_CASE(variables_are_resolved)
{
  const auto r = rules(table, 3);
  BOOST_REQUIRE_EQUAL(r.size(), 6U);
  BOOST_CHECK_CLOSE(r[2].when[2]->first, 0.04, 1e-9);
  BOOST_CHECK_CLOSE(r[2].when[2]->second, 0.4, 1e-9);
  BOOST_CHECK_EQUAL(match(r, {50, 3, 0.4f}), "heikkolumisade");
  BOOST_CHECK_EQUAL(match(r, {50, 3, 0.41f}), "lumisade");

  // A changed variable value changes the resolved rules and their hash
  const auto old = variables["k"];
  variables["k"] = 0.3;
  const auto r2 = rules(table, 3);
  variables["k"] = old;
  BOOST_CHECK_EQUAL(match(r2, {50, 3, 0.35f}), "lumisade");
  BOOST_CHECK_NE(r[2].hash_value(), r2[2].hash_value());
}

BOOST_AUTO_TEST_CASE(unknown_variable_is_named)
{
  const auto msg = error(R"([{ "when": [[0, "$X"]], "symbol": "a" }])", 1);
  BOOST_CHECK_MESSAGE(msg.find("'$X'") != std::string::npos, msg);
}

BOOST_AUTO_TEST_CASE(parse_errors)
{
  BOOST_CHECK(!error("[]", 1).empty());
  BOOST_CHECK(!error(R"([{ "when": [[0, 1]], "symbol": "a" }])", 2).empty());    // count
  BOOST_CHECK(!error(R"([{ "when": [[0]], "symbol": "a" }])", 1).empty());       // one bound
  BOOST_CHECK(!error(R"([{ "when": [[0, "H"]], "symbol": "a" }])", 1).empty());  // no '$'
  BOOST_CHECK(!error(R"([{ "when": [[0, 1]] }])", 1).empty());                   // no symbol
  BOOST_CHECK(!error(R"([{ "when": [[0, 1]], "symbol": "" }])", 1).empty());
  BOOST_CHECK(!error(R"([{ "when": [[0, 1]], "symbol": "a", "x": 1 }])", 1).empty());
}

BOOST_AUTO_TEST_CASE(inverted_range_never_matches)
{
  // qdpress: v < lo or v > hi always fails when lo > hi, numbers or resolved variables alike
  BOOST_CHECK(error(R"([{ "when": [[2, 1]], "symbol": "a" }])", 1).empty());
  BOOST_CHECK(error(R"([{ "when": [["$k", "$H"]], "symbol": "a" }])", 1).empty());
  const auto r = rules(R"([{ "when": [[2, 1]], "symbol": "a" },
                           { "when": [["$k", "$H"]], "symbol": "b" },
                           { "when": [null], "symbol": "c" }])",
                       1);
  for (float v : {0.0f, 0.04f, 0.2f, 0.4f, 1.0f, 1.5f, 2.0f, 3.0f})
    BOOST_CHECK_EQUAL(match(r, {v}), "c");
}

BOOST_AUTO_TEST_CASE(missing_found)
{
  bool missing = true;
  const auto r = rules(R"([{ "when": [[0, 10], [0, 1]], "symbol": "a" },
                           { "when": [[20, 30], null], "symbol": "b" }])",
                       2);
  // A match clears the flag
  BOOST_CHECK(matchMulti(r, {5, 0.5f}, &missing).has_value());
  BOOST_CHECK(!missing);
  BOOST_CHECK(matchMulti(r, {25, kFloatMissing}, &missing).has_value());
  BOOST_CHECK(!missing);
  // No match without missing values
  BOOST_CHECK(!matchMulti(r, {15, 0.5f}, &missing).has_value());
  BOOST_CHECK(!missing);
  // No match and a missing value met in the first rule
  BOOST_CHECK(!matchMulti(r, {5, kFloatMissing}, &missing).has_value());
  BOOST_CHECK(missing);
  BOOST_CHECK(!matchMulti(r, {kFloatMissing, 0.5f}, &missing).has_value());
  BOOST_CHECK(missing);
  // As qdpress: the ranges of a rule are checked up to the first failing one, a missing value
  // after it in every rule is not met
  BOOST_CHECK(!matchMulti(r, {15, kFloatMissing}, &missing).has_value());
  BOOST_CHECK(!missing);
}

BOOST_AUTO_TEST_CASE(table_paths)
{
  BOOST_CHECK_EQUAL(multiTablePath("weather"), "mappings/weather.json");
  BOOST_CHECK_EQUAL(multiTablePath("hs/weather"), "mappings/hs/weather.json");
  BOOST_CHECK_THROW(multiTablePath(""), Fmi::Exception);
  BOOST_CHECK_THROW(multiTablePath("/etc/x"), Fmi::Exception);
  BOOST_CHECK_THROW(multiTablePath("../x"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(table_file)
{
  const auto path = "/tmp/test_press_multisymbol_" + std::to_string(getpid()) + ".json";
  {
    std::ofstream out(path);
    out << R"({ "parameters": ["A", "B"], "rules": [{ "when": [[0, 1], null], "symbol": "x" }] })";
  }
  const auto t = loadMultiTable(path, {"A", "B"});
  BOOST_CHECK_EQUAL(t->rules.size(), 1U);
  BOOST_CHECK(t->size > 0);
  // Cached
  BOOST_CHECK_EQUAL(loadMultiTable(path, {"A", "B"}).get(), t.get());
  // Parameters must agree with the cell
  BOOST_CHECK_THROW(loadMultiTable(path, {"B", "A"}), Fmi::Exception);
  BOOST_CHECK_THROW(loadMultiTable(path, {"A"}), Fmi::Exception);
  std::remove(path.c_str());
  BOOST_CHECK_THROW(loadMultiTable(path, {"A", "B"}), Fmi::Exception);
}
