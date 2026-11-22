// ======================================================================
/*!
 * \brief Press (newspaper product) settings of a product
 */
// ======================================================================

#pragma once

#include "press/Page.h"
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
};

// The product day: the date of the valid time in the press time zone plus the day shift
// (request parameter dayshift, qdpress Ennakko / -s)
Fmi::Date productDay(const Fmi::DateTime& theValidTime,
                     const Settings& theSettings,
                     int theDayShift = 0);

// The time of a press product without a time in the request or in the product: the run time
// truncated to the full hour (the hour boundary is the same in every whole-hour zone)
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
