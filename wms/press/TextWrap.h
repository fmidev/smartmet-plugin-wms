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

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
