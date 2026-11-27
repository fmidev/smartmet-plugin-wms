// ======================================================================
// Unit tests for the press repeat layer: the time generators, the shift of the inner times,
// placement, per-copy overrides and the qids of the copies.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressRepeatTest
#include <boost/test/unit_test.hpp>

#include "press/Repeat.h"

#include <json/reader.h>
#include <json/writer.h>
#include <macgyver/Exception.h>
#include <functional>
#include <sstream>
#include <string>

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
    throw std::runtime_error(errors);
  return json;
}

std::string compact(const Json::Value& theJson)
{
  Json::StreamWriterBuilder b;
  b["indentation"] = "";
  return Json::writeString(b, theJson);
}

bool failsWith(const std::function<void()>& theCode, const std::string& theText)
{
  try
  {
    theCode();
  }
  catch (const std::exception& ex)
  {
    return std::string(ex.what()).find(theText) != std::string::npos;
  }
  return false;
}

std::string timesOf(const std::string& theTimes)
{
  std::string localtime;
  std::string hour_tz;
  const auto times = expandRepeatTimes(parse(theTimes), localtime, hour_tz, "r");
  std::string out;
  for (const auto& t : times)
    out += (out.empty() ? "" : " ") + std::to_string(t.day) + "/" + std::to_string(t.hour);
  return out;
}

// A test absolute shift: appends "+<hours>"
const AbsoluteShift test_shift = [](const std::string& theTime, int theHours)
{ return theTime + "+" + std::to_string(theHours); };

Json::Value shifted(const std::string& theLayer, int theHours, int theDays = 0)
{
  auto json = parse(theLayer);
  shiftLayerTimes(json, theHours, theDays, test_shift, "r");
  return json;
}
}  // namespace

BOOST_AUTO_TEST_CASE(time_generators)
{
  BOOST_CHECK_EQUAL(timesOf(R"([{"from": {"day": 1, "hour": 14}, "every": 8, "count": 4}])"),
                    "1/14 1/22 2/6 2/14");
  BOOST_CHECK_EQUAL(timesOf(R"([{"days": [1, 4, 3, 2], "hour": 12}])"), "1/12 4/12 3/12 2/12");
  BOOST_CHECK_EQUAL(timesOf(R"([{"day": 5}])"), "5/12");
  // The forms concatenate in order
  BOOST_CHECK_EQUAL(timesOf(R"([{"from": {"day": 1, "hour": 14}, "every": 8, "count": 2},
                                {"days": [2, 3], "hour": 15}, {"day": 5, "hour": 12}])"),
                    "1/14 1/22 2/15 3/15 5/12");
  // Day roll backwards from a negative day
  BOOST_CHECK_EQUAL(timesOf(R"([{"from": {"day": -1, "hour": 18}, "every": 6, "count": 3}])"),
                    "-1/18 0/0 0/6");
}

BOOST_AUTO_TEST_CASE(time_zones)
{
  std::string localtime;
  std::string hour_tz;
  expandRepeatTimes(parse(R"([{"from": {"day": 1, "localtime": "utc"}, "every": 24, "count": 2},
                              {"day": 4, "localtime": "utc"}])"),
                    localtime,
                    hour_tz,
                    "r");
  BOOST_CHECK_EQUAL(localtime, "utc");
  BOOST_CHECK_EQUAL(hour_tz, "");
  expandRepeatTimes(parse(R"([{"day": 1, "hour_tz": "UTC"}])"), localtime, hour_tz, "r");
  BOOST_CHECK_EQUAL(hour_tz, "UTC");
  expandRepeatTimes(parse(R"([{"day": 1}])"), localtime, hour_tz, "r");
  BOOST_CHECK_EQUAL(localtime, "product");

  BOOST_CHECK(failsWith([] { timesOf(R"([{"day": 1, "localtime": "utc"}, {"day": 2}])"); },
                        "all entries must use the same"));
  BOOST_CHECK(failsWith([] { timesOf(R"([{"day": 1, "localtime": "utc", "hour_tz": "UTC"}])"); },
                        "cannot both be given"));
  BOOST_CHECK(
      failsWith([] { timesOf(R"([{"day": 1, "localtime": "station"}])"); }, "'localtime' must be"));
}

