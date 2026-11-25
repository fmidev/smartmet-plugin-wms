// The part of the chart observations which needs the observation engine, see
// ChartObservations.cpp for the pure part (unit tested without the engines)

#include "State.h"
#include "press/ChartObservations.h"
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>

#ifndef WITHOUT_OBSERVATION
#include <engines/observation/Engine.h>
#include <engines/observation/Settings.h>
#include <timeseries/ParameterTools.h>
#include <timeseries/TimeSeriesInclude.h>
#endif

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
#ifdef WITHOUT_OBSERVATION

ObservationDays readObservationDays(const State& /* theState */,
                                    const std::string& /* theStationType */,
                                    int /* theFmisid */,
                                    const std::string& /* theParameter */,
                                    const Fmi::DateTime& /* theStart */,
                                    const Fmi::DateTime& /* theEnd */)
{
  throw Fmi::Exception(BCP, "Chart layer: observations are not available in this build");
}

#else

ObservationDays readObservationDays(const State& theState,
                                    const std::string& theStationType,
                                    int theFmisid,
                                    const std::string& theParameter,
                                    const Fmi::DateTime& theStart,
                                    const Fmi::DateTime& theEnd)
{
  try
  {
    Engine::Observation::Settings settings;
    settings.starttime = theStart;
    settings.endtime = theEnd;
    settings.starttimeGiven = true;
    settings.stationtype = theStationType;
    settings.timezone = "UTC";
    settings.useCommonQueryMethod = true;
    settings.parameters.push_back(TS::makeParameter(theParameter));
    settings.taggedFMISIDs.emplace_back(Fmi::to_string(theFmisid), theFmisid);

    auto res = theState.getObsEngine().values(settings);
    ObservationDays days;
    if (res && res->size() == 1)
      days = observationDays(res->front());
    if (days.empty())
    {
      // Make the cause visible: an unknown parameter name of the station type (e.g.
      // MaximumTemperature instead of tmax for "daily") gives an empty series, not an error
      Fmi::Exception(BCP, "Chart observations: no values, check the parameter name of the station type")
          .addParameter("stationtype", theStationType)
          .addParameter("fmisid", Fmi::to_string(theFmisid))
          .addParameter("parameter", theParameter)
          .addParameter("starttime", Fmi::to_iso_string(theStart))
          .addParameter("endtime", Fmi::to_iso_string(theEnd))
          .printError();
    }
    return days;
  }
  catch (...)
  {
    // A database error must not fail the whole page: the chart is drawn without the values
    Fmi::Exception::Trace(BCP, "Reading chart observations failed, drawing an empty series")
        .addParameter("stationtype", theStationType)
        .addParameter("fmisid", Fmi::to_string(theFmisid))
        .addParameter("parameter", theParameter)
        .printError();
    return {};
  }
}

#endif

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
