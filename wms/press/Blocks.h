// ======================================================================
/*!
 * \brief Helpers of the press blocks and superblocks that need no server state
 *
 * - area presets (customer areas/<name>.json) and symbol-set mappings
 *   (customer symbols/<set>/mapping.json): parsing and validation
 * - the shape2ps smoothing rule of docs/press-layers.md 9.8
 * - superblock definitions (customer superblocks/<name>.json): parameter checking, the
 *   substitution of $name / ${name} in the values and the qid prefixing
 *
 * Everything works on Json::Value so that it can be unit tested without a server.
 */
// ======================================================================

#pragma once

#include <json/json.h>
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
namespace Press
{
// ----------------------------------------------------------------------
// Customer files
// ----------------------------------------------------------------------

// Validate a name or a path relative to the customer directory: not empty, no leading '/', no
// '..', no empty or '.' components and only letters, digits and "_-./" (the what is used in the
// error message)
void checkBlockName(const std::string& theName, const std::string& theWhat);

// Customer relative paths: areas/<name>.json, superblocks/<name>.json,
// symbols/<set>/mapping.json. The names are validated.
std::string areaFile(const std::string& theName);
std::string superBlockFile(const std::string& theName);
std::string symbolMappingFile(const std::string& theSet);

// Read and parse a JSON file. Throws naming the file if it cannot be read or parsed.
Json::Value readJsonFile(const std::string& thePath);

// ----------------------------------------------------------------------
// Area presets
// ----------------------------------------------------------------------

struct AreaPreset
{
  Json::Value projection;  // crs, bboxcrs, cx, cy, resolution | x1, y1, x2, y2 (no xsize, ysize)
  std::string grid_producer;
  double grid_cell_m = 0;  // 0: not given
};

// A preset file or an inline area: {"projection": {...}, "grid": {"producer", "cell_m"}}, or an
// object that is the projection itself. The name is used in error messages.
AreaPreset parseArea(const Json::Value& theJson, const std::string& theName);

// The projection of the preset for a block of the given size in page points
Json::Value areaProjection(const AreaPreset& theArea, double theWidth, double theHeight);

// ----------------------------------------------------------------------
// Symbol-set mappings
// ----------------------------------------------------------------------

struct SymbolMapping
{
  std::string parameter = "WeatherSymbol3";
  std::vector<std::pair<double, std::string>> values;  // ascending value, symbol name in the set
  std::optional<double> scale;
};

SymbolMapping parseSymbolMapping(const Json::Value& theJson, const std::string& theSet);

// The symbols array of a symbol cell: [{"value": v, "symbol": "<set>/<name>"}, ...]
Json::Value symbolCellEntries(const SymbolMapping& theMapping, const std::string& theSet);

// ----------------------------------------------------------------------
// Smoothing of the shape2ps maps (docs/press-layers.md 9.8)
// ----------------------------------------------------------------------

struct BoxSmoother
{
  int radius = 0;
  int passes = 0;
};

// The per-axis variance (px^2) of the PseudoGaussian weight a^2 / (a^2 + (f d)^2), d <= a
double pseudoGaussianVariance(double theFactor, double theRadius);

// The box smoother of the rule: the smallest passes in 2..4 with an integer radius whose variance
// is within 15 % of the target, else the closest; none when the target is below 0.5 cells^2.
// theCellPixels is the grid cell size in output pixels.
std::optional<BoxSmoother> shape2psSmoother(double theVariancePx2, double theCellPixels);

// Metres per pixel of a projected area for the given view size: from x1..x2 or from resolution
// (km per pixel). Throws for areas it cannot compute (geographic or by centre without resolution).
double areaMetresPerPixel(const Json::Value& theProjection);

// ----------------------------------------------------------------------
// Superblocks
// ----------------------------------------------------------------------

struct SuperParameter
{
  std::string type;  // int, number, string, bool, object
  bool has_default = false;
  Json::Value default_value;
  std::string label;
  Json::Value choices;  // array or null
  std::optional<double> min;
  std::optional<double> max;
};

struct SuperBlockDefinition
{
  std::string title;
  std::string description;
  std::map<std::string, SuperParameter> parameters;
  std::optional<double> width;
  std::optional<double> height;
  Json::Value layers;  // array
};

SuperBlockDefinition parseSuperBlock(const Json::Value& theJson, const std::string& theName);

// The values of all parameters: the given settings checked against the declarations, the defaults
// for the others. Unknown settings, wrong types, values outside choices/min/max and a missing
// setting without default throw, naming the superblock and the setting.
Json::Value resolveSettings(const SuperBlockDefinition& theDefinition,
                            const Json::Value& theSettings,
                            const std::string& theName);

// A copy of the template where a string value exactly "$name" is replaced by the typed value of
// the parameter and "${name}" inside a longer string by its text. Object keys are never touched.
// An unknown parameter name throws.
//
// A template that is an array is a list of parts (and so is every "layers" array in it): a part
// with "repeat": {"over": "$array", "as": "town", "dx": 10, "dy": 0} is instantiated once per
// element of the array parameter. In the copy "$town.<member>" / "${town.<member>}" are the members
// of the element (an unknown member throws), "$town" the element and "$town_index" its 0-based
// index; every qid of the copy gets ".<i>" and the copy is moved by (i*dx, i*dy) by a group around
// it (none if both are 0). dx and dy are numbers or "$name" of number parameters, default 0. An
// empty array gives no copies. Repeats do not nest: a repeat inside a repeated part throws.
Json::Value substituteParameters(const Json::Value& theTemplate,
                                 const Json::Value& theValues,
                                 const std::string& theName);

// Prefix every qid of the layers array and of the arrays nested in "layers" with "<prefix>.".
// A layer without qid gets none.
void prefixQids(Json::Value& theLayers, const std::string& thePrefix);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
