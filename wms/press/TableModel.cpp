#include "press/TableModel.h"
#include "press/TimeFormat.h"
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/TimeZoneFactory.h>
#include <newbase/NFmiLocation.h>
#include <newbase/NFmiMetTime.h>
#include <cmath>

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
std::string twoDecimals(double theValue)
{
  auto s = fmt::format("{:.2f}", theValue);
  while (s.back() == '0')
    s.pop_back();
  if (s.back() == '.')
    s.pop_back();
  if (s == "-0")
    s = "0";
  return s;
}
}  // namespace

std::string symbolTransform(double theX,
                            double theY,
                            double theScale,
                            const std::optional<float>& theAngle)
{
  auto transform = "translate(" + twoDecimals(theX) + "," + twoDecimals(theY) + ")";
  if (theAngle)
    transform += fmt::format(" rotate({})", *theAngle == 0 ? 0.0f : *theAngle);
  if (theScale != 1.0)
    transform += " scale(" + twoDecimals(theScale) + ")";
  return transform;
}

const std::string& TableLocation::displayName(const std::string& theLanguage) const
{
  for (const auto& lang : languageCandidates(theLanguage, theLanguage))
  {
    auto it = display.find(lang);
    if (it != display.end())
      return it->second;
  }
  return name;
}

std::size_t TableGeometry::row(std::size_t theLocation, std::size_t theTime) const
{
  return transpose ? theTime : theLocation;
}

std::size_t TableGeometry::column(std::size_t theLocation, std::size_t theTime) const
{
  return transpose ? theLocation : theTime;
}

CellRect TableGeometry::cell(std::size_t theLocation, std::size_t theTime) const
{
  const auto r = row(theLocation, theTime);
  const auto c = column(theLocation, theTime);
  return {x + header_column_width + static_cast<double>(c) * column_width,
          y + header_row_height + static_cast<double>(r) * row_height,
          column_width,
          row_height};
}

CellRect TableGeometry::rowHeader(std::size_t theIndex) const
{
  return {x,
          y + header_row_height + static_cast<double>(theIndex) * row_height,
          header_column_width,
          row_height};
}

CellRect TableGeometry::columnHeader(std::size_t theIndex) const
{
  return {x + header_column_width + static_cast<double>(theIndex) * column_width,
          y,
          column_width,
          header_row_height};
}

double TableGeometry::width(std::size_t theColumns) const
{
  return header_column_width + static_cast<double>(theColumns) * column_width;
}

double TableGeometry::height(std::size_t theRows) const
{
  return header_row_height + static_cast<double>(theRows) * row_height;
}

std::size_t TableGeometry::hash_value() const
{
  auto hash = Fmi::hash_value(x);
  Fmi::hash_combine(hash, Fmi::hash_value(y));
  Fmi::hash_combine(hash, Fmi::hash_value(row_height));
  Fmi::hash_combine(hash, Fmi::hash_value(column_width));
  Fmi::hash_combine(hash, Fmi::hash_value(header_column_width));
  Fmi::hash_combine(hash, Fmi::hash_value(header_row_height));
  Fmi::hash_combine(hash, Fmi::hash_value(transpose));
  return hash;
}

bool isStriped(std::size_t theRow, int theEvery, int theOffset)
{
  if (theEvery <= 0)
    return false;
  const auto row = static_cast<long>(theRow);
  if (row < theOffset)
    return false;
  return (row - theOffset) % theEvery == 0;
}

bool isActive(const std::vector<int>& theIndexes, std::size_t theIndex)
{
  if (theIndexes.empty())
    return true;
  for (auto i : theIndexes)
    if (static_cast<std::size_t>(i) == theIndex)
      return true;
  return false;
}

std::size_t ClassRule::hash_value() const
{
  auto hash = Fmi::hash_value(lolimit);
  Fmi::hash_combine(hash, Fmi::hash_value(hilimit));
  Fmi::hash_combine(hash, Fmi::hash_value(negative));
  Fmi::hash_combine(hash, Fmi::hash_value(css_class));
  return hash;
}

std::optional<std::string> cellClass(const std::vector<ClassRule>& theRules,
                                     double theValue,
                                     bool thePrintsNegative)
{
  for (const auto& rule : theRules)
  {
    if (rule.lolimit && theValue < *rule.lolimit)
      continue;
    if (rule.hilimit && theValue >= *rule.hilimit)
      continue;
    if (rule.negative && *rule.negative != thePrintsNegative)
      continue;
    return rule.css_class;
  }
  return {};
}

