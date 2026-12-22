// ======================================================================
/*!
 * \brief Number layer
 */
// ======================================================================

#pragma once

#include "AttributeSelection.h"
#include "Label.h"
#include "Layer.h"
#include "ObservationSources.h"
#include "ParameterInfo.h"
#include "PointValueOptions.h"
#include "Positions.h"
#include <timeseries/ParameterFactory.h>
#include <timeseries/TimeSeriesInclude.h>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace CTPP
{
class CDT;
}  // namespace CTPP
namespace SmartMet::Plugin::Dali
{
class PointData;
}  // namespace SmartMet::Plugin::Dali

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class State;

class NumberLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;
  std::string generateGeoTiff(State& theState) override;
  std::string generateDataTile(State& theState) override;
  void addMVTLayer(class MVTTileBuilder& builder, State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  void addGridParameterInfo(ParameterInfos& infos, const State& theState) const override;

  std::optional<TS::ParameterAndFunctions> param_funcs;

  // Grid coordinate settings
  std::optional<Positions> positions;

  // Require at least this many valid values
  int minvalues = 0;

  // Minimum distance, priorities of numbers
  PointValueOptions point_value_options;

  // Several observation parameters combined, used instead of paraminfo.parameter if set
  ObservationSources sources;

  // Label settings
  Label label;

  // default symbol
  std::optional<std::string> symbol;
  std::optional<double> scale;  // has no effect on numbers, only on the symbol

  std::vector<AttributeSelection> numbers;

 protected:
  // False for derived layers which select their parameters themselves
  virtual bool requiresParameter() const { return true; }

  void addSymbols(CTPP::CDT& theGlobals,
                  CTPP::CDT& group_cdt,
                  State& theState,
                  const std::vector<PointData>& pointvalues,
                  double xmultiplier,
                  double xoffset) const;
  int addNumbers(CTPP::CDT& theGlobals,
                 CTPP::CDT& theLayersCdt,
                 State& theState,
                 const std::vector<PointData>& pointvalues,
                 double xmultiplier,
                 double xoffset) const;

 private:
  virtual void generate_gridEngine(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState);
  virtual void generate_qEngine(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState);

};  // class NumberLayer

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
