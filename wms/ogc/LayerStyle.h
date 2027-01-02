// ======================================================================
/*!
 * \brief A Web Maps Service Layer Style data structure
 *
 * Characteristics:
 *
 *  -
 *  -
 */
// ======================================================================

#pragma once

#include "../Text.h"
#include <iosfwd>
#include <macgyver/CDT.h>
#include <optional>
#include <set>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
struct LegendURL
{
  LegendURL() : format("image/png") {}
  std::string format;
  std::string online_resource;
  std::string width;
  std::string height;
};

struct LayerStyle
{
  LayerStyle() = default;

  std::string name = "default";
  std::optional<Dali::Text> title;
  std::optional<Dali::Text> abstract;

  LegendURL legend_url;
  Fmi::CDT getCapabilities(const std::string& language, const std::string& defaultLanguage) const;
};

// Layers with optional alternative styles
static std::set<std::string> supportedStyleLayers = {"isoline",
                                                     "isoband",
                                                     "symbol",
                                                     "arrow",
                                                     "null",
                                                     "number",
                                                     "isolabel",
                                                     "circle",
                                                     "map",
                                                     "postgis",
                                                     "wkt",
                                                     "location",
                                                     "finnish_road_observation",
                                                     "present_weather_observation",
                                                     "cloud_ceiling"};

std::ostream& operator<<(std::ostream& ost, const LayerStyle& layerStyle);

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
