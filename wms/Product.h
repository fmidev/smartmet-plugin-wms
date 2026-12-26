// ======================================================================
/*!
 * \brief Full product specification
 */
// ======================================================================

#pragma once

#include "Animation.h"
#include "Attributes.h"
#include "Defs.h"
#include "ParameterInfo.h"
#include "Png.h"
#include "Properties.h"
#include "Text.h"
#include "Views.h"
#include "WarnedURLs.h"
#include "Webp.h"
#include "press/Settings.h"
#include <json/forwards.h>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>

namespace CTPP
{
class CDT;
}  // namespace CTPP

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class Config;
class State;

class Product : public Properties
{
 public:
  ~Product() override;
  void init(Json::Value& theJson, const State& theState, const Config& theConfig);
  void check_errors(const std::string& name, WarnedURLs& warnedURLs) const;

  void generate(CTPP::CDT& theGlobals, State& theState);
  void checkAnimationMemory(const Config& theConfig,
                            std::uint64_t theFrames,
                            std::size_t theSvgBytes,
                            std::size_t theSvgCopies) const;
  std::size_t hash_value(const State& theState) const;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState);

  ParameterInfos getGridParameterInfo(const State& theState) const;

  // Returns GeoTiff bytes by finding the first geotiff layer in the product.
  // Throws if no geotiff layer is found or the grid engine is unavailable.
  std::string generateGeoTiff(State& theState);

  // Assembles a Mapbox Vector Tile from all layers that support MVT output.
  // Returns the serialized protobuf bytes.
  std::string generateMVT(State& theState);

  // Generates datatile PNG output by finding the first datatile-capable layer.
  // Returns raw PNG bytes with RGBA-encoded float data.
  std::string generateDataTile(State& theState);

  // Element specific:
  std::optional<std::string> svg_tmpl;
  std::string type;
  std::optional<int> width;
  std::optional<int> height;
  std::optional<Text> title;

  // Animation settings
  Animation animation;

  // Defs section
  Defs defs;

  // SVG attributes (id, class, style, ...)
  Attributes attributes;

  // Views
  Views views;

  // PNG rendering options
  Png png;

  // WebP rendering options
  Webp webp;

  // Press (newspaper) settings, set only when the product has a 'press' block
  std::optional<Press::Settings> press;

 private:
  std::optional<std::uint64_t> itsRenderedWidth;
  std::optional<std::uint64_t> itsRenderedHeight;
};  // class Product

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
