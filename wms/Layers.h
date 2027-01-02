// ======================================================================
/*!
 * \brief Layers container
 */
// ======================================================================

#pragma once

#include "ParameterInfo.h"
#include "Projection.h"
#include <json/forwards.h>
#include <cstddef>
#include <list>
#include <memory>
#include <optional>
#include <string>

namespace SmartMet::Plugin::Dali
{
struct Warnings;
}  // namespace SmartMet::Plugin::Dali

namespace Fmi
{
class CDT;
}

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class Config;
class Layer;
class Properties;
class State;

class Layers
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties);

  void check_warnings(Warnings& warnings) const;

  void generate(Fmi::CDT& theGlobals, Fmi::CDT& theLayersCdt, State& theState);
  void getFeatureInfo(Fmi::CDT& theInfo, const State& theState);

  bool getProjection(Fmi::CDT& theGlobals,
                     Fmi::CDT& theLayersCdt,
                     State& theState,
                     Projection& projection);
  std::optional<std::string> getProjectionParameter();
  void setProjection(const Projection& projection);

  std::size_t hash_value(const State& theState) const;

  bool empty() const { return layers.empty(); }

  void addGridParameterInfo(ParameterInfos& infos, const State& theState) const;

  std::list<std::shared_ptr<Layer> > layers;

 private:
  Projection gridProjection(Fmi::CDT& theGlobals, State& theState);
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
