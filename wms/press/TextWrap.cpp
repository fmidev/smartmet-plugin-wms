#include "press/TextWrap.h"
#include <sstream>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
namespace
{
std::vector<std::string> split_paragraphs(const std::string& theText)
{
  std::vector<std::string> paragraphs;
  std::string current;
  std::istringstream in(theText);
  std::string line;
  while (std::getline(in, line))
  {
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    const bool blank = (line.find_first_not_of(" \t") == std::string::npos);
    if (blank)
    {
      if (!current.empty())
        paragraphs.push_back(current);
      current.clear();
      paragraphs.emplace_back();  // separator
    }
    else
    {
      if (!current.empty())
        current += ' ';
      current += line;
    }
  }
  if (!current.empty())
    paragraphs.push_back(current);
  return paragraphs;
}
}  // namespace

std::vector<std::string> wrapText(const std::string& theText,
                                  double theWidth,
                                  const std::function<double(const std::string&)>& theMeasure)
{
  std::vector<std::string> lines;

  // Drop blank lines at the ends and collapse runs of blank lines into one separator
  auto paragraphs = split_paragraphs(theText);
  bool first = true;
  bool pending_blank = false;
  for (const auto& paragraph : paragraphs)
  {
    if (paragraph.find_first_not_of(" \t") == std::string::npos)
    {
      pending_blank = !first;
      continue;
    }
    if (pending_blank)
      lines.emplace_back();
    pending_blank = false;
    first = false;

    std::istringstream words(paragraph);
    std::string word;
    std::string line;
    while (words >> word)
    {
      if (line.empty())
        line = word;
      else if (theMeasure(line + " " + word) <= theWidth)
        line += " " + word;
      else
      {
        lines.push_back(line);
        line = word;
      }
    }
    lines.push_back(line);
  }
  return lines;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
