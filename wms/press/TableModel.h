// ======================================================================
/*!
 * \brief Pure model of the press table layer: geometry, stripes, cell classes
 */
// ======================================================================

#pragma once

#include "press/TimeFormat.h"
#include "press/TimeWindow.h"
#include <macgyver/DateTime.h>
#include <macgyver/LocalDateTime.h>
#include <newbase/NFmiPoint.h>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
struct TableLocation
{
  std::string name;
  std::map<std::string, std::string> display;  // per language
  double longitude = 0;
  double latitude = 0;
  std::optional<std::string> tz;
  std::optional<int> fmisid;  // chart only: the observation station of observation series

  // Pointgrid placement, the data point when neither is set
  std::optional<NFmiPoint> place;                    // longitude and latitude
  std::optional<std::pair<double, double>> page_xy;  // view pixel coordinates
  double place_dx = 0;                               // pixel offset after the projection
  double place_dy = 0;

  // Table: offset of the whole row (column when transposed) of the location
  double dx = 0;
  double dy = 0;

  // The display name in the given language, the name if there is none
  const std::string& displayName(const std::string& theLanguage) const;
};

struct CellRect
{
  double x, y, width, height;
};

struct TableGeometry
{
  double x = 0, y = 0;  // top-left, parent coordinates
  double row_height = 0, column_width = 0;
  double header_column_width = 0, header_row_height = 0;
  bool transpose = false;  // false: rows = locations, columns = times

  CellRect cell(std::size_t theLocation, std::size_t theTime) const;
  CellRect rowHeader(std::size_t theIndex) const;
  CellRect columnHeader(std::size_t theIndex) const;

  // Display row / column of a cell
  std::size_t row(std::size_t theLocation, std::size_t theTime) const;
  std::size_t column(std::size_t theLocation, std::size_t theTime) const;

  // Full width and height of a table with the given number of display rows and columns
  double width(std::size_t theColumns) const;
  double height(std::size_t theRows) const;

  std::size_t hash_value() const;
};

// Row theRow is striped when every > 0, theRow >= offset and (theRow - offset) % every == 0
bool isStriped(std::size_t theRow, int theEvery, int theOffset);

// A cell is active in a row (or column) when the index list is empty or contains the index
// (qdpress StationTableActive / TimeTableActive enumerated by the converter)
bool isActive(const std::vector<int>& theIndexes, std::size_t theIndex);

// A class rule matches when all given conditions hold: lolimit <= v < hilimit and
// negative == (the printed value carries a minus sign)
struct ClassRule
{
  std::optional<double> lolimit;
  std::optional<double> hilimit;
  std::optional<bool> negative;
  std::string css_class;

  std::size_t hash_value() const;
};

// The class of the first matching rule, if any. The value must not be missing.
std::optional<std::string> cellClass(const std::vector<ClassRule>& theRules,
                                     double theValue,
                                     bool thePrintsNegative);

// The base class followed by the value class, separated by a space
std::string joinClasses(const std::string& theBase, const std::optional<std::string>& theClass);

// A text rule of a text cell: value (exact) or lolimit <= v < hilimit; no conditions matches all.
// With a circular range a lolimit > hilimit wraps around (v >= lolimit or v < hilimit).
struct TextRule
{
  std::optional<double> value;
  std::optional<double> lolimit;
  std::optional<double> hilimit;
  std::map<std::string, std::string> text;  // per language, "default" is the fallback
  std::string css_class;

  std::size_t hash_value() const;
};

// Index of the first matching rule. With theCircular (> 0) the value is first normalised into
// [0, theCircular). The value must not be missing.
std::optional<std::size_t> matchText(double theValue,
                                     const std::vector<TextRule>& theRules,
                                     std::optional<double> theCircular);

// The text in the given language, the default language or "default"; throws if none
const std::string& ruleText(const TextRule& theRule,
                            const std::string& theLanguage,
                            const std::string& theDefaultLanguage);

enum class LocalTimeMode
{
  Utc,      // the hour is UTC
  Product,  // the hour is local time in the product time zone
  Station,  // the hour is local time at the location (location tz must be set)
  Legacy    // the hour is local time by the qdpress longitude rule
};

