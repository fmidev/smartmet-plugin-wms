// ======================================================================
/*!
 * \brief Command line driver over the press aggregation code
 *
 * Used by the qdpress parity harness (kept with the private press material).
 *
 * Usage: press_aggregate_tool < cases.json > results.csv
 *
 * Input is a JSON array of cases:
 *
 *   {"id": "...", "data": "<querydata dir or file>", "param": 4,
 *    "station": {"name": "...", "lon": 24.94, "lat": 60.17},
 *    "modifier": "none|min|max|mean|sum", "window": [8, 19], "relative": false,
 *    "first_plot_time": "2026-11-21T10:00Z", "segment_time": "...",
 *    "rule": "legacy|timezone", "tz": "Europe/Helsinki", "legacy_dst": false,
 *    "local": true, "allow_missing": false, "area": false}
 *
 * "tz", "local" (default true) and "allow_missing" (default false) are optional. For area
 * cases (AreaMinimum/AreaMaximum over point data) the window is ignored and the extreme is
 * taken at segment_time.
 *
 * Output CSV: id,value,place,start,end,extreme_time
 * value is printed with two decimals or as "missing"; start/end are the resolved UTC window
 * (empty for area and non-aggregated cases); extreme_time is the UTC time of the extreme
 * for point data Min/Max (empty otherwise).
 */
// ======================================================================

#include "press/Aggregation.h"
#include "press/TimeWindow.h"
#include <json/json.h>
#include <macgyver/Exception.h>
#include <newbase/NFmiFastQueryInfo.h>
#include <newbase/NFmiQueryData.h>
#include <cstdio>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
Fmi::DateTime parseTime(const std::string& s)
{
  int y = 0, mo = 0, d = 0, h = 0, mi = 0;
  if (std::sscanf(s.c_str(), "%d-%d-%dT%d:%d", &y, &mo, &d, &h, &mi) != 5)
    throw Fmi::Exception(BCP, "Invalid time, expecting YYYY-MM-DDTHH:MMZ").addParameter("time", s);
  return Fmi::DateTime(Fmi::Date(y, mo, d), Fmi::Hours(h) + Fmi::Minutes(mi));
}

std::string formatTime(const Fmi::DateTime& t)
{
  char buf[32];
  std::snprintf(buf,
                sizeof(buf),
                "%04d-%02d-%02dT%02d:%02dZ",
                static_cast<int>(t.date().year()),
                static_cast<int>(t.date().month()),
                static_cast<int>(t.date().day()),
                static_cast<int>(t.time_of_day().hours()),
                static_cast<int>(t.time_of_day().minutes()));
  return buf;
}

Modifier parseModifier(const std::string& s)
{
  if (s == "none")
    return Modifier::None;
  if (s == "min")
    return Modifier::Min;
  if (s == "max")
    return Modifier::Max;
  if (s == "mean")
    return Modifier::Mean;
  if (s == "sum")
    return Modifier::Sum;
  throw Fmi::Exception(BCP, "Unknown modifier").addParameter("modifier", s);
}

std::string formatValue(float v)
{
  if (v == kFloatMissing)
    return "missing";
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%.2f", v);
  return buf;
}

// CSV field quoting for names with commas or quotes
std::string csv(const std::string& s)
{
  if (s.find_first_of(",\"\n") == std::string::npos)
    return s;
  std::string out = "\"";
  for (char c : s)
  {
    if (c == '"')
      out += '"';
    out += c;
  }
  return out + "\"";
}

struct Loaded
{
  std::unique_ptr<NFmiQueryData> data;
  std::unique_ptr<NFmiFastQueryInfo> info;
};

NFmiFastQueryInfo& load(std::map<std::string, Loaded>& cache, const std::string& path)
{
  auto it = cache.find(path);
  if (it == cache.end())
  {
    Loaded l;
    l.data.reset(new NFmiQueryData(path));
    l.info.reset(new NFmiFastQueryInfo(l.data.get()));
    it = cache.emplace(path, std::move(l)).first;
  }
  return *it->second.info;
}

void runCase(const Json::Value& c, std::map<std::string, Loaded>& cache)
{
  const std::string id = c["id"].asString();
  auto& info = load(cache, c["data"].asString());

  const auto par = static_cast<FmiParameterName>(c["param"].asInt());
  if (!info.Param(par))
    throw Fmi::Exception(BCP, "Parameter not in data").addParameter("param", std::to_string(par));

  const auto& st = c["station"];
  const NFmiPoint lonlat(st["lon"].asDouble(), st["lat"].asDouble());
  const Modifier m = parseModifier(c["modifier"].asString());
  const auto segment_time = parseTime(c["segment_time"].asString());

  std::string value;
  std::string place;
  std::string start;
  std::string end;
  std::string extreme_time;

  if (c.get("area", false).asBool())
  {
    const auto res = areaExtreme(info, m, segment_time);
    value = formatValue(res.value);
    if (res.place)
      place = res.place->GetName().CharPtr();
  }
  else
  {
    WindowContext ctx;
    ctx.first_plot_time = parseTime(c["first_plot_time"].asString());
    ctx.segment_time = segment_time;
    ctx.rule = (c.get("rule", "legacy").asString() == "timezone" ? LocalTimeRule::TimeZone
                                                                 : LocalTimeRule::Legacy);
    ctx.tz = c.get("tz", "").asString();
    ctx.longitude = lonlat.X();
    ctx.legacy_dst = c.get("legacy_dst", false).asBool();
    ctx.local = c.get("local", true).asBool();

    TimeRange range{segment_time, segment_time};
    if (m != Modifier::None)
    {
      const auto& w = c["window"];
      HourWindow hw{w[0].asInt(), w[1].asInt(), c.get("relative", false).asBool()};
      range = resolveWindow(hw, ctx);
      start = formatTime(range.start);
      end = formatTime(range.end);
    }

    ParamRules rules;
    rules.allow_missing = c.get("allow_missing", false).asBool();
    const auto res = aggregateTime(info, lonlat, m, range, segment_time, rules);
    value = formatValue(res.value);
    if (res.extreme_time)
      extreme_time = formatTime(*res.extreme_time);
  }

  std::cout << csv(id) << ',' << value << ',' << csv(place) << ',' << start << ',' << end << ','
            << extreme_time << '\n';
}

}  // namespace

int main()
{
  try
  {
    Json::Value root;
    Json::CharReaderBuilder builder;
    std::string errors;
    if (!Json::parseFromStream(builder, std::cin, &root, &errors))
    {
      std::cerr << "press_aggregate_tool: invalid JSON: " << errors << '\n';
      return 1;
    }
    if (!root.isArray())
    {
      std::cerr << "press_aggregate_tool: expecting a JSON array of cases\n";
      return 1;
    }

    std::map<std::string, Loaded> cache;
    std::cout << "id,value,place,start,end,extreme_time\n";
    int failures = 0;
    for (const auto& c : root)
    {
      try
      {
        runCase(c, cache);
      }
      catch (...)
      {
        ++failures;
        std::cerr << "press_aggregate_tool: case " << c["id"].asString() << " failed:\n";
        Fmi::Exception::Trace(BCP, "Case failed").printError();
      }
    }
    return failures == 0 ? 0 : 1;
  }
  catch (...)
  {
    Fmi::Exception::Trace(BCP, "press_aggregate_tool failed").printError();
    return 1;
  }
}
