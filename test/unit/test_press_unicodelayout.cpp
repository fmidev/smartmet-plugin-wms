// ======================================================================
// Unit tests for the press unicode text layout (ICU breaks, bidi, wrapping, justification)
// with a fake measurer: every code point is 10 units wide.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressUnicodeLayoutTest
#include <boost/test/unit_test.hpp>

#include "press/Hyphenation.h"
#include "press/ParagraphFitter.h"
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

BOOST_AUTO_TEST_CASE(paragraph_separator_does_not_throw)
{
  // U+2029 inside a paragraph used to make ubidi_setLine throw
  const auto lines = layoutParagraph("abc\xE2\x80\xA9" "def ghi", "en", Direction::Auto, "start",
                                     span(0, 1000), fake, 0);
  BOOST_REQUIRE_EQUAL(lines.size(), 1u);
  BOOST_CHECK((texts(lines[0]) == std::vector<std::string>{"abc", "def", "ghi"}));
  // NEL, VT, FF and the file separators are spaces too
  for (const char* sep : {"\xC2\x85", "\x0B", "\x0C", "\x1C", "\x1E"})
  {
    const auto l = layoutParagraph(std::string("abc") + sep + "def", "en", Direction::Auto, "start",
                                   span(0, 1000), fake, 0);
    BOOST_REQUIRE_EQUAL(l.size(), 1u);
    BOOST_CHECK_EQUAL(l[0].pieces.size(), 2u);
  }
}

BOOST_AUTO_TEST_CASE(line_separator_forces_break)
{
  const auto lines = layoutParagraph("ab cd\xE2\x80\xA8" "ef", "en", Direction::Ltr, "justify",
                                     span(0, 1000), fake, 0);
  BOOST_REQUIRE_EQUAL(lines.size(), 2u);
  BOOST_CHECK((texts(lines[0]) == std::vector<std::string>{"ab", "cd"}));
  BOOST_CHECK_CLOSE(lines[0].pieces[1].x, 30, 1e-9);  // not justified: it is a last line
  BOOST_CHECK((texts(lines[1]) == std::vector<std::string>{"ef"}));
}

BOOST_AUTO_TEST_CASE(gaps_from_actual_whitespace)
{
  // The Arabic glued to the Latin has no space between them visually
  const auto lines =
      layoutParagraph("xx أب جدabc yy", "en", Direction::Ltr, "start", span(0, 1000), fake, 0);
  BOOST_REQUIRE_EQUAL(lines.size(), 1u);
  const std::vector<std::string> expect{"xx", "جد", "أب", "abc", "yy"};
  BOOST_REQUIRE(texts(lines[0]) == expect);
  const auto& p = lines[0].pieces;
  BOOST_CHECK_CLOSE(p[0].x, 0, 1e-9);
  BOOST_CHECK_CLOSE(p[1].x, 30 + 20, 1e-9);  // right edge of a left-to-right placed rtl piece
  BOOST_CHECK_CLOSE(p[2].x, 60 + 20, 1e-9);
  BOOST_CHECK_CLOSE(p[3].x, 80, 1e-9);       // abc directly after أب
  BOOST_CHECK_CLOSE(p[4].x, 80 + 30 + 10, 1e-9);
}

BOOST_AUTO_TEST_CASE(bidi_controls_not_in_pieces)
{
  const auto lines = layoutParagraph("abc \xE2\x80\xAB" "أب cd\xE2\x80\xAC ef", "en", Direction::Ltr,
                                     "start", span(0, 1000), fake, 0);
  BOOST_REQUIRE_EQUAL(lines.size(), 1u);
  for (const auto& piece : lines[0].pieces)
  {
    BOOST_CHECK(!piece.text.empty());
    BOOST_CHECK(piece.text.find("\xE2\x80\xAB") == std::string::npos);
    BOOST_CHECK(piece.text.find("\xE2\x80\xAC") == std::string::npos);
  }
}

