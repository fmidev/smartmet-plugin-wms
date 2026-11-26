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
#include "Text.h"
#include "press/TableModel.h"
#include <macgyver/Astronomy.h>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/TimeZoneFactory.h>
#include <functional>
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
// No value only if the sun does not rise or set (polar day or night). An event that exists
// but falls on another local date (Oulu at midsummer: sunset 00:20 the next date) is returned
// with its own local date, the caller prints its time.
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

  // The polar flags of Fmi::Astronomy are set whenever the event is not on the local date, e.g.
  // at Oulu at midsummer, although the sun sets (at 00:20 the next date). So the event is taken as
  // real when it is within half a day of the solar noon of the date: the sunrise before and
  // the sunset after the noon. Otherwise the nearest event is days or months away (a true polar
  // day or night, or the sun just grazes the horizon) and there is no time.
  const auto event = rise ? st.sunrise.utc_time() : st.sunset.utc_time();
  const auto noon = st.noon.utc_time();
  if (event.is_not_a_date_time())
    return std::nullopt;
  const auto dt = rise ? noon - event : event - noon;
  if (dt < Fmi::Seconds(0) || dt > Fmi::Hours(12))
    return std::nullopt;

  // The result is in the time zone of the date, with its own local date
  return Fmi::LocalDateTime(event, theZone);
}

// The time zone of a location, the name given by theLookup(longitude, latitude) (the geonames
// time zone polygons). Throws if the lookup gives no name or an unknown zone.
inline Fmi::TimeZonePtr locationZone(
    const std::function<std::string(double, double)>& theLookup, double theLongitude, double theLatitude)
{
  const auto name = theLookup(theLongitude, theLatitude);
  if (name.empty())
    throw Fmi::Exception(BCP, "Timetext layer: no time zone found for the location")
        .addParameter("longitude", std::to_string(theLongitude))
        .addParameter("latitude", std::to_string(theLatitude));
  return Fmi::TimeZoneFactory::instance().time_zone_from_string(name);
}

// What the sun does on a date when it neither rises nor sets
enum class PolarState
{
  Day,   // the sun stays above the horizon
  Night  // the sun stays below the horizon
};

// Decided by the sun at the local (solar) noon of the date: the polar day and night flags of
// Fmi::Astronomy, which are the same elevation test as its sunrise and sunset (the apparent
// elevation of the noon against the horizon of the sunrise definition); in the remaining case, an
// event that falls on another local date, the elevation of the noon is above or below the horizon
// (-0.833 degrees). Works in both hemispheres: the elevation has no notion of north or south.
inline PolarState polarState(const Fmi::Date& theDate,
                             double theLongitude,
                             double theLatitude,
                             const Fmi::TimeZonePtr& theZone)
{
  const auto st = Fmi::Astronomy::solar_time(
      Fmi::LocalDateTime(theDate, Fmi::Hours(12), theZone), theLongitude, theLatitude);
  if (st.polar_night())
    return PolarState::Night;
  if (st.polar_day())
    return PolarState::Day;
  const auto pos = Fmi::Astronomy::solar_position(st.noon, theLongitude, theLatitude);
  return pos.dark() ? PolarState::Night : PolarState::Day;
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
  bool tz_location = false;  // tz "location": the zone of longitude/latitude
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
  Text polar_day{"polar_day"};      // sun above the horizon all day, empty: polar
  Text polar_night{"polar_night"};  // sun below the horizon all day, empty: polar

};  // class TimeTextLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
