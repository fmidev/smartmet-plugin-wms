#include "press/ViewTime.h"
#include "Config.h"
#include "JsonTools.h"
#include "State.h"
#include "press/TableJson.h"
#include "press/TableModel.h"
#include <engines/geonames/Engine.h>
#include <engines/querydata/Engine.h>
#include <json/value.h>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeZoneFactory.h>
#include <memory>
#include <set>
#include <string>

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
// The product valid time, parsed as Properties::init does
Fmi::DateTime productTime(const Json::Value& theProduct, const State& theState)
{
  Json::Value tmp(Json::objectValue);
  tmp["time"] = theProduct["time"];
  if (theProduct.isMember("tz"))
    tmp["tz"] = theProduct["tz"];
  Fmi::TimeZonePtr tz;
  JsonTools::remove_tz(tz, tmp, "tz", theState.getGeoEngine().getTimeZones());
  std::optional<Fmi::DateTime> time;
  JsonTools::remove_time(time, tmp, "time", tz);
  if (!time)
    throw Fmi::Exception(BCP, "View 'at' needs the product time");
  return *time;
}

// The last valid time of the querydata of the view producer
Fmi::DateTime latestTime(const Json::Value& theProduct,
                         const Json::Value& theView,
                         const State& theState)
{
  std::string producer = theState.getConfig().defaultModel();
  if (theProduct["producer"].isString())
    producer = theProduct["producer"].asString();
  if (theView["producer"].isString())
    producer = theView["producer"].asString();
  if (producer.empty())
    throw Fmi::Exception(BCP, "View 'at.latest' needs a producer");

  auto q = theState.getModel(producer);
  if (!q)
    throw Fmi::Exception(BCP, "View 'at.latest': no querydata").addParameter("producer", producer);
  auto times = q->validTimes();
  if (!times || times->empty())
    throw Fmi::Exception(BCP, "View 'at.latest': the data has no times")
        .addParameter("producer", producer);
  return times->back();
}

Fmi::DateTime viewTime(const Json::Value& theAt,
                       const Json::Value& theProduct,
                       const Json::Value& theView,
                       const std::string& thePressTz,
                       const State& theState)
{
  if (!theAt.isObject())
    throw Fmi::Exception(BCP, "View 'at' must be an object");
  TableJson::checkKeys(theAt, {"day", "hour", "localtime", "on", "latest"}, "at");

  const auto& latest = theAt["latest"];
  if (!latest.isNull())
  {
    if (!latest.isBool())
      throw Fmi::Exception(BCP, "View 'at.latest' must be a boolean");
    if (latest.asBool())
    {
      for (const char* name : {"day", "hour", "localtime", "on"})
        if (theAt.isMember(name))
          throw Fmi::Exception(
              BCP, std::string("View 'at.latest' cannot be used with 'at.") + name + "'");
      return latestTime(theProduct, theView, theState);
    }
  }

  int day = 0;
  int hour = 12;
  const auto& d = theAt["day"];
  if (!d.isNull())
  {
    if (!d.isInt())
      throw Fmi::Exception(BCP, "View 'at.day' must be an integer");
    day = d.asInt();
  }
  const auto& h = theAt["hour"];
  if (!h.isNull())
  {
    if (!h.isInt() || h.asInt() < 0 || h.asInt() > 23)
      throw Fmi::Exception(BCP, "View 'at.hour' must be an integer in the range 0-23");
    hour = h.asInt();
  }

  bool utc = false;
  if (theAt.isMember("localtime"))
  {
    const auto mode = TableJson::getString(theAt, "localtime");
    if (mode == "utc")
      utc = true;
    else if (mode != "product")
      throw Fmi::Exception(BCP, "View 'at.localtime' must be 'utc' or 'product'");
  }

  bool run = false;
  if (theAt.isMember("on"))
  {
    const auto on = TableJson::getString(theAt, "on");
    if (on == "run")
      run = true;
    else if (on != "product")
      throw Fmi::Exception(BCP, "View 'at.on' must be 'product' or 'run'");
  }

  // The product day (the day shift is in the product time) or the run day, in the press zone
  const auto zone = Fmi::TimeZoneFactory::instance().time_zone_from_string(thePressTz);
  const auto base = (run ? theState.runTime() : productTime(theProduct, theState));
  const auto date = Fmi::LocalDateTime(base, zone).local_time().date() + day;
  const Fmi::DateTime local(date, Fmi::Hours(hour));
  return (utc ? local : localToUtc(local, zone));
}

// The contours[] entries of a weathermap block give their valid time with 'at' like a view (an
// entry without 'at' or 'time' uses the block's 'at', if any). The layers nested in the layers of
// the view (groups, blocks) are searched, the layers of a superblock definition are not
void resolveLayerTimes(Json::Value& theLayers,
                       const Json::Value& theProduct,
                       const std::string& thePressTz,
                       const State& theState)
{
  if (!theLayers.isArray())
    return;
  for (auto& layer : theLayers)
  {
    if (!layer.isObject())
      continue;
    // The copies of a repeat are resolved by the layer after their times are shifted
    if (layer.get("layer_type", "").asString() == "repeat")
      continue;
    if (layer.get("layer_type", "").asString() == "weathermap" && layer.isMember("contours") &&
        layer["contours"].isArray())
    {
      for (auto& entry : layer["contours"])
      {
        if (!entry.isObject())
          continue;
        const bool own = entry.isMember("at");
        if (own && entry.isMember("time"))
          throw Fmi::Exception(BCP, "Contour 'at' and 'time' cannot both be given");
        if (!own && (entry.isMember("time") || !layer.isMember("at")))
          continue;
        Json::Value producer_holder(Json::objectValue);
        if (entry.isMember("producer"))
          producer_holder["producer"] = entry["producer"];
        else if (layer.isMember("producer"))
          producer_holder["producer"] = layer["producer"];
        const auto t = viewTime(own ? entry["at"] : layer["at"], theProduct, producer_holder,
                                thePressTz, theState);
        entry.removeMember("at");
        entry["time"] = Fmi::to_iso_string(t);
      }
    }
    if (layer.isMember("layers"))
      resolveLayerTimes(layer["layers"], theProduct, thePressTz, theState);
  }
}

}  // namespace