BOOST_AUTO_TEST_CASE(ideographic_space_is_trailing)
{
  const auto segs = lineBreakSegments("文\xE3\x80\x80" "字", "zh-Hans");
  BOOST_REQUIRE(segs.size() >= 2);
  BOOST_CHECK_EQUAL(segs[0].text, "文");
  BOOST_CHECK_EQUAL(segs[0].trailing_spaces, "\xE3\x80\x80");
  const auto lines = layoutParagraph("文\xE3\x80\x80" "字", "zh-Hans", Direction::Ltr, "right",
                                     span(0, 100), fake, 0);
  BOOST_REQUIRE_EQUAL(lines.size(), 1u);
  BOOST_CHECK_CLOSE(lines[0].pieces.back().x + 10, 100, 1e-9);  // ends at the right edge
}

BOOST_AUTO_TEST_CASE(split_unicode_paragraphs)
{
  using V = std::vector<std::string>;
  BOOST_CHECK(splitUnicodeParagraphs("\n\naa  bb\ncc\n\n\n\tdd\t ee \n\n") == (V{"aa bb cc", "dd ee"}));
  BOOST_CHECK(splitUnicodeParagraphs(" \n \n").empty());
  BOOST_CHECK(splitUnicodeParagraphs("aa\xE2\x80\xA9" "bb") == (V{"aa", "bb"}));
  BOOST_CHECK(splitUnicodeParagraphs("aa\xC2\x85" "bb") == (V{"aa bb"}));
  // A newline between two characters of a script without spaces is removed
  BOOST_CHECK(splitUnicodeParagraphs("天气\n晴朗") == (V{"天气晴朗"}));
  BOOST_CHECK(splitUnicodeParagraphs("ภาษา\nไทย") == (V{"ภาษาไทย"}));
  BOOST_CHECK(splitUnicodeParagraphs("天气\nabc") == (V{"天气 abc"}));
  BOOST_CHECK(splitUnicodeParagraphs("abc\n天气") == (V{"abc 天气"}));
  BOOST_CHECK(splitUnicodeParagraphs("كتب\nأحمد") == (V{"كتب أحمد"}));
}

BOOST_AUTO_TEST_CASE(needs_unicode_layout_by_script)
{
  BOOST_CHECK(!needsUnicodeLayout("Huomenna on pilvistä, 5 °C ≤ 10 mm & tuuli"));
  BOOST_CHECK(!needsUnicodeLayout("Привет мир"));
  BOOST_CHECK(!needsUnicodeLayout("Ελληνικά"));
  BOOST_CHECK(!needsUnicodeLayout("Amanhã nublado."));
  BOOST_CHECK(needsUnicodeLayout("天气"));
  BOOST_CHECK(needsUnicodeLayout("ไทย"));
  BOOST_CHECK(needsUnicodeLayout("שלום"));
  BOOST_CHECK(needsUnicodeLayout("hello مرحبا"));
  BOOST_CHECK(needsUnicodeLayout("नमस्ते"));
}

// ----------------------------------------------------------------------
// qdpress paragraph rules (ParagraphFitter.h) in the unicode layout
// ----------------------------------------------------------------------

namespace
{
std::vector<std::string> lineTexts(const std::vector<LaidLine>& lines)
{
  std::vector<std::string> ret;
  for (const auto& line : lines)
  {
    std::string s;
    for (const auto& piece : line.pieces)
      s += (s.empty() ? "" : " ") + piece.text;
    ret.push_back(s);
  }
  return ret;
}
}  // namespace

BOOST_AUTO_TEST_CASE(fit_defaults_are_the_greedy_wrap)
{
  const std::string text = "aa bb cc dd ee ff gg hh";
  const auto plain = layoutParagraph(text, "en", Direction::Ltr, "start", span(0, 100), fake, 0);
  FitOptions options;
  const auto fitted =
      layoutParagraph(text, "en", Direction::Ltr, "start", span(0, 100), fake, 0, &options);
  BOOST_CHECK(lineTexts(plain) == lineTexts(fitted));
  for (std::size_t i = 0; i < plain.size(); ++i)
    for (std::size_t k = 0; k < plain[i].pieces.size(); ++k)
      BOOST_CHECK_EQUAL(plain[i].pieces[k].x, fitted[i].pieces[k].x);
}

