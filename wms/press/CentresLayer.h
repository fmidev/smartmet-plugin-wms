// ======================================================================
/*!
 * \brief Press centres layer
 *
 * Pressure highs and lows: the local extrema of a grid parameter at one
 * time, drawn as a letter or a symbol, optionally with the value. Replaces
 * the high/low centres that qdpress got from an external job.
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include "press/CellEval.h"
#include "press/NumberFormat.h"
#include "press/PressureCentres.h"
#include "press/TableModel.h"
#include <json/value.h>
#include <newbase/NFmiParameterName.h>
#include <cstddef>
#include <optional>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class State;

namespace Press
{
class CentresLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  // The mark of the highs or the lows
  struct Mark
  {
    bool used = false;
    std::optional<std::string> text;  // a letter, or ...
    Cell symbol;                      // ... a symbol cell (type "symbol")
    std::string css_class;
  };

  struct Value
  {
    bool used = false;
    Json::Value format_json;  // resolved against the page settings when generating
    NumberFormat format;      // without page settings, for validation and hashing
    double dx = 0;
    double dy = 0;
    std::string css_class;
  };

  enum class Method
  {
    Window,      // local extrema of a window at the requested time
    Persistence  // merge-tree persistence over all times of the data set
  };

  FmiParameterName param = kFmiBadParameter;  // paraminfo.parameter
  Method method = Method::Window;
  PersistenceSettings persistence;  // method "persistence"
  int radius = 8;
  double min_prominence = 0;
  AtTime at;
  Mark high;
  Mark low;
  Value value;

};  // class CentresLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
