// ======================================================================
/*!
 * \brief Legend layer
 */
// ======================================================================

#pragma once

#include "AttributeSelection.h"
#include "Isoband.h"
#include "Isoline.h"
#include "Layer.h"
#include "LegendLabels.h"
#include "LegendSymbols.h"
#include <cstddef>
#include <vector>

namespace Fmi
{
class CDT;
}  // namespace Fmi

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class State;

class LegendLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(Fmi::CDT& theGlobals, Fmi::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(Fmi::CDT& theInfo, const State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  int x = 10;
  int y = 10;
  int dx = 0;
  int dy = 20;

  LegendSymbols symbols;
  LegendLabels labels;
  std::vector<Isoband> isobands;
  std::vector<Isoline> isolines;

 private:
  // The parameter values or ranges to be styled separately
  std::vector<AttributeSelection> symbol_vector;
  void generate_from_symbol_vector(Fmi::CDT& theGlobals, Fmi::CDT& theLayersCdt, State& theState);
  void addIsobandSymbol(Fmi::CDT& theGlobals,
                        Fmi::CDT& theLayersCdt,
                        State& theState,
                        std::size_t num,
                        int xpos,
                        int ypos);
  void addIsobandText(Fmi::CDT& theGlobals,
                      Fmi::CDT& theLayersCdt,
                      State& theState,
                      const Isoband& isoband,
                      int xpos,
                      int ypos);
};  // class LegendLayer

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
