#include "press/UnicodeLayout.h"
#include "press/IcuLocale.h"
#include "press/ParagraphFitter.h"
#include "press/TimeFormat.h"
#include <macgyver/Exception.h>
#include <unicode/brkiter.h>
#include <unicode/locid.h>
#include <unicode/uchar.h>
#include <unicode/uscript.h>
#include <unicode/ubidi.h>
#include <unicode/unistr.h>
#include <algorithm>
#include <memory>
#include <set>
#include <unordered_map>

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
// The root locale for tags ICU or our parser does not accept: the break rules are those of the
// script, a locale only tailors them
icu::Locale localeOf(const std::string& theTag)
{
  try
  {
    UErrorCode status = U_ZERO_ERROR;
    auto locale = localeForLanguageTag(canonicalTag(theTag), status);
    if (U_SUCCESS(status) && !locale.isBogus())
      return locale;
  }
  catch (...)
  {
  }
  return icu::Locale::getRoot();
}

// Trailing spaces of a segment: the space and the ideographic space
bool isTrailingSpace(char16_t c)
{
  return c == u' ' || c == 0x3000;
}

// Embedding, override and isolate controls: analysed, not drawn
bool isBidiControl(char16_t c)
{
  return (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069);
}

// A script written without spaces between words
bool isSpacelessChar(UChar32 c)
{
  static const UScriptCode scripts[] = {USCRIPT_HAN,
                                        USCRIPT_HIRAGANA,
                                        USCRIPT_KATAKANA,
                                        USCRIPT_THAI,
                                        USCRIPT_LAO,
                                        USCRIPT_KHMER,
                                        USCRIPT_MYANMAR};
  for (auto script : scripts)
    if (uscript_hasScript(c, script))
      return true;
  return false;
}

// A segment in UTF-16 units of the paragraph: [start, end) is the text, [end, space_end) the
// trailing spaces
struct Seg
{
  int32_t start = 0;
  int32_t end = 0;
  int32_t space_end = 0;
  bool hyphen = false;  // a hyphen is drawn after the segment (a word broken at a hyphenation point)
};

std::vector<Seg> segmentsOf(const icu::UnicodeString& theText, const std::string& theTag)
{
  std::vector<Seg> segs;
  if (theText.isEmpty())
    return segs;

  UErrorCode status = U_ZERO_ERROR;
  std::unique_ptr<icu::BreakIterator> breaker(
      icu::BreakIterator::createLineInstance(localeOf(theTag), status));
  if (U_FAILURE(status) || !breaker)
    throw Fmi::Exception(BCP, "Creating the ICU line break iterator failed")
        .addParameter("tag", theTag);
  breaker->setText(theText);

  int32_t prev = breaker->first();
  for (int32_t pos = breaker->next(); pos != icu::BreakIterator::DONE; pos = breaker->next())
  {
    Seg seg;
    seg.start = prev;
    seg.space_end = pos;
    seg.end = pos;
    while (seg.end > seg.start && isTrailingSpace(theText[seg.end - 1]))
      --seg.end;
    prev = pos;
    if (seg.end == seg.start)
    {
      // Only spaces (leading ones): they belong to the segment before
      if (!segs.empty())
        segs.back().space_end = seg.space_end;
      continue;
    }
    segs.push_back(seg);
  }
  return segs;
}

// UTF-8 of the range without the bidi controls
std::string utf8(const icu::UnicodeString& theText, int32_t theStart, int32_t theEnd)
{
  icu::UnicodeString s;
  for (int32_t i = theStart; i < theEnd; ++i)
    if (!isBidiControl(theText[i]))
      s.append(theText[i]);
  std::string ret;
  s.toUTF8String(ret);
  return ret;
}

struct BidiDeleter
{
  void operator()(UBiDi* p) const { ubidi_close(p); }
};
using BidiPtr = std::unique_ptr<UBiDi, BidiDeleter>;

// Widths are measured once per text within a paragraph
class CachedMeasure
{
 public:
  explicit CachedMeasure(const Measure& theMeasure) : itsMeasure(theMeasure) {}
  double operator()(const std::string& s)
  {
    const auto it = itsCache.find(s);
    if (it != itsCache.end())
      return it->second;
    const double w = itsMeasure(s);
    itsCache.emplace(s, w);
    return w;
  }