BOOST_AUTO_TEST_CASE(time_errors)
{
  BOOST_CHECK(failsWith([] { timesOf("[]"); }, "non-empty array"));
  BOOST_CHECK(failsWith([] { timesOf(R"([{"day": 1, "nope": 2}])"); }, "unknown setting 'nope'"));
  BOOST_CHECK(failsWith([] { timesOf(R"([{"from": {"day": 1}, "count": 2}])"); }, "'every'"));
  BOOST_CHECK(
      failsWith([] { timesOf(R"([{"from": {"day": 1}, "every": 0, "count": 2}])"); }, "'every'"));
  BOOST_CHECK(
      failsWith([] { timesOf(R"([{"from": {"day": 1}, "every": 6, "count": 0}])"); }, "'count'"));
  BOOST_CHECK(failsWith([] { timesOf(R"([{"days": [], "hour": 12}])"); }, "'days'"));
  BOOST_CHECK(failsWith([] { timesOf(R"([{"day": 1, "hour": 24}])"); }, "0-23"));
  BOOST_CHECK(failsWith([]
                        { timesOf(R"([{"from": {"day": 1, "x": 1}, "every": 6, "count": 2}])"); },
                        "unknown setting 'x'"));
}

BOOST_AUTO_TEST_CASE(shift_relative_keys)
{
  // at: day/hour normalised, defaults 0 and 12
  BOOST_CHECK_EQUAL(
      compact(shifted(
          R"({"layer_type": "pointgrid", "at": {"day": 1, "hour": 22, "localtime": "utc"}})",
          8)["at"]),
      R"({"day":2,"hour":6,"localtime":"utc"})");
  BOOST_CHECK_EQUAL(compact(shifted(R"({"layer_type": "extreme", "at": {}})", -16)["at"]),
                    R"({"day":-1,"hour":20})");
  // latest does not move
  BOOST_CHECK_EQUAL(
      compact(shifted(R"({"layer_type": "centres", "at": {"latest": true}})", 24)["at"]),
      R"({"latest":true})");
  // timetext and its second time (defaults to the first)
  const auto tt = shifted(
      R"({"layer_type": "timetext", "day": 1, "hour": 15, "hour_tz": "UTC", "second": {"day": 3}})",
      24);
  BOOST_CHECK_EQUAL(tt["day"].asInt(), 2);
  BOOST_CHECK_EQUAL(tt["hour"].asInt(), 15);
  BOOST_CHECK_EQUAL(tt["hour_tz"].asString(), "UTC");
  BOOST_CHECK_EQUAL(compact(tt["second"]), R"({"day":4,"hour":15})");
  const auto tt2 = shifted(R"({"layer_type": "timetext"})", 30);
  BOOST_CHECK_EQUAL(tt2["day"].asInt(), 1);
  BOOST_CHECK_EQUAL(tt2["hour"].asInt(), 18);
  // condition.data
  BOOST_CHECK_EQUAL(
      compact(shifted(
          R"({"layer_type": "image", "condition": {"data": {"producer": "p", "day": 1, "hour": 12, "hour_tz": "UTC"}}})",
          48)["condition"]),
      R"({"data":{"day":3,"hour":12,"hour_tz":"UTC","producer":"p"}})");
  // table times: whole days move the days, other shifts write hours
  BOOST_CHECK_EQUAL(
      compact(shifted(R"({"layer_type": "table", "times": {"days": [0, 1], "hour": 15}})",
                      24)["times"]),
      R"({"days":[1,2],"hours":[15,15]})");
  BOOST_CHECK_EQUAL(
      compact(
          shifted(R"({"layer_type": "table", "times": {"days": [0, 1], "hour": 18}})", 8)["times"]),
      R"({"days":[1,2],"hours":[2,2]})");
  BOOST_CHECK_EQUAL(
      compact(shifted(R"({"layer_type": "table", "times": {"days": [0, 1], "hours": [6, 18]}})",
                      24)["times"]),
      R"({"days":[1,2],"hours":[6,18]})");
  // weathermap: at, times (with and without the at wrapper), contours at and time
  const auto wm = shifted(R"({"layer_type": "weathermap", "at": {"day": 1},
      "times": [{"at": {"day": 1, "hour": 12}, "dx": 5}, {"day": 2, "hour": 0}],
      "contours": [{"at": {"day": 1, "hour": 12, "on": "run"}}, {"time": "T"}]})",
                          24);
  BOOST_CHECK_EQUAL(compact(wm["at"]), R"({"day":2,"hour":12})");
  BOOST_CHECK_EQUAL(compact(wm["times"]),
                    R"([{"at":{"day":2,"hour":12},"dx":5},{"day":3,"hour":0}])");
  BOOST_CHECK_EQUAL(compact(wm["contours"]),
                    R"([{"at":{"day":2,"hour":12,"on":"run"}},{"time":"T+24"}])");
  // chart period by whole days
  BOOST_CHECK_EQUAL(
      compact(
          shifted(R"({"layer_type": "chart", "period": {"from": {"day": -9}}})", 24, 1)["period"]),
      R"({"from":{"day":-8},"to":{"day":1}})");
  // absolute time of any layer, nested layers
  const auto g =
      shifted(R"({"layer_type": "group", "layers": [{"time": "X", "layer_type": "isoband"},
                                                               {"layer_type": "timetext", "day": 0}]})",
              6);
  BOOST_CHECK_EQUAL(g["layers"][0]["time"].asString(), "X+6");
  BOOST_CHECK_EQUAL(g["layers"][1]["hour"].asInt(), 18);
  // layers without a time are unchanged
  BOOST_CHECK_EQUAL(compact(shifted(R"({"layer_type": "image", "symbol": "s", "x": 1})", 24)),
                    R"({"layer_type":"image","symbol":"s","x":1})");
  // an inner repeat: its times entries move in their own convention, its layers too
  const auto inner = shifted(R"({"layer_type": "group", "layers": [{"layer_type": "repeat",
      "times": [{"from": {"day": 1, "hour": 20}, "every": 6, "count": 2}, {"days": [1, 2], "hour": 22},
                {"day": 3}],
      "layers": [{"layer_type": "timetext", "day": 1, "hour": 20}]}]})",
                             8)["layers"][0];
  BOOST_CHECK_EQUAL(
      compact(inner["times"]),
      R"([{"count":2,"every":6,"from":{"day":2,"hour":4}},{"days":[2,3],"hour":6},{"day":3,"hour":20}])");
  BOOST_CHECK_EQUAL(inner["layers"][0]["day"].asInt(), 2);
  BOOST_CHECK_EQUAL(inner["layers"][0]["hour"].asInt(), 4);
}

