// ======================================================================
// Unit tests for the press block helpers: area presets, symbol mappings, the shape2ps smoothing
// rule and the superblock parameters, substitution and qid prefixing.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressBlocksTest
#include <boost/test/unit_test.hpp>

#include "press/Blocks.h"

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

// Fmi::Exception::what() holds the whole chain of messages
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
}  // namespace

BOOST_AUTO_TEST_CASE(file_names)
{
  BOOST_CHECK_EQUAL(areaFile("finland"), "areas/finland.json");
  BOOST_CHECK_EQUAL(superBlockFile("mappanel"), "superblocks/mappanel.json");
  BOOST_CHECK_EQUAL(symbolMappingFile("dalipress/laitos"), "symbols/dalipress/laitos/mapping.json");
  BOOST_CHECK(failsWith([] { areaFile(""); }, "must not be empty"));
  BOOST_CHECK(failsWith([] { areaFile("/etc/passwd"); }, "relative"));
  BOOST_CHECK(failsWith([] { areaFile("../x"); }, "'..'"));
  BOOST_CHECK(failsWith([] { superBlockFile("a//b"); }, "empty"));
  BOOST_CHECK(failsWith([] { symbolMappingFile("a b"); }, "letters"));
}

BOOST_AUTO_TEST_CASE(area_preset)
{
  auto a = parseArea(parse(R"({"projection":{"crs":"EPSG:3067","bboxcrs":"EPSG:3067","x1":1,"y1":2,
      "x2":3,"y2":4},"grid":{"producer":"pal_skandinavia","cell_m":7490}})"),
                     "finland");
  BOOST_CHECK_EQUAL(a.grid_producer, "pal_skandinavia");
  BOOST_CHECK_EQUAL(a.grid_cell_m, 7490);
  const auto p = areaProjection(a, 400, 656);
  BOOST_CHECK_EQUAL(p["xsize"].asInt(), 400);
  BOOST_CHECK_EQUAL(p["ysize"].asInt(), 656);
  BOOST_CHECK_EQUAL(p["crs"].asString(), "EPSG:3067");

  // a bare projection is an area too
  auto b = parseArea(parse(R"({"crs":"EPSG:4326","bbox":"20,60,30,70"})"), "inline");
  BOOST_CHECK_EQUAL(b.grid_cell_m, 0);

  BOOST_CHECK(failsWith([] { parseArea(parse("[]"), "x"); }, "JSON object"));
  BOOST_CHECK(failsWith([] { parseArea(parse(R"({"projection":{"bbox":"1,2,3,4"}})"), "x"); },
                        "needs a 'crs'"));
  BOOST_CHECK(failsWith([] { parseArea(parse(R"({"projection":{"crs":"a","xsize":1}})"), "x"); },
                        "'xsize'"));
  BOOST_CHECK(failsWith(
      [] { parseArea(parse(R"({"projection":{"crs":"a"},"grid":{"cell_m":-1}})"), "x"); },
      "cell_m"));
  BOOST_CHECK(failsWith([] { parseArea(parse(R"({"projection":{"crs":"a"},"bad":1})"), "x"); },
                        "unknown setting 'bad'"));
}

BOOST_AUTO_TEST_CASE(symbol_mapping)
{
  auto m = parseSymbolMapping(
      parse(R"({"parameter":"WeatherSymbol3","scale":0.15,"values":{"2":"s2","1":"symbol_1"}})"),
      "set");
  BOOST_CHECK_EQUAL(m.parameter, "WeatherSymbol3");
  BOOST_REQUIRE(m.scale);
  BOOST_CHECK_EQUAL(*m.scale, 0.15);
  BOOST_CHECK_EQUAL(compact(symbolCellEntries(m, "a/b")),
                    R"([{"symbol":"a/b/symbol_1","value":1},{"symbol":"a/b/s2","value":2}])");

  BOOST_CHECK(failsWith([] { parseSymbolMapping(parse("{}"), "s"); }, "'values'"));
  BOOST_CHECK(failsWith([] { parseSymbolMapping(parse(R"({"values":{"x":"a"}})"), "s"); },
                        "not a number"));
  BOOST_CHECK(failsWith([] { parseSymbolMapping(parse(R"({"values":{"1":""}})"), "s"); },
                        "non-empty string"));
  BOOST_CHECK(failsWith([] { parseSymbolMapping(parse(R"({"values":{"1":"a"},"night":{}})"), "s"); },
                        "unknown setting 'night'"));
}

