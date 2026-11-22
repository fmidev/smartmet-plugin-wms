#include "press/CustomerSettings.h"
#include <json/reader.h>
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/TimeZoneFactory.h>
#include <filesystem>
#include <fstream>
#include <sstream>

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
const int days_in_month[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

// Parse "ddmm" into month*100+day
int parseDdmm(const std::string& theText)
{
  if (theText.size() != 4 || theText.find_first_not_of("0123456789") != std::string::npos)
    throw Fmi::Exception(BCP, "Date must be given as ddmm").addParameter("Date", theText);
  const int day = std::stoi(theText.substr(0, 2));
  const int month = std::stoi(theText.substr(2, 2));
  if (month < 1 || month > 12 || day < 1 || day > days_in_month[month - 1])
    throw Fmi::Exception(BCP, "Invalid ddmm date").addParameter("Date", theText);
  return month * 100 + day;
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Parse a ddmm-ddmm range
 */
// ----------------------------------------------------------------------

DayRange parseDayRange(const std::string& theRange)
{
  try
  {
    if (theRange.size() != 9 || theRange[4] != '-')
      throw Fmi::Exception(BCP, "Date range must be given as ddmm-ddmm")
          .addParameter("Range", theRange);
    return {parseDdmm(theRange.substr(0, 4)), parseDdmm(theRange.substr(5, 4))};
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("Range", theRange);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief True if the day is in any of the inclusive, possibly year-wrapping ranges
 */
// ----------------------------------------------------------------------

bool inDayRanges(const std::vector<DayRange>& theRanges, const Fmi::Date& theDay)
{
  const int md = static_cast<int>(theDay.month() * 100 + theDay.day());
  for (const auto& range : theRanges)
  {
    const bool inside = (range.first <= range.second) ? (md >= range.first && md <= range.second)
                                                      : (md >= range.first || md <= range.second);
    if (inside)
      return true;
  }
  return false;
}

// ----------------------------------------------------------------------
/*!
 * \brief Load the settings file. A missing file means empty settings.
 */
// ----------------------------------------------------------------------

CustomerSettings CustomerSettings::load(const std::string& thePath)
{
  CustomerSettings ret;
  ret.itsPath = thePath;
  try
  {
    std::error_code ec;
    if (!std::filesystem::exists(thePath, ec))
      return ret;

    const auto mtime = std::filesystem::last_write_time(thePath, ec);
    if (ec)
      throw Fmi::Exception(BCP, "Press settings file is not readable");
    const auto size = std::filesystem::file_size(thePath, ec);
    if (ec)
      throw Fmi::Exception(BCP, "Press settings file is not readable");
    ret.itsExists = true;
    ret.itsMtime = static_cast<long long>(mtime.time_since_epoch().count());
    ret.itsSize = static_cast<long long>(size);

    std::ifstream in(thePath, std::ios::binary);
    if (!in)
      throw Fmi::Exception(BCP, "Failed to open press settings file");
    std::ostringstream text;
    text << in.rdbuf();

    Json::Value json;
    Json::Reader reader;
    if (!reader.parse(text.str(), json))
      throw Fmi::Exception(BCP, "Press settings file is not valid JSON")
          .addDetail(reader.getFormattedErrorMessages());
    if (!json.isObject())
      throw Fmi::Exception(BCP, "Press settings file must contain a JSON object");

    for (const auto& name : json.getMemberNames())
    {
      const auto& value = json[name];
      if (name == "switches")
      {
        if (!value.isObject())
          throw Fmi::Exception(BCP, "Press settings 'switches' must be an object");
        for (const auto& sname : value.getMemberNames())
        {
          const auto& sjson = value[sname];
          if (!sjson.isObject())
            throw Fmi::Exception(BCP, "Press settings switch must be an object")
                .addParameter("Switch", sname);
          Switch sw;
          for (const auto& key : sjson.getMemberNames())
          {
            const auto& v = sjson[key];
            if (key == "value")
            {
              const auto s = (v.isString() ? v.asString() : std::string());
              if (s == "on")
                sw.value = Value::On;
              else if (s == "off")
                sw.value = Value::Off;
              else if (s == "default")
                sw.value = Value::Default;
              else
                throw Fmi::Exception(BCP, "Switch value must be 'on', 'off' or 'default'")
                    .addParameter("Switch", sname);
            }
            else if (key == "default_dates")
            {
              if (!v.isArray())
                throw Fmi::Exception(BCP, "Switch default_dates must be an array")
                    .addParameter("Switch", sname);
              for (const auto& r : v)
              {
                if (!r.isString())
                  throw Fmi::Exception(BCP, "Switch default_dates must be ddmm-ddmm strings")
                      .addParameter("Switch", sname);
                sw.default_dates.push_back(parseDayRange(r.asString()));
              }
            }
            else
              throw Fmi::Exception(BCP, "Unknown switch setting '" + key + "'")
                  .addParameter("Switch", sname);
          }
          ret.itsSwitches[sname] = sw;
        }
      }
      else if (name == "variables")
      {
        if (!value.isObject())
          throw Fmi::Exception(BCP, "Press settings 'variables' must be an object");
        for (const auto& vname : value.getMemberNames())
        {
          if (!value[vname].isNumeric())
            throw Fmi::Exception(BCP, "Press settings variable must be a number")
                .addParameter("Variable", vname);
          ret.itsVariables[vname] = value[vname].asDouble();
        }
      }
      else
        throw Fmi::Exception(BCP, "Unknown press settings key '" + name + "'");
    }
    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to read press settings").addParameter("Path", thePath);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The state of a switch on the given day
 */
// ----------------------------------------------------------------------

bool CustomerSettings::switchOn(const std::string& theName,
                                const Fmi::Date& theDay,
                                const std::string& theTz) const
{
  try
  {
    const auto it = itsSwitches.find(theName);
    if (it != itsSwitches.end())
    {
      if (it->second.value == Value::On)
        return true;
      if (it->second.value == Value::Off)
        return false;
      if (!it->second.default_dates.empty())
        return inDayRanges(it->second.default_dates, theDay);
    }

    // qdpress "todellinen" winter time: no daylight saving time on the product day
    if (theName == "winter_time")
    {
      const auto zone = Fmi::TimeZoneFactory::instance().time_zone_from_string(theTz);
      return !Fmi::LocalDateTime(Fmi::DateTime(theDay, Fmi::Hours(12)), zone).dst_on();
    }

    return false;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("Switch", theName);
  }
}

std::optional<double> CustomerSettings::variable(const std::string& theName) const
{
  const auto it = itsVariables.find(theName);
  if (it == itsVariables.end())
    return {};
  return it->second;
}

std::size_t CustomerSettings::hash_value() const
{
  auto hash = Fmi::hash_value(itsPath);
  Fmi::hash_combine(hash, Fmi::hash_value(itsExists));
  Fmi::hash_combine(hash, Fmi::hash_value(itsMtime));
  Fmi::hash_combine(hash, Fmi::hash_value(itsSize));
  return hash;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
