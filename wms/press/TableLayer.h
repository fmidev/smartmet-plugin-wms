// ======================================================================
/*!
 * \brief Press forecast table layer
 *
 * One layer draws the whole table: stripes, grid lines, header rows and
 * columns and the cell values, all inside one <g>.
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include "press/CellEval.h"
#include "press/TableModel.h"
#include "press/TimeWindow.h"
#include <json/value.h>
#include <macgyver/DateTime.h>
#include <macgyver/LocalDateTime.h>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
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
class TableLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  struct Times
  {
    std::vector<int> days;                   // day offsets from the product day
    int hour = 12;                           // hour of the day
    std::vector<int> hours;                  // per column hours, parallel to days; empty: hour
    std::optional<LocalTimeMode> localtime;  // default depends on the page compat
  };

  struct Header
  {
    std::string css_class;
    double dx = 0;
    double dy = 0;
    std::optional<std::string> format;  // time format of a time header
    bool draw = true;                   // false: no header texts
    std::optional<std::string> tz;      // time header: display zone or "legacy"
    std::optional<int> tz_location;     // time header: location of the shown times (default 0)
  };

  struct Stripes
  {
    int every = 0;
    int offset = 0;
    std::string css_class;
  };

  struct Grid
  {
    bool vertical = false;
    bool horizontal = false;
    std::string css_class;
  };

  using Aggregate = CellAggregate;
  using Cell = Press::Cell;

  std::vector<TableLocation> locations;
  Times times;
  TableGeometry geometry;  // x and y come from the layer settings
  Header row_header;
  Header column_header;
  Stripes stripes;
  Grid grid;
  std::vector<Cell> cells;

 private:
  Fmi::LocalDateTime headerTime(const CellContext& theContext,
                                const Header& theHeader,
                                std::size_t theTime) const;

  void addDecorations(CTPP::CDT& theGroup) const;
  void addHeaders(CTPP::CDT& theGroup, const CellContext& theContext) const;
  void addCells(CTPP::CDT& theGlobals,
                CTPP::CDT& theGroup,
                State& theState,
                const CellContext& theContext) const;

};  // class TableLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
