// ======================================================================
/*!
 * \brief Font size parsing and text measuring for the press textblock layer
 *
 * Unlike getTextDimension (TextUtility.h) the size may be fractional and the width is not
 * rounded, so that the wrap width matches the rendered text.
 */
// ======================================================================

#pragma once

#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// The default size of a textblock without a font-size attribute, in pixels
constexpr double default_font_size = 10;

// A CSS font size in pixels: a plain number or <n>px, or <n>pt (1pt = 4/3 px). Other units,
// non-positive and unparseable values throw.
double parseFontSize(const std::string& theSize);

struct TextExtents
{
  double width = 0;   // max(ink width, advance)
  double height = 0;  // ink height
};

// Measure the text with cairo. The weight is bold for "bold", "bolder" and numeric weights 600 or
// more, otherwise normal; the style is "italic", "oblique" or normal.
TextExtents measureText(const std::string& theText,
                        const std::string& theFamily,
                        double theSize,
                        const std::string& theStyle,
                        const std::string& theWeight);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
