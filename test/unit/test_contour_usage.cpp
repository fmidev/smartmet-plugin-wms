// Unit tests for the contouring usage statistics used by precontouring

#define BOOST_TEST_MODULE ContourUsageTest
#include "ContourUsage.h"
#include <boost/test/unit_test.hpp>
#include <spine/Table.h>
#include <ctime>
#include <string>
#include <vector>

using SmartMet::Plugin::Dali::ContourRecipe;
using SmartMet::Plugin::Dali::ContourUsage;

namespace
{
ContourRecipe recipe(const std::string& producer, const std::string& crs = "EPSG:3857")
{
  ContourRecipe r;
  r.type = "isoband";
  r.source = "querydata";
  r.producer = producer;
  r.parameter = "Temperature";
  r.crs = crs;
  r.crs_hash = std::hash<std::string>()(crs);
  r.options_hash = 42;
  return r;
}

const std::time_t t0 = 1800000000;
}  // namespace

BOOST_AUTO_TEST_CASE(recipe_hash_ignores_reporting_fields)
{
  auto a = recipe("meps");
  auto b = a;
  b.ineligible = "sampling";
  BOOST_CHECK_EQUAL(a.hash(), b.hash());

  b = a;
  b.crs_hash += 1;
  BOOST_CHECK_NE(a.hash(), b.hash());

  b = a;
  b.level = 850;
  BOOST_CHECK_NE(a.hash(), b.hash());
}

BOOST_AUTO_TEST_CASE(options_hash_ignores_box_and_time)
{
  using SmartMet::Engine::Contour::Range;
  SmartMet::Engine::Contour::Options a(
      SmartMet::Spine::Parameter("Temperature", SmartMet::Spine::Parameter::Type::Data),
      Fmi::DateTime(),
      std::vector<Range>{Range(0.0, 5.0)});
  auto b = a;
  b.bbox = Fmi::BBox(10, 20, 30, 40);
  b.subdivide = 3;
  b.threads = 4;
  BOOST_CHECK_EQUAL(ContourRecipe::optionsHash(a), ContourRecipe::optionsHash(b));

  b.limits.emplace_back(5.0, 10.0);
  BOOST_CHECK_NE(ContourRecipe::optionsHash(a), ContourRecipe::optionsHash(b));
}

BOOST_AUTO_TEST_CASE(rate_and_cost)
{
  // A half life of one hour: 10 requests within a moment are worth 5 an hour later
  ContourUsage usage(100, 3600);
  for (int i = 0; i < 10; i++)
    usage.record(recipe("meps"), 3, 20, t0);

  auto now = usage.summaries(0.95, t0);
  BOOST_REQUIRE_EQUAL(now.size(), 1U);
  BOOST_CHECK_CLOSE(now[0].cost, 20.0, 1e-6);
  BOOST_CHECK_EQUAL(now[0].count, 10U);

  auto later = usage.summaries(0.95, t0 + 3600);
  BOOST_CHECK_CLOSE(later[0].rate, now[0].rate / 2, 1e-6);
  BOOST_CHECK_CLOSE(later[0].score, later[0].rate * 20, 1e-6);
}

BOOST_AUTO_TEST_CASE(sorted_by_score)
{
  ContourUsage usage(100, 3600);
  usage.record(recipe("cheap"), 0, 1, t0);
  usage.record(recipe("cheap"), 0, 1, t0);
  usage.record(recipe("expensive"), 0, 500, t0);

  auto s = usage.summaries(0.95, t0);
  BOOST_REQUIRE_EQUAL(s.size(), 2U);
  BOOST_CHECK_EQUAL(s[0].recipe.producer, "expensive");
  BOOST_CHECK_EQUAL(s[1].recipe.producer, "cheap");
}