// A single day and hour (JSON key 'at' of the pointgrid and extreme layers), as in the table
// 'times' with a single day
struct AtTime
{
  int day = 0;                             // day offset from the product day
  int hour = 12;                           // hour of the day
  std::optional<LocalTimeMode> localtime;  // default depends on the page compat
};

// UTC time of hour theHour on day theProductDay + theDay in the given local time. Only the
// date of theProductDay is used. A local hour that does not exist (spring forward) resolves to
// the instant one hour later. Legacy mode uses daylight saving time when it is in effect in
// Europe/Helsinki on the product day (qdpress used the clock of the rendering machine).
// Local wall clock time to UTC, a nonexistent local time moves one hour forward
Fmi::DateTime localToUtc(const Fmi::DateTime& theLocal, const Fmi::TimeZonePtr& theZone);

Fmi::DateTime cellTime(const Fmi::DateTime& theProductDay,
                       int theDay,
                       int theHour,
                       const TableLocation& theLocation,
                       LocalTimeMode theMode,
                       const std::string& theProductTz);

// The qdpress daylight saving flag of the legacy mode: daylight saving time is in effect in
// Europe/Helsinki at 12:00 on the product day
bool legacyDst(const Fmi::DateTime& theProductDay);

// The header time zone value meaning the qdpress station local time
constexpr const char* legacy_tz = "legacy";

// The UTC time theUtc as shown by a time header with the time zone theTz: a zone name, or
// "legacy" for the qdpress station local time of the location (NFmiStationPoint::LocalTime):
// Finnish time (Europe/Helsinki) inside the qdpress Finland box (longitude 19.1-31.6, latitude
// 59.5-70.15, exclusive), elsewhere the legacy longitude offset with the product day DST flag.
// The qdpress WMO number table is not reproduced.
Fmi::LocalDateTime headerDisplayTime(const Fmi::DateTime& theUtc,
                                     const std::string& theTz,
                                     const TableLocation& theLocation,
                                     const Fmi::DateTime& theProductDay);

// The text of a time cell: the UTC time theUtc in the zone theTz (a zone name or "legacy", see
// headerDisplayTime) formatted with the time format in the language
std::string timeCellText(const Fmi::DateTime& theUtc,
                         const std::string& theTz,
                         const std::string& theFormat,
                         const TimeLocale& theLanguage,
                         const TableLocation& theLocation,
                         const Fmi::DateTime& theProductDay);

// Hour of column theIndex: theHours[theIndex], or theHour when theHours is empty
int columnHour(const std::vector<int>& theHours, int theHour, std::size_t theIndex);

// A rectangle moved by dx, dy
CellRect offsetRect(const CellRect& theRect, double theDx, double theDy);

// The transform of a symbol <use>: translate(x,y) [rotate(a)] [scale(s)]. The rotation is about the
// symbol anchor (translate first). Coordinates and scale have at most two decimals, the angle is
// printed in the shortest form. The scale is left out when 1, the rotation when there is no angle
// (so symbols without a rotate block keep their output).
std::string symbolTransform(double theX,
                            double theY,
                            double theScale,
                            const std::optional<float>& theAngle);

// Symbol rotation angle: direction + offset, no normalisation; nullopt for a missing direction
std::optional<double> rotateAngle(float theDirection, double theOffset);

// The sun elevation in degrees at the point and time: qdpress NFmiParamRect::SunElevation
// (NFmiLocation::ElevationAngle), used for the SolarElevation parameter when the data lacks it and
// for the night variants of multisymbol cells
float solarElevation(double theLongitude, double theLatitude, const Fmi::DateTime& theTime);

// qdpress aggregation window adjustments: the backup day moves the window one day back, after
// which years (first, last) set the years of the start and end times. February 29th becomes
// February 28th in a non-leap year.
TimeRange adjustWindow(const TimeRange& theRange,
                       bool theBackupDay,
                       const std::optional<std::pair<int, int>>& theYears);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
