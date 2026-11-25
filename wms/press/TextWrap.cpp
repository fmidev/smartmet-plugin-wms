#include "press/TextWrap.h"
#include <algorithm>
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

std::vector<std::string> splitParagraphs(const std::string& theText)
{
  std::vector<std::string> ret;
  for (const auto& paragraph : split_paragraphs(theText))
  {
    std::string collapsed;
    std::istringstream words(paragraph);
    std::string word;
    while (words >> word)
    {
      if (!collapsed.empty())
        collapsed += ' ';
      collapsed += word;
    }
    if (!collapsed.empty())
      ret.push_back(collapsed);
  }
  return ret;
}

std::vector<std::string> splitWords(const std::string& theLine)
{
  std::vector<std::string> words;
  std::istringstream in(theLine);
  std::string word;
  while (in >> word)
    words.push_back(word);
  return words;
}

std::vector<double> justifyWords(const std::vector<std::string>& theWords,
                                 double theWidth,
                                 const std::function<double(const std::string&)>& theMeasure)
{
  std::vector<double> offsets;
  if (theWords.empty())
    return offsets;

  // The natural start of word i is the width of the words up to it minus its own width
  std::vector<std::string> prefixes;
  std::string prefix;
  for (const auto& word : theWords)
  {
    if (!prefix.empty())
      prefix += ' ';
    prefix += word;
    prefixes.push_back(prefix);
  }

  const auto n = theWords.size();
  double gap = 0;
  if (n > 1)
    gap = std::max(0.0, (theWidth - theMeasure(prefixes.back())) / static_cast<double>(n - 1));

  offsets.push_back(0);
  for (std::size_t i = 1; i < n; i++)
    offsets.push_back(theMeasure(prefixes[i]) - theMeasure(theWords[i]) +
                      static_cast<double>(i) * gap);
  return offsets;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
