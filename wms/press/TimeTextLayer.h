// ======================================================================
/*!
 * \brief Press time text layer
 *
 * Replaces qdpress #TimeText and #SunTime: a localised weekday or date text of the valid time,
 * the origin time or the wall clock time, or the sunrise or sunset time of a location.
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include "press/TableModel.h"
#include <macgyver/Astronomy.h>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/TimeZoneFactory.h>
#include <optional>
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
// Sunrise or sunset ("sunrise" or "sunset") of the given local date in the given time zone.
// No value if the sun does not rise or set on that date (polar day or night).
inline std::optional<Fmi::LocalDateTime> sunEvent(const std::string& theKind,
                                                  const Fmi::Date& theDate,
                                                  double theLongitude,
                                                  double theLatitude,
                                                  const Fmi::TimeZonePtr& theZone)
{
  const bool rise = (theKind == "sunrise");
  if (!rise && theKind != "sunset")
    throw Fmi::Exception(BCP, "Timetext layer: not a sun time kind").addParameter("kind", theKind);

  const auto st = Fmi::Astronomy::solar_time(
      Fmi::LocalDateTime(theDate, Fmi::Hours(12), theZone), theLongitude, theLatitude);
  if (st.polar_day() || st.polar_night())
    return std::nullopt;

  // The result is in the time zone of the date, whatever zone solar_time uses internally
  const Fmi::LocalDateTime t(rise ? st.sunrise.utc_time() : st.sunset.utc_time(), theZone);
  if (t.local_time().date() != theDate)
    return std::nullopt;
  return t;
}

// The UTC time of a "valid" text: hour theHour wall clock time in theHourZone on the date
// theDay days after the product day
inline Fmi::DateTime validTextTime(const Fmi::DateTime& theProductDay,
                                   int theDay,
                                   int theHour,
                                   const Fmi::TimeZonePtr& theHourZone)
{
  return localToUtc(theProductDay + Fmi::Hours(24 * theDay + theHour), theHourZone);
}

class TimeTextLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  // The name of the time zone of the text: the layer tz or press.tz
  std::string effectiveZone(const State& theState) const;

  std::string kind = "valid";  // valid, now, origintime, sunrise or sunset
  double x = 0;
  double y = 0;
  int day = 0;            // offset from the product day
  int hour = 12;          // hour of the day of the valid time
  std::string hour_tz;    // zone of the hour, empty = the zone of the text
  bool layer_tz = false;  // "tz" given in the layer itself, otherwise press.tz
  // A second time (kind valid): the tokens of the format with the flag 2 show it. Same zone of the
  // hour (hour_tz) as the first time.
  bool has_second = false;
  int second_day = 0;
  int second_hour = 12;
  std::string format = "%A %-d.%-m.";
  double longitude = 24.94;  // sun times
  double latitude = 60.17;
  Fmi::DateTime now;        // run time of the request (runtime or wall clock), set in init
  std::string polar = "-";  // text if the sun does not rise or set

};  // class TimeTextLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
