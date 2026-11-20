// ======================================================================
/*!
 * \brief Press (newspaper product) settings of a product
 */
// ======================================================================

#pragma once

#include <json/forwards.h>
#include <cstddef>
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

struct Settings
{
  // Throws if press products are disabled in the plugin configuration
  void init(Json::Value& theJson, const Config& theConfig);
  std::size_t hash_value() const;

  ColourMode colour_mode = ColourMode::Rgb;
  std::string palette;      // path relative to the customer directory
  std::string icc_profile;  // path relative to the customer directory
};

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
