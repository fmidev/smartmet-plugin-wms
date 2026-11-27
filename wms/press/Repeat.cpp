#include "press/Repeat.h"
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>
#include <algorithm>
#include <map>
#include <set>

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
// More copies than this is a mistake (a generator with a huge count)
const std::size_t MaxCopies = 1000;

// The member exists and is of the type (never adds a null member as operator[] would)
bool has(const Json::Value& theJson, const char* theKey, Json::ValueType theType)
{
  return theJson.isObject() && theJson.isMember(theKey) && theJson[theKey].type() == theType;
}

std::string context(const std::string& theName)
{
  return "Repeat '" + theName + "'";
}

void rejectUnknown(const Json::Value& theJson,
                   const std::set<std::string>& theKnown,
                   const std::string& theContext)
{
  for (const auto& name : theJson.getMemberNames())
    if (theKnown.find(name) == theKnown.end())
      throw Fmi::Exception(BCP, theContext + ": unknown setting '" + name + "'");
}

int intKey(const Json::Value& theJson,
           const char* theKey,
           int theDefault,
           const std::string& theContext)
{
  if (!theJson.isMember(theKey))
    return theDefault;
  const auto& j = theJson[theKey];
  if (!j.isInt())
    throw Fmi::Exception(BCP, theContext + ": '" + theKey + "' must be an integer");
  return j.asInt();
}

int hourKey(const Json::Value& theJson, const std::string& theContext)
{
  const int hour = intKey(theJson, "hour", 12, theContext);
  if (hour < 0 || hour > 23)
    throw Fmi::Exception(BCP, theContext + ": 'hour' must be an integer in the range 0-23");
  return hour;
}

double numberKey(const Json::Value& theJson,
                 const char* theKey,
                 double theDefault,
                 const std::string& theContext)
{
  if (!theJson.isMember(theKey))
    return theDefault;
  const auto& j = theJson[theKey];
  if (!j.isNumeric())
    throw Fmi::Exception(BCP, theContext + ": '" + theKey + "' must be a number");
  return j.asDouble();
}

// Day offsets are limited to a year either way, so the hours of a time stay far inside an int
const int MaxDays = 366;

long long floorDiv(long long theValue, long long theDivisor)
{
  long long q = theValue / theDivisor;
  if (theValue % theDivisor != 0 && ((theValue < 0) != (theDivisor < 0)))
    --q;
  return q;
}

RepeatTime normalised(long long theHours, const std::string& theContext)
{
  const long long day = floorDiv(theHours, 24);
  if (day < -10 * MaxDays || day > 10 * MaxDays)
    throw Fmi::Exception(BCP, theContext + ": the shifted day is out of range");
  RepeatTime t;
  t.day = static_cast<int>(day);
  t.hour = static_cast<int>(theHours - 24LL * day);
  return t;
}

int dayKey(const Json::Value& theJson, const std::string& theContext)
{
  const int day = intKey(theJson, "day", 0, theContext);
  if (day < -MaxDays || day > MaxDays)
    throw Fmi::Exception(BCP,
                         theContext + ": 'day' must be within -" + Fmi::to_string(MaxDays) +
                             " .. " + Fmi::to_string(MaxDays));
  return day;
}

// The zone of one entry: localtime and hour_tz of the entry (or of its 'from'), merged
void entryZone(const Json::Value& theEntry,
               const Json::Value& theFrom,
               std::string& theLocaltime,
               std::string& theHourTz,
               const std::string& theContext)
{
  theLocaltime.clear();
  theHourTz.clear();
  for (const auto* json : {&theEntry, &theFrom})
  {
    if (!json->isObject())
      continue;
    if (json->isMember("localtime"))
    {
      const auto& j = (*json)["localtime"];
      if (!j.isString() || (j.asString() != "utc" && j.asString() != "product"))
        throw Fmi::Exception(BCP, theContext + ": 'localtime' must be 'utc' or 'product'");
      if (!theLocaltime.empty() && theLocaltime != j.asString())
        throw Fmi::Exception(BCP, theContext + ": two different 'localtime' values");
      theLocaltime = j.asString();
    }
    if (json->isMember("hour_tz"))
    {
      const auto& j = (*json)["hour_tz"];
      if (!j.isString() || j.asString().empty())
        throw Fmi::Exception(BCP, theContext + ": 'hour_tz' must be a time zone name");
      if (!theHourTz.empty() && theHourTz != j.asString())
        throw Fmi::Exception(BCP, theContext + ": two different 'hour_tz' values");
      theHourTz = j.asString();
    }
  }
  if (!theLocaltime.empty() && !theHourTz.empty())
    throw Fmi::Exception(BCP, theContext + ": 'localtime' and 'hour_tz' cannot both be given");
  if (theLocaltime.empty() && theHourTz.empty())
    theLocaltime = "product";
}

