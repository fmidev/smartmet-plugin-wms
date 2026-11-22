// ======================================================================
/*!
 * \brief Press pointgrid layer
 *
 * The cells of a table (numbers, symbols, texts) drawn at the locations
 * on a map view. The data is read at the location's coordinates and drawn
 * at its 'place' (default: the data point), so that a value representative
 * of a town can be shown at the town. Replaces the qdpress #Segment station
 * placement (PlaceOnMap).
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include "press/CellEval.h"
#include "press/TableModel.h"
#include <json/value.h>
#include <cstddef>
#include <optional>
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
class PointGridLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  // The one time of all the locations, as in the table 'times' with a single day. The JSON key
  // is 'time' when its value is an object, a string 'time' is the generic layer valid time.
  struct Time
  {
    int day = 0;                             // day offset from the product day
    int hour = 12;                           // hour of the day
    std::optional<LocalTimeMode> localtime;  // default depends on the page compat
  };

  std::vector<TableLocation> locations;
  Time point_time;
  std::vector<Cell> cells;

};  // class PointGridLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
