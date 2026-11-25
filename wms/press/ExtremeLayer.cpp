#include "press/ExtremeLayer.h"
#include <unicode/unistr.h>
#include "Config.h"
#include "JsonTools.h"
#include "State.h"
#include "press/ExtremeText.h"
#include "press/Settings.h"
#include "press/TableJson.h"
#include <ctpp2/CDT.hpp>
#include <engines/geonames/Engine.h>
#include <macgyver/CharsetTools.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeZoneFactory.h>
#include <newbase/NFmiFastQueryInfo.h>
#include <newbase/NFmiLocation.h>
#include <newbase/NFmiMetTime.h>
#include <timeseries/ParameterFactory.h>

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
const char* layer_name = "Extreme layer";

FmiParameterName parseParameter(const std::string& theName)
{
  return static_cast<FmiParameterName>(TS::ParameterFactory::instance().parse(theName).number());
}

std::string removeString(Json::Value& theJson, const char* theName, const std::string& theDefault)
{
  auto json = JsonTools::remove(theJson, theName);
  if (json.isNull())
    return theDefault;
  if (!json.isString())
    throw Fmi::Exception(BCP, std::string("Extreme layer: '") + theName + "' must be a string");
  return json.asString();
}

double removeDouble(Json::Value& theJson, const char* theName)
{
  auto json = JsonTools::remove(theJson, theName);
  if (json.isNull())
    return 0;
  if (!json.isNumeric())
    throw Fmi::Exception(BCP, std::string("Extreme layer: '") + theName + "' must be a number");
  return json.asDouble();
}

// Station names in querydata are usually ISO-8859-1
std::string toUtf8(const std::string& theName)
{
  return Fmi::is_utf8(theName) ? theName : Fmi::latin1_to_utf8(theName);
}