void checkDottedQids(const Json::Value& theJson)
{
  if (theJson.isArray())
  {
    for (const auto& item : theJson)
      checkDottedQids(item);
  }
  else if (theJson.isObject())
  {
    if (theJson["qid"].isString() && theJson["qid"].asString().find('.') != std::string::npos)
      throw Fmi::Exception(BCP, "The qid '" + theJson["qid"].asString() +
                                    "' must not contain dots: the plugin makes the dotted qids of "
                                    "the parts of blocks and superblocks");
    for (const auto& name : theJson.getMemberNames())
      checkDottedQids(theJson[name]);
  }
}

namespace
{
// Two repeats with one qid would make the same copy qids. A repeat inside a repeat is named by
// the chain of the enclosing repeats (its copies are <outer>.<inner>.<i>), so the chains must be
// unique: the qids after the expansion.
void checkRepeatQids(const Json::Value& theJson,
                     const std::string& theChain,
                     std::set<std::string>& theQids)
{
  if (theJson.isArray())
  {
    for (const auto& item : theJson)
      checkRepeatQids(item, theChain, theQids);
  }
  else if (theJson.isObject())
  {
    std::string chain = theChain;
    if (theJson.isMember("layer_type") && theJson["layer_type"].isString() &&
        theJson["layer_type"].asString() == "repeat" && theJson.isMember("qid") &&
        theJson["qid"].isString())
    {
      chain += "/" + theJson["qid"].asString();
      if (!theQids.insert(chain).second)
        throw Fmi::Exception(BCP,
                             "Two repeat layers have the qid '" + theJson["qid"].asString() + "'");
    }
    for (const auto& name : theJson.getMemberNames())
      checkRepeatQids(theJson[name], chain, theQids);
  }
}
}  // namespace

namespace
{
void collectIds(const Json::Value& theJson, Json::Value& theIds)
{
  if (theJson.isArray())
  {
    for (const auto& item : theJson)
      collectIds(item, theIds);
  }
  else if (theJson.isObject())
  {
    if (theJson.isMember("attributes") && theJson["attributes"].isObject() &&
        theJson["attributes"].isMember("id") && theJson["attributes"]["id"].isString())
      theIds.append(theJson["attributes"]["id"]);
    for (const auto& name : theJson.getMemberNames())
      collectIds(theJson[name], theIds);
  }
}
}  // namespace

std::set<std::string> pressProductIds(const State& theState)
{
  std::set<std::string> ids;
  const auto& context = theState.pressTimeContext();
  if (context && (*context)["ids"].isArray())
    for (const auto& id : (*context)["ids"])
      ids.insert(id.asString());
  return ids;
}

void resolveRepeatTimes(Json::Value& theLayers, const State& theState)
{
  try
  {
    const auto& context = theState.pressTimeContext();
    if (!context)
      return;
    resolveLayerTimes(
        theLayers, (*context)["product"], (*context)["press_tz"].asString(), theState);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Resolving the times of the repeat copies failed!");
  }
}

std::string pressTimeZone(const State& theState)
{
  const auto& context = theState.pressTimeContext();
  if (!context || !(*context)["press_tz"].isString())
    return "UTC";
  return (*context)["press_tz"].asString();
}

void resolveViewTimes(Json::Value& theProduct, const State& theState)
{
  try
  {
    if (!theProduct.isObject() || !theProduct.isMember("press"))
      return;
    checkDottedQids(theProduct["views"]);
    {
      std::set<std::string> repeat_qids;
      checkRepeatQids(theProduct["views"], "", repeat_qids);
    }
    auto& views = theProduct["views"];
    if (!views.isArray())
      return;

    std::string press_tz = "UTC";
    const auto& press = theProduct["press"];
    if (press.isObject() && press["tz"].isString())
      press_tz = press["tz"].asString();

    // The context of the repeat layers, which resolve the times of their copies at init
    {
      auto context = std::make_shared<Json::Value>(Json::objectValue);
      auto& product = (*context)["product"];
      product = Json::Value(Json::objectValue);
      for (const char* key : {"time", "tz", "producer"})
        if (theProduct.isMember(key))
          product[key] = theProduct[key];
      (*context)["press_tz"] = press_tz;
      // the ids the product defines (repeat copies do not rename references to them)
      Json::Value ids(Json::arrayValue);
      collectIds(theProduct, ids);
      (*context)["ids"] = ids;
      theState.pressTimeContext(context);
    }

    for (auto& view : views)
    {
      if (view.isObject() && view.isMember("layers"))
        resolveLayerTimes(view["layers"], theProduct, press_tz, theState);
      if (!view.isObject() || !view.isMember("at"))
        continue;
      if (view.isMember("time"))
        throw Fmi::Exception(BCP, "View 'at' and 'time' cannot both be given");
      const auto t = viewTime(view["at"], theProduct, view, press_tz, theState);
      view.removeMember("at");
      view["time"] = Fmi::to_iso_string(t);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Resolving the view times failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