BOOST_AUTO_TEST_CASE(plan_and_placement)
{
  const auto plan = parseRepeat(parse(R"([{"days": [1, 4, 3, 2], "hour": 12}])"),
                                Json::Value(),
                                parse(R"({"columns": 2, "dx": 69.5, "dy": 113.2})"),
                                parse(R"([{}, {"y": 5}, {"x": 1, "set": {"a.b": 1}}])"),
                                "r");
  BOOST_CHECK_EQUAL(plan.count, 4U);
  BOOST_CHECK_EQUAL(plan.x[0], 0);
  BOOST_CHECK_EQUAL(plan.y[0], 0);
  BOOST_CHECK_EQUAL(plan.x[1], 69.5);
  BOOST_CHECK_EQUAL(plan.y[1], 5);
  BOOST_CHECK_EQUAL(plan.x[2], 1);
  BOOST_CHECK_EQUAL(plan.y[2], 113.2);
  BOOST_CHECK_EQUAL(plan.x[3], 69.5);
  BOOST_CHECK_EQUAL(plan.y[3], 113.2);
  BOOST_CHECK(plan.sets[2].isObject());
  BOOST_CHECK(plan.sets[3].isNull());

  // One row by default
  const auto row =
      parseRepeat(Json::Value(), Json::Value(3), parse(R"({"dx": 10})"), Json::Value(), "r");
  BOOST_CHECK_EQUAL(row.x[2], 20);
  BOOST_CHECK_EQUAL(row.y[2], 0);
  BOOST_CHECK(row.times.empty());

  BOOST_CHECK(failsWith(
      [] { parseRepeat(Json::Value(), Json::Value(), Json::Value(), Json::Value(), "r"); },
      "'times' or 'count' is required"));
  BOOST_CHECK(failsWith(
      []
      { parseRepeat(parse(R"([{"day": 1}])"), Json::Value(2), Json::Value(), Json::Value(), "r"); },
      "cannot both be given"));
  BOOST_CHECK(failsWith(
      [] { parseRepeat(Json::Value(), Json::Value(0), Json::Value(), Json::Value(), "r"); },
      "'count' must be"));
  BOOST_CHECK(failsWith(
      [] { parseRepeat(Json::Value(), Json::Value(2), Json::Value(), parse("[{}, {}, {}]"), "r"); },
      "'copies' has 3 entries but there are 2 copies"));
  BOOST_CHECK(failsWith(
      []
      { parseRepeat(Json::Value(), Json::Value(2), parse(R"({"rows": 2})"), Json::Value(), "r"); },
      "unknown setting 'rows'"));
  BOOST_CHECK(failsWith(
      []
      { parseRepeat(Json::Value(), Json::Value(2), Json::Value(), parse(R"([{"dx": 2}])"), "r"); },
      "unknown setting 'dx'"));
}

