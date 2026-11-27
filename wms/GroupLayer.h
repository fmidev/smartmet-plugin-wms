// ======================================================================
/*!
 * \brief A background layer to fill the view
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include <cstddef>
#include <optional>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{

class GroupLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;
  void check_warnings(Warnings& warnings) const override;

  std::size_t hash_value(const State& theState) const override;

  int compression = 0;

  // Optional translation of the group origin (page points), written as translate(x,y) in front
  // of attributes.transform
  std::optional<double> x;
  std::optional<double> y;

 protected:
  // Writes the opening <g> (when the layer is valid) and returns true, the caller then generates
  // the content and calls generateEnd
  bool generateStart(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState);
  void generateEnd(CTPP::CDT& theLayersCdt, State& theState) const;

 private:
};  // class GroupLayer

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
