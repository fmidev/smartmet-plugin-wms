// ======================================================================
/*!
 * \brief Press page geometry: trim size, bleed and crop marks
 *
 * All values are stored in points (1/72 inch). The SVG root is the trim size plus the bleed on
 * every side; layer coordinates are page points measured from the trim corner, which the
 * generator achieves by wrapping the page content in a translate(bleed,bleed) group.
 */
// ======================================================================

#pragma once

#include <json/forwards.h>
#include <cstddef>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
struct PageGeometry
{
  double trim_width = 0;   // points
  double trim_height = 0;  // points
  double bleed = 0;        // points, on every side
  bool crop_marks = false;

  double totalWidth() const { return trim_width + 2 * bleed; }
  double totalHeight() const { return trim_height + 2 * bleed; }
};

// Convert a length in "mm" or "pt" to points, throws for other units
double toPoints(double theValue, const std::string& theUnit);

// Parse the press.page block {width, height, unit, bleed, crop_marks}; throws on errors
PageGeometry parsePage(const Json::Value& theJson);

std::size_t hashValue(const PageGeometry& thePage);

// Number as used in the SVG: at most 4 decimals, no trailing zeros
std::string formatPoints(double theValue);

// Start tag of the group translating the page content by the bleed
std::string translateOpen(const PageGeometry& thePage);

// The eight crop mark lines in SVG root coordinates, empty if crop_marks is false
std::string cropMarks(const PageGeometry& thePage);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
