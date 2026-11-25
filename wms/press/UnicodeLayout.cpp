#include "press/UnicodeLayout.h"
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
    auto locale = icu::Locale::forLanguageTag(canonicalTag(theTag), status);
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
                                 std::size_t theFirstLine)
{
  std::vector<LaidLine> lines;
  const auto segs = segmentsOf(theText, theTag);
  if (segs.empty())
    return lines;

  BidiPtr para(ubidi_open());
  UErrorCode status = U_ZERO_ERROR;
  ubidi_setPara(para.get(), theText.getBuffer(), theText.length(), theLevel, nullptr, &status);
  if (U_FAILURE(status))
    throw Fmi::Exception(BCP, "ICU bidi analysis failed").addParameter("tag", theTag);
  const bool para_rtl = (ubidi_getParaLevel(para.get()) & 1) != 0;

  const auto count = segs.size();
  std::vector<double> widths(count);
  std::vector<double> space_widths(count, 0.0);
  for (std::size_t i = 0; i < count; ++i)
  {
    widths[i] = theMeasure(utf8(theText, segs[i].start, segs[i].end));
    if (segs[i].space_end > segs[i].end)
      space_widths[i] = theMeasure(utf8(theText, segs[i].end, segs[i].space_end));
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

  std::size_t first = 0;
  while (first < count)
  {
    const auto span = theSpan(theFirstLine + lines.size());
    const double avail = span.second - span.first;

    // Greedy wrapping over the segments, then checked with the widths that are drawn
    double natural = widths[first];
    std::size_t next = first + 1;
    while (next < count)
    {
      const double add = space_widths[next - 1] + widths[next];
      if (natural + add > avail + 1e-9)
        break;
      natural += add;
      ++next;
    }

    std::vector<Item> items;
    double total = build(first, next, items);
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
                                      std::size_t theFirstLine)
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
    auto laid = layoutPart(part, theTag, level, theAlign, theSpan, measure, theFirstLine + lines.size());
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