// ----------------------------------------------------------------------
// Time shifts
// ----------------------------------------------------------------------

// Shift {day, hour} of an object (defaults 0 and 12). Both keys are written.
void shiftDayHour(Json::Value& theJson, int theHours, const std::string& theContext)
{
  const int day = intKey(theJson, "day", 0, theContext);
  const int hour = intKey(theJson, "hour", 12, theContext);
  const auto t = normalised(24LL * day + hour + theHours, theContext);
  theJson["day"] = t.day;
  theJson["hour"] = t.hour;
}

void shiftAt(Json::Value& theAt, int theHours, const std::string& theContext)
{
  if (!theAt.isObject())
    return;  // the layer throws
  if (theAt.isMember("latest") && theAt["latest"].isBool() && theAt["latest"].asBool())
    return;  // the latest data time does not move
  shiftDayHour(theAt, theHours, theContext + " at");
}

// One times entry of an inner repeat: from {day, hour}, {days, hour} or {day, hour}
void shiftRepeatEntry(Json::Value& theEntry, int theHours, const std::string& theContext)
{
  if (!theEntry.isObject())
    return;  // the inner repeat throws
  if (has(theEntry, "from", Json::objectValue))
  {
    shiftDayHour(theEntry["from"], theHours, theContext + " from");
    return;
  }
  if (has(theEntry, "days", Json::arrayValue))
  {
    // one hour for all the days: the days move by the same carry
    const int hour = intKey(theEntry, "hour", 12, theContext);
    const auto t = normalised(static_cast<long long>(hour) + theHours, theContext);
    for (auto& d : theEntry["days"])
      if (d.isInt())
        d = d.asInt() + t.day;
    theEntry["hour"] = t.hour;
    return;
  }
  shiftDayHour(theEntry, theHours, theContext);
}

// A weathermap times entry with a time of its own (else it has only dx/dy: the block's at)
bool timeEntry(const Json::Value& theEntry)
{
  if (!theEntry.isObject())
    return false;
  if (theEntry.isMember("at"))
    return true;
  for (const char* key : {"day", "hour", "localtime", "on", "latest"})
    if (theEntry.isMember(key))
      return true;
  return false;
}

void shiftTime(Json::Value& theLayer,
               int theHours,
               const AbsoluteShift& theShift,
               const std::string& theContext)
{
  if (!theLayer.isMember("time"))
    return;
  const auto& t = theLayer["time"];
  if (!t.isString())
    throw Fmi::Exception(BCP,
                         theContext + ": a 'time' that is not a time string cannot be shifted");
  theLayer["time"] = theShift(t.asString(), theHours);
}

// The table 'times': {days, hour | hours, localtime}
void shiftTableTimes(Json::Value& theTimes, int theHours, const std::string& theContext)
{
  if (!has(theTimes, "days", Json::arrayValue))
    return;  // the layer throws
  // Always written as days and hours (one per column), so that the set paths are the same in
  // every copy
  auto& days = theTimes["days"];
  const int hour = intKey(theTimes, "hour", 12, theContext + " times");
  const auto& hours = theTimes["hours"];
  Json::Value new_days(Json::arrayValue);
  Json::Value new_hours(Json::arrayValue);
  for (Json::ArrayIndex i = 0; i < days.size(); i++)
  {
    if (!days[i].isInt())
      return;  // the layer throws
    int h = hour;
    if (hours.isArray())
    {
      if (i >= hours.size() || !hours[i].isInt())
        return;
      h = hours[i].asInt();
    }
    const auto t = normalised(24LL * days[i].asInt() + h + theHours, theContext + " times");
    new_days.append(t.day);
    new_hours.append(t.hour);
  }
  theTimes["days"] = new_days;
  theTimes.removeMember("hour");
  theTimes["hours"] = new_hours;
}

