#include "press/Condition.h"
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/TimeZoneFactory.h>
#include <macgyver/Hash.h>
#include <algorithm>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// ----------------------------------------------------------------------
/*!
 * \brief Parse a data availability condition from JSON
 */
// ----------------------------------------------------------------------

DataCondition DataCondition::parse(const Json::Value& theJson)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Condition 'data' must be a JSON object");

    DataCondition ret;
    bool has_producer = false;
    bool has_parameter = false;
    bool has_day = false;
    bool has_hour = false;
    for (const auto& name : theJson.getMemberNames())
    {
      const auto& json = theJson[name];
      if (name == "producer")
      {
        if (!json.isString() || json.asString().empty())
          throw Fmi::Exception(BCP, "Condition data 'producer' must be a non-empty string");
        ret.producer = json.asString();
        has_producer = true;
      }
      else if (name == "parameter")
      {
        if (!json.isString() || json.asString().empty())
          throw Fmi::Exception(BCP, "Condition data 'parameter' must be a non-empty string");
        ret.parameter = json.asString();
        has_parameter = true;
      }
      else if (name == "day")
      {
        if (!json.isInt())
          throw Fmi::Exception(BCP, "Condition data 'day' must be an integer");
        ret.day = json.asInt();
        has_day = true;
      }
      else if (name == "hour")
      {
        if (!json.isInt() || json.asInt() < 0 || json.asInt() > 23)
          throw Fmi::Exception(BCP, "Condition data 'hour' must be an integer 0-23");
        ret.hour = json.asInt();
        has_hour = true;
      }
      else if (name == "hour_tz")
      {
        if (!json.isString() || json.asString().empty())
          throw Fmi::Exception(BCP, "Condition data 'hour_tz' must be a non-empty string");
        // throws if the zone is unknown
        Fmi::TimeZoneFactory::instance().time_zone_from_string(json.asString());
        ret.hour_tz = json.asString();
      }
      else if (name == "location")
      {
        if (!json.isObject() || json.size() != 2 || !json["longitude"].isNumeric() ||
            !json["latitude"].isNumeric())
          throw Fmi::Exception(
              BCP, "Condition data 'location' must have numeric 'longitude' and 'latitude'");
        ret.location = std::make_pair(json["longitude"].asDouble(), json["latitude"].asDouble());
      }
      else if (name == "require")
      {
        const auto value = (json.isString() ? json.asString() : std::string());
        if (value == "value")
          ret.require = DataRequire::Value;
        else if (value == "time")
          ret.require = DataRequire::Time;
        else
          throw Fmi::Exception(BCP, "Condition data 'require' must be 'value' or 'time'");
      }
      else
        throw Fmi::Exception(BCP, "Condition data does not have a setting named '" + name + "'");
    }
    // The time of the data needs no parameter
    if (!has_producer || (!has_parameter && ret.require != DataRequire::Time) || !has_day ||
        !has_hour)
      throw Fmi::Exception(
          BCP,
          "Condition data requires the settings 'producer', 'parameter' (not with require "
          "'time'), 'day' and 'hour'");
    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t DataCondition::hash_value() const
{
  auto hash = Fmi::hash_value(producer);
  Fmi::hash_combine(hash, Fmi::hash_value(parameter));
  Fmi::hash_combine(hash, Fmi::hash_value(day));
  Fmi::hash_combine(hash, Fmi::hash_value(hour));
  Fmi::hash_combine(hash, Fmi::hash_value(location.has_value()));
  if (location)
  {
    Fmi::hash_combine(hash, Fmi::hash_value(location->first));
    Fmi::hash_combine(hash, Fmi::hash_value(location->second));
  }
  if (require != DataRequire::Value)
    Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(require)));
  if (!hour_tz.empty())
    Fmi::hash_combine(hash, Fmi::hash_value(hour_tz));
  return hash;
}

// ----------------------------------------------------------------------
/*!
 * \brief Parse a condition from JSON
 */
// ----------------------------------------------------------------------