BOOST_AUTO_TEST_CASE(smoothing_rule)
{
  // docs 9.8: PseudoGaussian 2 10 has the variance 18.57 px^2
  BOOST_CHECK_CLOSE(pseudoGaussianVariance(2, 10), 18.57, 0.5);

  // Europe temperature: box R = 6, P = 2 (cell 12760 m at the Europe view scale)
  const auto s = shape2psSmoother(18.57, 0.8138);
  BOOST_REQUIRE(s);
  BOOST_CHECK_EQUAL(s->radius, 6);
  BOOST_CHECK_EQUAL(s->passes, 2);

  // too little smoothing: none
  BOOST_CHECK(!shape2psSmoother(18.57, 10));

  Json::Value p = parse(R"({"crs":"EPSG:3067","bboxcrs":"EPSG:3067","x1":0,"x2":400000,"xsize":400})");
  BOOST_CHECK_EQUAL(areaMetresPerPixel(p), 1000);
  p = parse(R"({"crs":"EPSG:4326","bboxcrs":"EPSG:4326","x1":0,"x2":4,"xsize":400})");
  BOOST_CHECK(failsWith([&] { areaMetresPerPixel(p); }, "projected"));
  p = parse(R"({"crs":"EPSG:3067","resolution":2.5})");
  BOOST_CHECK_EQUAL(areaMetresPerPixel(p), 2500);
  p = parse(R"({"crs":"EPSG:3067","resolution":"2500m"})");
  BOOST_CHECK_CLOSE(areaMetresPerPixel(p), 2500, 1e-9);
  p = parse(R"({"crs":"EPSG:3067"})");
  BOOST_CHECK(failsWith([&] { areaMetresPerPixel(p); }, "resolution"));
}

namespace
{
const char* definition = R"({
  "title":"Map panel","description":"d","width":200,"height":260,
  "parameters":{
    "day":{"type":"int","default":1,"label":"Day","min":0,"max":9},
    "area":{"type":"string","default":"finland","choices":["finland","europe"]},
    "scale":{"type":"number","default":1.5},
    "flag":{"type":"bool","default":false},
    "extra":{"type":"object","default":{"a":1}},
    "list":{"type":"array","default":[1,2]},
    "must":{"type":"string"}
  },
  "layers":[{"qid":"title","layer_type":"timetext","day":"$day","format":"%A ${day}.","$day":"key",
             "list":["$area",{"deep":"$scale"}]},
            {"qid":"grp","layer_type":"group","layers":[{"qid":"in","text":"${area}-${scale}-${flag}"}]}]
})";
}

