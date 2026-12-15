// ======================================================================
/*!
 * \brief METAR layer
 */
// ======================================================================

#pragma once

#ifndef WITHOUT_AVI

#include "Layer.h"

namespace CTPP
{
class CDT;
}  // namespace CTPP

namespace SmartMet::Plugin::Dali
{

class MetarLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;
  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;
  std::size_t hash_value(const State& theState) const override;

 private:
  bool show_temperature = true;
  bool show_dewpoint = true;
  bool show_visibility = true;
  bool show_status = true;
  bool show_wind = true;
  bool show_pressure = true;
  bool show_gust = true;
  bool show_weather = true;
  bool show_sky_info = true;
};

}  // namespace SmartMet::Plugin::Dali

#endif  // WITHOUT_AVI
