// ======================================================================
/*!
 * \brief Greedy word wrapping for the press textblock layer
 */
// ======================================================================

#pragma once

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
// Wrap the text into lines no wider than theWidth as given by theMeasure. Words are packed
// greedily, a word wider than the box gets a line of its own. Paragraphs are separated by blank
// lines and an empty string is emitted between them; a single newline is a space.
std::vector<std::string> wrapText(const std::string& theText,
                                  double theWidth,
                                  const std::function<double(const std::string&)>& theMeasure);

// The paragraphs of a text as wrapText sees them: separated by blank lines, a single newline is a
// space, runs of blanks collapse into one space, blank paragraphs are dropped
std::vector<std::string> splitParagraphs(const std::string& theText);

// The words of a line (a wrapText line split at spaces)
std::vector<std::string> splitWords(const std::string& theLine);

// The x offsets of the words of a line justified to theWidth: the space missing from the width is
// divided evenly between the gaps of the words, as the PostScript widthshow of qdpress paragraph
// texts does. The first word is at 0. A single word, or a line already wider than theWidth, keeps
// the natural spacing.
std::vector<double> justifyWords(const std::vector<std::string>& theWords,
                                 double theWidth,
                                 const std::function<double(const std::string&)>& theMeasure);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
