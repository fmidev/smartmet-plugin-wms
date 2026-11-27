// ======================================================================
/*!
 * \brief Press (newspaper product) settings of a product
 */
// ======================================================================

#pragma once

#include "press/Page.h"
#include "press/TimeFormat.h"
#include <json/forwards.h>
#include <macgyver/DateTime.h>
#include <cstddef>
#include <optional>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class Config;

namespace Press
{
enum class ColourMode
{
  Rgb,
  Cmyk
};

enum class Compat
{
  None,
  Qdpress
};

struct Settings
{
  // Throws if press products are disabled in the plugin configuration
  void init(Json::Value& theJson, const Config& theConfig);
  std::size_t hash_value() const;

  ColourMode colour_mode = ColourMode::Rgb;
  std::string palette;      // path relative to the customer directory
  std::string icc_profile;  // path relative to the customer directory
  bool zero_sign = true;    // show a sign for zero values
  Compat compat = Compat::None;
  std::string tz = "UTC";               // product time zone
  std::string decimal_separator = ".";  // decimal separator of formatted numbers
  std::optional<PageGeometry> page;     // print page size, bleed and crop marks
  std::string settings;  // customer switches file, path relative to the customer directory
  NameOverridesMap names;      // inline house-style names (press.names as an object)
  std::string names_file;      // press.names as a path relative to the customer directory
  bool number_locale = false;  // default of the number format key "locale"
  // preview.min_stroke_width: the smallest stroke width of the svg and png outputs (screen
  // previews) in product pixels; print outputs (pdf, ps) are never changed
  std::optional<double> preview_min_stroke_width;
};

// The product day: the date of the valid time in the press time zone. The day shift is already
// in the valid time (see shiftDays).
Fmi::Date productDay(const Fmi::DateTime& theValidTime, const Settings& theSettings);

// The time moved by whole days in the local wall clock of the zone (request parameter dayshift,
// qdpress Ennakko / -s). A nonexistent local time (spring forward) moves one hour forward.
Fmi::DateTime shiftDays(const Fmi::DateTime& theTime, int theDays, const std::string& theTz);

// The default product time of a press product without a time: the run time truncated to the full
// hour
Fmi::DateTime defaultProductTime(const Fmi::DateTime& theRunTime);

// Press products are only available through the Dali interface (WMS, tiles and WMTS do not
// resolve the customer directory needed for palettes and profiles). Throws for a press product.
void rejectOutsideDali(const std::optional<Settings>& theSettings);

// Throws if press layers are disabled in the plugin configuration
void requireEnabled(const Config& theConfig, const std::string& theLayerType);
void requireEnabled(bool theEnabled, const std::string& theLayerType);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
