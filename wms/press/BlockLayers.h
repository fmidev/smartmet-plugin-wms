// ======================================================================
/*!
 * \brief Press blocks: weathermap, contourmap and superblock
 *
 * All three derive from GroupLayer: they write one <g> (with the block qid, x/y translate and
 * attributes) and build their content as inner layers in init() from JSON they synthesise from
 * the block keys, using the existing layers (image, map, pointgrid, isoband, isoline, isolabel)
 * through the LayerFactory. See docs/press-layers.md, sections 8.4 to 8.7.
 */
// ======================================================================

#pragma once

#include "GroupLayer.h"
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

// ----------------------------------------------------------------------

class WeatherMapLayer : public GroupLayer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;
};

// ----------------------------------------------------------------------

class ContourMapLayer : public GroupLayer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  std::size_t hash_value(const State& theState) const override;

 private:
  double width = 0;
  double height = 0;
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

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
