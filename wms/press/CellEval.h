// ======================================================================
/*!
 * \brief Press cell model shared by the table and pointgrid layers
 *
 * A cell definition (number, symbol or text) is evaluated for a location
 * at a time and rendered as SVG at a position. The table places the cells
 * in its grid, the pointgrid at the locations on a map.
 */
// ======================================================================

#pragma once

#include "AttributeSelection.h"
#include "press/Aggregation.h"
#include "press/MultiSymbol.h"
#include "press/NumberFormat.h"
#include "press/TableModel.h"
#include "press/TimeWindow.h"
#include <engines/querydata/Q.h>
#include <json/value.h>
#include <macgyver/DateTime.h>
#include <macgyver/LocalDateTime.h>
#include <newbase/NFmiParameterName.h>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class NFmiFastQueryInfo;

namespace CTPP
{
class CDT;
}

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class Layer;
class State;

namespace Press
{
struct Settings;

// qdpress time aggregation of a cell value
struct CellAggregate
{
  Modifier function = Modifier::Max;
  HourWindow hours{0, 0, false};
  std::optional<std::pair<int, int>> years;  // first and last year of the window
  bool backup_day = false;                   // the window is one day earlier
  ParamRules rules;

  std::size_t hash_value() const;
};

// Rotation of a symbol cell by a direction parameter (momentary value at the cell time)
struct CellRotate
{
  std::string parameter;
  FmiParameterName param = kFmiBadParameter;
  double offset = 0;  // degrees added to the direction
};

struct Cell
{
  std::string type;  // "number", "symbol", "text" or "multisymbol"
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
  std::optional<CellAggregate> aggregate;
  std::optional<double> scale;              // symbol cells
  std::vector<AttributeSelection> symbols;  // symbol cells
  std::optional<CellRotate> rotate;         // symbol cells
  std::vector<TextRule> texts;              // text cells
  std::optional<double> circular;           // text cells: period of the value, e.g. 360

  // multisymbol cells: the parameters and either inline rules or a shared rules file name
  std::vector<std::string> parameters;
  std::vector<FmiParameterName> params;
  MultiRules rules;
  std::string table;
};

// Per request state of the cell evaluation
struct CellContext
{
  std::string layer;  // layer name for error messages, e.g. "Table layer"
  std::string language;
  std::string default_language;
  LocalTimeMode localtime = LocalTimeMode::Product;
  Fmi::DateTime product_day;  // midnight of the valid time's date in the press time zone
  std::string product_tz;
  Fmi::TimeZonePtr product_zone;
  std::shared_ptr<NFmiFastQueryInfo> info;
  std::vector<NumberFormat> formats;                      // per cell, with the page defaults
  std::map<const Cell*, ResolvedMultiRules> multi_rules;  // multisymbol cells, variables resolved
};

// The context of a layer: language, local time mode (the given one, else by the page compat),
// product day and, when there are cells, the querydata theModel of the layer producer and the
// cell formats with the page defaults. theModel is not used without cells and may then be empty.
// Throws if the station mode lacks a time zone or the cells have no data.
CellContext makeCellContext(const Layer& theLayer,
                            State& theState,
                            const Engine::Querydata::Q& theModel,
                            const std::string& theLayerName,
                            const std::optional<LocalTimeMode>& theLocalTime,
                            const std::vector<TableLocation>& theLocations,
                            const std::vector<Cell>& theCells);

// The value of a cell definition at the location (its data point) and time. Without an aggregate
// block the value at the time, with one the qdpress aggregation over the hour window of the
// local day of the time.
float cellValue(const Cell& theCell,
                const TableLocation& theLocation,
                const Fmi::DateTime& theTime,
                const CellContext& theContext);

// The momentary values of the parameters of a multisymbol cell at the location and time (empty for
// other cells). As in qdpress a missing FogIntensity or ProbabilityThunderstorm counts as 0.
std::vector<float> cellValues(const Cell& theCell,
                              const TableLocation& theLocation,
                              const Fmi::DateTime& theTime,
                              const CellContext& theContext);

// The rules of a multisymbol cell (inline or from the customer rules file) with the settings
// variables resolved. With theHash the identity of the rules file (path, modification time and
// size) is combined into it. Throws for a missing file or an unknown variable.
ResolvedMultiRules cellMultiRules(const Cell& theCell,
                                  const State& theState,
                                  const std::string& theLayerName,
                                  std::size_t* theHash = nullptr);

// The momentary value of the rotate parameter of a symbol cell at the location and time,
// kFloatMissing if the cell has no rotate block or no data
float cellDirection(const Cell& theCell,
                    const TableLocation& theLocation,
                    const Fmi::DateTime& theTime,
                    const CellContext& theContext);

// The aggregation window (UTC) of an aggregate block: the hour window of the local day of the
// time, in the local time mode of the context, with the backup day and years applied
TimeRange cellWindow(const CellAggregate& theAggregate,
                     const TableLocation& theLocation,
                     const Fmi::DateTime& theTime,
                     const CellContext& theContext);

// Add the text or symbol of a cell definition with the value at x + dx, y + dy. A symbol cell
// with a rotate block is rotated by theDirection + offset and draws nothing without a direction.
// A multisymbol cell uses theValues (see cellValues) instead of theValue.
void addCell(CTPP::CDT& theGlobals,
             CTPP::CDT& theGroup,
             State& theState,
             const Cell& theCell,
             const NumberFormat& theFormat,
             const CellContext& theContext,
             double theX,
             double theY,
             float theValue,
             float theDirection = kFloatMissing,
             const std::vector<float>& theValues = {});

// Combine the hash of the cell definitions including the symbol files
void hash_combine_cells(std::size_t& theHash,
                        const std::vector<Cell>& theCells,
                        const State& theState);

// SVG helpers
std::string coord(double theValue);  // at most two decimals
CTPP::CDT element(const std::string& theTag, const std::string& theClass);
CTPP::CDT text(double theX, double theY, const std::string& theClass, const std::string& theText);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
