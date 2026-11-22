#include "press/Condition.h"
#include <json/value.h>
#include <macgyver/Exception.h>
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
      else if (name == "not")
      {
        if (!json.isBool())
          throw Fmi::Exception(BCP, "Condition 'not' must be a boolean");
        ret.negate = json.asBool();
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

    if (weekdays)
    {
      const auto wd = static_cast<int>(theContext.product_day.day_of_week().iso_encoding());
      ok = (std::find(weekdays->begin(), weekdays->end(), wd) != weekdays->end());
    }

    if (ok && !dates.empty())
      ok = inDayRanges(dates, theContext.product_day);

    if (ok && min_run_hour)
      ok = (theContext.run_hour >= *min_run_hour);

    if (ok && switch_name)
    {
      static const CustomerSettings empty;
      const auto* settings = (theContext.settings ? theContext.settings : &empty);
      ok = settings->switchOn(*switch_name, theContext.product_day, theContext.tz);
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
  Fmi::hash_combine(hash, Fmi::hash_value(negate));
  return hash;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
