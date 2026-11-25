// ======================================================================
// Unit tests for the press unicode text layout (ICU breaks, bidi, wrapping, justification)
// with a fake measurer: every code point is 10 units wide.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressUnicodeLayoutTest
#include <boost/test/unit_test.hpp>

#include "press/UnicodeLayout.h"
#include <numeric>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
std::size_t codePoints(const std::string& s)
{
  std::size_t n = 0;
  for (unsigned char c : s)
    if ((c & 0xC0) != 0x80)
      ++n;
  return n;
}

double fake(const std::string& s)
{
  return 10.0 * static_cast<double>(codePoints(s));
}

LineSpan span(double x0, double x1)
{
  return [x0, x1](std::size_t) { return std::make_pair(x0, x1); };
}

std::vector<std::string> texts(const LaidLine& line)
{
  std::vector<std::string> ret;
  for (const auto& p : line.pieces)
    ret.push_back(p.text);
  return ret;
}

const char* thai = "ภาษาไทยเป็นภาษาที่ไม่มีช่องว่างระหว่างคำ";
const char* cjk = "每个字都可以换行每个字都可以换行";
// "wrote Ahmad 25 a message word here" with a number and a Latin word inside
const char* arabic = "كتب أحمد 25 رسالة word هنا";
}  // namespace

BOOST_AUTO_TEST_CASE(thai_segments)
{
  const auto segs = lineBreakSegments(thai, "th");
  BOOST_CHECK(segs.size() > 1);
  std::string joined;
  for (const auto& s : segs)
    joined += s.text + s.trailing_spaces;
  BOOST_CHECK_EQUAL(joined, thai);
}

BOOST_AUTO_TEST_CASE(cjk_segments)
{
  const auto segs = lineBreakSegments(cjk, "zh-Hans");
  BOOST_CHECK(segs.size() > 4);
  std::string joined;
  for (const auto& s : segs)
    joined += s.text + s.trailing_spaces;
  BOOST_CHECK_EQUAL(joined, cjk);
}

BOOST_AUTO_TEST_CASE(latin_segments_keep_spaces_apart)
{
  const auto segs = lineBreakSegments("aa  bb cc", "en");
  BOOST_REQUIRE_EQUAL(segs.size(), 3u);
  BOOST_CHECK_EQUAL(segs[0].text, "aa");
  BOOST_CHECK_EQUAL(segs[0].trailing_spaces, "  ");
  BOOST_CHECK_EQUAL(segs[2].trailing_spaces, "");
}

BOOST_AUTO_TEST_CASE(greedy_wrap)
{
  // 10 units per character, width 50: "aa bb" is 50
  const auto lines =
      layoutParagraph("aa bb cc dd", "en", Direction::Ltr, "start", span(0, 50), fake, 0);
  BOOST_REQUIRE_EQUAL(lines.size(), 2u);
  BOOST_CHECK((texts(lines[0]) == std::vector<std::string>{"aa", "bb"}));
  BOOST_CHECK((texts(lines[1]) == std::vector<std::string>{"cc", "dd"}));
  BOOST_CHECK_CLOSE(lines[0].pieces[0].x, 0, 1e-9);
  BOOST_CHECK_CLOSE(lines[0].pieces[1].x, 30, 1e-9);
}

BOOST_AUTO_TEST_CASE(overlong_segment_own_line)
{
  const auto lines =
      layoutParagraph("aa bbbbbbbbbbbb cc", "en", Direction::Ltr, "start", span(0, 50), fake, 0);
  BOOST_REQUIRE_EQUAL(lines.size(), 3u);
  BOOST_CHECK_EQUAL(lines[1].pieces[0].text, "bbbbbbbbbbbb");
}

BOOST_AUTO_TEST_CASE(thai_wraps_within_width)
{
  const double width = 100;
  const auto lines = layoutParagraph(thai, "th", Direction::Auto, "start", span(0, width), fake, 0);
  BOOST_CHECK(lines.size() > 1);
  for (const auto& line : lines)
  {
    double right = 0;
    for (const auto& p : line.pieces)
      right = std::max(right, p.x + fake(p.text));
    BOOST_CHECK_LE(right, width + 1e-9);
  }
}

BOOST_AUTO_TEST_CASE(bidi_mixed_line)
{
  const auto lines = layoutParagraph(arabic, "ar", Direction::Auto, "start", span(0, 1000), fake, 0);
  BOOST_REQUIRE_EQUAL(lines.size(), 1u);
  BOOST_CHECK(lines[0].rtl);
  const std::vector<std::string> expect{"هنا", "word", "رسالة", "25", "أحمد", "كتب"};
  BOOST_CHECK(texts(lines[0]) == expect);
  const std::vector<bool> rtl{true, false, true, false, true, true};
  for (std::size_t i = 0; i < rtl.size(); ++i)
    BOOST_CHECK_MESSAGE(lines[0].pieces[i].rtl == rtl[i], "piece " << i);
  // A right-to-left paragraph starts at the right edge: the rightmost piece ends at x1
  BOOST_CHECK_CLOSE(lines[0].pieces.back().x, 1000, 1e-9);
  // The Latin word and the number are left-to-right pieces anchored at their left edge: the piece
  // sequence does not overlap
  for (std::size_t i = 0; i + 1 < lines[0].pieces.size(); ++i)
  {
    const auto& a = lines[0].pieces[i];
    const auto& b = lines[0].pieces[i + 1];
    const double a_right = a.rtl ? a.x : a.x + fake(a.text);
    const double b_left = b.rtl ? b.x - fake(b.text) : b.x;
    BOOST_CHECK_LE(a_right, b_left + 1e-9);
  }
}