// The chart 'period': from.day and to.day are whole days
void shiftPeriod(Json::Value& thePeriod, int theDays, const std::string& theContext)
{
  if (!thePeriod.isObject())
    return;
  for (const char* key : {"from", "to"})
  {
    if (thePeriod.isMember(key) && thePeriod[key].isObject())
    {
      auto& j = thePeriod[key];
      j["day"] = intKey(j, "day", 0, theContext + " period." + key) + theDays;
    }
    else if (!thePeriod.isMember(key) && std::string(key) == "to")
    {
      // The default {day: 0}
      Json::Value to(Json::objectValue);
      to["day"] = theDays;
      thePeriod["to"] = to;
    }
    // "month_start" (a string) stays: the month of the product day
  }
}

void shiftLayer(Json::Value& theLayer,
                int theHours,
                int theDays,
                const AbsoluteShift& theShift,
                const std::string& theName)
{
  if (!theLayer.isObject())
    return;
  const std::string type = theLayer.get("layer_type", "").asString();
  const std::string ctx = context(theName) + " layer '" + theLayer.get("qid", "").asString() + "'";

  // An inner repeat: its times entries move in their own convention (its layers below too, so
  // its copy j of outer copy i is at inner time j moved by the outer step)
  if (type == "repeat" && !theLayer.isMember("time") && has(theLayer, "times", Json::arrayValue))
    for (auto& entry : theLayer["times"])
      shiftRepeatEntry(entry, theHours, ctx + " times");

  // A layer with an absolute time: everything inside it follows that valid time (9.1)
  if (theLayer.isMember("time"))
  {
    shiftTime(theLayer, theHours, theShift, ctx);
    return;
  }

  // The default times are written out so that they move with the copy
  if ((type == "pointgrid" || type == "extreme" || type == "centres") && !theLayer.isMember("at"))
  {
    Json::Value at(Json::objectValue);
    at["day"] = 0;
    at["hour"] = 12;
    theLayer["at"] = at;
  }
  if (type == "weathermap" && !theLayer.isMember("at") && theLayer.isMember("towns"))
  {
    bool own_times = false;
    if (has(theLayer, "times", Json::arrayValue))
      for (const auto& entry : theLayer["times"])
        own_times = own_times || timeEntry(entry);
    if (!own_times)
    {
      bool view_time_contours = false;
      if (has(theLayer, "contours", Json::arrayValue))
        for (const auto& entry : theLayer["contours"])
          view_time_contours = view_time_contours || (entry.isObject() && !entry.isMember("at") &&
                                                      !entry.isMember("time"));
      if (view_time_contours)
      {
        if (theHours != 0)
          throw Fmi::Exception(BCP,
                               ctx +
                                   ": give the weathermap an 'at' (its towns and contours "
                                   "have the default time, which cannot be shifted)");
      }
      else
      {
        Json::Value at(Json::objectValue);
        at["day"] = 0;
        at["hour"] = 12;
        theLayer["at"] = at;
      }
    }
  }

  // Generic keys of any layer
  if (has(theLayer, "condition", Json::objectValue) &&
      has(theLayer["condition"], "data", Json::objectValue))
  {
    auto& data = theLayer["condition"]["data"];
    if (data.isMember("day") && data.isMember("hour"))
      shiftDayHour(data, theHours, ctx + " condition.data");
  }
  if (theLayer.isMember("at"))
    shiftAt(theLayer["at"], theHours, ctx);

  if (type == "timetext")
  {
    const int day = intKey(theLayer, "day", 0, ctx);
    const int hour = intKey(theLayer, "hour", 12, ctx);
    if (theLayer.isMember("second") && theLayer["second"].isObject())
    {
      // The second time defaults to the first: written out before both move
      auto& second = theLayer["second"];
      second["day"] = intKey(second, "day", day, ctx + " second");
      second["hour"] = intKey(second, "hour", hour, ctx + " second");
      shiftDayHour(second, theHours, ctx + " second");
    }
    shiftDayHour(theLayer, theHours, ctx);
  }
  else if (type == "table")
  {
    if (theLayer.isMember("times"))
      shiftTableTimes(theLayer["times"], theHours, ctx);
  }
  else if (type == "chart")
  {
    if (theLayer.isMember("period"))
      shiftPeriod(theLayer["period"], theDays, ctx);
    else
    {
      Json::Value period(Json::objectValue);
      period["from"] = "month_start";
      shiftPeriod(period, theDays, ctx);
      theLayer["period"] = period;
    }
  }
  else if (type == "weathermap")
  {
    if (has(theLayer, "times", Json::arrayValue))
      for (auto& entry : theLayer["times"])
      {
        if (!entry.isObject())
          continue;
        if (entry.isMember("at"))
          shiftAt(entry["at"], theHours, ctx + " times");
        else if (timeEntry(entry))
          shiftAt(entry, theHours, ctx + " times");
        // an entry with only dx/dy has the block at
      }
    if (has(theLayer, "contours", Json::arrayValue))
      for (auto& entry : theLayer["contours"])
      {
        if (!entry.isObject())
          continue;
        if (entry.isMember("at"))
          shiftAt(entry["at"], theHours, ctx + " contours");
        shiftTime(entry, theHours, theShift, ctx + " contours");
      }
  }

  if (has(theLayer, "layers", Json::arrayValue))
    for (auto& layer : theLayer["layers"])
      shiftLayer(layer, theHours, theDays, theShift, theName);
}

