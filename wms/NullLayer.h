// ======================================================================
/*!
 * \brief A dummy layer to make style additions easier
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include <cstddef>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{

class NullLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void check_warnings(Warnings& warnings) const override;

  void generate(Fmi::CDT& theGlobals, Fmi::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(Fmi::CDT& theInfo, const State& theState) override;

  std::size_t hash_value(const State& theState) const override;

};  // class TagLayer

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