std::string joinClasses(const std::string& theBase, const std::optional<std::string>& theClass)
{
  if (!theClass || theClass->empty())
    return theBase;
  if (theBase.empty())
    return *theClass;
  return theBase + " " + *theClass;
}

std::size_t TextRule::hash_value() const
{
  auto hash = Fmi::hash_value(value);
  Fmi::hash_combine(hash, Fmi::hash_value(lolimit));
  Fmi::hash_combine(hash, Fmi::hash_value(hilimit));
  for (const auto& lang_text : text)
  {
    Fmi::hash_combine(hash, Fmi::hash_value(lang_text.first));
    Fmi::hash_combine(hash, Fmi::hash_value(lang_text.second));
  }
  Fmi::hash_combine(hash, Fmi::hash_value(css_class));
  return hash;
}

namespace
{
double normalise(double theValue, double theCircular)
{
  auto v = std::fmod(theValue, theCircular);
  if (v < 0)
    v += theCircular;
  // fmod of a tiny negative value may round up to the period itself
  if (v >= theCircular)
    v = 0;
  return v;
}
}  // namespace

std::optional<std::size_t> matchText(double theValue,
                                     const std::vector<TextRule>& theRules,
                                     std::optional<double> theCircular)
{
  const bool circular = theCircular && *theCircular > 0;
  const double v = circular ? normalise(theValue, *theCircular) : theValue;

  for (std::size_t i = 0; i < theRules.size(); i++)
  {
    const auto& rule = theRules[i];
    if (rule.value)
    {
      const double want = circular ? normalise(*rule.value, *theCircular) : *rule.value;
      if (v == want)
        return i;
      continue;
    }
    if (circular && rule.lolimit && rule.hilimit && *rule.lolimit > *rule.hilimit)
    {
      if (v >= *rule.lolimit || v < *rule.hilimit)
        return i;
      continue;
    }
    if (rule.lolimit && v < *rule.lolimit)
      continue;
    if (rule.hilimit && v >= *rule.hilimit)
      continue;
    return i;
  }
  return {};
}

const std::string& ruleText(const TextRule& theRule,
                            const std::string& theLanguage,
                            const std::string& theDefaultLanguage)
{
  for (const auto& lang : languageCandidates(theLanguage, theDefaultLanguage))
  {
    auto it = theRule.text.find(lang);
    if (it != theRule.text.end())
      return it->second;
  }
  auto it = theRule.text.find("default");
  if (it != theRule.text.end())
    return it->second;
  throw Fmi::Exception(BCP, "Table layer: no text for the language")
      .addParameter("language", theLanguage);
}

namespace
{
Fmi::TimeZonePtr zone(const std::string& theName)
{
  return Fmi::TimeZoneFactory::instance().time_zone_from_string(theName);
}
}  // namespace

Fmi::DateTime localToUtc(const Fmi::DateTime& theLocal, const Fmi::TimeZonePtr& theZone)
{
  auto t = Fmi::LocalDateTime(theLocal.date(), theLocal.time_of_day(), theZone).utc_time();
  if (!t.is_not_a_date_time())
    return t;
  const auto later = theLocal + Fmi::Hours(1);
  t = Fmi::LocalDateTime(later.date(), later.time_of_day(), theZone).utc_time();
  if (t.is_not_a_date_time())
    throw Fmi::Exception(BCP, "Table layer: local time does not exist")
        .addParameter("time", Fmi::date_time::to_iso_string(theLocal));
  return t;
}

namespace
{
Fmi::DateTime withYear(const Fmi::DateTime& theTime, int theYear)
{
  const auto date = theTime.date();
  const int month = date.month();
  int day = date.day();
  const bool leap = (theYear % 4 == 0 && theYear % 100 != 0) || theYear % 400 == 0;
  if (month == 2 && day == 29 && !leap)
    day = 28;
  return {Fmi::Date(theYear, month, day), theTime.time_of_day()};
}
}  // namespace

