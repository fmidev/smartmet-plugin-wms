#include "press/UnicodeLayout.h"
#include "press/TimeFormat.h"
#include <macgyver/Exception.h>
#include <unicode/brkiter.h>
#include <unicode/locid.h>
#include <unicode/ubidi.h>
#include <unicode/unistr.h>
#include <algorithm>
#include <memory>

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
    while (seg.end > seg.start && theText[seg.end - 1] == u' ')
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

std::string utf8(const icu::UnicodeString& theText, int32_t theStart, int32_t theEnd)
{
  std::string ret;
  theText.tempSubStringBetween(theStart, theEnd).toUTF8String(ret);
  return ret;
}

struct BidiDeleter
{
  void operator()(UBiDi* p) const { ubidi_close(p); }
};
using BidiPtr = std::unique_ptr<UBiDi, BidiDeleter>;

// A piece of a line in visual order, with the number of spaces that follow it logically
struct VisualPiece
{
  std::string text;
  double width = 0;
  int32_t begin = 0;  // logical start in the paragraph
  int spaces = 0;
  bool rtl = false;
};
}  // namespace

std::vector<Segment> lineBreakSegments(const std::string& theParagraph, const std::string& theTag)
{
  const auto text = icu::UnicodeString::fromUTF8(theParagraph);
  std::vector<Segment> ret;
  for (const auto& seg : segmentsOf(text, theTag))
    ret.push_back(Segment{utf8(text, seg.start, seg.end), utf8(text, seg.end, seg.space_end)});
  return ret;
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

  std::vector<LaidLine> lines;

  const auto text = icu::UnicodeString::fromUTF8(theParagraph);
  const auto segs = segmentsOf(text, theTag);
  if (segs.empty())
    return lines;

  // Paragraph direction and the bidi levels
  BidiPtr para(ubidi_open());
  UErrorCode status = U_ZERO_ERROR;
  const UBiDiLevel level = (theDirection == Direction::Ltr
                                ? UBIDI_LTR
                                : (theDirection == Direction::Rtl ? UBIDI_RTL : UBIDI_DEFAULT_LTR));
  ubidi_setPara(para.get(), text.getBuffer(), text.length(), level, nullptr, &status);
  if (U_FAILURE(status))
    throw Fmi::Exception(BCP, "ICU bidi analysis failed").addParameter("tag", theTag);
  const bool para_rtl = (ubidi_getParaLevel(para.get()) & 1) != 0;

  const double space_width = theMeasure(" ");
  const auto count = segs.size();
  std::vector<double> widths(count);
  for (std::size_t i = 0; i < count; ++i)
    widths[i] = theMeasure(utf8(text, segs[i].start, segs[i].end));
  const auto spaces_after = [&](std::size_t i) { return segs[i].space_end - segs[i].end; };

  // Greedy wrapping over the segments
  std::size_t first = 0;
  while (first < count)
  {
    const auto span = theSpan(theFirstLine + lines.size());
    const double avail = span.second - span.first;

    double natural = widths[first];
    std::size_t next = first + 1;
    while (next < count)
    {
      const double add = spaces_after(next - 1) * space_width + widths[next];
      if (natural + add > avail + 1e-9)
        break;
      natural += add;
      ++next;
    }
    const bool last_line = (next == count);

    // The line's pieces in visual order
    BidiPtr line_bidi(ubidi_open());
    ubidi_setLine(para.get(), segs[first].start, segs[next - 1].space_end, line_bidi.get(), &status);
    if (U_FAILURE(status))
      throw Fmi::Exception(BCP, "ICU bidi line analysis failed").addParameter("tag", theTag);

    std::vector<VisualPiece> visual;
    const int32_t runs = ubidi_countRuns(line_bidi.get(), &status);
    for (int32_t r = 0; r < runs; ++r)
    {
      int32_t log_start = 0;
      int32_t len = 0;
      const bool rtl = (ubidi_getVisualRun(line_bidi.get(), r, &log_start, &len) == UBIDI_RTL);
      const int32_t a = segs[first].start + log_start;
      const int32_t b = a + len;

      std::vector<VisualPiece> run;
      for (std::size_t s = first; s < next; ++s)
      {
        const int32_t from = std::max(a, segs[s].start);
        const int32_t to = std::min(b, segs[s].end);
        if (from >= to)
          continue;
        VisualPiece piece;
        piece.text = utf8(text, from, to);
        piece.begin = from;
        piece.rtl = rtl;
        piece.spaces = (to == segs[s].end && s + 1 < next) ? spaces_after(s) : 0;
        run.push_back(piece);
      }
      if (rtl)
        std::reverse(run.begin(), run.end());
      visual.insert(visual.end(), run.begin(), run.end());
    }

    // Widths of the pieces (a segment split by a bidi run boundary is measured per part)
    for (auto& piece : visual)
      piece.width = theMeasure(piece.text);

    // The gap between two neighbours is the spaces after the one that comes first in the text
    const auto gap_spaces = [&visual](std::size_t i)
    {
      const auto& a = visual[i];
      const auto& b = visual[i + 1];
      return (a.begin < b.begin ? a : b).spaces;
    };
    double total = 0;
    int total_spaces = 0;
    for (std::size_t i = 0; i < visual.size(); ++i)
    {
      total += visual[i].width;
      if (i + 1 < visual.size())
      {
        total += gap_spaces(i) * space_width;
        total_spaces += gap_spaces(i);
      }
    }

    // Alignment
    double extra_per_space = 0;
    double extra_per_gap = 0;
    double left = span.first;
    const bool justify = (theAlign == "justify" && !last_line && visual.size() > 1 && total < avail);
    if (justify)
    {
      const double extra = avail - total;
      if (total_spaces > 0)
        extra_per_space = extra / total_spaces;
      else
        extra_per_gap = extra / static_cast<double>(visual.size() - 1);
    }
    else if (theAlign == "right" || (theAlign == "start" && para_rtl) ||
             (theAlign == "justify" && para_rtl))
      left = span.second - total;

    LaidLine laid;
    laid.rtl = para_rtl;
    double cursor = left;
    for (std::size_t i = 0; i < visual.size(); ++i)
    {
      Piece piece;
      piece.text = visual[i].text;
      piece.rtl = visual[i].rtl;
      piece.x = piece.rtl ? cursor + visual[i].width : cursor;
      laid.pieces.push_back(piece);
      cursor += visual[i].width;
      if (i + 1 < visual.size())
        cursor += gap_spaces(i) * (space_width + extra_per_space) + extra_per_gap;
    }
    lines.push_back(std::move(laid));
    first = next;
  }
  return lines;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