BOOST_AUTO_TEST_CASE(superblock_definition_and_settings)
{
  const auto def = parseSuperBlock(parse(definition), "mappanel");
  BOOST_CHECK_EQUAL(def.title, "Map panel");
  BOOST_CHECK_EQUAL(def.parameters.size(), 7u);
  BOOST_REQUIRE(def.width);

  const auto v = resolveSettings(def, parse(R"({"day":2,"must":"m"})"), "mappanel");
  BOOST_CHECK_EQUAL(v["day"].asInt(), 2);
  BOOST_CHECK_EQUAL(v["area"].asString(), "finland");  // the default
  BOOST_CHECK_EQUAL(v["extra"]["a"].asInt(), 1);
  BOOST_CHECK_EQUAL(v["list"].size(), 2u);

  auto fails = [&](const char* settings, const char* text)
  { return failsWith([&] { resolveSettings(def, parse(settings), "mappanel"); }, text); };
  BOOST_CHECK(fails(R"({"must":"m","nope":1})", "unknown setting 'nope'"));
  BOOST_CHECK(fails(R"({"must":"m","day":"x"})", "setting 'day' must be of the type int"));
  BOOST_CHECK(fails(R"({"must":"m","day":1.5})", "type int"));
  BOOST_CHECK(fails(R"({"must":"m","day":10})", "above the maximum"));
  BOOST_CHECK(fails(R"({"must":"m","day":-1})", "below the minimum"));
  BOOST_CHECK(fails(R"({"must":"m","area":"mars"})", "not one of the choices"));
  BOOST_CHECK(fails(R"({"must":"m","flag":1})", "type bool"));
  BOOST_CHECK(fails(R"({"day":1})", "setting 'must' is required"));
  BOOST_CHECK(fails(R"([])", "'settings' must be an object"));
  BOOST_CHECK(failsWith([&] { resolveSettings(def, parse(R"({"must":"m","day":99})"), "mappanel"); },
                        "Superblock 'mappanel'"));

  // parse errors name the superblock
  BOOST_CHECK(failsWith([] { parseSuperBlock(parse(R"({"layers":[],"bad":1})"), "sb"); },
                        "Superblock 'sb': unknown setting 'bad'"));
  BOOST_CHECK(failsWith(
      [] { parseSuperBlock(parse(R"({"layers":[],"parameters":{"a":{"type":"date"}}})"), "sb"); },
      "type must be"));
  BOOST_CHECK(failsWith(
      [] { parseSuperBlock(parse(R"({"layers":[],"parameters":{"a":{"type":"int","default":"x"}}})"), "sb"); },
      "default is not of the type"));
  BOOST_CHECK(failsWith([] { parseSuperBlock(parse(R"({"title":"x"})"), "sb"); },
                        "'layers' must be an array"));
}