// ----------------------------------------------------------------------
// Overrides and names
// ----------------------------------------------------------------------

Json::Value* findQid(Json::Value& theLayers, const std::string& theQid)
{
  if (!theLayers.isArray())
    return nullptr;
  for (auto& layer : theLayers)
  {
    if (!layer.isObject())
      continue;
    if (has(layer, "qid", Json::stringValue) && layer["qid"].asString() == theQid)
      return &layer;
    if (has(layer, "layers", Json::arrayValue))
      if (auto* found = findQid(layer["layers"], theQid))
        return found;
  }
  return nullptr;
}

std::vector<std::string> split(const std::string& theText)
{
  std::vector<std::string> parts;
  std::string::size_type start = 0;
  while (true)
  {
    const auto pos = theText.find('.', start);
    parts.push_back(theText.substr(start, pos - start));
    if (pos == std::string::npos)
      break;
    start = pos + 1;
  }
  return parts;
}

bool isIndex(const std::string& theText)
{
  return !theText.empty() && theText.find_first_not_of("0123456789") == std::string::npos;
}

// <qid>.<inner qid>.<i> for every qid of the copy; the old -> new names are collected
void renameQids(Json::Value& theLayers,
                const std::string& thePrefix,
                const std::string& theSuffix,
                std::map<std::string, std::string>& theNames)
{
  if (!theLayers.isArray())
    return;
  for (auto& layer : theLayers)
  {
    if (!layer.isObject())
      continue;
    if (has(layer, "qid", Json::stringValue) && !layer["qid"].asString().empty())
    {
      const auto name = thePrefix + "." + layer["qid"].asString() + "." + theSuffix;
      theNames[layer["qid"].asString()] = name;
      layer["qid"] = name;
    }
    // the layers of an inner repeat are named by it: <outer>.<inner>.<i>.<q>.<j>
    if (layer.isMember("layers") && layer.get("layer_type", "").asString() != "repeat")
      renameQids(layer["layers"], thePrefix, theSuffix, theNames);
  }
}

bool nameEnd(char theChar)
{
  return theChar == '_' || theChar == '.' || theChar == ')' || theChar == '"';
}

// References to the ids the inner layers make from their qids ("url(#map_clip)", "#map.contour1")
// follow the renamed qids of the copy
void renameReferences(Json::Value& theJson,
                      const std::map<std::string, std::string>& theNames,
                      const std::set<std::string>& theIds)
{
  if (theJson.isArray() || theJson.isObject())
  {
    for (auto it = theJson.begin(); it != theJson.end(); ++it)
      renameReferences(*it, theNames, theIds);
    return;
  }
  if (!theJson.isString())
    return;
  std::string s = theJson.asString();
  bool changed = false;
  std::string::size_type pos = 0;
  while ((pos = s.find('#', pos)) != std::string::npos)
  {
    ++pos;
    // an id the product defines itself is not a generated one
    const auto end = s.find_first_of(")\" ", pos);
    if (theIds.count(s.substr(pos, end == std::string::npos ? std::string::npos : end - pos)) > 0)
      continue;
    // the longest inner qid that starts here and ends at a name boundary
    std::string best;
    for (const auto& kv : theNames)
      if (kv.first.size() > best.size() && s.compare(pos, kv.first.size(), kv.first) == 0 &&
          (pos + kv.first.size() == s.size() || nameEnd(s[pos + kv.first.size()])))
        best = kv.first;
    if (best.empty())
      continue;
    s.replace(pos, best.size(), theNames.at(best));
    pos += theNames.at(best).size();
    changed = true;
  }
  if (changed)
    theJson = s;
}