BOOST_AUTO_TEST_CASE(lead_time_coverage)
{
  ContourUsage usage(100, 3600);
  // 95 requests at lead times 0-18 hours, 5 far in the future
  for (int i = 0; i < 95; i++)
    usage.record(recipe("meps"), i % 19, 10, t0);
  for (int i = 0; i < 5; i++)
    usage.record(recipe("meps"), 200, 10, t0);

  auto s = usage.summaries(0.95, t0);
  BOOST_REQUIRE_EQUAL(s.size(), 1U);
  BOOST_CHECK_EQUAL(s[0].lead_first, 0);
  BOOST_CHECK_EQUAL(s[0].lead_last, 18);

  s = usage.summaries(1.0, t0);
  BOOST_CHECK_EQUAL(s[0].lead_last, 200);

  // Observations have negative lead times relative to the latest data
  ContourUsage obs(100, 3600);
  for (int i = 0; i < 20; i++)
    obs.record(recipe("radar"), -0.5 * i, 1, t0);
  s = obs.summaries(1.0, t0);
  BOOST_CHECK_EQUAL(s[0].lead_first, -10);
  BOOST_CHECK_EQUAL(s[0].lead_last, 0);
}

BOOST_AUTO_TEST_CASE(least_used_recipes_are_dropped)
{
  // Ten recipes per shard at most
  ContourUsage usage(160, 3600);
  for (int i = 0; i < 200; i++)
  {
    usage.record(recipe("busy"), 0, 1, t0);
    usage.record(recipe("p" + std::to_string(i)), 0, 1, t0 + i);
  }
  BOOST_CHECK_LE(usage.size(), 160U);

  bool busy_kept = false;
  for (const auto& s : usage.summaries(0.95, t0 + 200))
    if (s.recipe.producer == "busy")
      busy_kept = true;
  BOOST_CHECK(busy_kept);
}

BOOST_AUTO_TEST_CASE(admin_table)
{
  ContourUsage usage(100, 3600);
  auto r = recipe("meps");
  r.ineligible = "sampling";
  usage.record(r, 2, 10);
  auto table = usage.table(0.95);
  BOOST_REQUIRE(table);
  BOOST_CHECK_EQUAL(table->get(6, 0), "meps");
  BOOST_CHECK_EQUAL(table->get(11, 0), "sampling");
}

BOOST_AUTO_TEST_CASE(precontoured_requests_do_not_lower_the_cost)
{
  ContourUsage usage(100, 3600);
  usage.record(recipe("meps"), 0, 100, t0);
  for (int i = 0; i < 9; i++)
    usage.record(recipe("meps"), 0, std::nullopt, t0);

  auto s = usage.summaries(0.95, t0);
  BOOST_REQUIRE_EQUAL(s.size(), 1U);
  BOOST_CHECK_CLOSE(s[0].cost, 100.0, 1e-6);
  BOOST_CHECK_EQUAL(s[0].count, 10U);
}

BOOST_AUTO_TEST_CASE(base_hash_ignores_the_crs)
{
  auto a = recipe("meps", "EPSG:3857");
  auto b = recipe("meps", "EPSG:3067");
  BOOST_CHECK_EQUAL(a.baseHash(), b.baseHash());
  BOOST_CHECK_NE(a.hash(), b.hash());
}

BOOST_AUTO_TEST_CASE(forced_recipes_are_never_evicted)
{
  ContourUsage usage(16, 3600);  // one recipe per shard
  auto radar = recipe("radar");
  radar.forced = true;
  usage.record(radar, 0, 10, t0);

  for (int i = 0; i < 500; i++)
    for (int j = 0; j < 3; j++)
      usage.record(recipe("model" + std::to_string(i)), 0, 10, t0 + 10);

  bool found = false;
  for (const auto& s : usage.summaries(0.95, t0 + 20))
    if (s.recipe.producer == "radar")
    {
      found = true;
      BOOST_CHECK(s.recipe.forced);
    }
  BOOST_CHECK(found);

  // The flag sticks even if later requests are not forced
  usage.record(recipe("radar"), 0, 10, t0 + 30);
  for (const auto& s : usage.summaries(0.95, t0 + 40))
    if (s.recipe.producer == "radar")
      BOOST_CHECK(s.recipe.forced);
}