Condition Condition::parse(const Json::Value& theJson)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Condition must be a JSON object");

    Condition ret;
    for (const auto& name : theJson.getMemberNames())
    {
      const auto& json = theJson[name];
      if (name == "weekdays")
      {
        if (!json.isArray() || json.empty())
          throw Fmi::Exception(BCP, "Condition 'weekdays' must be a non-empty array");
        std::vector<int> days;
        for (const auto& d : json)
        {
          if (!d.isInt() || d.asInt() < 1 || d.asInt() > 7)
            throw Fmi::Exception(BCP, "Condition weekdays must be integers 1-7 (1=Monday)");
          days.push_back(d.asInt());
        }
        ret.weekdays = days;
      }
      else if (name == "dates")
      {
        if (!json.isArray() || json.empty())
          throw Fmi::Exception(BCP, "Condition 'dates' must be a non-empty array");
        for (const auto& r : json)
        {
          if (!r.isString())
            throw Fmi::Exception(BCP, "Condition dates must be ddmm-ddmm strings");
          ret.dates.push_back(parseDayRange(r.asString()));
        }
      }
      else if (name == "min_run_hour")
      {
        if (!json.isInt() || json.asInt() < 0 || json.asInt() > 23)
          throw Fmi::Exception(BCP, "Condition 'min_run_hour' must be an integer 0-23");
        ret.min_run_hour = json.asInt();
      }
      else if (name == "switch")
      {
        if (!json.isString() || json.asString().empty())
          throw Fmi::Exception(BCP, "Condition 'switch' must be a non-empty string");
        ret.switch_name = json.asString();
      }
      else if (name == "data")
        ret.data = DataCondition::parse(json);
      else if (name == "not")
      {
        if (!json.isBool())
          throw Fmi::Exception(BCP, "Condition 'not' must be a boolean");
        ret.negate = json.asBool();
      }
      else if (name == "on")
      {
        const auto value = (json.isString() ? json.asString() : std::string());
        if (value == "product")
          ret.on = ConditionDay::Product;
        else if (value == "run")
          ret.on = ConditionDay::Run;
        else
          throw Fmi::Exception(BCP, "Condition 'on' must be 'product' or 'run'");
      }
      else
        throw Fmi::Exception(BCP, "Condition does not have a setting named '" + name + "'");
    }
    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Evaluate the condition
 */
// ----------------------------------------------------------------------

bool Condition::holds(const ConditionContext& theContext) const
{
  try
  {
    bool ok = true;

    const auto& day = (on == ConditionDay::Run ? theContext.run_day : theContext.product_day);

    if (weekdays)
    {
      const auto wd = static_cast<int>(day.day_of_week().iso_encoding());
      ok = (std::find(weekdays->begin(), weekdays->end(), wd) != weekdays->end());
    }

    if (ok && !dates.empty())
      ok = inDayRanges(dates, day);

    if (ok && min_run_hour)
      ok = (theContext.run_hour >= *min_run_hour);

    if (ok && switch_name)
    {
      static const CustomerSettings empty;
      const auto* settings = (theContext.settings ? theContext.settings : &empty);
      ok = settings->switchOn(*switch_name, theContext.product_day, theContext.tz);
    }

    if (ok && data)
    {
      if (!theContext.data_available)
        throw Fmi::Exception(BCP, "Internal error: data condition was not evaluated");
      ok = *theContext.data_available;
    }

    return negate ? !ok : ok;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t Condition::hash_value() const
{
  auto hash = Fmi::hash_value(weekdays ? 1 : 0);
  if (weekdays)
    for (auto d : *weekdays)
      Fmi::hash_combine(hash, Fmi::hash_value(d));
  for (const auto& r : dates)
  {
    Fmi::hash_combine(hash, Fmi::hash_value(r.first));
    Fmi::hash_combine(hash, Fmi::hash_value(r.second));
  }
  Fmi::hash_combine(hash, Fmi::hash_value(min_run_hour));
  Fmi::hash_combine(hash, Fmi::hash_value(switch_name));
  if (data)
    Fmi::hash_combine(hash, data->hash_value());
  Fmi::hash_combine(hash, Fmi::hash_value(negate));
  if (on != ConditionDay::Product)
    Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(on)));
  return hash;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