// The weathermaps of the copies must be told apart: their clip paths and parts are named by qid
void requireMapQids(const Json::Value& theLayers, const std::string& theName)
{
  if (!theLayers.isArray())
    return;
  for (const auto& layer : theLayers)
  {
    if (!layer.isObject())
      continue;
    if (layer.get("layer_type", "").asString() == "weathermap" &&
        !has(layer, "qid", Json::stringValue))
      throw Fmi::Exception(BCP, "repeat '" + theName + "': inner weathermap needs a qid");
    if (has(layer, "layers", Json::arrayValue))
      requireMapQids(layer["layers"], theName);
  }
}

}  // namespace

// ----------------------------------------------------------------------

std::vector<RepeatTime> expandRepeatTimes(const Json::Value& theTimes,
                                          std::string& theLocaltime,
                                          std::string& theHourTz,
                                          const std::string& theName)
{
  const auto ctx = context(theName) + ": times";
  if (!theTimes.isArray() || theTimes.empty())
    throw Fmi::Exception(BCP, ctx + " must be a non-empty array");

  std::vector<RepeatTime> out;
  std::string zone_key;
  for (Json::ArrayIndex i = 0; i < theTimes.size(); i++)
  {
    const auto& entry = theTimes[i];
    const auto ectx = ctx + "[" + Fmi::to_string(i) + "]";
    if (!entry.isObject())
      throw Fmi::Exception(BCP, ectx + " must be an object");

    std::string localtime;
    std::string hour_tz;
    if (entry.isMember("from"))
    {
      rejectUnknown(entry, {"from", "every", "count", "localtime", "hour_tz"}, ectx);
      const auto& from = entry["from"];
      if (!from.isObject())
        throw Fmi::Exception(BCP, ectx + ": 'from' must be an object {day, hour}");
      rejectUnknown(from, {"day", "hour", "localtime", "hour_tz"}, ectx + " from");
      entryZone(entry, from, localtime, hour_tz, ectx);
      const int day = dayKey(from, ectx + " from");
      const int hour = hourKey(from, ectx + " from");
      if (!entry.isMember("every") || !entry["every"].isInt() || entry["every"].asInt() <= 0)
        throw Fmi::Exception(BCP, ectx + ": 'every' must be a positive integer (hours)");
      if (!entry.isMember("count") || !entry["count"].isInt() || entry["count"].asInt() < 1)
        throw Fmi::Exception(BCP, ectx + ": 'count' must be an integer of at least 1");
      const int every = entry["every"].asInt();
      const int count = entry["count"].asInt();
      if (static_cast<std::size_t>(count) > MaxCopies)
        throw Fmi::Exception(BCP, ectx + ": more than " + Fmi::to_string(MaxCopies) + " copies");
      if (static_cast<long long>(every) * count > 24LL * MaxDays)
        throw Fmi::Exception(BCP,
                             ectx + ": 'every' x 'count' must be at most " +
                                 Fmi::to_string(24 * MaxDays) + " hours");
      for (int k = 0; k < count; k++)
        out.push_back(normalised(24LL * day + hour + static_cast<long long>(k) * every, ectx));
    }
    else if (entry.isMember("days"))
    {
      rejectUnknown(entry, {"days", "hour", "localtime", "hour_tz"}, ectx);
      entryZone(entry, Json::Value(), localtime, hour_tz, ectx);
      const auto& days = entry["days"];
      if (!days.isArray() || days.empty())
        throw Fmi::Exception(BCP, ectx + ": 'days' must be a non-empty array of integers");
      const int hour = hourKey(entry, ectx);
      for (const auto& d : days)
      {
        if (!d.isInt())
          throw Fmi::Exception(BCP, ectx + ": 'days' must be a non-empty array of integers");
        Json::Value tmp(Json::objectValue);
        tmp["day"] = d;
        out.push_back(RepeatTime{dayKey(tmp, ectx + " days"), hour});
      }
    }
    else
    {
      rejectUnknown(entry, {"day", "hour", "localtime", "hour_tz"}, ectx);
      entryZone(entry, Json::Value(), localtime, hour_tz, ectx);
      out.push_back(RepeatTime{dayKey(entry, ectx), hourKey(entry, ectx)});
    }

    const auto key = hour_tz.empty() ? localtime : "tz:" + hour_tz;
    if (i == 0)
    {
      zone_key = key;
      theLocaltime = localtime;
      theHourTz = hour_tz;
    }
    else if (key != zone_key)
      throw Fmi::Exception(BCP, ctx + ": all entries must use the same 'localtime' or 'hour_tz'");
    if (out.size() > MaxCopies)
      throw Fmi::Exception(BCP, ctx + ": more than " + Fmi::to_string(MaxCopies) + " copies");
  }
  return out;
}

