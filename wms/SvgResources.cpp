#include "SvgResources.h"
#include <macgyver/Exception.h>
#include <string_view>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace SvgResources
{
namespace
{
// Split at the separators, an empty last part is dropped
std::vector<std::string> split(const std::string& theString, char theSeparator)
{
  std::vector<std::string> parts;
  std::string part;
  for (const char c : theString)
  {
    if (c == theSeparator)
    {
      parts.push_back(part);
      part.clear();
    }
    else
      part += c;
  }
  if (!part.empty())
    parts.push_back(part);
  return parts;
}

// A non-empty text of ASCII letters, digits and the given punctuation
bool is_plain(const std::string& theText, std::string_view thePunctuation)
{
  if (theText.empty())
    return false;
  for (const char c : theText)
  {
    const bool alnum = ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'));
    if (!alnum && thePunctuation.find(c) == std::string_view::npos)
      return false;
  }
  return true;
}
}  // namespace

bool parseLocalIri(const std::string& theValue,
                   std::string& theName,
                   std::map<std::string, std::string>& theParameters)
{
  if (theValue.size() < 6 || theValue.compare(0, 5, "url(#") != 0 || theValue.back() != ')')
    return false;

  const auto list = split(theValue.substr(5, theValue.size() - 6), '?');
  theName = (list.empty() ? std::string() : list[0]);
  if (list.size() > 1)
  {
    for (const auto& p : split(list[1], '&'))
    {
      // A name without a value is ignored
      const auto param = split(p, '=');
      if (param.size() != 2)
        continue;

      // The values are copied into the SVG as such
      if (!is_plain(param[0], "_-") || !is_plain(param[1], "#.,%+_-"))
        throw Fmi::Exception(BCP,
                             "SVG resource parameter names may contain letters, digits, '_' and "
                             "'-', and values also the characters '#.,%+'");

      theParameters.insert(std::make_pair(param[0], param[1]));
    }
  }
  return true;
}

}  // namespace SvgResources
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
