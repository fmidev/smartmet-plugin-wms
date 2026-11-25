// ======================================================================
/*!
 * \brief Unicode text layout for the press textblock layer
 *
 * ICU line break opportunities (also for scripts without spaces) and bidirectional order, greedy
 * wrapping over the segments, justification. The widths come from a measurer given by the caller
 * (pango in the plugin, a fake one in the unit tests), so this module is pure.
 *
 * A paragraph is cut into segments at the line break opportunities. A line is a run of whole
 * segments; its visual order comes from the ICU bidi algorithm and every output piece is one
 * segment (or the part of one inside a bidi run) with its own position and direction.
 */
// ======================================================================

#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
struct FitOptions;  // ParagraphFitter.h

struct Segment
{
  std::string text;             // the segment without its trailing spaces
  std::string trailing_spaces;  // the spaces after it (belong to the segment before them)
};

// The paragraph cut at the ICU line break opportunities of the language tag (UAX #14 with ICU's
// dictionaries for Thai, Lao, Khmer, Myanmar and CJK)
std::vector<Segment> lineBreakSegments(const std::string& theParagraph, const std::string& theTag);

// The paragraphs of a text for layoutParagraph: blank lines (and U+2029, U+001C..U+001E) separate
// paragraphs, a single newline is a space (CSS segment break transformation) except between two
// characters of a script without spaces (Han, Hiragana, Katakana, Thai, Lao, Khmer, Myanmar), where
// it is removed; U+0085, VT and FF are spaces; runs of blanks collapse; U+2028 is kept (forced line
// break in layoutParagraph). Blank paragraphs are dropped.
std::vector<std::string> splitUnicodeParagraphs(const std::string& theText);

// True if the text needs the unicode layout: it contains a character of a script other than Latin,
// Greek, Cyrillic, Common and Inherited, or a strong right-to-left character
bool needsUnicodeLayout(const std::string& theText);

enum class Direction
{
  Auto,
  Ltr,
  Rtl
};

// A drawn piece: x is the anchor edge, the left edge for left-to-right text and the right edge for
// right-to-left text
struct Piece
{
  std::string text;
  double x = 0;
  bool rtl = false;
};

struct LaidLine
{
  std::vector<Piece> pieces;
  bool rtl = false;  // direction of the paragraph this line belongs to
};

using Measure = std::function<double(const std::string&)>;

// The horizontal span (x0, x1) available to a line; theLine is the index of the line in the text
// block (so that a shape can give every line its own span)
using LineSpan = std::function<std::pair<double, double>(std::size_t theLine)>;

// Lay out one paragraph (no newlines, blank runs already collapsed). Other paragraph and line
// separators are handled: U+2029, U+0085, U+001C..U+001E, VT and FF become spaces, U+2028 forces a
// line break (the line before it is aligned as a last line). The bidi controls U+202A..U+202E and
// U+2066..U+2069 take part in the analysis but are not part of the pieces. Trailing spaces are
// U+0020 and U+3000. theAlign is "start", "left",
// "right" or "justify". theFirstLine is the text block line index of the first line of the
// paragraph (given to theSpan). Wrapping is greedy; a segment wider than the line gets a line of
// its own. Justification fills every line but the last one: the missing width goes to the spaces,
// or to the gaps between the pieces when the line has no spaces; the last line is start aligned.
// Throws for an unknown align.
std::vector<LaidLine> layoutParagraph(const std::string& theParagraph,
                                      const std::string& theTag,
                                      Direction theDirection,
                                      const std::string& theAlign,
                                      const LineSpan& theSpan,
                                      const Measure& theMeasure,
                                      std::size_t theFirstLine,
                                      const FitOptions* theFit = nullptr);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