RepeatPlan parseRepeat(const Json::Value& theTimes,
                       const Json::Value& theCount,
                       const Json::Value& theGrid,
                       const Json::Value& theCopies,
                       const std::string& theName)
{
  const auto ctx = context(theName);
  RepeatPlan plan;

  if (!theTimes.isNull())
  {
    if (!theCount.isNull())
      throw Fmi::Exception(BCP, ctx + ": 'times' and 'count' cannot both be given");
    plan.times = expandRepeatTimes(theTimes, plan.localtime, plan.hour_tz, theName);
    plan.count = plan.times.size();
  }
  else if (!theCount.isNull())
  {
    if (!theCount.isInt() || theCount.asInt() < 1 ||
        static_cast<std::size_t>(theCount.asInt()) > MaxCopies)
      throw Fmi::Exception(
          BCP, ctx + ": 'count' must be an integer from 1 to " + Fmi::to_string(MaxCopies));
    plan.count = theCount.asInt();
  }
  else
    throw Fmi::Exception(BCP, ctx + ": 'times' or 'count' is required");

  // The grid
  int columns = static_cast<int>(plan.count);
  double dx = 0;
  double dy = 0;
  if (!theGrid.isNull())
  {
    if (!theGrid.isObject())
      throw Fmi::Exception(BCP, ctx + ": 'grid' must be an object {columns, dx, dy}");
    rejectUnknown(theGrid, {"columns", "dx", "dy"}, ctx + " grid");
    columns = intKey(theGrid, "columns", columns, ctx + " grid");
    if (columns < 1)
      throw Fmi::Exception(BCP, ctx + " grid: 'columns' must be at least 1");
    dx = numberKey(theGrid, "dx", 0, ctx + " grid");
    dy = numberKey(theGrid, "dy", 0, ctx + " grid");
  }
  for (std::size_t i = 0; i < plan.count; i++)
  {
    plan.x.push_back(static_cast<double>(i % columns) * dx);
    plan.y.push_back(static_cast<double>(i / columns) * dy);
  }
  plan.sets.resize(plan.count);

  // The per-copy settings
  if (!theCopies.isNull())
  {
    if (!theCopies.isArray())
      throw Fmi::Exception(BCP, ctx + ": 'copies' must be an array");
    if (theCopies.size() > plan.count)
      throw Fmi::Exception(BCP,
                           ctx + ": 'copies' has " + Fmi::to_string(theCopies.size()) +
                               " entries but there are " + Fmi::to_string(plan.count) + " copies");
    for (Json::ArrayIndex i = 0; i < theCopies.size(); i++)
    {
      const auto& copy = theCopies[i];
      const auto cctx = ctx + " copies[" + Fmi::to_string(i) + "]";
      if (!copy.isObject())
        throw Fmi::Exception(BCP, cctx + " must be an object");
      rejectUnknown(copy, {"x", "y", "set"}, cctx);
      plan.x[i] = numberKey(copy, "x", plan.x[i], cctx);
      plan.y[i] = numberKey(copy, "y", plan.y[i], cctx);
      if (copy.isMember("set"))
      {
        if (!copy["set"].isObject())
          throw Fmi::Exception(BCP, cctx + ": 'set' must be an object");
        plan.sets[i] = copy["set"];
      }
    }
  }
  return plan;
}