BOOST_AUTO_TEST_CASE(fit_hyphenates_a_segment_and_indents)
{
  const auto hyphenator = makeHyphenator("qdpress");
  FitOptions options;
  options.hyphenator = hyphenator.get();
  options.hyphen.narrow_column = true;
  options.indent = 20;
  // 10 units per character, 110 wide: the first line has 90 (indent 20). "Sataa " is 60, then
  // "lumisadetta" breaks at the last fitting point: "lumi-" (50) is too wide, "lu-" (30) fits
  const auto lines = layoutParagraph(
      "Sataa lumisadetta kovasti", "fi", Direction::Ltr, "start", span(0, 110), fake, 0, &options);
  const auto t = lineTexts(lines);
  BOOST_REQUIRE(t.size() >= 2);
  BOOST_CHECK_EQUAL(t[0], "Sataa lu-");
  BOOST_CHECK_EQUAL(lines[0].pieces[0].x, 20);
  BOOST_CHECK(t[1].substr(0, 2) == "mi");
  BOOST_CHECK_EQUAL(lines[1].pieces[0].x, 0);
}

BOOST_AUTO_TEST_CASE(fit_tolerance_keeps_the_word_whole)
{
  const auto hyphenator = makeHyphenator("qdpress");
  FitOptions options;
  options.hyphenator = hyphenator.get();
  options.hyphen.narrow_column = true;
  options.tolerance = 30;
  // "aaa bbb" is 70 of 100: it misses 30 <= tolerance, the next word is not hyphenated
  const auto lines = layoutParagraph(
      "aaa bbb vesisadetta", "fi", Direction::Ltr, "start", span(0, 100), fake, 0, &options);
  BOOST_CHECK_EQUAL(lineTexts(lines)[0], "aaa bbb");
}

BOOST_AUTO_TEST_CASE(fit_with_hyphenation_breaks_at_spaces_only)
{
  const auto hyphenator = makeHyphenator("qdpress");
  FitOptions options;
  options.hyphenator = hyphenator.get();
  options.hyphen.narrow_column = true;
  // ICU would break "m/s" after the slash; "ab m/s" is 60 wide, the line 55: m/s moves down whole
  const auto lines =
      layoutParagraph("ab m/s", "sv", Direction::Ltr, "start", span(0, 55), fake, 0, &options);
  const auto t = lineTexts(lines);
  BOOST_REQUIRE(t.size() == 2);
  BOOST_CHECK_EQUAL(t[0], "ab");
  BOOST_CHECK_EQUAL(t[1], "m/s");
  // Without the hyphenator the ICU opportunity is used
  const auto plain = layoutParagraph("ab m/s", "sv", Direction::Ltr, "start", span(0, 55), fake, 0);
  BOOST_CHECK(lineTexts(plain)[0] != "ab");
}

BOOST_AUTO_TEST_CASE(fit_with_hyphenation_keeps_icu_breaks_in_spaceless_scripts)
{
  const auto hyphenator = makeHyphenator("qdpress");
  FitOptions options;
  options.hyphenator = hyphenator.get();
  // The Thai and the CJK text (10 units a code point) wrap in a narrow span as without it
  for (const char* text : {thai, cjk})
  {
    const auto plain = layoutParagraph(text, "th", Direction::Ltr, "start", span(0, 100), fake, 0);
    const auto fitted =
        layoutParagraph(text, "th", Direction::Ltr, "start", span(0, 100), fake, 0, &options);
    BOOST_CHECK(fitted.size() > 1);
    BOOST_CHECK(lineTexts(plain) == lineTexts(fitted));
  }
}
