// Unit tests for the selection of the recipes to precontour

#define BOOST_TEST_MODULE PrecontourSelectionTest
#include "GridNative.h"
#include "PrecontourSelection.h"
#include <boost/test/unit_test.hpp>
#include <engines/contour/Options.h>
#include <string>
#include <vector>

using SmartMet::Plugin::Dali::ContourUsage;
using SmartMet::Plugin::Dali::CrsVariant;
using SmartMet::Plugin::Dali::PrecontourSelection;
using SmartMet::Plugin::Dali::PrecontourSelectionSettings;
using SmartMet::Plugin::Dali::selectRecipes;

namespace
{
std::size_t crshash(const std::string& crs)
{
  return std::hash<std::string>()("def:" + crs);
}

std::optional<CrsVariant> resolve(const std::string& name)
{
  if (name == "EPSG:unknown")
    return {};
  return CrsVariant{"def:" + name, crshash(name)};
}

// Summary of a recipe, score in seconds per hour
ContourUsage::Summary summary(const std::string& producer,
                              const std::string& crs,
                              double score,
                              int param = 1,
                              bool forced = false)
{
  using SmartMet::Engine::Contour::Range;
  static auto options = std::make_shared<SmartMet::Engine::Contour::Options>(
      SmartMet::Spine::Parameter("Temperature", SmartMet::Spine::Parameter::Type::Data),
      Fmi::DateTime(),
      std::vector<Range>{Range(0.0, 5.0)});

  ContourUsage::Summary s;
  s.recipe.type = "isoband";
  s.recipe.source = "querydata";
  s.recipe.producer = producer;
  s.recipe.parameter = "P" + std::to_string(param);
  s.recipe.crs = "def:" + crs;
  s.recipe.crs_hash = crshash(crs);
  s.recipe.options_hash = 42;
  s.recipe.options = options;
  s.recipe.forced = forced;
  s.score = 1000 * score;
  s.lead_first = 2;
  s.lead_last = 5;
  return s;
}

PrecontourSelectionSettings settings()
{
  PrecontourSelectionSettings s;
  s.score_threshold = 1;
  s.crs_threshold = 1;
  s.max_recipes = 10;
  s.crs_default = {"EPSG:3857"};
  return s;
}

bool has(const std::vector<PrecontourSelection>& sel, const std::string& crs, int param = 1)
{
  for (const auto& s : sel)
    if (s.recipe.crs == "def:" + crs && s.recipe.parameter == "P" + std::to_string(param))
      return true;
  return false;
}
}  // namespace

BOOST_AUTO_TEST_CASE(default_crs_from_group_score)
{
  // Neither CRS alone passes the threshold, together they do
  std::vector<ContourUsage::Summary> sums{summary("ec", "EPSG:3067", 0.6),
                                          summary("ec", "EPSG:4326", 0.5)};
  auto sel = selectRecipes(sums, "ec", true, settings(), resolve);
  BOOST_CHECK_EQUAL(sel.size(), 1);
  BOOST_CHECK(has(sel, "EPSG:3857"));
  BOOST_CHECK(!sel.front().all_times);
  BOOST_CHECK_EQUAL(sel.front().lead_first, 2);
  BOOST_CHECK_EQUAL(sel.front().lead_last, 5);
  BOOST_CHECK(!sel.front().recipe.forced);
}

BOOST_AUTO_TEST_CASE(other_crs_needs_own_score)
{
  std::vector<ContourUsage::Summary> sums{summary("ec", "EPSG:3067", 2.0),
                                          summary("ec", "EPSG:4326", 0.5),
                                          summary("ec", "EPSG:3857", 0.1)};
  auto sel = selectRecipes(sums, "ec", true, settings(), resolve);
  BOOST_CHECK_EQUAL(sel.size(), 2);
  BOOST_CHECK(has(sel, "EPSG:3857"));
  BOOST_CHECK(has(sel, "EPSG:3067"));
  BOOST_CHECK(!has(sel, "EPSG:4326"));
}