// A candidate of the extreme: a station of point data (index set) or a location
struct Candidate
{
  TableLocation location;
  std::optional<unsigned long> index;
};

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void ExtremeLayer::init(Json::Value& theJson,
                        const State& theState,
                        const Config& theConfig,
                        const Properties& theProperties)
{
  try
  {
    requireEnabled(theConfig, "extreme");

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Extreme-layer JSON is not a JSON object");

    Layer::init(theJson, theState, theConfig, theProperties);

    type = "extreme";

    if (paraminfo.parameter.empty())
      throw Fmi::Exception(BCP, "Extreme layer: 'parameter' is required");
    param = parseParameter(paraminfo.parameter);

    const auto fn = removeString(theJson, "function", "");
    if (fn == "max")
      function = Modifier::Max;
    else if (fn == "min")
      function = Modifier::Min;
    else
      throw Fmi::Exception(BCP, "Extreme layer: 'function' must be 'max' or 'min'")
          .addParameter("function", fn);

    at = TableJson::parseAt(JsonTools::remove(theJson, "at"), layer_name);

    auto json = JsonTools::remove(theJson, "locations");
    if (!json.isNull())
    {
      if (!json.isArray() || json.empty())
        throw Fmi::Exception(BCP, "Extreme layer: 'locations' must be a non-empty array");
      for (const auto& j : json)
        locations.push_back(TableJson::parseLocation(j));
    }

    if (at.localtime == LocalTimeMode::Station)
    {
      if (locations.empty())
        throw Fmi::Exception(BCP, "Extreme layer: localtime 'station' needs locations");
      // Station local time needs a time zone for every location, look up the missing ones
      for (auto& loc : locations)
        if (!loc.tz)
          loc.tz = theState.getGeoEngine().getTimeZoneName(loc.longitude, loc.latitude);
    }

    json = JsonTools::remove(theJson, "aggregate");
    if (!json.isNull())
      aggregate = TableJson::parseAggregate(json);

    json = JsonTools::remove(theJson, "companions");
    if (!json.isNull())
    {
      if (!json.isObject())
        throw Fmi::Exception(BCP, "Extreme layer: 'companions' must be a JSON object");
      for (const auto& name : json.getMemberNames())
      {
        if (!validPlaceholderName(name) || name == "value" || name == "place" || name == "time")
          throw Fmi::Exception(BCP, "Extreme layer: invalid companion name '" + name + "'");
        const auto& j = json[name];
        TableJson::checkKeys(j, {"parameter", "format"}, "companions." + name);
        Companion c;
        c.parameter = TableJson::getString(j, "parameter");
        if (c.parameter.empty())
          throw Fmi::Exception(BCP, "Extreme layer: companion '" + name + "' needs a parameter");
        c.param = parseParameter(c.parameter);
        c.format_json = j["format"];
        c.format.init(c.format_json, nullptr);
        companions[name] = c;
      }
    }

    text = removeString(theJson, "text", text);
    std::set<std::string> companion_names;
    for (const auto& name_companion : companions)
      companion_names.insert(name_companion.first);
    checkExtremeTemplate(text, companion_names);

    css_class = removeString(theJson, "class", "");
    classes = TableJson::parseClasses(JsonTools::remove(theJson, "classes"), layer_name);
    json = JsonTools::remove(theJson, "parts");
    if (!json.isNull())
    {
      if (!json.isBool())
        throw Fmi::Exception(BCP, "Extreme layer: 'parts' must be a boolean");
      parts = json.asBool();
    }

    format_json = JsonTools::remove(theJson, "format");
    format.init(format_json, nullptr);

    time_format = removeString(theJson, "time_format", time_format);

    json = JsonTools::remove(theJson, "names");
    if (!json.isNull())
    {
      if (!json.isObject())
        throw Fmi::Exception(BCP, "Extreme layer: 'names' must be a JSON object");
      for (const auto& name : json.getMemberNames())
      {
        const auto& j = json[name];
        if (!j.isObject())
          throw Fmi::Exception(BCP, "Extreme layer: 'names' entries must be JSON objects")
              .addParameter("name", name);
        for (const auto& lang : j.getMemberNames())
          names[name][lang] = TableJson::getString(j, lang.c_str());
      }
    }

    json = JsonTools::remove(theJson, "place");
    if (!json.isNull())
    {
      TableJson::checkKeys(json, {"max_length", "capitalize", "fill", "none"}, "place");
      if (json.isMember("max_length"))
      {
        if (!json["max_length"].isInt() || json["max_length"].asInt() < 1)
          throw Fmi::Exception(BCP, "Extreme layer: place.max_length must be a positive integer");
        place.max_length = json["max_length"].asInt();
      }
      if (json.isMember("capitalize"))
      {
        if (!json["capitalize"].isBool())
          throw Fmi::Exception(BCP, "Extreme layer: place.capitalize must be a boolean");
        place.capitalize = json["capitalize"].asBool();
      }
      if (json.isMember("fill"))
      {
        if (!json["fill"].isString() || json["fill"].asString().empty() ||
            icu::UnicodeString::fromUTF8(json["fill"].asString()).countChar32() != 1)
          throw Fmi::Exception(BCP, "Extreme layer: place.fill must be one character");
        if (place.max_length == 0)
          throw Fmi::Exception(BCP, "Extreme layer: place.fill needs place.max_length");
        place.fill = json["fill"].asString();
      }
      if (json.isMember("none"))
      {
        if (!json["none"].isString())
          throw Fmi::Exception(BCP, "Extreme layer: place.none must be a string");
        place.none = json["none"].asString();
      }
    }

    missing = removeString(theJson, "missing", missing);
    x = removeDouble(theJson, "x");
    y = removeDouble(theJson, "y");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The display name of a station in the data
 */
// ----------------------------------------------------------------------

std::string ExtremeLayer::stationName(const std::string& theDataName,
                                      const std::string& theLanguage,
                                      const std::string& theDefaultLanguage) const
{
  const auto it = names.find(theDataName);
  if (it == names.end())
    return theDataName;
  for (const auto& lang : languageCandidates(theLanguage, theDefaultLanguage))
  {
    const auto jt = it->second.find(lang);
    if (jt != it->second.end())
      return jt->second;
  }
  return theDataName;
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void ExtremeLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    static const Settings default_settings;
    const auto* page = theState.pressSettings();
    if (!page)
      page = &default_settings;

    auto q = getModel(theState);
    if (!q)
      throw Fmi::Exception(BCP, "Extreme layer: no querydata for the producer")
          .addParameter("producer", paraminfo.producer ? *paraminfo.producer : "");

    const auto ctx = makeCellContext(*this, theState, q, layer_name, at.localtime, locations, {});

    if (!q->firstLevel())
      throw Fmi::Exception(BCP, "Extreme layer: unable to set the first level in querydata");
    auto info = q->info();

    if (!info->Param(param))
      throw Fmi::Exception(BCP, "Extreme layer: parameter not available in the data")
          .addParameter("parameter", paraminfo.parameter);
    for (const auto& name_companion : companions)
      if (!info->Param(name_companion.second.param))
        throw Fmi::Exception(BCP, "Extreme layer: companion parameter not available in the data")
            .addParameter("parameter", name_companion.second.parameter);

    if (info->IsGrid() && locations.empty())
      throw Fmi::Exception(BCP, "Extreme layer: extreme over grid data needs locations");

    // The candidates: all stations of point data or the locations
    std::vector<Candidate> candidates;
    if (locations.empty())
    {
      for (info->ResetLocation(); info->NextLocation();)
      {
        Candidate c;
        c.location.name = toUtf8(info->Location()->GetName().CharPtr());
        const auto lonlat = info->LatLon();
        c.location.longitude = lonlat.X();
        c.location.latitude = lonlat.Y();
        c.index = info->LocationIndex();
        candidates.push_back(c);
      }
    }
    else
    {
      for (const auto& loc : locations)
        candidates.push_back(Candidate{loc, std::nullopt});
    }

    // The value of every candidate at its time or over its window
    info->Param(param);
    const Modifier m = aggregate ? aggregate->function : Modifier::None;
    const ParamRules rules = aggregate ? aggregate->rules : ParamRules{};
    std::vector<float> values;
    std::vector<AggregateResult> results;
    std::vector<Fmi::DateTime> times;
    for (const auto& c : candidates)
    {
      const auto t =
          cellTime(ctx.product_day, at.day, at.hour, c.location, ctx.localtime, ctx.product_tz);
      const auto range = aggregate ? cellWindow(*aggregate, c.location, t, ctx) : TimeRange{t, t};
      AggregateResult r{kFloatMissing, std::nullopt};
      if (c.index)
      {
        info->LocationIndex(*c.index);
        r = aggregateStationTime(*info, m, range, t, rules);
      }
      else
      {
        const NFmiPoint lonlat(c.location.longitude, c.location.latitude);
        r = aggregateTime(*info, lonlat, m, range, t, rules);
      }
      values.push_back(r.value);
      results.push_back(r);
      times.push_back(t);
    }

    // The extreme, its place and the companions at the same place and time
    ExtremeResult result{kFloatMissing, std::nullopt, std::nullopt, {}};
    const auto best = pickExtreme(values, function);
    std::optional<std::string> zone_name;
    if (best)
    {
      const auto& c = candidates[*best];
      result.value = values[*best];
      result.time = results[*best].extreme_time;
      zone_name = c.location.tz;

      // As qdpress AreaMaximum: no place for a precipitation extreme that is not positive
      if (extremeHasPlace(param, result.value))
      {
        result.place = (c.index ? stationName(c.location.name, ctx.language, ctx.default_language)
                                : c.location.displayName(ctx.language));

        const auto t = result.time ? *result.time : times[*best];
        for (const auto& name_companion : companions)
        {
          info->Param(name_companion.second.param);
          float value = kFloatMissing;
          if (c.index)
          {
            info->LocationIndex(*c.index);
            if (info->Time(NFmiMetTime(t)))
              value = info->FloatValue();
          }
          else
          {
            const NFmiPoint lonlat(c.location.longitude, c.location.latitude);
            value = aggregateTime(*info, lonlat, Modifier::None, TimeRange{t, t}, t, {}).value;
          }
          result.companions[name_companion.first] = value;
        }
      }
    }

    ExtremeTextFormat tf;
    tf.value.init(format_json, page, ctx.language);
    for (const auto& name_companion : companions)
      tf.companions[name_companion.first].init(name_companion.second.format_json, page, ctx.language);
    tf.time_format = time_format;
    tf.language = ctx.language;
    tf.names = ctx.names;
    tf.missing = missing;
    tf.place = place;
    if (ctx.localtime == LocalTimeMode::Station && zone_name)
      tf.zone = Fmi::TimeZoneFactory::instance().time_zone_from_string(*zone_name);
    else if (ctx.localtime != LocalTimeMode::Utc)
      tf.zone = ctx.product_zone;

    const auto rendered = renderExtremeParts(text, result, tf);

    // The value class of the extreme, evaluated with the sign as printed
    const auto value_class = extremeValueClass(classes, result.value, tf.value);

    std::string content;
    for (const auto& part : rendered)
    {
      if (!parts || part.name.empty())
      {
        content += Fmi::safexmlescape(part.text);
        continue;
      }
      auto cls = "extreme-" + part.name;
      if (part.name == "value")
        cls = joinClasses(cls, value_class);
      content += "<tspan class=\"" + Fmi::safexmlescape(cls) + "\">" +
                 Fmi::safexmlescape(part.text) + "</tspan>";
    }

    addCss(theGlobals, theState);

    // The qid is the default id
    Attributes attrs = attributes;
    {
      // With parts only the value tspan carries the value class
      const auto cls = joinClasses(joinClasses(attrs.value("class"), css_class),
                                   parts ? std::optional<std::string>() : value_class);
      if (!cls.empty())
        attrs.add("class", cls);
    }
    if (!qid.empty() && attrs.value("id").empty())
      attrs.add("id", qid);

    CTPP::CDT text_cdt(CTPP::CDT::HASH_VAL);
    text_cdt["start"] = "<text";
    text_cdt["end"] = "</text>";
    text_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
    theState.addAttributes(theGlobals, text_cdt, attrs);
    text_cdt["attributes"]["x"] = coord(x);
    text_cdt["attributes"]["y"] = coord(y);
    text_cdt["cdata"] = content;
    theLayersCdt.PushBack(text_cdt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo
 */
// ----------------------------------------------------------------------

void ExtremeLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t ExtremeLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
    Fmi::hash_combine(hash, getModelHashValueOrEmpty(theState));

    Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(param)));
    Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(function)));
    for (const auto& loc : locations)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(loc.name));
      for (const auto& name_value : loc.display)
      {
        Fmi::hash_combine(hash, Fmi::hash_value(name_value.first));
        Fmi::hash_combine(hash, Fmi::hash_value(name_value.second));
      }
      Fmi::hash_combine(hash, Fmi::hash_value(loc.longitude));
      Fmi::hash_combine(hash, Fmi::hash_value(loc.latitude));
      Fmi::hash_combine(hash, Fmi::hash_value(loc.tz));
    }
    Fmi::hash_combine(hash, Fmi::hash_value(at.day));
    Fmi::hash_combine(hash, Fmi::hash_value(at.hour));
    Fmi::hash_combine(hash, Fmi::hash_value(at.localtime ? static_cast<int>(*at.localtime) : -1));
    Fmi::hash_combine(hash, Fmi::hash_value(aggregate.has_value()));
    if (aggregate)
      Fmi::hash_combine(hash, aggregate->hash_value());
    for (const auto& name_companion : companions)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(name_companion.first));
      Fmi::hash_combine(hash, Fmi::hash_value(name_companion.second.parameter));
      Fmi::hash_combine(hash, name_companion.second.format.hash_value());
    }
    Fmi::hash_combine(hash, Fmi::hash_value(text));
    Fmi::hash_combine(hash, Fmi::hash_value(css_class));
    for (const auto& rule : classes)
      Fmi::hash_combine(hash, rule.hash_value());
    Fmi::hash_combine(hash, Fmi::hash_value(parts));
    Fmi::hash_combine(hash, format.hash_value());
    Fmi::hash_combine(hash, Fmi::hash_value(time_format));
    for (const auto& name_languages : names)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(name_languages.first));
      for (const auto& lang_text : name_languages.second)
      {
        Fmi::hash_combine(hash, Fmi::hash_value(lang_text.first));
        Fmi::hash_combine(hash, Fmi::hash_value(lang_text.second));
      }
    }
    // Set only with the key place, other hashes stay the same
    if (!place.Default())
    {
      Fmi::hash_combine(hash, Fmi::hash_value(place.max_length));
      Fmi::hash_combine(hash, Fmi::hash_value(place.capitalize));
      Fmi::hash_combine(hash, Fmi::hash_value(place.fill));
      Fmi::hash_combine(hash, Fmi::hash_value(place.none));
    }
    Fmi::hash_combine(hash, Fmi::hash_value(missing));
    Fmi::hash_combine(hash, Fmi::hash_value(x));
    Fmi::hash_combine(hash, Fmi::hash_value(y));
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