BOOST_AUTO_TEST_CASE(set_paths)
{
  auto layers = parse(R"([{"qid": "g", "layer_type": "group", "layers": [
      {"qid": "map", "contours": [{"isobands": "a"}], "attributes": {"fill": "red"}}]}])");
  applyRepeatSet(layers, "map.contours.0.isobands", Json::Value("b"), "r");
  BOOST_CHECK_EQUAL(layers[0]["layers"][0]["contours"][0]["isobands"].asString(), "b");
  applyRepeatSet(layers, "map.attributes", parse(R"({"fill": "blue"})"), "r");
  BOOST_CHECK_EQUAL(layers[0]["layers"][0]["attributes"]["fill"].asString(), "blue");

  BOOST_CHECK(failsWith([&] { applyRepeatSet(layers, "nope.x", Json::Value(1), "r"); },
                        "no inner layer has the qid 'nope'"));
  BOOST_CHECK(failsWith([&]
                        { applyRepeatSet(layers, "map.contours.1.isobands", Json::Value(1), "r"); },
                        "the path does not exist ('1' is not an index"));
  BOOST_CHECK(failsWith([&] { applyRepeatSet(layers, "map.width", Json::Value(1), "r"); },
                        "the path does not exist ('width')"));
  BOOST_CHECK(failsWith([&] { applyRepeatSet(layers, "map", Json::Value(1), "r"); },
                        "<inner qid>.<key path>"));
}

BOOST_AUTO_TEST_CASE(expand_copies)
{
  const auto layers = parse(R"([{"qid": "day", "layer_type": "timetext", "day": 1, "hour": 14,
                                 "condition": {"data": {"producer": "p", "day": 1, "hour": 14}}},
                                {"qid": "g", "layer_type": "group", "layers": [{"qid": "dot", "tag": "circle"}]}])");
  const auto plan =
      parseRepeat(parse(R"([{"from": {"day": 1, "hour": 14}, "every": 8, "count": 3}])"),
                  Json::Value(),
                  parse(R"({"dx": 10})"),
                  parse(R"([{}, {}, {"set": {"day.hour": 3}}])"),
                  "r");
  const auto out = expandRepeat(layers, plan, "strip", test_shift);
  // copy 0 at the origin is not grouped, the others are
  BOOST_REQUIRE_EQUAL(out.size(), 4U);
  BOOST_CHECK_EQUAL(out[0]["qid"].asString(), "strip.day.0");
  BOOST_CHECK_EQUAL(out[0]["hour"].asInt(), 14);
  BOOST_CHECK_EQUAL(out[1]["qid"].asString(), "strip.g.0");
  BOOST_CHECK_EQUAL(out[1]["layers"][0]["qid"].asString(), "strip.dot.0");
  BOOST_CHECK_EQUAL(out[2]["layer_type"].asString(), "group");
  BOOST_CHECK_EQUAL(out[2]["x"].asDouble(), 10);
  BOOST_CHECK(!out[2].isMember("qid"));
  const auto& c1 = out[2]["layers"][0];
  BOOST_CHECK_EQUAL(c1["qid"].asString(), "strip.day.1");
  BOOST_CHECK_EQUAL(c1["day"].asInt(), 1);
  BOOST_CHECK_EQUAL(c1["hour"].asInt(), 22);
  BOOST_CHECK_EQUAL(c1["condition"]["data"]["hour"].asInt(), 22);
  const auto& c2 = out[3]["layers"][0];
  BOOST_CHECK_EQUAL(c2["day"].asInt(), 2);
  BOOST_CHECK_EQUAL(c2["hour"].asInt(), 3);  // set after the shift
  BOOST_CHECK_EQUAL(c2["condition"]["data"]["hour"].asInt(), 6);
  BOOST_CHECK_EQUAL(out[3]["layers"][1]["layers"][0]["qid"].asString(), "strip.dot.2");

  // A nested repeat throws also without times
  // A nested repeat: the inner repeat and its own layers are named by the inner repeat
  const auto nested = parse(R"([{"qid": "col", "layer_type": "repeat", "count": 2,
                                 "layers": [{"qid": "dot", "tag": "circle"}]}])");
  const auto p2 = parseRepeat(Json::Value(), Json::Value(2), Json::Value(), Json::Value(), "r");
  const auto nout = expandRepeat(nested, p2, "row", test_shift);
  BOOST_REQUIRE_EQUAL(nout.size(), 2U);
  BOOST_CHECK_EQUAL(nout[1]["qid"].asString(), "row.col.1");
  BOOST_CHECK_EQUAL(nout[1]["layers"][0]["qid"].asString(), "dot");
}

