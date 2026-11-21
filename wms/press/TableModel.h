// ======================================================================
/*!
 * \brief Pure model of the press table layer: geometry, stripes, cell classes
 */
// ======================================================================

#pragma once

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
namespace Press
{
struct TableLocation
{
  std::string name;
  std::map<std::string, std::string> display;  // per language
  double longitude = 0;
  double latitude = 0;
  std::optional<std::string> tz;

  // The display name in the given language, the name if there is none
  const std::string& displayName(const std::string& theLanguage) const;
};

struct CellRect
{
  double x, y, width, height;
};

struct TableGeometry
{
  double x = 0, y = 0;  // top-left, parent coordinates
  double row_height = 0, column_width = 0;
  double header_column_width = 0, header_row_height = 0;
  bool transpose = false;  // false: rows = locations, columns = times

  CellRect cell(std::size_t theLocation, std::size_t theTime) const;
  CellRect rowHeader(std::size_t theIndex) const;
  CellRect columnHeader(std::size_t theIndex) const;

  // Display row / column of a cell
  std::size_t row(std::size_t theLocation, std::size_t theTime) const;
  std::size_t column(std::size_t theLocation, std::size_t theTime) const;

  // Full width and height of a table with the given number of display rows and columns
  double width(std::size_t theColumns) const;
  double height(std::size_t theRows) const;

  std::size_t hash_value() const;
};

// Row theRow is striped when every > 0, theRow >= offset and (theRow - offset) % every == 0
bool isStriped(std::size_t theRow, int theEvery, int theOffset);

// A class rule matches when all given conditions hold: lolimit <= v < hilimit and
// negative == (the printed value carries a minus sign)
struct ClassRule
{
  std::optional<double> lolimit;
  std::optional<double> hilimit;
  std::optional<bool> negative;
  std::string css_class;

  std::size_t hash_value() const;
};

// The class of the first matching rule, if any. The value must not be missing.
std::optional<std::string> cellClass(const std::vector<ClassRule>& theRules,
                                     double theValue,
                                     bool thePrintsNegative);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