BOOST_AUTO_TEST_CASE(superblock_substitution)
{
  const auto def = parseSuperBlock(parse(definition), "mappanel");
  const auto v = resolveSettings(def, parse(R"({"day":3,"must":"m","scale":2.5,"flag":true})"), "mappanel");
  const auto out = substituteParameters(def.layers, v, "mappanel");

  // $name gives the typed value, ${name} the text; keys are not touched; arrays and nested objects
  const auto& l = out[0];
  BOOST_CHECK(l["day"].isInt());
  BOOST_CHECK_EQUAL(l["day"].asInt(), 3);
  BOOST_CHECK_EQUAL(l["format"].asString(), "%A 3.");
  BOOST_CHECK_EQUAL(l["$day"].asString(), "key");
  BOOST_CHECK_EQUAL(l["list"][0].asString(), "finland");
  BOOST_CHECK_EQUAL(l["list"][1]["deep"].asDouble(), 2.5);
  BOOST_CHECK_EQUAL(out[1]["layers"][0]["text"].asString(), "finland-2.5-true");

  // the template is unchanged
  BOOST_CHECK_EQUAL(def.layers[0]["day"].asString(), "$day");

  // not parameters: left as they are
  BOOST_CHECK_EQUAL(substituteParameters(parse(R"(["$5","a$b c","$","${ok"])")[0], v, "x").asString(), "$5");
  // the escape: a literal text with a dollar
  BOOST_CHECK_EQUAL(substituteParameters(parse(R"("$$EUR")"), v, "x").asString(), "$EUR");
  BOOST_CHECK(failsWith([&] { substituteParameters(parse(R"("$nope")"), v, "mappanel"); },
                        "unknown parameter 'nope'"));
  BOOST_CHECK(failsWith([&] { substituteParameters(parse(R"("x ${nope} y")"), v, "mappanel"); },
                        "unknown parameter 'nope'"));
  BOOST_CHECK(failsWith([&] { substituteParameters(parse(R"("x ${extra} y")"), v, "mappanel"); },
                        "inside a text"));
  BOOST_CHECK(failsWith([&] { substituteParameters(parse(R"("x ${day")"), v, "mappanel"); },
                        "unterminated"));
}

BOOST_AUTO_TEST_CASE(superblock_qid_prefix)
{
  auto layers = parse(R"([{"qid":"a","layers":[{"qid":"b"},{"x":1}]},{"y":2},{"qid":""}])");
  prefixQids(layers, "day2");
  BOOST_CHECK_EQUAL(compact(layers),
                    R"([{"layers":[{"qid":"day2.b"},{"x":1}],"qid":"day2.a"},{"y":2},{"qid":""}])");
}

// ----------------------------------------------------------------------
// repeat
// ----------------------------------------------------------------------

BOOST_AUTO_TEST_CASE(superblock_repeat)
{
  const auto values = parse(R"({"towns":[{"name":"A","lon":1.5},{"name":"B","lon":-2},{"name":"C","lon":3}],
                                "step":60,"none":[],"title":"T"})");
  const auto layers = parse(R"([
    {"qid":"head","text":"$title"},
    {"repeat":{"over":"$towns","as":"town","dx":"$step","dy":2},
     "qid":"sun","cdata":"${town.name}-${town_index}","lon":"$town.lon",
     "layers":[{"qid":"in","text":"n${town_index}"}]}
  ])");
  const auto out = substituteParameters(layers, values, "sb");
  BOOST_REQUIRE_EQUAL(out.size(), 4u);
  BOOST_CHECK_EQUAL(out[0]["qid"].asString(), "head");

  // copy i is in a group moved by (i*dx, i*dy), the qids get .<i>, also the nested ones
  for (int i = 0; i < 3; i++)
  {
    const auto& g = out[i + 1];
    BOOST_CHECK_EQUAL(g["layer_type"].asString(), "group");
    BOOST_CHECK(!g.isMember("qid"));
    BOOST_CHECK_EQUAL(g["x"].asDouble(), 60.0 * i);
    BOOST_CHECK_EQUAL(g["y"].asDouble(), 2.0 * i);
    BOOST_REQUIRE_EQUAL(g["layers"].size(), 1u);
    const auto& p = g["layers"][0];
    BOOST_CHECK(!p.isMember("repeat"));
    BOOST_CHECK_EQUAL(p["qid"].asString(), "sun." + std::to_string(i));
    BOOST_CHECK_EQUAL(p["layers"][0]["qid"].asString(), "in." + std::to_string(i));
    BOOST_CHECK_EQUAL(p["layers"][0]["text"].asString(), "n" + std::to_string(i));
  }
  BOOST_CHECK_EQUAL(out[1]["layers"][0]["cdata"].asString(), "A-0");
  BOOST_CHECK_EQUAL(out[2]["layers"][0]["cdata"].asString(), "B-1");
  BOOST_CHECK(out[1]["layers"][0]["lon"].isDouble());
  BOOST_CHECK_EQUAL(out[2]["layers"][0]["lon"].asInt(), -2);

  // with the instance prefix the qids are <instance>.<part>.<i>
  Json::Value copy = out;
  prefixQids(copy, "sun");
  BOOST_CHECK_EQUAL(copy[3]["layers"][0]["qid"].asString(), "sun.sun.2");

  // no offset: no group
  const auto flat = substituteParameters(
      parse(R"([{"repeat":{"over":"$towns","as":"t"},"qid":"q","n":"$t.name"}])"), values, "sb");
  BOOST_REQUIRE_EQUAL(flat.size(), 3u);
  BOOST_CHECK_EQUAL(flat[2]["qid"].asString(), "q.2");
  BOOST_CHECK_EQUAL(flat[2]["n"].asString(), "C");

  // elements with their own offset "x" / "y" from the first copy; the others keep i*dx, i*dy
  const auto own = substituteParameters(
      parse(R"([{"repeat":{"over":"$cols","as":"c","dx":10},"qid":"q","n":"$c.name"}])"),
      parse(R"({"cols":[{"name":"A","x":0},{"name":"B","x":66},{"name":"C"},
                        {"name":"D","x":194,"y":-1.5}]})"),
      "sb");
  BOOST_REQUIRE_EQUAL(own.size(), 4u);
  BOOST_CHECK_EQUAL(own[0]["x"].asDouble(), 0.0);
  BOOST_CHECK_EQUAL(own[1]["x"].asDouble(), 66.0);
  BOOST_CHECK_EQUAL(own[2]["x"].asDouble(), 20.0);
  BOOST_CHECK_EQUAL(own[3]["x"].asDouble(), 194.0);
  BOOST_CHECK_EQUAL(own[1]["y"].asDouble(), 0.0);
  BOOST_CHECK_EQUAL(own[3]["y"].asDouble(), -1.5);
  BOOST_CHECK_EQUAL(own[3]["layers"][0]["n"].asString(), "D");

  // without dx, dy an element with its own offset is still moved; the others are not grouped
  const auto mixed =
      substituteParameters(parse(R"([{"repeat":{"over":"$cols","as":"c"},"qid":"q"}])"),
                           parse(R"({"cols":[{"name":"A"},{"name":"B","x":5}]})"), "sb");
  BOOST_REQUIRE_EQUAL(mixed.size(), 2u);
  BOOST_CHECK_EQUAL(mixed[0]["qid"].asString(), "q.0");
  BOOST_CHECK_EQUAL(mixed[1]["layer_type"].asString(), "group");
  BOOST_CHECK_EQUAL(mixed[1]["x"].asDouble(), 5.0);

  // an empty array draws nothing
  BOOST_CHECK_EQUAL(
      substituteParameters(parse(R"([{"repeat":{"over":"$none","as":"t"},"qid":"q"},{"a":1}])"),
                           values, "sb")
          .size(),
      1u);

  // a repeat in the layers of a group
  const auto nested = substituteParameters(
      parse(R"([{"layer_type":"group","layers":[{"repeat":{"over":"$towns","as":"t"},"n":"$t.name"}]}])"),
      values, "sb");
  BOOST_CHECK_EQUAL(nested[0]["layers"].size(), 3u);

  // $x.y outside a repeat stays a literal
  BOOST_CHECK_EQUAL(substituteParameters(parse(R"("$town.name")"), values, "sb").asString(), "$town.name");
}

