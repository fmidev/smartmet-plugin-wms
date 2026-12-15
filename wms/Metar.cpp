// ----------------------------------------------------------------------
/*!
 * \todo Drawing functions have lots of duplicated code that should be refactored after the design
 * is finalized.
 */
// ----------------------------------------------------------------------

#include "Metar.h"
#include "metaf.hpp"
#include <fmt/format.h>
#include <gis/OGR.h>
#include <macgyver/StringConversion.h>

namespace
{

using namespace SmartMet::Plugin::Dali::Metar;

// ----------------------------------------------------------------------
/*!
 * \brief Check if the current element is RMK or one of trend keywords.
 *
 * Elements that are parts of trends and remarks should be ignored.
 */
// ----------------------------------------------------------------------
bool isTrendOrRemark(const metaf::GroupInfo& ginfo)
{
  if (holds_alternative<metaf::KeywordGroup>(ginfo.group))
  {
    const auto& kgroup{get<metaf::KeywordGroup>(ginfo.group)};
    return kgroup.type() == metaf::KeywordGroup::Type::RMK;
  }
  else if (holds_alternative<metaf::TrendGroup>(ginfo.group))
  {
    return true;
  }
  else
  {
    return false;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Return a formatted pressure string from a parsed METAR.
 *
 * If there is no pressure information, return an empty string.
 */
// ----------------------------------------------------------------------
std::string getPressure(const metaf::ParseResult& metar)
{
  for (const auto& ginfo : metar.groups)
  {
    if (holds_alternative<metaf::PressureGroup>(ginfo.group))
    {
      const auto& pgroup{get<metaf::PressureGroup>(ginfo.group)};
      const auto press{pgroup.atmosphericPressure().toUnit(metaf::Pressure::Unit::HECTOPASCAL)};
      if (press)
      {
        return fmt::format("{:d}", static_cast<int>(std::round(*press)));
      }
    }
    else if (isTrendOrRemark(ginfo))
    {
      break;
    }
  }
  return std::string{};
}

// ----------------------------------------------------------------------
/*!
 * \brief Return a set of formatted sky info strings from a parsed METAR.
 *
 * In case of CAVOK or SKC, return "CAVOK" or "SKC".
 * If vertical visibility is available, return it as "VVxxx".
 * Otherwise, return the raw cloud layer strings.
 * \todo Raw cloud layer strings may have "///"s; decide what to do with them.
 */
// ----------------------------------------------------------------------
SkyInfo getSkyInfo(const metaf::ParseResult& metar)
{
  SkyInfo cgroups;
  for (const auto& ginfo : metar.groups)
  {
    if (holds_alternative<metaf::KeywordGroup>(ginfo.group))
    {
      const auto& kgroup{get<metaf::KeywordGroup>(ginfo.group)};
      if (kgroup.type() == metaf::KeywordGroup::Type::CAVOK)
      {
        // CAVOK override.
        return {"CAVOK"};
      }
    }
    else if (holds_alternative<metaf::CloudGroup>(ginfo.group))
    {
      const auto& cgroup{get<metaf::CloudGroup>(ginfo.group)};
      if (cgroup.type() == metaf::CloudGroup::Type::VERTICAL_VISIBILITY)
      {
        // Vertical visibility override.
        const auto vv{cgroup.verticalVisibility().toUnit(metaf::Distance::Unit::FEET)};
        if (vv)
        {
          const auto h_feet{vv.value() / 100};  // hectofeet
          return {fmt::format("VV{:03.0f}", h_feet)};
        }
      }
      if (cgroup.amount() == metaf::CloudGroup::Amount::NONE_SKC)
      {
        // SKC override.
        return {"SKC"};
      }
      else
      {
        cgroups.push_front(ginfo.rawString);
      }
    }
    else if (isTrendOrRemark(ginfo))
    {
      break;
    }
  }
  return cgroups;
}

// ----------------------------------------------------------------------
/*!
 * \brief Return a SVG color string for StatusColor.
 */
// ----------------------------------------------------------------------
std::string getSvgColor(StatusColor color)
{
  switch (color)
  {
    case StatusColor::BLUE:
      return "blue";
    case StatusColor::GREEN:
      return "green";
    case StatusColor::ORANGE:
      return "orange";
    case StatusColor::RED:
      return "red";
    case StatusColor::WHITE:
      return "white";
    case StatusColor::YELLOW:
      return "yellow";
    default:
      return "black";
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Return a status color for a parsed METAR.
 *
 * Status color is a summary of aviation weather.  It depends on the visibility and cloud base
 * height.  The calculation of cloud base follows Aviation Weather Handbook, 2026 edition, pp. 300:
 *
 *   "The ceiling is the lowest layer aloft reported as broken or overcast. If the sky is totally
 *   obscured with ground-based clouds, the vertical visibility is the ceiling."
 *
 * CAVOK is interpreted as visibility 10000 m and cloud base 5000 ft.
 * SKC is interpreted as visibility 10000 m and cloud base 12000 ft.
 * \todo Are these correct interpretations?
 */
// ----------------------------------------------------------------------
StatusColor getStatusColor(const metaf::ParseResult& metar)
{
  std::optional<float> visibility;
  std::optional<float> cloudbase;
  for (const auto& ginfo : metar.groups)
  {
    if (holds_alternative<metaf::VisibilityGroup>(ginfo.group))
    {
      const auto& vgroup{get<metaf::VisibilityGroup>(ginfo.group)};
      const auto vis{vgroup.visibility().toUnit(metaf::Distance::Unit::METERS)};
      if (vis && !visibility)
      {
        visibility = *vis;
      }
    }
    else if (holds_alternative<metaf::CloudGroup>(ginfo.group))
    {
      const auto& cgroup{get<metaf::CloudGroup>(ginfo.group)};
      if (cgroup.type() == metaf::CloudGroup::Type::VERTICAL_VISIBILITY)
      {
        // Vertical visibility overrides cloud layer heights.
        const auto vv{cgroup.verticalVisibility().toUnit(metaf::Distance::Unit::FEET)};
        if (vv)
        {
          cloudbase = *vv;
        }
      }
      else if (cgroup.type() == metaf::CloudGroup::Type::CLOUD_LAYER)
      {
        if (cgroup.amount() == metaf::CloudGroup::Amount::BROKEN ||
            cgroup.amount() == metaf::CloudGroup::Amount::OVERCAST)
        {
          const auto base{cgroup.height().toUnit(metaf::Distance::Unit::FEET)};
          if (base && !cloudbase)
          {
            cloudbase = *base;
          }
        }
        else if (cgroup.amount() == metaf::CloudGroup::Amount::NONE_SKC)
        {
          // SKC override.
          visibility = 10000;
          cloudbase = 12000;
        }
      }
    }
    else if (holds_alternative<metaf::KeywordGroup>(ginfo.group))
    {
      const auto& kgroup{get<metaf::KeywordGroup>(ginfo.group)};
      if (kgroup.type() == metaf::KeywordGroup::Type::CAVOK)
      {
        // CAVOK override.
        visibility = 10000;
        cloudbase = 5000;
      }
    }
    else if (isTrendOrRemark(ginfo))
    {
      break;
    }
  }

  // No visibility nor cloud base -> no status.
  if (!visibility && !cloudbase)
  {
    return StatusColor::NONE;
  }

  float vis{1e9};
  float cb{1e9};
  if (visibility)
    vis = *visibility;
  if (cloudbase)
    cb = *cloudbase;
  if (vis < 800 || cb < 200)
  {
    return StatusColor::RED;
  }
  else if (vis < 1600 || cb < 300)
  {
    return StatusColor::ORANGE;
  }
  else if (vis < 3700 || cb < 700)
  {
    return StatusColor::YELLOW;
  }
  else if (vis < 5000 || cb < 1500)
  {
    return StatusColor::GREEN;
  }
  else if (vis < 8000 || cb < 2000)
  {
    return StatusColor::WHITE;
  }
  else
  {
    return StatusColor::BLUE;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Return formatted air temperature and dew point strings from a parsed METAR.
 *
 * If there is no temperature information, return empty strings.
 */
// ----------------------------------------------------------------------
Temperature getTemperatures(const metaf::ParseResult& metar)
{
  auto formatTemp{[](const std::optional<float>& t)
                  {
                    std::string s;
                    if (t)
                    {
                      std::string prefix{*t < 0 ? "M" : ""};
                      const auto at{fabsf(*t)};
                      s = fmt::format("{}{:02.0f}", prefix, at);
                    }
                    return s;
                  }};

  Temperature temp;
  for (const auto& ginfo : metar.groups)
  {
    if (holds_alternative<metaf::TemperatureGroup>(ginfo.group))
    {
      const auto& tgroup{get<metaf::TemperatureGroup>(ginfo.group)};
      const auto air{tgroup.airTemperature().temperature()};
      const auto dp{tgroup.dewPoint().temperature()};
      temp.air = formatTemp(air);
      temp.dewPoint = formatTemp(dp);
      return temp;
    }
    else if (isTrendOrRemark(ginfo))
    {
      break;
    }
  }
  return temp;
}

// ----------------------------------------------------------------------
/*!
 * \brief Return formatted visibility string from a parsed METAR.
 *
 * If there is no visibility information or state is CAVOK/SKC, return an empty string.
 */
// ----------------------------------------------------------------------
std::string getVisibility(const metaf::ParseResult& metar)
{
  std::string vis;
  for (const auto& ginfo : metar.groups)
  {
    if (holds_alternative<metaf::VisibilityGroup>(ginfo.group))
    {
      const auto& vgroup{get<metaf::VisibilityGroup>(ginfo.group)};
      const auto visibility{vgroup.visibility().toUnit(metaf::Distance::Unit::METERS)};
      if (visibility && vis.empty())
      {
        if (visibility > 9999)
          vis = "9999";
        else
          vis = fmt::format("{:.0f}", *visibility);
      }
    }
    else if (holds_alternative<metaf::KeywordGroup>(ginfo.group))
    {
      const auto& kgroup{get<metaf::KeywordGroup>(ginfo.group)};
      if (kgroup.type() == metaf::KeywordGroup::Type::CAVOK)
      {
        // CAVOK override.
        vis = "";
      }
    }
    else if (holds_alternative<metaf::CloudGroup>(ginfo.group))
    {
      const auto& cgroup{get<metaf::CloudGroup>(ginfo.group)};
      if (cgroup.amount() == metaf::CloudGroup::Amount::NONE_SKC)
      {
        // SKC override.
        vis = "";
      }
    }
    else if (isTrendOrRemark(ginfo))
    {
      break;
    }
  }
  return vis;
}

// ----------------------------------------------------------------------
/*!
 * \brief Return raw weather string from a parsed METAR.
 *
 * Return an empty string if there is no weather information.
 */
// ----------------------------------------------------------------------
std::string getWeather(const metaf::ParseResult& metar)
{
  for (const auto& ginfo : metar.groups)
  {
    if (holds_alternative<metaf::WeatherGroup>(ginfo.group))
    {
      const auto& wgroup{get<metaf::WeatherGroup>(ginfo.group)};
      if (wgroup.type() == metaf::WeatherGroup::Type::CURRENT)
      {
        return ginfo.rawString;
      }
    }
    else if (holds_alternative<metaf::TrendGroup>(ginfo.group))
    {
      break;
    }
  }
  return std::string{};
}

// ----------------------------------------------------------------------
/*!
 * \brief Return wind information from a parsed METAR.
 *
 * Extract and return numeric wind speed and direction, and formatted wind gust string.
 */
// ----------------------------------------------------------------------

Wind getWind(const metaf::ParseResult& metar)
{
  Wind wind;
  for (const auto& ginfo : metar.groups)
  {
    if (holds_alternative<metaf::WindGroup>(ginfo.group))
    {
      const auto& wgroup{get<metaf::WindGroup>(ginfo.group)};
      const auto speed{wgroup.windSpeed().toUnit(metaf::Speed::Unit::KNOTS)};
      const auto dir{wgroup.direction().degrees()};
      const auto gust{wgroup.gustSpeed().toUnit(metaf::Speed::Unit::KNOTS)};
      if (speed)
      {
        wind.speed = *speed;
      }
      if (dir)
      {
        wind.dir = *dir;
      }
      if (gust)
      {
        wind.gust = fmt::format("G{:d}", static_cast<int>(std::round(*gust)));
      }
      return wind;
    }
    else if (holds_alternative<metaf::TrendGroup>(ginfo.group))
    {
      break;
    }
  }
  return wind;
}

void drawStation(Drawing& drawing, const MetarData& metar)
{
  if (metar.statusColor != SmartMet::Plugin::Dali::Metar::StatusColor::NONE)
  {
    CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
    CTPP::CDT tags(CTPP::CDT::ARRAY_VAL);
    CTPP::CDT tag(CTPP::CDT::HASH_VAL);
    tag["start"] = "<rect";
    tag["end"] = "/>";
    tag["attributes"]["x"] = Fmi::to_string(-10);
    tag["attributes"]["y"] = Fmi::to_string(-10);
    tag["attributes"]["width"] = Fmi::to_string(20);
    tag["attributes"]["height"] = Fmi::to_string(20);
    tag["attributes"]["fill"] = getSvgColor(metar.statusColor);
    tag["attributes"]["class"] = "MetarStatus";
    cdt["tags"].PushBack(tag);
    drawing.cdt.PushBack(cdt);
  }
}

void drawAirTemperature(Drawing& drawing, const MetarData& metar)
{
  if (!metar.temp.air.empty())
  {
    CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
    cdt["start"] = "<text";
    cdt["end"] = "</text>";
    cdt["attributes"]["x"] = Fmi::to_string(-15);
    cdt["attributes"]["y"] = Fmi::to_string(-5);
    cdt["attributes"]["class"] = "MetarText";
    cdt["attributes"]["style"] = "text-anchor: end";
    cdt["cdata"] = Fmi::safexmlescape(metar.temp.air);
    drawing.cdt.PushBack(cdt);
  }
}

void drawDewPoint(Drawing& drawing, const MetarData& metar)
{
  if (!metar.temp.dewPoint.empty())
  {
    CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
    cdt["start"] = "<text";
    cdt["end"] = "</text>";
    cdt["attributes"]["x"] = Fmi::to_string(-15);
    cdt["attributes"]["y"] = Fmi::to_string(25);
    cdt["attributes"]["class"] = "MetarText";
    cdt["attributes"]["style"] = "text-anchor: end";
    cdt["cdata"] = Fmi::safexmlescape(metar.temp.dewPoint);
    drawing.cdt.PushBack(cdt);
  }
}

void drawPressure(Drawing& drawing, const MetarData& metar)
{
  if (!metar.pressure.empty())
  {
    CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
    cdt["start"] = "<text";
    cdt["end"] = "</text>";
    cdt["attributes"]["x"] = Fmi::to_string(15);
    cdt["attributes"]["y"] = Fmi::to_string(-5);
    cdt["attributes"]["class"] = "MetarText";
    cdt["cdata"] = Fmi::safexmlescape(metar.pressure);
    drawing.cdt.PushBack(cdt);
  }
}

void drawSkyInfo(Drawing& drawing, const MetarData& metar)
{
  double offset{0};
  for (const auto& info : metar.skyInfo)
  {
    CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
    cdt["start"] = "<text";
    cdt["end"] = "</text>";
    cdt["attributes"]["x"] = Fmi::to_string(0);
    cdt["attributes"]["y"] = Fmi::to_string(40 + offset);
    cdt["attributes"]["class"] = "MetarText";
    cdt["attributes"]["style"] = "text-anchor: middle";
    cdt["cdata"] = Fmi::safexmlescape(info);
    offset += 15.0;
    drawing.cdt.PushBack(cdt);
  }
}

void drawVisibility(Drawing& drawing, const MetarData& metar)
{
  if (!metar.visibility.empty())
  {
    CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
    cdt["start"] = "<text";
    cdt["end"] = "</text>";
    cdt["attributes"]["x"] = Fmi::to_string(-15);
    cdt["attributes"]["y"] = Fmi::to_string(10);
    cdt["attributes"]["class"] = "MetarText";
    cdt["attributes"]["style"] = "text-anchor: end";
    cdt["cdata"] = Fmi::safexmlescape(metar.visibility);
    drawing.cdt.PushBack(cdt);
  }
}

void drawWindBarb(Drawing& drawing,
                  const MetarData& metar,
                  const Fmi::CoordinateTransformation& ct,
                  double lon,
                  double lat)
{
  if (metar.wind.speed == -1 || metar.wind.dir == -1)
  {
    return;
  }

  // This logic is from wms/test/dali/customers/test/symbols/generate_windbarbs, function barbname.
  int i;
  if (metar.wind.speed == 0)
  {
    i = 0;
  }
  else if (metar.wind.speed <= 2)
  {
    i = 1;
  }
  else
  {
    i = 5 * std::floor((metar.wind.speed + 2) / 5);
  }
  const std::string windBarb{"windbarb_" + Fmi::to_string(std::min(i, 250))};
  drawing.windBarb = windBarb;

  const auto corr{Fmi::OGR::gridNorth(ct, lon, lat)};
  if (!corr)
  {
    return;
  }
  const auto winddir{lround(fmod(metar.wind.dir + *corr + 180, 360))};
  CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
  CTPP::CDT tags(CTPP::CDT::ARRAY_VAL);
  CTPP::CDT tag(CTPP::CDT::HASH_VAL);
  tag["start"] = "<use";
  tag["end"] = "/>";
  tag["attributes"]["xlink:href"] = "#" + windBarb;
  tag["attributes"]["transform"] = fmt::format("rotate({:d})", winddir);
  cdt["tags"].PushBack(tag);
  drawing.cdt.PushBack(cdt);
}

void drawWindGust(Drawing& drawing, const MetarData& metar)
{
  if (!metar.wind.gust.empty())
  {
    CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
    cdt["start"] = "<text";
    cdt["end"] = "</text>";
    cdt["attributes"]["x"] = Fmi::to_string(15);
    cdt["attributes"]["y"] = Fmi::to_string(10);
    cdt["attributes"]["class"] = "MetarText";
    cdt["cdata"] = Fmi::safexmlescape(metar.wind.gust);
    drawing.cdt.PushBack(cdt);
  }
}

void drawWeatherInfo(Drawing& drawing, const MetarData& metar)
{
  if (!metar.weatherInfo.empty())
  {
    CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
    cdt["start"] = "<text";
    cdt["end"] = "</text>";
    cdt["attributes"]["x"] = Fmi::to_string(15);
    cdt["attributes"]["y"] = Fmi::to_string(25);
    cdt["attributes"]["class"] = "MetarText";
    cdt["cdata"] = Fmi::safexmlescape(metar.weatherInfo);
    drawing.cdt.PushBack(cdt);
  }
}

}  // namespace

namespace SmartMet::Plugin::Dali::Metar
{

MetarData parse(const std::string& msg)
{
  const auto metar{metaf::Parser::parse(msg)};
  MetarData data;
  data.temp = getTemperatures(metar);
  data.pressure = getPressure(metar);
  data.skyInfo = getSkyInfo(metar);
  data.statusColor = getStatusColor(metar);
  data.visibility = getVisibility(metar);
  data.weatherInfo = getWeather(metar);
  data.wind = getWind(metar);
  return data;
}

Drawing draw(const MetarData& metar,
             const Fmi::CoordinateTransformation& ct,
             double lon,
             double lat)
{
  Drawing drawing{CTPP::CDT{CTPP::CDT::ARRAY_VAL}, {}};
  drawStation(drawing, metar);
  drawAirTemperature(drawing, metar);
  drawVisibility(drawing, metar);
  drawDewPoint(drawing, metar);
  drawPressure(drawing, metar);
  drawWindGust(drawing, metar);
  drawWeatherInfo(drawing, metar);
  drawSkyInfo(drawing, metar);
  drawWindBarb(drawing, metar, ct, lon, lat);
  return drawing;
}

std::vector<std::string> getSymbols()
{
  std::vector<std::string> speeds{"windbarb_0", "windbarb_1"};
  for (int speed = 5; speed <= 250; speed += 5)
  {
    speeds.push_back("windbarb_" + Fmi::to_string(speed));
  }
  return speeds;
}

std::ostream& operator<<(std::ostream& os, const StatusColor& c)
{
  os << static_cast<int>(c);
  return os;
}

}  // namespace SmartMet::Plugin::Dali::Metar