Fmi::DateTime cellTime(const Fmi::DateTime& theProductDay,
                       int theDay,
                       int theHour,
                       const TableLocation& theLocation,
                       LocalTimeMode theMode,
                       const std::string& theProductTz)
{
  try
  {
    const auto date = theProductDay.date() + theDay;
    const Fmi::DateTime local(date, Fmi::Hours(theHour));

    switch (theMode)
    {
      case LocalTimeMode::Utc:
        return local;
      case LocalTimeMode::Product:
        return localToUtc(local, zone(theProductTz));
      case LocalTimeMode::Station:
        if (!theLocation.tz)
          throw Fmi::Exception(BCP, "Table layer: location has no time zone")
              .addParameter("location", theLocation.name);
        return localToUtc(local, zone(*theLocation.tz));
      case LocalTimeMode::Legacy:
        // As in qdpress the DST flag is the same for the whole product
        return local -
               Fmi::Hours(legacyUtcOffsetHours(theLocation.longitude, legacyDst(theProductDay)));
    }
    throw Fmi::Exception(BCP, "Table layer: unknown local time mode");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool legacyDst(const Fmi::DateTime& theProductDay)
{
  return Fmi::LocalDateTime(theProductDay.date(), Fmi::Hours(12), zone("Europe/Helsinki")).dst_on();
}

Fmi::LocalDateTime headerDisplayTime(const Fmi::DateTime& theUtc,
                                     const std::string& theTz,
                                     const TableLocation& theLocation,
                                     const Fmi::DateTime& theProductDay)
{
  try
  {
    if (theTz != legacy_tz)
      return {theUtc, zone(theTz)};

    const auto lon = theLocation.longitude;
    const auto lat = theLocation.latitude;
    const bool finland = lon > 19.1 && lon < 31.6 && lat > 59.5 && lat < 70.15;
    if (finland)
      return {theUtc, zone("Europe/Helsinki")};

    // The wall clock of the offset, shown as such
    const auto offset = legacyUtcOffsetHours(lon, legacyDst(theProductDay));
    return {theUtc + Fmi::Hours(offset), zone("UTC")};
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string timeCellText(const Fmi::DateTime& theUtc,
                         const std::string& theTz,
                         const std::string& theFormat,
                         const TimeLocale& theLanguage,
                         const TableLocation& theLocation,
                         const Fmi::DateTime& theProductDay)
{
  try
  {
    return formatTime(
        headerDisplayTime(theUtc, theTz, theLocation, theProductDay), theFormat, theLanguage);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

int columnHour(const std::vector<int>& theHours, int theHour, std::size_t theIndex)
{
  if (theHours.empty())
    return theHour;
  return theHours.at(theIndex);
}

CellRect offsetRect(const CellRect& theRect, double theDx, double theDy)
{
  return {theRect.x + theDx, theRect.y + theDy, theRect.width, theRect.height};
}

float solarElevation(double theLongitude, double theLatitude, const Fmi::DateTime& theTime)
{
  NFmiLocation location(theLongitude, theLatitude);
  return static_cast<float>(location.ElevationAngle(NFmiMetTime(theTime)));
}

std::optional<double> rotateAngle(float theDirection, double theOffset)
{
  if (theDirection == kFloatMissing || !std::isfinite(theDirection))
    return std::nullopt;
  return static_cast<double>(theDirection) + theOffset;
}

TimeRange adjustWindow(const TimeRange& theRange,
                       bool theBackupDay,
                       const std::optional<std::pair<int, int>>& theYears)
{
  try
  {
    auto range = theRange;
    if (theBackupDay)
    {
      range.start -= Fmi::Hours(24);
      range.end -= Fmi::Hours(24);
    }
    if (theYears)
    {
      // The window keeps its offsets from the anchor day (the day of the window midpoint) which is
      // moved into the climatology years: a window crossing New Year or ending on February 29th
      // keeps its length
      const auto half = (range.end - range.start).total_seconds() / 2;
      const auto anchor = (range.start + Fmi::Seconds(half)).date();
      const Fmi::DateTime anchor_time(anchor, Fmi::Hours(0));
      const auto first = withYear(anchor_time, theYears->first);
      const auto second = withYear(anchor_time, theYears->second);
      const auto start_offset = range.start - anchor_time;
      const auto end_offset = range.end - anchor_time;
      range.start = first + start_offset;
      range.end = second + end_offset;
      if (range.end < range.start)
        throw Fmi::Exception(BCP, "Table layer: aggregate years give an empty time window")
            .addParameter("first", std::to_string(theYears->first))
            .addParameter("last", std::to_string(theYears->second));
    }
    return range;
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
