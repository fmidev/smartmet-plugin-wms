// ======================================================================
/*!
 * \brief The qdpress paragraph fitter of the press textblock layer
 *
 * The line fitting rule of the qdpress paragraph macro (Paragraph in startEpsTavu3.ps): words are
 * added to a line while they fit. A word that does not fit is first tested against the tolerance:
 * a line that misses at most the tolerance of its width is output as it is. Otherwise the word is
 * broken at the last hyphenation point whose prefix and a hyphen still fit, the line is output with
 * the hyphen and the rest of the word starts the next line; a word without a fitting point moves
 * to the next line. A first word wider than the line is accepted whole.
 *
 * fitLine is the decision for one line over abstract items (words in the classic layout, ICU
 * segments in the unicode layout); fitParagraph is the classic layout of one paragraph of words.
 * With tolerance 0 and no hyphenator the result is a greedy word wrap.
 */
// ======================================================================

#pragma once

#include "press/Hyphenation.h"
#include "press/UnicodeLayout.h"
#include <cstddef>
#include <functional>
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
struct FitOptions
{
  double tolerance = 0;  // a line missing at most this much width is output as it is
  double indent = 0;     // the first line of a paragraph starts this much later
  const Hyphenator* hyphenator = nullptr;  // none: words are not broken
  HyphenOptions hyphen;
};

// The items a line is made of
struct FitItems
{
  std::size_t count = 0;

  // The text of item i
  std::function<std::string(std::size_t)> text;

  // The hyphenation points of item i, ascending byte offsets into its text (never 0 or the length)
  std::function<std::vector<std::size_t>(std::size_t)> points;

  // The width of the items [first, next) in a line, followed (after a space, unless next == first) by
  // theTail when that is not empty
  std::function<double(std::size_t first, std::size_t next, const std::string& tail)> width;
};

struct LineFit
{
  std::size_t next = 0;  // the line has the items [first, next) whole
  bool split = false;    // and ends with the part of item `next` before `offset`
  std::size_t offset = 0;
  bool hyphen = false;  // a hyphen is printed after the part (not when the text has one there)

  // The first hyphenation point of the item that did not fit (byte offset, 0 = none): qdpress
  // does not put it back, so the rest of the word (or the word moved down) has no point there.
  // Only for a point where a hyphen is printed (a hyphen of the text stays a point).
  std::size_t dropped = 0;
};

// The items of the line that starts with item `first`, which has theAvail width
LineFit fitLine(const FitItems& theItems, std::size_t first, double theAvail, double theTolerance);

struct FittedLine
{
  std::vector<std::string> words;  // the last one has the hyphen of a broken word
  double offset = 0;               // start of the line from the start of its span (indent)
  double avail = 0;                // width of the line from its start: the span less the indent
};

// The span of the lines; theFirstLine is the index of the first line of the paragraph in its block
using LineSpanFn = LineSpan;

// Lay out one paragraph of words separated by single spaces. theMeasure gives the width of a text.
std::vector<FittedLine> fitParagraph(const std::string& theParagraph,
                                     const std::function<double(const std::string&)>& theMeasure,
                                     const LineSpanFn& theSpan,
                                     std::size_t theFirstLine,
                                     const FitOptions& theOptions);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
