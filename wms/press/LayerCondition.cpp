#include "press/LayerCondition.h"
#include "Config.h"
#include "Properties.h"
#include "State.h"
#include "press/Aggregation.h"
#include "press/ConverterCache.h"
#include "press/CustomerSettings.h"
#include "press/Settings.h"
#include "press/TableModel.h"
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/TimeZoneFactory.h>
#include <newbase/NFmiFastQueryInfo.h>
#include <timeseries/ParameterFactory.h>
#include <memory>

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
const Settings& pressSettings(const State& theState)
{
  static const Settings default_settings;
  const auto* settings = theState.pressSettings();
  return settings ? *settings : default_settings;
}

}  // namespace

const CustomerSettings& customerSettings(const State& theState)
{
  if (!theState.customerSettings())
  {
    const auto& settings = pressSettings(theState);
    if (settings.settings.empty())
      theState.customerSettings(std::make_shared<const CustomerSettings>());
    else
    {
      const auto root = customerRoot(theState.getConfig().rootDirectory(theState.useWms()),
                                     theState.getCustomer());
      const auto path = resolveCustomerPath(root, settings.settings);
      theState.customerSettings(
          std::make_shared<const CustomerSettings>(CustomerSettings::load(path)));
    }
  }
  return *theState.customerSettings();
}

bool dataAvailable(const State& theState,
                   const DataCondition& theCondition,
                   Fmi::Date theProductDay)
{
  try
  {
    const auto q = theState.getModel(theCondition.producer);
    if (!q)
      throw Fmi::Exception(BCP, "No querydata for the data condition producer");
    if (!q->firstLevel())
      throw Fmi::Exception(BCP, "Unable to set the first level in querydata");

    // A per request copy
    const auto info = q->info();
    // A time check (require time) without a parameter does not depend on the parameters of the data
    if (!theCondition.parameter.empty())
    {
      const auto param = static_cast<FmiParameterName>(
          TS::ParameterFactory::instance().parse(theCondition.parameter).number());
      if (!info->Param(param))
        throw Fmi::Exception(BCP, "Parameter not available in the data");
    }

    const auto zone =
        Fmi::TimeZoneFactory::instance().time_zone_from_string(pressSettings(theState).tz);
    // The hour is a wall clock hour in hour_tz, by default in press.tz
    const auto hour_zone = theCondition.hour_tz.empty()
                               ? zone
                               : Fmi::TimeZoneFactory::instance().time_zone_from_string(
                                     theCondition.hour_tz);
    const auto time = localToUtc(
        Fmi::DateTime(theProductDay) + Fmi::Hours(24 * theCondition.day + theCondition.hour),
        hour_zone);

    std::optional<NFmiPoint> lonlat;
    if (theCondition.location)
      lonlat = NFmiPoint(theCondition.location->first, theCondition.location->second);
    return dataAtTime(*info, time, lonlat, theCondition.require);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Evaluating the press data condition failed!")
        .addParameter("producer", theCondition.producer)
        .addParameter("parameter", theCondition.parameter);
  }
}

std::optional<Condition> parseCondition(const Json::Value& theJson, const Config& theConfig)
{
  try
  {
    if (theJson.isNull())
      return {};
    if (!theConfig.pressEnabled())
      throw Fmi::Exception(BCP, "Layer and view 'condition' requires press.enabled");
    return Condition::parse(theJson);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

ConditionContext conditionContext(const Condition& theCondition,
                                  const Properties& theProperties,
                                  const State& theState)
{
  try
  {
    const auto& settings = pressSettings(theState);
    const auto run_time = theState.runTime();
    // The dayshift is already in the valid time of the product (Plugin.cpp)
    const auto valid_time =
        (theProperties.hasValidTime() ? theProperties.getValidTime()
                                      : shiftDays(run_time, theState.dayShift(), settings.tz));
    const auto zone = Fmi::TimeZoneFactory::instance().time_zone_from_string(settings.tz);

    ConditionContext ctx;
    ctx.product_day = productDay(valid_time, settings);
    const auto run_local = Fmi::LocalDateTime(run_time, zone).local_time();
    ctx.run_day = run_local.date();
    ctx.run_hour = run_local.time_of_day().hours();
    ctx.tz = settings.tz;
    if (theCondition.switch_name)
      ctx.settings = &customerSettings(theState);
    if (theCondition.data)
      ctx.data_available = dataAvailable(theState, *theCondition.data, ctx.product_day);
    return ctx;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool conditionHolds(const std::optional<Condition>& theCondition,
                    const Properties& theProperties,
                    const State& theState)
{
  try
  {
    if (!theCondition)
      return true;
    return theCondition->holds(conditionContext(*theCondition, theProperties, theState));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Evaluating the press condition failed!");
  }
}

std::size_t conditionHash(const std::optional<Condition>& theCondition,
                          const Properties& theProperties,
                          const State& theState)
{
  try
  {
    if (!theCondition)
      return 0;
    const auto ctx = conditionContext(*theCondition, theProperties, theState);
    auto hash = theCondition->hash_value();
    if (theCondition->usesDay())
      Fmi::hash_combine(hash, Fmi::hash_value(ctx.product_day.to_iso_string()));
    if (theCondition->usesRunDay())
      Fmi::hash_combine(hash, Fmi::hash_value(ctx.run_day.to_iso_string()));
    if (theCondition->min_run_hour)
      Fmi::hash_combine(hash, Fmi::hash_value(ctx.run_hour));
    if (theCondition->switch_name)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(ctx.tz));
      Fmi::hash_combine(hash, ctx.settings->hash_value());
    }
    if (theCondition->data)
    {
      Fmi::hash_combine(hash, theState.getModelHashValue(theCondition->data->producer));
      Fmi::hash_combine(hash, Fmi::hash_value(*ctx.data_available));
    }
    Fmi::hash_combine(hash, Fmi::hash_value(theCondition->holds(ctx)));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
