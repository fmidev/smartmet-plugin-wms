#include "press/TimeTextLayer.h"
#include "Config.h"
#include "Hash.h"
#include "JsonTools.h"
#include "State.h"
#include "press/Settings.h"
#include "press/TableModel.h"
#include "press/Names.h"
#include "press/TimeFormat.h"
#include <ctpp2/CDT.hpp>
#include <engines/geonames/Engine.h>
#include <engines/querydata/Engine.h>
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeZoneFactory.h>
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
const std::set<std::string> known_kinds = {"valid", "now", "origintime", "sunrise", "sunset"};

// SVG coordinate with at most two decimals
std::string coord(double theValue)
{
  auto s = fmt::format("{:.2f}", theValue);
  while (s.back() == '0')
    s.pop_back();
  if (s.back() == '.')
    s.pop_back();
  if (s == "-0")
    s = "0";
  return s;
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void TimeTextLayer::init(Json::Value& theJson,
                         const State& theState,
                         const Config& theConfig,
                         const Properties& theProperties)
{
  try
  {
    requireEnabled(theConfig, "timetext");

    // The run time (request parameter runtime or the wall clock), used both for the hash and
    // for the text
    now = theState.runTime();

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Timetext-layer JSON is not a JSON object");

    // tz "location" is not a zone name: the zone is looked up from longitude and latitude
    if (theJson.isMember("tz") && theJson["tz"].isString() && theJson["tz"].asString() == "location")
    {
      theJson.removeMember("tz");
      tz_location = true;
    }

    // Only a tz of the layer itself overrides press.tz, the inherited one defaults to UTC
    layer_tz = theJson.isMember("tz");

    Layer::init(theJson, theState, theConfig, theProperties);

    type = "timetext";

    JsonTools::remove_string(kind, theJson, "kind", kind);
    if (known_kinds.find(kind) == known_kinds.end())
      throw Fmi::Exception(BCP, "Timetext layer: unknown kind").addParameter("kind", kind);

    JsonTools::remove_double(x, theJson, "x");
    JsonTools::remove_double(y, theJson, "y");
    JsonTools::remove_int(day, theJson, "day", day);
    JsonTools::remove_int(hour, theJson, "hour", hour);
    if (hour < 0 || hour > 23)
      throw Fmi::Exception(BCP, "Timetext layer: hour must be 0-23");
    JsonTools::remove_string(hour_tz, theJson, "hour_tz", hour_tz);
    if (!hour_tz.empty())
      Fmi::TimeZoneFactory::instance().time_zone_from_string(hour_tz);  // throws if unknown
    if (theJson.isMember("second"))
    {
      const Json::Value json = theJson["second"];
      theJson.removeMember("second");
      if (!json.isObject())
        throw Fmi::Exception(BCP, "Timetext layer: 'second' must be an object");
      if (kind != "valid")
        throw Fmi::Exception(BCP, "Timetext layer: 'second' is for the kind valid only");
      for (const auto& name : json.getMemberNames())
        if (name != "day" && name != "hour")
          throw Fmi::Exception(BCP, "Timetext layer: unknown setting '" + name + "' in second");
      // As the first time unless given
      second_day = day;
      second_hour = hour;
      auto integer = [&json](const char* theName, int& theValue)
      {
        if (!json.isMember(theName))
          return;
        const auto& j = json[theName];
        if (!j.isInt())
          throw Fmi::Exception(BCP,
                               std::string("Timetext layer: 'second.") + theName + "' must be an integer");
        theValue = j.asInt();
      };
      integer("day", second_day);
      integer("hour", second_hour);
      if (second_hour < 0 || second_hour > 23)
        throw Fmi::Exception(BCP, "Timetext layer: second.hour must be 0-23");
      has_second = true;
    }
    JsonTools::remove_string(format, theJson, "format", format);
    checkTimeFormat(format, has_second);
    if (language)
      checkLanguage(*language);
    JsonTools::remove_double(longitude, theJson, "longitude");
    JsonTools::remove_double(latitude, theJson, "latitude");
    JsonTools::remove_string(polar, theJson, "polar", polar);
    for (auto* t : {&polar_day, &polar_night})
    {
      const char* key = (t == &polar_day ? "polar_day" : "polar_night");
      auto json = JsonTools::remove(theJson, key);
      if (!json.isNull())
        t->init(json, theConfig);
    }
    if (tz_location && kind != "sunrise" && kind != "sunset")
      throw Fmi::Exception(BCP, "Timetext layer: tz 'location' is for the kinds sunrise and sunset");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The name of the time zone of the text: the layer tz or press.tz
 */
// ----------------------------------------------------------------------

std::string TimeTextLayer::effectiveZone(const State& theState) const
{
  if (layer_tz)
    return tz ? tz->name() : std::string("UTC");
  const auto* page = theState.pressSettings();
  return page ? page->tz : Settings().tz;
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void TimeTextLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    static const Settings default_settings;
    const auto* page = theState.pressSettings();
    if (!page)
      page = &default_settings;

    const TimeLocale lang(language ? *language : theState.getConfig().defaultLanguage(),
                          nameOverrides(theState));
    // The time zone of the layer ("tz" is parsed by Properties), by default the press time zone
    const auto product_zone = Fmi::TimeZoneFactory::instance().time_zone_from_string(page->tz);
    const Fmi::TimeZonePtr zone =
        tz_location ? locationZone([&theState](double lon, double lat)
                                   { return theState.getGeoEngine().getTimeZoneName(lon, lat); },
                                   longitude,
                                   latitude)
                    : (layer_tz ? tz : product_zone);

    std::string content;

    if (kind == "now")
    {
      content = formatTime(Fmi::LocalDateTime(now, zone), format, lang);
    }
    else if (kind == "origintime")
    {
      auto q = getModel(theState);
      if (!q)
        throw Fmi::Exception(BCP, "Timetext layer: no querydata for the producer")
            .addParameter("producer", paraminfo.producer ? *paraminfo.producer : "");
      content = formatTime(Fmi::LocalDateTime(q->originTime(), zone), format, lang);
    }
    else
    {
      // The product day is the date of the valid time in the press time zone
      const auto product_day = Fmi::DateTime(productDay(getValidTime(), *page));

      if (kind == "valid")
      {
        // Day and hour as wall clock time in hour_tz, by default in the zone of the text
        const auto hour_zone =
            hour_tz.empty() ? zone
                            : Fmi::TimeZoneFactory::instance().time_zone_from_string(hour_tz);
        const auto utc = validTextTime(product_day, day, hour, hour_zone);
        std::optional<Fmi::LocalDateTime> second;
        if (has_second)
          second = Fmi::LocalDateTime(
              validTextTime(product_day, second_day, second_hour, hour_zone), zone);
        content = formatTime(Fmi::LocalDateTime(utc, zone), format, lang, second);
      }
      else
      {
        const auto date = (product_day + Fmi::Hours(24 * day)).date();
        const auto t = sunEvent(kind, date, longitude, latitude, zone);
        if (t)
          content = formatTime(*t, format, lang);
        else
        {
          const auto& config = theState.getConfig();
          const auto& texts = (polarState(date, longitude, latitude, zone) == PolarState::Day)
                                  ? polar_day
                                  : polar_night;
          // The language tags of the text as in the textblock layer, no text: polar
          const std::string* found = nullptr;
          for (const auto& tag : languageCandidates(language ? *language : config.defaultLanguage(),
                                            config.defaultLanguage()))
            if ((found = texts.find(tag)) != nullptr)
              break;
          if (!found)
            found = texts.find("default");
          content = found ? *found : polar;
        }
      }
    }

    CTPP::CDT text_cdt(CTPP::CDT::HASH_VAL);
    text_cdt["start"] = "<text";
    text_cdt["end"] = "</text>";
    theState.addAttributes(theGlobals, text_cdt, attributes);
    text_cdt["attributes"]["x"] = coord(x);
    text_cdt["attributes"]["y"] = coord(y);
    text_cdt["cdata"] = Fmi::safexmlescape(content);
    theLayersCdt.PushBack(text_cdt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

void TimeTextLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t TimeTextLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
    if (kind == "origintime")
      Fmi::hash_combine(hash, getModelHashValueOrEmpty(theState));
    Fmi::hash_combine(hash, Fmi::hash_value(kind));
    // Properties::hash_value ignores the time zone, but it changes the text
    Fmi::hash_combine(hash, Fmi::hash_value(effectiveZone(theState)));
    Fmi::hash_combine(hash, Fmi::hash_value(hour_tz));
    if (kind == "now")
      Fmi::hash_combine(hash, Fmi::hash_value(now));
    Fmi::hash_combine(hash, Fmi::hash_value(x));
    Fmi::hash_combine(hash, Fmi::hash_value(y));
    Fmi::hash_combine(hash, Fmi::hash_value(day));
    Fmi::hash_combine(hash, Fmi::hash_value(hour));
    if (has_second)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(second_day));
      Fmi::hash_combine(hash, Fmi::hash_value(second_hour));
    }
    Fmi::hash_combine(hash, Fmi::hash_value(format));
    Fmi::hash_combine(hash, Fmi::hash_value(longitude));
    Fmi::hash_combine(hash, Fmi::hash_value(latitude));
    Fmi::hash_combine(hash, Fmi::hash_value(polar));
    // Set only with the new keys, other hashes stay the same
    if (tz_location)
      Fmi::hash_combine(hash, Fmi::hash_value(std::string("tz_location")));
    if (!polar_day.empty() || !polar_night.empty())
    {
      Fmi::hash_combine(hash, polar_day.hash_value(theState));
      Fmi::hash_combine(hash, polar_night.hash_value(theState));
      Fmi::hash_combine(hash,
                        Fmi::hash_value(language ? *language : theState.getConfig().defaultLanguage()));
    }
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Calculating hash_value for the layer failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
