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

#include "Intersections.h"
#include "Layer.h"
#include "Map.h"
#include "press/CellEval.h"
#include "press/PointThinning.h"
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

  // The one time of all the locations (JSON key 'at')
  using Time = AtTime;

  std::vector<TableLocation> locations;
  Time point_time;
  std::vector<Cell> cells;
  std::optional<PointThinSpec> thin;  // JSON key 'thin' (qdpress DistanceCheck)

 private:
  // The parsed masks of a cell, and the cells that read the data of its intersections
  struct CellMask
  {
    std::vector<Map> inside;
    std::vector<Map> outside;
    Intersections intersect;
    std::vector<std::size_t> intersect_cells;  // index in mask_cells for each intersect parameter
    std::vector<std::string> intersect_parameters;
    bool active = false;
  };
  std::vector<CellMask> masks;  // per cell
  std::vector<Cell> mask_cells;  // hidden cells reading the intersection parameters
  void initMasks(const Config& theConfig);

  bool dataProjection() const;
  bool trueNorth() const;

};  // class PointGridLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