 private:
  const Measure& itsMeasure;
  std::unordered_map<std::string, double> itsCache;
};

// A drawn item of a line in visual order: a piece of text or a run of spaces
struct Item
{
  std::string text;
  double width = 0;
  int spaces = 0;  // number of space characters, 0 for a piece
  bool rtl = false;
};

// Lay out one text without forced line breaks. theLevel is the explicit paragraph level.
std::vector<LaidLine> layoutPart(const icu::UnicodeString& theText,
                                 const std::string& theTag,
                                 UBiDiLevel theLevel,
                                 const std::string& theAlign,
                                 const LineSpan& theSpan,
                                 CachedMeasure& theMeasure,
                                 std::size_t theFirstLine,
                                 const FitOptions* theFit,
                                 bool theFirstPart)
{
  std::vector<LaidLine> lines;
  auto segs = segmentsOf(theText, theTag);
  if (segs.empty())
    return lines;

  // With the qdpress hyphenation a line breaks at spaces and at hyphenation points only, not at
  // the other ICU opportunities (after "/", an en dash, ...): the segments without a space after
  // them are joined to the next one
  if (theFit != nullptr && theFit->hyphenator != nullptr)
  {
    std::vector<Seg> joined;
    for (const auto& seg : segs)
    {
      // (not in the scripts written without spaces, where the ICU breaks are the only ones)
      if (!joined.empty() && joined.back().end == joined.back().space_end &&
          !isSpacelessChar(theText.char32At(theText.getChar32Start(joined.back().end - 1))) &&
          !isSpacelessChar(theText.char32At(seg.start)))
      {
        joined.back().end = seg.end;
        joined.back().space_end = seg.space_end;
      }
      else
        joined.push_back(seg);
    }
    segs = std::move(joined);
  }

  BidiPtr para(ubidi_open());
  UErrorCode status = U_ZERO_ERROR;
  ubidi_setPara(para.get(), theText.getBuffer(), theText.length(), theLevel, nullptr, &status);
  if (U_FAILURE(status))
    throw Fmi::Exception(BCP, "ICU bidi analysis failed").addParameter("tag", theTag);
  const bool para_rtl = (ubidi_getParaLevel(para.get()) & 1) != 0;

  auto count = segs.size();
  std::vector<double> widths(count);
  std::vector<double> space_widths(count, 0.0);
  for (std::size_t i = 0; i < count; ++i)
  {
    widths[i] = theMeasure(utf8(theText, segs[i].start, segs[i].end));
    if (segs[i].space_end > segs[i].end)
      space_widths[i] = theMeasure(utf8(theText, segs[i].end, segs[i].space_end));
  }

  // The hyphenation points of the text as UTF-16 indexes; those that did not fit are dropped
  std::vector<int32_t> hyphen_points;
  std::set<int32_t> dropped_points;
  if (theFit != nullptr && theFit->hyphenator != nullptr)
  {
    const auto text8 = utf8(theText, 0, theText.length());
    std::unordered_map<std::size_t, int32_t> index_of;
    std::size_t offset = 0;
    for (int32_t i = 0; i < theText.length(); ++i)
    {
      const char16_t c = theText[i];
      if (isBidiControl(c) || U16_IS_TRAIL(c))
        continue;
      index_of[offset] = i;
      offset += utf8(theText, i, i + (U16_IS_LEAD(c) ? 2 : 1)).size();
    }
    for (auto p : theFit->hyphenator->points(text8, theFit->hyphen))
    {
      const auto it = index_of.find(p);
      if (it != index_of.end())
        hyphen_points.push_back(it->second);
    }
  }

  // The items of the line made of the segments [first, next) in visual order. The trailing spaces
  // of the last segment are not drawn. Returns the width of the items.
  const auto build = [&](std::size_t first, std::size_t next, std::vector<Item>& items)
  {
    items.clear();
    BidiPtr line_bidi(ubidi_open());
    UErrorCode st = U_ZERO_ERROR;
    ubidi_setLine(para.get(), segs[first].start, segs[next - 1].space_end, line_bidi.get(), &st);
    if (U_FAILURE(st))
      throw Fmi::Exception(BCP, "ICU bidi line analysis failed").addParameter("tag", theTag);

    const int32_t runs = ubidi_countRuns(line_bidi.get(), &st);
    for (int32_t r = 0; r < runs; ++r)
    {
      int32_t log_start = 0;
      int32_t len = 0;
      const bool rtl = (ubidi_getVisualRun(line_bidi.get(), r, &log_start, &len) == UBIDI_RTL);
      const int32_t a = segs[first].start + log_start;
      const int32_t b = a + len;

      std::vector<Item> run;
      for (std::size_t s = first; s < next; ++s)
      {
        int32_t from = std::max(a, segs[s].start);
        int32_t to = std::min(b, segs[s].end);
        if (from < to)
        {
          Item item;
          item.text = utf8(theText, from, to);
          item.rtl = rtl;
          if (segs[s].hyphen && to == segs[s].end)
            item.text += '-';
          if (!item.text.empty())
            run.push_back(item);
        }
        if (s + 1 < next)
        {
          from = std::max(a, segs[s].end);
          to = std::min(b, segs[s].space_end);
          if (from < to)
          {
            Item item;
            item.text = utf8(theText, from, to);
            item.spaces = to - from;
            item.rtl = rtl;
            run.push_back(item);
          }
        }
      }
      if (rtl)
        std::reverse(run.begin(), run.end());
      items.insert(items.end(), run.begin(), run.end());
    }

    double total = 0;
    for (auto& item : items)
    {
      item.width = theMeasure(item.text);
      total += item.width;
    }
    return total;
  };

  const bool fitting = (theFit != nullptr && (theFit->tolerance != 0 || theFit->hyphenator != nullptr));

  std::size_t first = 0;
  while (first < count)
  {
    auto span = theSpan(theFirstLine + lines.size());
    if (theFit != nullptr && theFirstPart && lines.empty() && theFit->indent != 0)
    {
      // The first line of the paragraph starts the indent later, from the right in an RTL paragraph
      if (para_rtl)
        span.second -= theFit->indent;
      else
        span.first += theFit->indent;
    }
    const double avail = span.second - span.first;

    // Greedy wrapping over the segments, then checked with the widths that are drawn
    std::size_t next = first + 1;
    bool split_done = false;
    std::size_t split_index = 0;
    Seg orig_seg;
    double orig_width = 0;
    double orig_space = 0;

    if (!fitting)
    {
      double natural = widths[first];
      while (next < count)
      {
        const double add = space_widths[next - 1] + widths[next];
        if (natural + add > avail + 1e-9)
          break;
        natural += add;
        ++next;
      }
    }
    else
    {
      FitItems fit_items;
      fit_items.count = count;
      fit_items.text = [&](std::size_t i) { return utf8(theText, segs[i].start, segs[i].end); };
      if (!hyphen_points.empty())
        fit_items.points = [&](std::size_t i)
        {
          std::vector<std::size_t> ret;
          for (auto pt : hyphen_points)
            if (pt > segs[i].start && pt < segs[i].end && dropped_points.count(pt) == 0)
              ret.push_back(utf8(theText, segs[i].start, pt).size());
          return ret;
        };
      fit_items.width = [&](std::size_t f, std::size_t n, const std::string& tail)
      {
        if (n <= f)
          return theMeasure(tail);
        double t = widths[f];
        for (std::size_t i = f + 1; i < n; ++i)
          t += space_widths[i - 1] + widths[i];
        if (!tail.empty())
          t += space_widths[n - 1] + theMeasure(tail);
        return t;
      };

      const auto fit = fitLine(fit_items, first, avail + 1e-9, theFit->tolerance);
      next = fit.next;
      if (fit.dropped != 0)
      {
        for (auto pt : hyphen_points)
          if (pt > segs[fit.next].start && pt < segs[fit.next].end &&
              utf8(theText, segs[fit.next].start, pt).size() == fit.dropped)
            dropped_points.insert(pt);
      }
      if (fit.split)
      {
        // Split the segment: the part before the point with a hyphen, then the rest
        const auto n = fit.next;
        orig_seg = segs[n];
        orig_width = widths[n];
        orig_space = space_widths[n];
        int32_t mid = orig_seg.start;
        for (auto pt : hyphen_points)
          if (pt > orig_seg.start && pt < orig_seg.end &&
              utf8(theText, orig_seg.start, pt).size() == fit.offset)
            mid = pt;

        Seg a = orig_seg;
        a.end = a.space_end = mid;
        a.hyphen = fit.hyphen;
        Seg b = orig_seg;
        b.start = mid;
        const double wa =
            theMeasure(utf8(theText, a.start, a.end) + (fit.hyphen ? std::string("-") : ""));
        const double wb = theMeasure(utf8(theText, b.start, b.end));
        segs[n] = a;
        segs.insert(segs.begin() + static_cast<std::ptrdiff_t>(n) + 1, b);
        widths[n] = wa;
        widths.insert(widths.begin() + static_cast<std::ptrdiff_t>(n) + 1, wb);
        space_widths[n] = 0;
        space_widths.insert(space_widths.begin() + static_cast<std::ptrdiff_t>(n) + 1, orig_space);
        count = segs.size();
        split_done = true;
        split_index = n;
        next = n + 1;
      }
    }

    std::vector<Item> items;
    double total = build(first, next, items);
    if (split_done && total > avail + 1e-9)
    {
      // The drawn widths disagree with the estimate: do not break the segment
      segs[split_index] = orig_seg;
      segs.erase(segs.begin() + static_cast<std::ptrdiff_t>(split_index) + 1);
      widths[split_index] = orig_width;
      widths.erase(widths.begin() + static_cast<std::ptrdiff_t>(split_index) + 1);
      space_widths[split_index] = orig_space;
      space_widths.erase(space_widths.begin() + static_cast<std::ptrdiff_t>(split_index) + 1);
      count = segs.size();
      next = std::max(split_index, first + 1);
      total = build(first, next, items);
    }
    while (total > avail + 1e-9 && next - first > 1)
    {
      --next;
      total = build(first, next, items);
    }
    const bool last_line = (next == count);

    // Alignment
    int space_chars = 0;
    for (const auto& item : items)
      space_chars += item.spaces;

    double extra_per_space = 0;
    double extra_per_gap = 0;
    double left = span.first;
    const bool justify = (theAlign == "justify" && !last_line && total < avail &&
                          (space_chars > 0 || items.size() > 1));
    if (justify)
    {
      const double extra = avail - total;
      if (space_chars > 0)
        extra_per_space = extra / space_chars;
      else
        extra_per_gap = extra / static_cast<double>(items.size() - 1);
    }
    else if (theAlign == "right" || (theAlign == "start" && para_rtl) ||
             (theAlign == "justify" && para_rtl))
      left = span.second - total;

    LaidLine laid;
    laid.rtl = para_rtl;
    double cursor = left;
    for (std::size_t i = 0; i < items.size(); ++i)
    {
      const auto& item = items[i];
      if (item.spaces == 0)
      {
        Piece piece;
        piece.text = item.text;
        piece.rtl = item.rtl;
        piece.x = item.rtl ? cursor + item.width : cursor;
        laid.pieces.push_back(piece);
      }
      cursor += item.width + item.spaces * extra_per_space;
      if (i + 1 < items.size())
        cursor += extra_per_gap;
    }
    lines.push_back(std::move(laid));
    first = next;
  }
  return lines;
}
}  // namespace

