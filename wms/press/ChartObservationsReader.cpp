// The part of the chart observations which needs the observation engine, see
// ChartObservations.cpp for the pure part (unit tested without the engines)

#include "press/ChartObservations.h"
#include "State.h"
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
    if (!res || res->size() != 1)
      return {};
    return observationDays(res->front());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Reading chart observations failed!")
        .addParameter("stationtype", theStationType)
        .addParameter("fmisid", Fmi::to_string(theFmisid))
        .addParameter("parameter", theParameter);
  }
}

#endif

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
