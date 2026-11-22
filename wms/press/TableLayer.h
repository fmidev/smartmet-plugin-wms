// ======================================================================
/*!
 * \brief Press forecast table layer
 *
 * One layer draws the whole table: stripes, grid lines, header rows and
 * columns and the cell values, all inside one <g>.
 */
// ======================================================================

#pragma once

#include "AttributeSelection.h"
#include "Layer.h"
#include "press/Aggregation.h"
#include "press/NumberFormat.h"
#include "press/TableModel.h"
#include "press/TimeWindow.h"
#include <json/value.h>
#include <macgyver/DateTime.h>
#include <macgyver/LocalDateTime.h>
#include <newbase/NFmiParameterName.h>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class NFmiFastQueryInfo;

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class State;

namespace Press
{
struct Settings;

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
    std::optional<LocalTimeMode> localtime;  // default depends on the page compat
  };

  struct Header
  {
    std::string css_class;
    double dx = 0;
    double dy = 0;
    std::optional<std::string> format;  // time format of a time header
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

  // qdpress time aggregation of a cell value
  struct Aggregate
  {
    Modifier function = Modifier::Max;
    HourWindow hours{0, 0, false};
    std::optional<std::pair<int, int>> years;  // first and last year of the window
    bool backup_day = false;                   // the window is one day earlier
    ParamRules rules;

    std::size_t hash_value() const;
  };

  struct Cell
  {
    std::string type;  // "number", "symbol" or "text"
    std::string parameter;
    FmiParameterName param = kFmiBadParameter;
    std::string css_class;  // base class, value classes are appended
    double dx = 0;
    double dy = 0;
    Json::Value format_json;  // resolved against the page settings when generating
    NumberFormat format;      // without page settings, for validation and hashing
    std::vector<ClassRule> classes;
    std::optional<std::string> missing_text;
    std::string missing_class;
    std::optional<Aggregate> aggregate;
    std::optional<double> scale;              // symbol cells
    std::vector<AttributeSelection> symbols;  // symbol cells
    std::vector<TextRule> texts;              // text cells
    std::optional<double> circular;           // text cells: period of the value, e.g. 360
  };

  std::vector<TableLocation> locations;
  Times times;
  TableGeometry geometry;  // x and y come from the layer settings
  Header row_header;
  Header column_header;
  Stripes stripes;
  Grid grid;
  std::vector<Cell> cells;

 private:
  struct Context;

  LocalTimeMode localTimeMode(const Settings& thePage) const;
  Fmi::LocalDateTime headerTime(const Context& theContext, std::size_t theTime) const;
  float cellValue(const Context& theContext,
                  std::size_t theCell,
                  const TableLocation& theLocation,
                  const Fmi::DateTime& theTime) const;
  void addCell(CTPP::CDT& theGlobals,
               CTPP::CDT& theGroup,
               State& theState,
               const Context& theContext,
               std::size_t theCell,
               const CellRect& theRect,
               float theValue) const;

  void addDecorations(CTPP::CDT& theGroup) const;
  void addHeaders(CTPP::CDT& theGroup, const Context& theContext) const;
  void addCells(CTPP::CDT& theGlobals,
                CTPP::CDT& theGroup,
                State& theState,
                const Context& theContext) const;

};  // class TableLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