std::vector<Segment> lineBreakSegments(const std::string& theParagraph, const std::string& theTag)
{
  const auto text = icu::UnicodeString::fromUTF8(theParagraph);
  std::vector<Segment> ret;
  for (const auto& seg : segmentsOf(text, theTag))
    ret.push_back(Segment{utf8(text, seg.start, seg.end), utf8(text, seg.end, seg.space_end)});
  return ret;
}

std::vector<std::string> splitUnicodeParagraphs(const std::string& theText)
{
  const auto in = icu::UnicodeString::fromUTF8(theText);

  // Normalise the separators
  icu::UnicodeString norm;
  for (int32_t i = 0; i < in.length(); ++i)
  {
    const char16_t c = in[i];
    if (c == 0x2029 || (c >= 0x1C && c <= 0x1E))
      norm.append(u"\n\n");
    else if (c == 0x85 || c == 0x0B || c == 0x0C)
      norm.append(u' ');
    else if (c != u'\r')
      norm.append(c);
  }

  std::vector<std::string> ret;
  icu::UnicodeString current;
  bool have = false;
  const auto flush = [&]()
  {
    if (have)
    {
      std::string s;
      current.toUTF8String(s);
      ret.push_back(s);
    }
    current.remove();
    have = false;
  };

  int32_t pos = 0;
  while (pos <= norm.length())
  {
    int32_t end = norm.indexOf(u'\n', pos);
    if (end < 0)
      end = norm.length();

    // Collapse runs of blanks and trim
    icu::UnicodeString line;
    bool blank_pending = false;
    for (int32_t i = pos; i < end; ++i)
    {
      const char16_t c = norm[i];
      if (c == u' ' || c == u'\t')
        blank_pending = true;
      else
      {
        if (blank_pending && !line.isEmpty())
          line.append(u' ');
        blank_pending = false;
        line.append(c);
      }
    }

    if (line.isEmpty())
      flush();
    else if (!have)
    {
      current = line;
      have = true;
    }
    else
    {
      // A newline between two characters of a script without spaces is removed
      const auto last = current.char32At(current.moveIndex32(current.length(), -1));
      if (!(isSpacelessChar(last) && isSpacelessChar(line.char32At(0))))
        current.append(u' ');
      current.append(line);
    }
    pos = end + 1;
  }
  flush();
  return ret;
}

