// ======================================================================
/*!
 * \brief Observation series of the press chart layer
 *
 * The daily and monthly observations of one station (station types such as
 * opendata_daily and daily) as values per UTC date, for the chart layer
 * which draws the fractile and precipitation graphs of the press production.
 */
// ======================================================================

#pragma once

#include <macgyver/DateTime.h>
#include <timeseries/TimeSeries.h>
#include <map>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class State;

namespace Press
{
// One value per UTC date
using ObservationDays = std::map<Fmi::Date, double>;

// The values of a time series by the UTC date of their time stamp. Non-numeric and missing values
// are skipped. If a date has several values the first wins.
ObservationDays observationDays(const SmartMet::TimeSeries::TimeSeries& theValues);

// The values of an observation parameter of a station in [theStart, theEnd] by the UTC date of
// the time stamp. No result is an empty map. Throws if observations are not available.
ObservationDays readObservationDays(const State& theState,
                                    const std::string& theStationType,
                                    int theFmisid,
                                    const std::string& theParameter,
                                    const Fmi::DateTime& theStart,
                                    const Fmi::DateTime& theEnd);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
