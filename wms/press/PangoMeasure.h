// ======================================================================
/*!
 * \brief Text measuring with pango for the unicode layout of the press textblock layer
 *
 * Pango with fontconfig is the shaping engine and font fallback librsvg draws with, so the widths
 * agree with the rendering for Arabic, Thai, Devanagari and the rest. Each thread has its own
 * font map and context, so parallel renders do not share any pango state.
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
// The logical advance width of the text in pixels. Weight and style as in measureText (bold,
// bolder or a numeric weight of 600 or more is bold; italic and oblique), the family may be a
// comma separated list. The tag (BCP 47) selects the language specific shaping and fonts.
double pangoWidth(const std::string& theText,
                  const std::string& theFamily,
                  double theSize,
                  const std::string& theStyle,
                  const std::string& theWeight,
                  const std::string& theTag);

// The default line height: 1.2 x (ascent + descent) of the font for the language
double pangoLineHeight(const std::string& theFamily,
                       double theSize,
                       const std::string& theStyle,
                       const std::string& theWeight,
                       const std::string& theTag);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