bool needsUnicodeLayout(const std::string& theText)
{
  const auto text = icu::UnicodeString::fromUTF8(theText);
  for (int32_t i = 0; i < text.length();)
  {
    const UChar32 c = text.char32At(i);
    i += U16_LENGTH(c);
    UErrorCode status = U_ZERO_ERROR;
    const auto script = uscript_getScript(c, &status);
    if (U_SUCCESS(status) && script != USCRIPT_LATIN && script != USCRIPT_GREEK &&
        script != USCRIPT_CYRILLIC && script != USCRIPT_COMMON && script != USCRIPT_INHERITED)
      return true;
    const auto dir = u_charDirection(c);
    if (dir == U_RIGHT_TO_LEFT || dir == U_RIGHT_TO_LEFT_ARABIC)
      return true;
  }
  return false;
}

std::vector<LaidLine> layoutParagraph(const std::string& theParagraph,
                                      const std::string& theTag,
                                      Direction theDirection,
                                      const std::string& theAlign,
                                      const LineSpan& theSpan,
                                      const Measure& theMeasure,
                                      std::size_t theFirstLine,
                                      const FitOptions* theFit)
{
  if (theAlign != "start" && theAlign != "left" && theAlign != "right" && theAlign != "justify")
    throw Fmi::Exception(BCP, "Unknown text alignment").addParameter("align", theAlign);

  // Paragraph and line separators other than U+2028 are spaces here
  auto text = icu::UnicodeString::fromUTF8(theParagraph);
  for (int32_t i = 0; i < text.length(); ++i)
  {
    const char16_t c = text[i];
    if (c == 0x2029 || (c >= 0x1C && c <= 0x1E) || c == 0x85 || c == 0x0B || c == 0x0C)
      text.setCharAt(i, u' ');
  }

  // The direction is resolved once for the whole paragraph
  UBiDiLevel level = (theDirection == Direction::Ltr ? UBIDI_LTR : UBIDI_RTL);
  if (theDirection == Direction::Auto)
  {
    BidiPtr whole(ubidi_open());
    UErrorCode status = U_ZERO_ERROR;
    ubidi_setPara(whole.get(), text.getBuffer(), text.length(), UBIDI_DEFAULT_LTR, nullptr, &status);
    if (U_FAILURE(status))
      throw Fmi::Exception(BCP, "ICU bidi analysis failed").addParameter("tag", theTag);
    level = static_cast<UBiDiLevel>(ubidi_getParaLevel(whole.get()) & 1);
  }

  CachedMeasure measure(theMeasure);
  std::vector<LaidLine> lines;

  // U+2028 forces a line break
  int32_t pos = 0;
  while (pos <= text.length())
  {
    int32_t end = text.indexOf(static_cast<char16_t>(0x2028), pos);
    if (end < 0)
      end = text.length();
    const auto part = text.tempSubStringBetween(pos, end);
    auto laid = layoutPart(part,
                           theTag,
                           level,
                           theAlign,
                           theSpan,
                           measure,
                           theFirstLine + lines.size(),
                           theFit,
                           pos == 0);
    if (laid.empty())
    {
      if (end < text.length() || pos > 0)
        lines.emplace_back();  // a blank line
    }
    else
      lines.insert(lines.end(), laid.begin(), laid.end());
    pos = end + 1;
  }
  return lines;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
