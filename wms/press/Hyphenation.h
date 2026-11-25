// ======================================================================
/*!
 * \brief Hyphenation for the press textblock layer
 *
 * A hyphenator gives the places where a paragraph may be broken inside a word. "qdpress" is a
 * port of qdpress NFmiHyphenationString (the Finnish rule used also for Swedish and the other
 * languages of the newspaper texts); "none" has no break points.
 *
 * The qdpress rule looks at the characters around a point (spaces, the start and the end of the
 * text), so it is given a whole paragraph, not a word. Called with one word it hyphenates that
 * word as a text of its own.
 */
// ======================================================================

#pragma once

#include <cstddef>
#include <memory>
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
struct HyphenOptions
{
  // qdpress AvoidOrphanSyllables: no point leaving one or two letters next to a word end
  bool avoid_orphans = false;

  // The column is narrow (width / font size < 12): the points near the end of the text are kept,
  // which qdpress drops in wide columns (it wants 8 characters left after a point)
  bool narrow_column = false;
};

class Hyphenator
{
 public:
  virtual ~Hyphenator();

  // The break points of the paragraph, ascending, as byte offsets into the UTF-8 text: a point
  // is a break before that byte, never 0 or the length. A point after a hyphen of the text ("lumi-
  // tai", "pohjois-osa") is included (qdpress also breaks there, except before a digit); a
  // hyphen is printed at the other points only.
  virtual std::vector<std::size_t> points(const std::string& theText,
                                          const HyphenOptions& theOptions) const = 0;
};

// "none" (no points) or "qdpress", anything else throws
std::unique_ptr<Hyphenator> makeHyphenator(const std::string& theName);

// The hyphenation marks of qdpress alone, as byte offsets: the points of the qdpress rule without
// the points after hyphens that the text has. For the tests against NFmiHyphenationString.
std::vector<std::size_t> qdpressMarks(const std::string& theText, const HyphenOptions& theOptions);

// qdpress narrow column rule: the column is narrower than 12 font sizes
bool isNarrowColumn(double theWidth, double theFontSize);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