BOOST_AUTO_TEST_CASE(rtl_start_is_right)
{
  const auto rtl = layoutParagraph("كتب أحمد", "ar", Direction::Auto, "start", span(0, 100), fake, 0);
  BOOST_REQUIRE_EQUAL(rtl.size(), 1u);
  BOOST_CHECK_CLOSE(rtl[0].pieces.back().x, 100, 1e-9);  // right edge of the last visual piece

  const auto left = layoutParagraph("كتب أحمد", "ar", Direction::Auto, "left", span(0, 100), fake, 0);
  BOOST_CHECK_CLOSE(left[0].pieces.front().x, 0 + fake("أحمد"), 1e-9);

  const auto ltr = layoutParagraph("ab cd", "en", Direction::Ltr, "right", span(0, 100), fake, 0);
  BOOST_CHECK_CLOSE(ltr[0].pieces.back().x, 100 - 20, 1e-9);
  const auto ltr_start = layoutParagraph("ab cd", "en", Direction::Ltr, "start", span(0, 100), fake, 0);
  BOOST_CHECK_CLOSE(ltr_start[0].pieces.front().x, 0, 1e-9);

  // Forced direction
  const auto forced = layoutParagraph("ab cd", "en", Direction::Rtl, "start", span(0, 100), fake, 0);
  BOOST_CHECK(forced[0].rtl);
}

BOOST_AUTO_TEST_CASE(justify_spaces)
{
  // width 80: "aa bb" (50) then "cc": the first line is stretched, the gap gets the 30 missing
  const auto lines =
      layoutParagraph("aa bb cc", "en", Direction::Ltr, "justify", span(10, 60), fake, 0);
  BOOST_REQUIRE_EQUAL(lines.size(), 2u);
  // Line 1: "aa bb" is exactly 50 wide: nothing to add. Make it need stretching:
  const auto l2 = layoutParagraph("aa bb cc", "en", Direction::Ltr, "justify", span(0, 70), fake, 0);
  BOOST_REQUIRE_EQUAL(l2.size(), 2u);  // "aa bb" 50, + " cc" = 80 > 70
  BOOST_CHECK_CLOSE(l2[0].pieces[0].x, 0, 1e-9);
  BOOST_CHECK_CLOSE(l2[0].pieces[1].x, 70 - 20, 1e-9);  // last piece ends at x1
  BOOST_CHECK_CLOSE(l2[1].pieces[0].x, 0, 1e-9);        // last line start-aligned
}

BOOST_AUTO_TEST_CASE(justify_cjk_gaps)
{
  // 8 characters per line would be 80; width 75 fits 7 characters = 70, 5 missing spread on gaps
  const auto lines = layoutParagraph(cjk, "zh-Hans", Direction::Ltr, "justify", span(0, 75), fake, 0);
  BOOST_REQUIRE(lines.size() >= 2);
  const auto& first = lines[0];
  BOOST_REQUIRE(first.pieces.size() > 1);
  // The first line's last piece ends at the right edge
  const auto& last_piece = first.pieces.back();
  BOOST_CHECK_CLOSE(last_piece.x + fake(last_piece.text), 75, 1e-6);
  // Gaps are equal and positive
  const double gap0 = first.pieces[1].x - (first.pieces[0].x + fake(first.pieces[0].text));
  BOOST_CHECK(gap0 > 0);
  for (std::size_t i = 1; i + 1 < first.pieces.size(); ++i)
  {
    const double gap = first.pieces[i + 1].x - (first.pieces[i].x + fake(first.pieces[i].text));
    BOOST_CHECK_CLOSE(gap, gap0, 1e-6);
  }
}

BOOST_AUTO_TEST_CASE(last_line_start_aligned)
{
  const auto lines =
      layoutParagraph("aa bb cc dd ee", "en", Direction::Ltr, "justify", span(0, 70), fake, 0);
  BOOST_REQUIRE(lines.size() >= 2);
  const auto& last = lines.back();
  BOOST_CHECK_CLOSE(last.pieces.front().x, 0, 1e-9);
  if (last.pieces.size() > 1)
    BOOST_CHECK_CLOSE(last.pieces[1].x, 30, 1e-9);  // natural spacing
}

BOOST_AUTO_TEST_CASE(auto_direction_per_paragraph)
{
  const auto ar = layoutParagraph("كتب أحمد", "ar", Direction::Auto, "start", span(0, 100), fake, 0);
  const auto en = layoutParagraph("hello world", "en", Direction::Auto, "start", span(0, 100), fake, 3);
  BOOST_CHECK(ar[0].rtl);
  BOOST_CHECK(!en[0].rtl);
  BOOST_CHECK_CLOSE(ar[0].pieces.back().x, 100, 1e-9);
  BOOST_CHECK_CLOSE(en[0].pieces.front().x, 0, 1e-9);
}

BOOST_AUTO_TEST_CASE(line_span_gets_line_index)
{
  std::vector<std::size_t> seen;
  const LineSpan s = [&seen](std::size_t line)
  {
    seen.push_back(line);
    return std::make_pair(0.0, 20.0);
  };
  layoutParagraph("aa bb cc", "en", Direction::Ltr, "start", s, fake, 7);
  BOOST_CHECK((seen == std::vector<std::size_t>{7, 8, 9}));
}

BOOST_AUTO_TEST_CASE(invalid_align_throws)
{
  BOOST_CHECK_THROW(layoutParagraph("aa", "en", Direction::Ltr, "center", span(0, 50), fake, 0),
                    std::exception);
}