BOOST_AUTO_TEST_CASE(superblock_repeat_errors)
{
  const auto values = parse(R"({"towns":[{"name":"A"}],"n":3,"s":"x"})");
  auto fails = [&](const char* layers, const char* text)
  { return failsWith([&] { substituteParameters(parse(layers), values, "sb"); }, text); };

  BOOST_CHECK(fails(R"([{"repeat":{"over":"$towns","as":"t"},"n":"$t.zip"}])", "unknown member 'zip'"));
  BOOST_CHECK(fails(R"([{"repeat":{"over":"$towns","as":"t"},"n":"${t.zip}"}])", "unknown member 'zip'"));
  BOOST_CHECK(fails(R"([{"repeat":{"over":"$nope","as":"t"}}])", "unknown parameter 'nope'"));
  BOOST_CHECK(fails(R"([{"repeat":{"over":"$n","as":"t"}}])", "is not an array"));
  BOOST_CHECK(fails(R"([{"repeat":{"over":"towns","as":"t"}}])", "'over' must be"));
  BOOST_CHECK(fails(R"([{"repeat":{"as":"t"}}])", "'over' must be"));
  BOOST_CHECK(fails(R"([{"repeat":{"over":"$towns"}}])", "'as' must be"));
  BOOST_CHECK(fails(R"([{"repeat":{"over":"$towns","as":"n"}}])", "is a parameter name"));
  BOOST_CHECK(fails(R"([{"repeat":{"over":"$towns","as":"t","dz":1}}])", "unknown setting 'dz'"));
  BOOST_CHECK(fails(R"([{"repeat":{"over":"$towns","as":"t","dx":"$s"}}])", "'dx' must be a number"));
  BOOST_CHECK(fails(R"([{"repeat":5}])", "must be an object"));
  BOOST_CHECK(failsWith(
      [&] {
        substituteParameters(parse(R"([{"repeat":{"over":"$l","as":"t","dx":1}}])"),
                             parse(R"({"l":[{"x":"left"}]})"), "sb");
      },
      "member 'x' must be a number"));
  // an element is no object
  BOOST_CHECK(failsWith(
      [&] {
        substituteParameters(parse(R"([{"repeat":{"over":"$l","as":"t"},"a":"$t.x"}])"),
                             parse(R"({"l":[1,2]})"), "sb");
      },
      "unknown member 'x'"));
  // repeats do not nest
  BOOST_CHECK(fails(
      R"([{"repeat":{"over":"$towns","as":"t"},"layers":[{"repeat":{"over":"$towns","as":"u"}}]}])",
      "not supported"));
}
