#include "press/ParagraphFitter.h"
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
LineFit fitLine(const FitItems& theItems, std::size_t first, double theAvail, double theTolerance)
{
  LineFit ret;
  std::size_t n = first;
  while (n < theItems.count)
  {
    if (theItems.width(first, n + 1, std::string()) <= theAvail)
    {
      ++n;
      continue;
    }

    // Item n does not fit. A line close enough to the margin is output as it is.
    if (n > first && theAvail - theItems.width(first, n, std::string()) <= theTolerance)
      break;

    // The last point of the item whose prefix (and a hyphen) fits
    if (theItems.points)
    {
      const auto text = theItems.text(n);
      bool found = false;
      std::size_t best = 0;
      bool best_hyphen = false;
      std::size_t failed = 0;
      for (auto p : theItems.points(n))
      {
        if (p == 0 || p >= text.size())
          continue;
        const bool dash = (text[p - 1] == '-');
        const auto tail = text.substr(0, p) + (dash ? "" : "-");
        if (theItems.width(first, n, tail) > theAvail)
        {
          if (!dash)
            failed = p;
          break;
        }
        found = true;
        best = p;
        best_hyphen = !dash;
      }
      if (found)
      {
        ret.next = n;
        ret.split = true;
        ret.offset = best;
        ret.hyphen = best_hyphen;
        ret.dropped = failed;
        return ret;
      }
      if (n > first)
        ret.dropped = failed;
    }

    // No point: the item moves to the next line, a first item wider than the line is accepted
    if (n == first)
      ++n;
    break;
  }
  ret.next = n;
  return ret;
}

std::vector<FittedLine> fitParagraph(const std::string& theParagraph,
                                     const std::function<double(const std::string&)>& theMeasure,
                                     const LineSpanFn& theSpan,
                                     std::size_t theFirstLine,
                                     const FitOptions& theOptions)
{
  std::vector<std::string> words;
  {
    std::istringstream in(theParagraph);
    std::string word;
    while (in >> word)
      words.push_back(word);
  }

  std::vector<FittedLine> lines;
  if (words.empty())
    return lines;

  // The hyphenation points of the words, from those of the paragraph
  std::vector<std::vector<std::size_t>> points(words.size());
  if (theOptions.hyphenator != nullptr)
  {
    std::string text;
    std::vector<std::size_t> starts;
    for (const auto& word : words)
    {
      if (!text.empty())
        text += ' ';
      starts.push_back(text.size());
      text += word;
    }
    const auto all = theOptions.hyphenator->points(text, theOptions.hyphen);
    std::size_t w = 0;
    for (auto p : all)
    {
      while (w + 1 < words.size() && starts[w + 1] <= p)
        ++w;
      if (p > starts[w] && p < starts[w] + words[w].size())
        points[w].push_back(p - starts[w]);
    }
  }

  FitItems items;
  items.count = words.size();
  items.text = [&](std::size_t i) { return words[i]; };
  if (theOptions.hyphenator != nullptr)
    items.points = [&](std::size_t i) { return points[i]; };
  items.width = [&](std::size_t first, std::size_t next, const std::string& tail)
  {
    std::string s;
    for (std::size_t i = first; i < next; ++i)
    {
      if (!s.empty())
        s += ' ';
      s += words[i];
    }
    if (!tail.empty())
    {
      if (!s.empty())
        s += ' ';
      s += tail;
    }
    return s.empty() ? 0.0 : theMeasure(s);
  };

  std::size_t first = 0;
  while (first < words.size())
  {
    const auto span = theSpan(theFirstLine + lines.size());
    FittedLine line;
    line.offset = lines.empty() ? theOptions.indent : 0.0;
    line.avail = span.second - span.first - line.offset;

    const auto fit = fitLine(items, first, line.avail, theOptions.tolerance);
    for (std::size_t i = first; i < fit.next; ++i)
      line.words.push_back(words[i]);

    if (fit.split)
    {
      const auto& word = words[fit.next];
      line.words.push_back(word.substr(0, fit.offset) + (fit.hyphen ? "-" : ""));

      // The rest of the word is the next item
      std::vector<std::size_t> rest;
      for (auto p : points[fit.next])
        if (p > fit.offset && p != fit.dropped)
          rest.push_back(p - fit.offset);
      words[fit.next] = word.substr(fit.offset);
      points[fit.next] = rest;
      first = fit.next;
    }
    else
    {
      // A word that moved down loses the point that did not fit
      if (fit.dropped != 0 && fit.next < words.size())
      {
        auto& pts = points[fit.next];
        pts.erase(std::remove(pts.begin(), pts.end(), fit.dropped), pts.end());
      }
      first = fit.next;
    }
    lines.push_back(std::move(line));
  }
  return lines;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