BOOST_AUTO_TEST_CASE(review_fixes)
{
  // The reviewer's case: a weathermap with dx-only times, a pointgrid without at, a group with an
  // absolute time around a timetext
  const auto layers = parse(R"([
    {"qid":"m","layer_type":"weathermap","at":{"day":1,"hour":15,"localtime":"utc"},"times":[{"dx":0},{"dx":40}]},
    {"qid":"p","layer_type":"pointgrid","locations":[{"longitude":25,"latitude":60}]},
    {"qid":"g","layer_type":"group","time":"T","layers":[{"qid":"t","layer_type":"timetext","day":1}]}])");
  const auto plan = parseRepeat(parse(R"([{"days":[1,2],"hour":15,"localtime":"utc"}])"),
                                Json::Value(),
                                Json::Value(),
                                Json::Value(),
                                "r");
  const auto out = expandRepeat(layers, plan, "r", test_shift);
  BOOST_REQUIRE_EQUAL(out.size(), 6U);
  // copy 0 is normalised: the default time of the pointgrid is written out
  BOOST_CHECK_EQUAL(compact(out[1]["at"]), R"({"day":0,"hour":12})");
  // copy 1: the dx-only entries keep the block at, which moves
  BOOST_CHECK_EQUAL(compact(out[3]["at"]), R"({"day":2,"hour":15,"localtime":"utc"})");
  BOOST_CHECK_EQUAL(compact(out[3]["times"]), R"([{"dx":0},{"dx":40}])");
  BOOST_CHECK_EQUAL(compact(out[4]["at"]), R"({"day":1,"hour":12})");
  // the absolute time moves, the timetext inside follows it (product day + 1, not + 2)
  BOOST_CHECK_EQUAL(out[5]["time"].asString(), "T+24");
  BOOST_CHECK_EQUAL(compact(out[5]["layers"][0]),
                    R"({"day":1,"layer_type":"timetext","qid":"r.t.1"})");

  // weathermap towns without at: the default is written out (no contours on the view time)
  const auto towns =
      shifted(R"({"layer_type":"weathermap","towns":[{"name":"A"}],"times":[{"dx":5}]})", 24);
  BOOST_CHECK_EQUAL(compact(towns["at"]), R"({"day":1,"hour":12})");
  BOOST_CHECK(failsWith(
      []
      {
        shifted(
            R"({"layer_type":"weathermap","towns":[{"name":"A"}],"contours":[{"parameter":"T"}]})",
            24);
      },
      "give the weathermap an 'at'"));
  // table and chart keys are written also without a shift
  BOOST_CHECK_EQUAL(
      compact(shifted(R"({"layer_type": "table", "times": {"days": [0, 1]}})", 0)["times"]),
      R"({"days":[0,1],"hours":[12,12]})");
  BOOST_CHECK_EQUAL(compact(shifted(R"({"layer_type": "chart"})", 0)["period"]),
                    R"({"from":"month_start","to":{"day":0}})");
  // extreme and centres defaults
  BOOST_CHECK_EQUAL(compact(shifted(R"({"layer_type":"extreme"})", 6)["at"]),
                    R"({"day":0,"hour":18})");
  BOOST_CHECK_EQUAL(compact(shifted(R"({"layer_type":"centres"})", 0)["at"]),
                    R"({"day":0,"hour":12})");
}