BOOST_AUTO_TEST_CASE(below_threshold_and_other_producers_skipped)
{
  std::vector<ContourUsage::Summary> sums{summary("gfs", "EPSG:3857", 50),
                                          summary("ec", "EPSG:3857", 0.5)};
  auto sel = selectRecipes(sums, "ec", true, settings(), resolve);
  BOOST_CHECK(sel.empty());

  auto s = summary("ec", "EPSG:3857", 50);
  s.recipe.ineligible = "sampling";
  sel = selectRecipes({s}, "ec", true, settings(), resolve);
  BOOST_CHECK(sel.empty());
}

BOOST_AUTO_TEST_CASE(forced_recipes_selected_even_when_disabled)
{
  std::vector<ContourUsage::Summary> sums{summary("radar", "EPSG:3067", 0, 1, true),
                                          summary("radar", "EPSG:3857", 50, 2)};
  auto sel = selectRecipes(sums, "radar", false, settings(), resolve);
  BOOST_CHECK_EQUAL(sel.size(), 1);
  BOOST_CHECK(has(sel, "EPSG:3067"));
  BOOST_CHECK(sel.front().all_times);

  // Enabled: the statistics select the other parameter too
  sel = selectRecipes(sums, "radar", true, settings(), resolve);
  BOOST_CHECK_EQUAL(sel.size(), 2);
  BOOST_CHECK(has(sel, "EPSG:3857", 2));
}

BOOST_AUTO_TEST_CASE(max_recipes_limits_groups_not_crs)
{
  auto st = settings();
  st.max_recipes = 2;
  st.crs_default = {"EPSG:3857", "EPSG:3035", "EPSG:unknown"};
  std::vector<ContourUsage::Summary> sums;
  for (int p = 1; p <= 4; p++)
    sums.push_back(summary("ec", "EPSG:3067", 10 - p, p));
  auto sel = selectRecipes(sums, "ec", true, st, resolve);
  // Two groups, each in two default CRSs and EPSG:3067
  BOOST_CHECK_EQUAL(sel.size(), 6);
  BOOST_CHECK(has(sel, "EPSG:3035", 1));
  BOOST_CHECK(has(sel, "EPSG:3067", 2));
  BOOST_CHECK(!has(sel, "EPSG:3857", 3));
}

BOOST_AUTO_TEST_CASE(groups_ordered_by_combined_score)
{
  auto st = settings();
  st.max_recipes = 1;
  // Parameter 2 has the best single CRS score, parameter 1 the best combined score
  std::vector<ContourUsage::Summary> sums{summary("ec", "EPSG:3067", 5, 2),
                                          summary("ec", "EPSG:3067", 4, 1),
                                          summary("ec", "EPSG:4326", 4, 1)};
  auto sel = selectRecipes(sums, "ec", true, st, resolve);
  BOOST_CHECK(has(sel, "EPSG:3857", 1));
  BOOST_CHECK(!has(sel, "EPSG:3857", 2));
}

BOOST_AUTO_TEST_CASE(sources_are_selected_separately)
{
  // A querydata and a grid recipe of the same producer name
  auto qd = summary("ecmwf", "EPSG:3857", 5, 1);
  auto grid = summary("ecmwf", "EPSG:3857", 5, 2);
  grid.recipe.source = "grid";
  std::vector<ContourUsage::Summary> summaries{qd, grid};

  auto sel = selectRecipes(summaries, "ecmwf", true, settings(), resolve);
  BOOST_CHECK(has(sel, "EPSG:3857", 1));
  BOOST_CHECK(!has(sel, "EPSG:3857", 2));

  // A grid recipe needs to know what to fetch
  sel = selectRecipes(summaries, "ecmwf", true, settings(), resolve, "grid");
  BOOST_CHECK(sel.empty());

  summaries[1].recipe.grid = std::make_shared<SmartMet::Plugin::Dali::GridNative::Spec>();
  sel = selectRecipes(summaries, "ecmwf", true, settings(), resolve, "grid");
  BOOST_CHECK(!has(sel, "EPSG:3857", 1));
  BOOST_CHECK(has(sel, "EPSG:3857", 2));
  BOOST_REQUIRE(!sel.empty());
  BOOST_CHECK(sel.front().recipe.grid);
}
