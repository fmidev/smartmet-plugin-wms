// ======================================================================
/*!
 * \brief A SVG graphics element layer
 */
// ======================================================================

#pragma once

#include "Attributes.h"
#include "Layer.h"
#include "Text.h"
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class State;

class TagLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  std::optional<std::string> tag;

 private:
  void resolveEdgeRelativePosition(const State& theState);
  void positionSublayers(const std::string& longitude, const std::string& latitude);

  std::optional<Text> cdata;

  // Array form: several plain elements rendered inside the layer's own group
  struct TagEntry
  {
    std::string tag;
    Attributes attributes;
    std::optional<Text> cdata;
  };
  std::vector<TagEntry> tags;

};  // class TagLayer

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