BOOST_AUTO_TEST_CASE(bounds_and_names)
{
  BOOST_CHECK(failsWith([] { timesOf(R"([{"day": 367}])"); }, "'day' must be within"));
  BOOST_CHECK(failsWith([] { timesOf(R"([{"days": [1, -400]}])"); }, "'day' must be within"));
  BOOST_CHECK(failsWith([] { timesOf(R"([{"from": {"day": 0}, "every": 100, "count": 100}])"); },
                        "'every' x 'count'"));
  auto layers = parse(R"([{"qid": "a", "list": [1]}])");
  BOOST_CHECK(
      failsWith([&] { applyRepeatSet(layers, "a.list.99999999999999999999", Json::Value(1), "r"); },
                "is not an index"));

  // weathermaps need a qid, references to the generated ids of inner layers follow the copy
  const auto plan = parseRepeat(Json::Value(), Json::Value(2), Json::Value(), Json::Value(), "r");
  BOOST_CHECK(failsWith(
      [&] { expandRepeat(parse(R"([{"layer_type":"weathermap"}])"), plan, "r", test_shift); },
      "inner weathermap needs a qid"));
  const auto out = expandRepeat(parse(R"x([{"qid":"map","layer_type":"weathermap"},
                {"qid":"g","layer_type":"group","attributes":{"clip-path":"url(#map_clip)","fill":"#ffffff"}}])x"),
                                plan,
                                "r",
                                test_shift);
  BOOST_CHECK_EQUAL(out[3]["attributes"]["clip-path"].asString(), "url(#r.map.1_clip)");
  BOOST_CHECK_EQUAL(out[3]["attributes"]["fill"].asString(), "#ffffff");
  // a reference to an id the product defines itself stays
  const auto kept = expandRepeat(
      parse(
          R"x([{"qid":"map","layer_type":"group","attributes":{"clip-path":"url(#map_clip)"}}])x"),
      plan,
      "r",
      test_shift,
      {"map_clip"});
  BOOST_CHECK_EQUAL(kept[1]["attributes"]["clip-path"].asString(), "url(#map_clip)");
}

BOOST_AUTO_TEST_CASE(nesting)
{
  // Shift composition: outer copy i at day 1 + i, the inner copies at hours 6 and 18 of it
  const auto layers = parse(R"([{"qid": "day", "layer_type": "repeat",
      "times": [{"days": [1, 1], "hour": 6, "localtime": "utc"}],
      "layers": [{"qid": "t", "layer_type": "timetext", "day": 1, "hour": 6}]}])");
  auto inner_layers = layers;
  inner_layers[0]["times"] = parse(R"([{"from": {"day": 1, "hour": 6}, "every": 12, "count": 2}])");
  const auto outer = parseRepeat(parse(R"([{"days": [1, 2, 3], "hour": 6}])"),
                                 Json::Value(),
                                 Json::Value(),
                                 Json::Value(),
                                 "o");
  const auto out = expandRepeat(inner_layers, outer, "o", test_shift);
  BOOST_REQUIRE_EQUAL(out.size(), 3U);
  // copy 2 of the outer: the inner repeat starts on day 3
  const auto& r2 = out[2];
  BOOST_CHECK_EQUAL(r2["qid"].asString(), "o.day.2");
  BOOST_CHECK_EQUAL(compact(r2["times"]), R"([{"count":2,"every":12,"from":{"day":3,"hour":6}}])");
  // the inner expansion of that copy: (2, 1) is day 3 hour 18
  const auto iplan = parseRepeat(r2["times"], Json::Value(), Json::Value(), Json::Value(), "x");
  const auto copies = expandRepeat(r2["layers"], iplan, r2["qid"].asString(), test_shift);
  BOOST_CHECK_EQUAL(copies[1]["qid"].asString(), "o.day.2.t.1");
  BOOST_CHECK_EQUAL(copies[1]["day"].asInt(), 3);
  BOOST_CHECK_EQUAL(copies[1]["hour"].asInt(), 18);

  // An outer set reaches into the inner repeat
  auto set_layers = layers;
  applyRepeatSet(set_layers, "day.times.0.hour", Json::Value(9), "o");
  BOOST_CHECK_EQUAL(set_layers[0]["times"][0]["hour"].asInt(), 9);

  // The total limit over nesting
  {
    RepeatNestingGuard a(40, "a");
    RepeatNestingGuard b(25, "b");  // 1000
    BOOST_CHECK(failsWith([] { RepeatNestingGuard c(2, "c"); }, "more than 1000 copies in all"));
  }
  RepeatNestingGuard d(1000, "d");  // the guards above are gone
}
