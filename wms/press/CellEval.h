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
#include "press/IsolineLabel.h"
#include "press/MultiSymbol.h"
#include "press/NumberFormat.h"
#include "press/TimeFormat.h"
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
  // "true": the direction is from true north, the grid north convergence of the layer projection
  // at the location is added (qdpress VerticalLongitude); "grid" (default): drawn as is
  bool true_north = false;
};

struct Cell
{
  std::string type;  // "number", "symbol", "text", "multisymbol", "name", "time" or "constant"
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
  double factor = 1;  // qdpress ValueFactor: multiplies the non-missing value (not the rotation)
  // Pointgrid number, symbol and text cells: qdpress EquidistanceMarking/AndAdjusting
  std::optional<IsolineLabelSpec> isoline_label;
  std::optional<double> scale;              // symbol cells
  std::vector<AttributeSelection> symbols;  // symbol cells
  std::optional<CellRotate> rotate;         // symbol cells
  std::vector<TextRule> texts;              // text cells
  std::optional<double> circular;           // text cells: period of the value, e.g. 360

  // multisymbol cells: the parameters and either inline rules or a shared rules file name
  std::vector<std::string> parameters;
  std::vector<FmiParameterName> params;
  // The time aggregation of each parameter (qdpress integrates every parameter of the multisymbol
  // over the period of the cell); empty: all momentary, else one entry per parameter
  std::vector<std::optional<CellAggregate>> aggregates;
  MultiRules rules;
  std::string table;
  std::optional<std::string> missing_symbol;  // symbol: missing value; multisymbol: no rule
                                              // matched and a value was missing
  std::optional<std::string> night_suffix;    // night variant of the matched symbol

  // time cells: the format, the language (default: the layer language) and the zone ("legacy" or
  // a zone name; default: the time header zone of the table, else press.tz)
  std::string time_format = "%H:%M";
  std::optional<std::string> language;
  std::optional<std::string> tz;
  // name cells: the time of the cell is appended to the name (time_format, language, tz as in a
  // time cell)
  bool name_time = false;
  int name_time_shift = 0;  // hours added to the cell time (name cells with a time suffix)

  // Drawn only in these rows / columns (0-based); empty: all
  std::vector<int> active_rows;
  std::vector<int> active_columns;

  // Masks of a pointgrid cell (JSON as given, parsed by the layer): a Map or an array of Maps
  // (inside: all must hold, outside: none may) by the longitude/latitude of the location, and
  // intersections evaluated with the data at the data point and time. Null: no mask.
  Json::Value mask_inside;
  Json::Value mask_outside;
  Json::Value mask_intersect;
  bool hasMask() const
  {
    return !mask_inside.isNull() || !mask_outside.isNull() || !mask_intersect.isNull();
  }
};

// True if some cell needs querydata (all but name and time cells)
bool cellsNeedData(const std::vector<Cell>& theCells);

// What a cell draws at a location and time
struct CellData
{
  float value = kFloatMissing;        // the cell value (number, symbol and text cells)
  float direction = kFloatMissing;    // the rotate direction of a symbol cell
  std::optional<std::string> symbol;  // the symbol chosen by a multisymbol cell, if any
  std::string name;                   // the location name of a name cell
  std::string time;                   // the time text of a time cell
};

// The rules of a multisymbol cell for a request
struct MultiCell
{
  ResolvedMultiRules rules;                       // variables resolved
  std::vector<std::optional<std::string>> night;  // per rule, the existing night variant
};

// qdpress draws the night variant when the sun elevation (degrees) is below this
constexpr double night_elevation = -0.83;

// Per request state of the cell evaluation
struct CellContext
{
  std::string layer;  // layer name for error messages, e.g. "Table layer"
  std::string language;
  std::string default_language;
  const NameOverridesMap* names = nullptr;  // press.names, for the time formats
  LocalTimeMode localtime = LocalTimeMode::Product;
  Fmi::DateTime product_day;  // midnight of the valid time's date in the press time zone
  std::string product_tz;
  std::string time_tz;  // default zone of time cells: the table time header tz, else press.tz
  Fmi::TimeZonePtr product_zone;
  std::shared_ptr<NFmiFastQueryInfo> info;
  std::vector<NumberFormat> formats;  // per cell, with the page defaults
  std::vector<MultiCell> multi;       // per cell, empty for other than multisymbol cells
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

// The data of cell theIndex of the layer at the location and time: cellValue, cellDirection, the
// symbol of a multisymbol cell and the display name of the location in the context language
CellData cellData(const Cell& theCell,
                  std::size_t theIndex,
                  const TableLocation& theLocation,
                  const Fmi::DateTime& theTime,
                  const CellContext& theContext);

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
// size) is combined into it and inverted ranges are not warned about (the render does). Throws
// for a missing file or an unknown variable.
ResolvedMultiRules cellMultiRules(const Cell& theCell,
                                  const State& theState,
                                  const std::string& theLayerName,
                                  std::size_t* theHash = nullptr);

// The symbol of a multisymbol cell: the symbol of the first matching rule (none for a null
// symbol), its night variant when it exists and the sun is below night_elevation at the location
// and time, else the missing symbol if no rule matched and a missing value was met
std::optional<std::string> multiSymbol(const Cell& theCell,
                                       const MultiCell& theMulti,
                                       const std::vector<float>& theValues,
                                       const TableLocation& theLocation,
                                       const Fmi::DateTime& theTime);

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

// Add the text or symbol of a cell definition with the data at x + dx, y + dy. A symbol cell
// with a rotate block is rotated by the direction + offset and draws nothing without a direction.
// A multisymbol cell uses the parameter values, a name cell the name, a time cell the time text.
void addCell(CTPP::CDT& theGlobals,
             CTPP::CDT& theGroup,
             State& theState,
             const Cell& theCell,
             const NumberFormat& theFormat,
             const CellContext& theContext,
             double theX,
             double theY,
             const CellData& theData);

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
