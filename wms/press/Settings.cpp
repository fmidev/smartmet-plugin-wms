#include "press/Settings.h"
#include "Config.h"
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/TimeZoneFactory.h>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void Settings::init(Json::Value& theJson, const Config& theConfig)
{
  try
  {
    if (!theConfig.pressEnabled())
      throw Fmi::Exception(BCP, "Press products are disabled on this server");

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Press JSON is not a JSON object");

    const auto members = theJson.getMemberNames();
    for (const auto& name : members)
    {
      const Json::Value& json = theJson[name];

      if (name == "colour_mode")
      {
        const auto mode = json.asString();
        if (mode == "rgb")
          colour_mode = ColourMode::Rgb;
        else if (mode == "cmyk")
          colour_mode = ColourMode::Cmyk;
        else
          throw Fmi::Exception(BCP, "Press 'colour_mode' must be 'rgb' or 'cmyk'")
              .addParameter("Value", mode);
      }
      else if (name == "palette")
        palette = json.asString();
      else if (name == "icc_profile")
        icc_profile = json.asString();
      else if (name == "zero_sign")
        zero_sign = json.asBool();
      else if (name == "compat")
      {
        const auto value = json.asString();
        if (value == "none")
          compat = Compat::None;
        else if (value == "qdpress")
          compat = Compat::Qdpress;
        else
          throw Fmi::Exception(BCP, "Press 'compat' must be 'none' or 'qdpress'")
              .addParameter("Value", value);
      }
      else if (name == "tz")
        tz = json.asString();
      else if (name == "decimal_separator")
        decimal_separator = json.asString();
      else if (name == "page")
        page = parsePage(json);
      else if (name == "settings")
      {
        if (!json.isString() || json.asString().empty())
          throw Fmi::Exception(BCP, "Press 'settings' must be a non-empty path string");
        settings = json.asString();
      }
      else if (name == "names")
      {
        if (json.isString())
        {
          if (json.asString().empty())
            throw Fmi::Exception(BCP, "Press 'names' must be an object or a non-empty path string");
          names_file = json.asString();
        }
        else
          names = parseNameOverridesMap(json);
      }
      else if (name == "number_locale")
      {
        if (!json.isBool())
          throw Fmi::Exception(BCP, "Press 'number_locale' must be true or false");
        number_locale = json.asBool();
      }
      else if (name == "preview")
      {
        if (!json.isObject())
          throw Fmi::Exception(BCP, "Press 'preview' must be an object");
        for (const auto& key : json.getMemberNames())
        {
          if (key != "min_stroke_width")
            throw Fmi::Exception(BCP, "Press 'preview' does not have a setting named '" + key + "'");
          const auto& v = json[key];
          if (!v.isNumeric() || !(v.asDouble() > 0) || v.asDouble() > 100)
            throw Fmi::Exception(
                BCP, "Press 'preview.min_stroke_width' must be a number above 0 and at most 100");
          preview_min_stroke_width = v.asDouble();
        }
      }
      else
        throw Fmi::Exception(BCP, "Press does not have a setting named '" + name + "'");
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The product day
 */
// ----------------------------------------------------------------------

Fmi::DateTime defaultProductTime(const Fmi::DateTime& theRunTime)
{
  return Fmi::DateTime(theRunTime.date(), Fmi::Hours(theRunTime.time_of_day().hours()));
}

Fmi::Date productDay(const Fmi::DateTime& theValidTime, const Settings& theSettings)
{
  try
  {
    const auto zone = Fmi::TimeZoneFactory::instance().time_zone_from_string(theSettings.tz);
    return Fmi::LocalDateTime(theValidTime, zone).local_time().date();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("tz", theSettings.tz);
  }
}

Fmi::DateTime shiftDays(const Fmi::DateTime& theTime, int theDays, const std::string& theTz)
{
  try
  {
    if (theDays == 0)
      return theTime;
    const auto zone = Fmi::TimeZoneFactory::instance().time_zone_from_string(theTz);
    const auto local = Fmi::LocalDateTime(theTime, zone).local_time() + Fmi::Hours(24 * theDays);
    auto t = Fmi::LocalDateTime(local.date(), local.time_of_day(), zone).utc_time();
    if (!t.is_not_a_date_time())
      return t;
    const auto later = local + Fmi::Hours(1);
    t = Fmi::LocalDateTime(later.date(), later.time_of_day(), zone).utc_time();
    if (t.is_not_a_date_time())
      throw Fmi::Exception(BCP, "The shifted local time does not exist")
          .addParameter("time", Fmi::date_time::to_iso_string(local));
    return t;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("tz", theTz);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Reject press products outside the Dali interface
 */
// ----------------------------------------------------------------------

void rejectOutsideDali(const std::optional<Settings>& theSettings)
{
  if (theSettings)
    throw Fmi::Exception(BCP, "Press products are only available through the Dali interface");
}

// ----------------------------------------------------------------------
/*!
 * \brief Reject press layers when press is disabled
 */
// ----------------------------------------------------------------------

void requireEnabled(bool theEnabled, const std::string& theLayerType)
{
  if (!theEnabled)
    throw Fmi::Exception(BCP, "Press layer '" + theLayerType + "' requires press.enabled");
}

void requireEnabled(const Config& theConfig, const std::string& theLayerType)
{
  requireEnabled(theConfig.pressEnabled(), theLayerType);
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t Settings::hash_value() const
{
  try
  {
    auto hash = Fmi::hash_value(static_cast<int>(colour_mode));
    Fmi::hash_combine(hash, Fmi::hash_value(palette));
    Fmi::hash_combine(hash, Fmi::hash_value(icc_profile));
    Fmi::hash_combine(hash, Fmi::hash_value(zero_sign));
    Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(compat)));
    Fmi::hash_combine(hash, Fmi::hash_value(tz));
    Fmi::hash_combine(hash, Fmi::hash_value(decimal_separator));
    Fmi::hash_combine(hash, page ? hashValue(*page) : 0);
    Fmi::hash_combine(hash, Fmi::hash_value(settings));
    // Only the keys that are set, so that the hash of a product without them is what it was before
    if (!names.empty())
      Fmi::hash_combine(hash, hashNameOverrides(names));
    if (!names_file.empty())
      Fmi::hash_combine(hash, Fmi::hash_value(names_file));
    if (number_locale)
      Fmi::hash_combine(hash, Fmi::hash_value(number_locale));
    if (preview_min_stroke_width)
      Fmi::hash_combine(hash, Fmi::hash_value(*preview_min_stroke_width));
    return hash;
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