void shiftLayerTimes(Json::Value& theLayer,
                     int theHours,
                     int theDays,
                     const AbsoluteShift& theShift,
                     const std::string& theName)
{
  shiftLayer(theLayer, theHours, theDays, theShift, theName);
}

void applyRepeatSet(Json::Value& theLayers,
                    const std::string& theKey,
                    const Json::Value& theValue,
                    const std::string& theName)
{
  const auto ctx = context(theName) + ": set '" + theKey + "'";
  const auto parts = split(theKey);
  if (parts.size() < 2 || parts[0].empty())
    throw Fmi::Exception(BCP, ctx + ": the key must be \"<inner qid>.<key path>\"");
  auto* json = findQid(theLayers, parts[0]);
  if (!json)
    throw Fmi::Exception(BCP, ctx + ": no inner layer has the qid '" + parts[0] + "'");
  for (std::size_t i = 1; i < parts.size(); i++)
  {
    const auto& part = parts[i];
    if (json->isArray())
    {
      if (!isIndex(part) || part.size() > 9 || std::stoul(part) >= json->size())
        throw Fmi::Exception(BCP,
                             ctx + ": the path does not exist ('" + part + "' is not an index of " +
                                 "an array of " + Fmi::to_string(json->size()) + " elements)");
      json = &(*json)[static_cast<Json::ArrayIndex>(std::stoul(part))];
    }
    else if (json->isObject())
    {
      if (part.empty() || !json->isMember(part))
        throw Fmi::Exception(BCP, ctx + ": the path does not exist ('" + part + "')");
      json = &(*json)[part];
    }
    else
      throw Fmi::Exception(BCP, ctx + ": the path does not exist ('" + part + "')");
  }
  *json = theValue;
}

Json::Value expandRepeat(const Json::Value& theLayers,
                         const RepeatPlan& thePlan,
                         const std::string& theQid,
                         const AbsoluteShift& theShift,
                         const std::set<std::string>& theIds)
{
  if (!theLayers.isArray())
    throw Fmi::Exception(BCP, context(theQid) + ": 'layers' must be an array");

  requireMapQids(theLayers, theQid);

  Json::Value out(Json::arrayValue);
  for (std::size_t i = 0; i < thePlan.count; i++)
  {
    Json::Value copy = theLayers;
    // Every copy is normalised, also copy 0 (a shift by 0 writes the time keys), so that the set
    // paths exist alike in every copy
    int hours = 0;
    int days = 0;
    if (!thePlan.times.empty())
    {
      const auto& t0 = thePlan.times[0];
      const auto& ti = thePlan.times[i];
      hours = 24 * (ti.day - t0.day) + (ti.hour - t0.hour);
      days = ti.day - t0.day;
    }
    for (auto& layer : copy)
      shiftLayer(layer, hours, days, theShift, theQid);
    const auto& set = thePlan.sets[i];
    if (set.isObject())
      for (const auto& key : set.getMemberNames())
        applyRepeatSet(copy, key, set[key], theQid);

    std::map<std::string, std::string> names;
    renameQids(copy, theQid, Fmi::to_string(i), names);
    renameReferences(copy, names, theIds);

    if (thePlan.x[i] == 0 && thePlan.y[i] == 0)
    {
      for (const auto& layer : copy)
        out.append(layer);
    }
    else
    {
      Json::Value group(Json::objectValue);
      group["layer_type"] = "group";
      group["x"] = thePlan.x[i];
      group["y"] = thePlan.y[i];
      group["layers"] = copy;
      out.append(group);
    }
  }
  return out;
}

namespace
{
thread_local std::size_t repeat_copies = 1;
}

RepeatNestingGuard::RepeatNestingGuard(std::size_t theCount, const std::string& theQid)
    : itsSaved(repeat_copies)
{
  const std::size_t count = std::max<std::size_t>(theCount, 1);
  if (repeat_copies * count > MaxCopies)
    throw Fmi::Exception(BCP,
                         context(theQid) + ": more than " + Fmi::to_string(MaxCopies) +
                             " copies in all with the enclosing repeats");
  repeat_copies *= count;
}

RepeatNestingGuard::~RepeatNestingGuard()
{
  repeat_copies = itsSaved;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
