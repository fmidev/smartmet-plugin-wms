// ======================================================================
/*!
 * \brief Press extreme layer
 *
 * The minimum or maximum of a parameter over all stations of point data
 * or over a list of locations, drawn as one text with the value, the
 * place and optional companion values read at the same place and time
 * ("Lämpimin eilen: +9,9 °C Maarianhamina", "−34,0 °C Utsjoki 1965").
 * Replaces the qdpress AreaMaximum / AreaMinimum boxes.
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include "press/CellEval.h"
#include "press/ExtremeText.h"
#include "press/NumberFormat.h"
#include "press/TableModel.h"
#include <json/value.h>
#include <newbase/NFmiParameterName.h>
#include <cstddef>
#include <map>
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

namespace Press
{
class ExtremeLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  struct Companion
  {
    std::string parameter;
    FmiParameterName param = kFmiBadParameter;
    Json::Value format_json;  // resolved against the page settings when generating
    NumberFormat format;      // without page settings, for validation and hashing
  };

  FmiParameterName param = kFmiBadParameter;  // paraminfo.parameter
  Modifier function = Modifier::Max;
  std::vector<TableLocation> locations;  // empty: all stations of point data
  AtTime at;
  std::optional<CellAggregate> aggregate;
  std::map<std::string, Companion> companions;
  std::string text = "{value} {place}";
  std::string css_class;               // base class of the text
  std::vector<ClassRule> classes;      // value classes, the first match wins
  bool parts = false;                  // a <tspan> for every placeholder
  Json::Value format_json;
  NumberFormat format;
  std::string time_format = "%H:%M";
  std::map<std::string, std::map<std::string, std::string>> names;  // data name -> language
  ExtremePlaceFormat place;  // how {place} is written
  std::string missing = "-";
  double x = 0;
  double y = 0;

 private:
  std::string stationName(const std::string& theDataName,
                          const std::string& theLanguage,
                          const std::string& theDefaultLanguage) const;

};  // class ExtremeLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
