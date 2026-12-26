#include "AggregationUtility.h"
#include <engines/observation/Engine.h>
#include <engines/observation/Settings.h>
#include <macgyver/Exception.h>
#include <spine/Parameter.h>
#include <timeseries/DataFunction.h>
#include <timeseries/LocationParameters.h>
#include <timeseries/ParameterFactory.h>
#include <timeseries/ParameterTools.h>
#include <timeseries/TimeSeriesAggregator.h>
#include <timeseries/TimeSeriesGenerator.h>
#include <timeseries/TimeSeriesGeneratorCache.h>
#include <timeseries/TimeSeriesGeneratorOptions.h>
#include <timeseries/TimeSeriesTypes.h>
#include <timeseries/TimeSeriesUtility.h>
#include <algorithm>
#include <cstddef>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace SmartMet::Engine::Querydata
{
struct ParameterOptions;
}  // namespace SmartMet::Engine::Querydata

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace AggregationUtility
{

namespace
{

TS::TimeSeriesGenerator::LocalTimeList get_tlist(const std::list<Fmi::DateTime>& qengine_times,
                                                 const Fmi::DateTime& valid_time,
                                                 unsigned int interval_behind,
                                                 unsigned int interval_ahead)
{
  try
  {
    auto interval_start = valid_time;
    auto interval_end = valid_time;
    if (interval_behind > 0)
      interval_start -= Fmi::Minutes(interval_behind);
    if (interval_ahead > 0)
      interval_end += Fmi::Minutes(interval_ahead);

    TS::TimeSeriesGenerator::LocalTimeList tlist;
    Fmi::TimeZonePtr utc_zone("Etc/UTC");

    // The valid time is always included if the data covers it, even if it is between the data times
    bool add_valid_time = (!qengine_times.empty() && valid_time >= qengine_times.front() &&
                           valid_time <= qengine_times.back());

    for (const auto& t : qengine_times)
    {
      if (t >= valid_time && add_valid_time)
      {
        tlist.emplace_back(valid_time, utc_zone);
        add_valid_time = false;
      }
      if (t != valid_time && t >= interval_start && t <= interval_end)
        tlist.emplace_back(t, utc_zone);
    }

    return tlist;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// OBS ENGINE

bool set_aggregation_period(Engine::Observation::Settings& settings,
                            const std::vector<TS::ParameterAndFunctions>& paramFuncs)
{
  try
  {
    if (paramFuncs.empty())
      return false;

    unsigned int aggregationIntervalBehind = 0;
    unsigned int aggregationIntervalAhead = 0;
    for (const auto& paramAndFunctions : paramFuncs)
    {
      const auto& funcs = paramAndFunctions.functions;
      if (funcs.innerFunction.exists())
      {
        aggregationIntervalBehind =
            std::max(aggregationIntervalBehind, funcs.innerFunction.getAggregationIntervalBehind());
        aggregationIntervalAhead =
            std::max(aggregationIntervalAhead, funcs.innerFunction.getAggregationIntervalAhead());
      }
    }

    if (aggregationIntervalBehind == 0 && aggregationIntervalAhead == 0)
      return false;

    if (aggregationIntervalBehind > 0)
      settings.starttime = settings.starttime - Fmi::Minutes(aggregationIntervalBehind);
    if (aggregationIntervalAhead > 0)
      settings.endtime = settings.endtime + Fmi::Minutes(aggregationIntervalAhead);
    // Read all observartions
    settings.wantedtime = std::optional<Fmi::DateTime>();
    settings.timestep = 0;

    return (aggregationIntervalBehind > 0 || aggregationIntervalAhead > 0);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool is_location_parameter(const std::string& paramname)
{
  try
  {
    return (paramname == "stationlon" || paramname == "stationlat" || paramname == "fmisid" ||
            TS::is_location_parameter(paramname));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void fill_missing_location_params(TS::TimeSeries& ts)
{
  try
  {
    TS::Value missing_value = TS::None();
    TS::Value actual_value = missing_value;
    bool missing_values_exists = false;
    for (const auto& item : ts)
    {
      if (item.value == missing_value)
        missing_values_exists = true;
      else
        actual_value = item.value;
      if (actual_value != missing_value && missing_values_exists)
        break;
    }
    if (actual_value != missing_value && missing_values_exists)
    {
      for (auto& item : ts)
        if (item.value == missing_value)
          item.value = actual_value;
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

TS::TimeSeriesVectorPtr prepare_data_for_aggregation(
    const std::vector<Spine::Parameter>& parameters,
    const TS::TimeSeriesVectorPtr& observation_result,
    std::map<std::string, unsigned int>& parameterResultIndexes)
{
  try
  {
    // The observation engine returns one result column per requested parameter, and the
    // caller of aggregate_data() reads the final result back by that same parameter
    // position (fmisid_index, and the stationlon/stationlat indices it recorded when
    // building the parameter list). Every column therefore has to stay at its own index,
    // an empty one included. Compacting the vector - skipping empty columns while a
    // separate counter did not advance - shifted every later column and handed the caller
    // a different parameter's data, and the source column was not range checked at all.
    // The columns are moved from the result, which the caller no longer needs
    auto& result = *observation_result;

    auto ret = std::make_shared<TS::TimeSeriesVector>(parameters.size(), TS::TimeSeries());

    for (std::size_t i = 0; i < parameters.size(); i++)
    {
      const auto& parameter = parameters[i];

      // The index is the parameter position whether or not there is data for it
      parameterResultIndexes.insert(std::make_pair(TS::get_parameter_id(parameter), i));

      if (i >= result.size() || result[i].empty())
        continue;

      auto& result_at_index = (*ret)[i];
      result_at_index = std::move(result[i]);

      // If time location parameter contains missing values in some timesteps,
      // replace them with existing values to keep aggregation working
      if (is_location_parameter(parameter.name()))
        fill_missing_location_params(result_at_index);
    }

    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

TS::TimeSeriesVectorPtr do_aggregation(
    const std::vector<TS::ParameterAndFunctions>& paramFuncs,
    const TS::TimeSeriesVectorPtr& observation_result,
    const std::map<std::string, unsigned int>& parameterResultIndexes)
{
  try
  {
    // An aggregated column replaces the raw one at the same index. Appending instead
    // reordered the columns whenever a parameter was missing from the index map or its
    // aggregation produced nothing, and with more parameter functions than result columns
    // it produced a longer vector than the caller had allocated. Columns nobody aggregates
    // pass through unchanged, so the result always has one column per input column. They
    // are moved from the input, which the caller no longer needs.
    auto aggregated_observation_result =
        std::make_shared<TS::TimeSeriesVector>(observation_result->size(), TS::TimeSeries());
    std::vector<bool> aggregated(observation_result->size(), false);

    // iterate parameters and do aggregation
    for (const auto& item : paramFuncs)
    {
      std::string paramname = item.parameter.name();
      std::string pname_plus_snumber = TS::get_parameter_id(item.parameter);
      if (parameterResultIndexes.find(pname_plus_snumber) != parameterResultIndexes.end())
        paramname = pname_plus_snumber;
      else if (parameterResultIndexes.find(paramname) == parameterResultIndexes.end())
        continue;

      unsigned int resultIndex = parameterResultIndexes.at(paramname);
      if (resultIndex >= observation_result->size())
        continue;

      TS::DataFunctions pfunc = item.functions;

      // Without an inner function the column is already in place as read
      if (!pfunc.innerFunction.exists())
        continue;

      const TS::TimeSeries& ts = (*observation_result)[resultIndex];
      auto tsptr = TS::Aggregator::aggregate(ts, pfunc, ts.getTimes());

      // An aggregation that produced nothing must not leave the raw values in place, or
      // they would be reported as if they had been aggregated
      (*aggregated_observation_result)[resultIndex] = std::move(*tsptr);
      aggregated[resultIndex] = true;
    }

    for (std::size_t i = 0; i < aggregated.size(); i++)
      if (!aggregated[i])
        (*aggregated_observation_result)[i] = std::move((*observation_result)[i]);

    return aggregated_observation_result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

TS::TimeSeriesGeneratorCache::TimeList get_tlist(const Fmi::DateTime& valid_time)
{
  try
  {
    // Only one timstep is valid for a map
    TS::TimeSeriesGeneratorOptions toptions;
    toptions.startTime = valid_time;
    toptions.endTime = valid_time;
    toptions.timeStep = 0;
    TS::TimeSeriesGeneratorCache tsc;
    return tsc.generate(toptions, Fmi::TimeZonePtr::utc);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

TS::TimeSeriesVectorPtr aggregate_data(const TS::TimeSeriesVectorPtr& raw_data,
                                       const Engine::Observation::Settings& settings,
                                       const Fmi::DateTime& valid_time,
                                       const std::vector<TS::ParameterAndFunctions>& paramFuncs,
                                       unsigned int fmisid_index)

{
  try
  {
    // Get tlist, it contains only one timestep
    auto tlist = get_tlist(valid_time);

    // Get timesries grouped by fmisd and make sure that all timesteps in tlist are in the result
    // set (some timesteps in some locations may contain None-value)
    TS::TimeSeriesByLocation result_by_location =
        TS::get_timeseries_by_fmisid(settings.stationtype, raw_data, tlist, fmisid_index);

    // Allocate data structure for aggregated data
    TS::TimeSeriesVectorPtr ret =
        std::make_shared<TS::TimeSeriesVector>(raw_data->size(), TS::TimeSeries());

    // Iterate locations and do aggregation location by location
    for (const auto& observation_result_location : result_by_location)
    {
      const auto& observation_result = observation_result_location.second;
      std::map<std::string, unsigned int> parameterResultIndexes;
      // Prepare data for aggregation
      TS::TimeSeriesVectorPtr prepared_data = prepare_data_for_aggregation(
          settings.parameters, observation_result, parameterResultIndexes);

      // Do aggregation
      TS::TimeSeriesVectorPtr aggregated_data =
          do_aggregation(paramFuncs, prepared_data, parameterResultIndexes);

      // Remove redundant timesteps, only one timstep is valid for a map
      auto final_data = TS::erase_redundant_timesteps(aggregated_data, *tlist);

      // Add aggregated data into ret data structure. Both vectors are one column per
      // requested parameter, so the indices match; the guard is for safety only, since
      // ret->at() would otherwise throw out_of_range and fail the whole layer.
      for (unsigned int i = 0; i < final_data->size() && i < ret->size(); i++)
      {
        auto& destination_ts = ret->at(i);
        const auto& source_ts = final_data->at(i);
        destination_ts.insert(destination_ts.end(), source_ts.begin(), source_ts.end());
      }
    }

    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace

TS::Value get_qengine_value(const Engine::Querydata::Q& q,
                            const Engine::Querydata::ParameterOptions& options,
                            const Fmi::LocalDateTime& valid_time,
                            const std::optional<TS::ParameterAndFunctions>& param_funcs)
{
  try
  {
    TS::Value result;

    bool must_aggregate = (param_funcs && param_funcs->functions.innerFunction.exists());

    if (!must_aggregate)
    {
      result = q->value(options, valid_time);
    }
    else
    {
      auto qengine_times = q->validTimes();
      auto interval_behind = param_funcs->functions.innerFunction.getAggregationIntervalBehind();
      auto interval_ahead = param_funcs->functions.innerFunction.getAggregationIntervalAhead();
      auto tlist =
          get_tlist(*qengine_times, valid_time.utc_time(), interval_behind, interval_ahead);
      // QEngine query
      auto raw_data = q->values(options, tlist);
      // Aggregate data
      tlist.clear();
      tlist.push_back(valid_time);
      auto aggregated_data = TS::Aggregator::aggregate(*raw_data, param_funcs->functions, tlist);
      // Remove redundant timesteps, only one timstep is valid for a map
      auto final_data = TS::erase_redundant_timesteps(aggregated_data, tlist);

      // Only one timestep remains
      if (!final_data->empty())
        result = final_data->front().value;
    }

    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

TS::TimeSeriesVectorPtr get_obsengine_values(
    Engine::Observation::Engine& obsengine,
    const Fmi::DateTime& valid_time,
    const std::vector<TS::ParameterAndFunctions>& paramFuncs,
    unsigned int fmisid_index,
    Engine::Observation::Settings& settings)

{
  try
  {
    // Set aggregation period
    bool do_aggregation = set_aggregation_period(settings, paramFuncs);

    auto result = obsengine.values(settings);

    // Do aggregation
    if (do_aggregation)
      result = aggregate_data(result, settings, valid_time, paramFuncs, fmisid_index);

    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace AggregationUtility
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
