// ======================================================================
/*!
 * \brief Press blocks: map, superblock and repeat
 *
 * All three derive from GroupLayer: they write one <g> (with the block qid, x/y translate and
 * attributes) and build their content as inner layers in init() from JSON they synthesise from
 * the block keys, using the existing layers (image, map, pointgrid, isoband, isoline, isolabel)
 * through the LayerFactory. See docs/press-layers.md, sections 8.4 to 8.7.
 */
// ======================================================================

#pragma once

#include "GroupLayer.h"
#include <json/forwards.h>
#include <optional>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// <qid>.<part>, or empty for a block without qid
std::string partQid(const std::string& theQid, const std::string& thePart);

// A contour entry of a weathermap with "isobands": "json:isobands/<name>.json" and no css gets
// "css": "isobands/<name>.css" if that file exists (customer layers, else the resources). Applied
// before the includes are expanded, to the products and to the superblock definitions.
void defaultContourCss(Json::Value& theJson,
                       const std::string& theRoot,
                       const std::string& theLayersRoot);

// ----------------------------------------------------------------------

// The block of layer_type "weathermap": background, contours, overlay and town items in one group
class WeatherMapLayer : public GroupLayer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  std::size_t hash_value(const State& theState) const override;

 private:
  double width_ = 0;
  double height_ = 0;
  std::string clip_id;  // empty: not clipped
};

// ----------------------------------------------------------------------

class SuperBlockLayer : public GroupLayer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;
};

// ----------------------------------------------------------------------

// The layer "repeat": copies of its inner layers over times and positions (press-layers.md 8.9)
class RepeatLayer : public GroupLayer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  std::size_t hash_value(const State& theState) const override;
};

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
