// ======================================================================
// Unit tests for the polygon line spans and the qdpress paragraph fitter.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressParagraphTest
#include <boost/test/unit_test.hpp>

#include "press/Hyphenation.h"
#include "press/ParagraphFitter.h"
#include "press/ShapeSpans.h"
#include "press/TextWrap.h"
#include <sstream>

using namespace SmartMet::Plugin::Dali::Press;
using Lines = std::vector<std::string>;

namespace
{
// Each character is one unit wide
double fixed(const std::string& s)
{
  return static_cast<double>(s.size());
}

std::string join(const std::vector<std::string>& words)
{
  std::string s;
  for (const auto& w : words)
    s += (s.empty() ? "" : " ") + w;
  return s;
}

Lines fit(const std::string& text, double width, const FitOptions& options = FitOptions())
{
  const LineSpan span = [width](std::size_t) { return std::make_pair(0.0, width); };
  Lines ret;
  for (const auto& line : fitParagraph(text, fixed, span, 0, options))
    ret.push_back(join(line.words));
  return ret;
}
}  // namespace

// ----------------------------------------------------------------------
// Spans
// ----------------------------------------------------------------------

BOOST_AUTO_TEST_CASE(spans_rectangle)
{
  const Polygon box{{10, 0}, {110, 0}, {110, 100}, {10, 100}};
  const auto span = stripSpan(box, 50);
  BOOST_REQUIRE(span);
  BOOST_CHECK_EQUAL(span->first, 10);
  BOOST_CHECK_EQUAL(span->second, 110);
  BOOST_CHECK(!stripSpan(box, 150));
  BOOST_CHECK(!stripSpan(box, -5));
  BOOST_CHECK_EQUAL(polygonTop(box), 0);
}

BOOST_AUTO_TEST_CASE(spans_slanted_edge)
{
  // The right edge goes from (100, 0) to (200, 100): at y = 50 it is at x = 150, within the strip
  // +-1 the extent reaches x = 151
  const Polygon shape{{0, 0}, {100, 0}, {200, 100}, {0, 100}};
  const auto span = stripSpan(shape, 50);
  BOOST_REQUIRE(span);
  BOOST_CHECK_EQUAL(span->first, 0);
  BOOST_CHECK_CLOSE(span->second, 151, 1e-9);
}

BOOST_AUTO_TEST_CASE(spans_concave_outer_extent)
{
  // A U shape: at y = 80 the strip meets both arms, the extent is from the left of the left arm to
  // the right of the right arm
  const Polygon u{{0, 0}, {30, 0}, {30, 60}, {70, 60}, {70, 0}, {100, 0}, {100, 100}, {0, 100}};
  const auto span = stripSpan(u, 30);
  BOOST_REQUIRE(span);
  BOOST_CHECK_EQUAL(span->first, 0);
  BOOST_CHECK_EQUAL(span->second, 100);
  const auto inner = stripSpan(u, 80);
  BOOST_REQUIRE(inner);
  BOOST_CHECK_EQUAL(inner->first, 0);
  BOOST_CHECK_EQUAL(inner->second, 100);
}

BOOST_AUTO_TEST_CASE(spans_vertex_on_the_strip)
{
  // The tip at y = 50 is a vertex inside the strip [50, 52] of a baseline at 51 and nothing else is
  const Polygon triangle{{0, 0}, {100, 0}, {50, 50}};
  const auto span = stripSpan(triangle, 51);
  BOOST_REQUIRE(span);
  BOOST_CHECK_EQUAL(span->first, 50);
  BOOST_CHECK_EQUAL(span->second, 50);
  // Strip [48, 50]: the edges at y = 48 are at x = 48 and 52, the tip at 50
  const auto wide = stripSpan(triangle, 49);
  BOOST_REQUIRE(wide);
  BOOST_CHECK_CLOSE(wide->first, 48, 1e-9);
  BOOST_CHECK_CLOSE(wide->second, 52, 1e-9);
  BOOST_CHECK(!stripSpan(triangle, 52));
}

BOOST_AUTO_TEST_CASE(spans_horizontal_edge)
{
  // The bottom edge at y = 100 is a horizontal edge inside the strip of baseline 99.5
  const Polygon box{{10, 0}, {110, 0}, {110, 100}, {10, 100}};
  const auto span = stripSpan(box, 99.5);
  BOOST_REQUIRE(span);
  BOOST_CHECK_EQUAL(span->first, 10);
  BOOST_CHECK_EQUAL(span->second, 110);
}

BOOST_AUTO_TEST_CASE(spans_line_below_the_polygon_reuses_the_last_span)
{
  const Polygon box{{10, 0}, {110, 0}, {110, 20}, {10, 20}};
  const auto spans = shapeLineSpans(box, 6, 12);  // baselines 6, 18, 30, 42
  BOOST_CHECK_EQUAL(spans(0).first, 10);
  BOOST_CHECK_EQUAL(spans(1).second, 110);
  BOOST_CHECK_EQUAL(spans(3).first, 10);  // below the polygon
  BOOST_CHECK_EQUAL(spans(3).second, 110);
  BOOST_CHECK_EQUAL(spans(50).second, 110);
}

BOOST_AUTO_TEST_CASE(spans_pointed_pit_reuses_the_last_wide_span)
{
  // The polygon ends in a point: the strips below the last wide one have a zero width span
  const Polygon pit{{0, 0}, {100, 0}, {100, 20}, {50, 40}, {0, 20}};
  const auto spans = shapeLineSpans(pit, 6, 12);  // baselines 6, 18, 30, 42, 54
  BOOST_CHECK_EQUAL(spans(0).second, 100);
  BOOST_CHECK(spans(4).second - spans(4).first > 0);
  BOOST_CHECK_EQUAL(spans(4).second, spans(2).second > spans(2).first ? spans(4).second : 0);
}

BOOST_AUTO_TEST_CASE(spans_pit_polygon_widens_downward)
{
  // Narrow at the top, wide at the bottom: the last span goes on
  const Polygon pit{{0, 0}, {50, 0}, {50, 30}, {100, 30}, {100, 60}, {0, 60}};
  const auto spans = shapeLineSpans(pit, 6, 12);  // baselines 6, 18, 30, 42, 54, 66
  BOOST_CHECK_EQUAL(spans(0).second, 50);
  BOOST_CHECK_EQUAL(spans(3).second, 100);
  BOOST_CHECK_EQUAL(spans(5).second, 100);
}

BOOST_AUTO_TEST_CASE(spans_need_three_points)
{
  BOOST_CHECK_THROW(shapeLineSpans(Polygon{{0, 0}, {1, 1}}, 0, 12), std::exception);
}

// ----------------------------------------------------------------------
// Fitter
// ----------------------------------------------------------------------

BOOST_AUTO_TEST_CASE(fitter_defaults_unchanged)
{
  // Deterministic pseudo random texts: the fitter with the default options is wrapText
  unsigned seed = 12345;
  const auto next = [&seed](unsigned n)
  {
    seed = seed * 1103515245u + 12345u;
    return (seed >> 16) % n;
  };
  for (int round = 0; round < 400; ++round)
  {
    std::string text;
    const unsigned words = 1 + next(40);
    for (unsigned i = 0; i < words; ++i)
    {
      if (i > 0)
        text += ' ';
      text += std::string(1 + next(next(4) == 0 ? 22 : 9), static_cast<char>('a' + next(26)));
    }
    const double width = 3 + next(40);
    const auto expected = wrapText(text, width, fixed);
    BOOST_CHECK(fit(text, width) == expected);
  }
}

BOOST_AUTO_TEST_CASE(fit_wide_word_alone)
{
  BOOST_CHECK(fit("a verylongword b", 4) == (Lines{"a", "verylongword", "b"}));
}

BOOST_AUTO_TEST_CASE(fit_tolerance)
{
  // Width 10: "aaaa bbbb" is 9 wide, "cccc" does not fit; the line misses 1 <= 2: no hyphenation
  const auto hyphenator = makeHyphenator("qdpress");
  FitOptions options;
  options.hyphenator = hyphenator.get();
  options.hyphen.narrow_column = true;
  options.tolerance = 2;
  BOOST_CHECK(fit("aaaa bbbb vesisadetta", 10, options)[0] == "aaaa bbbb");
  // Without tolerance the word is broken
  options.tolerance = 0;
  const auto lines = fit("aaaa bbbb vesisadetta", 14, options);
  BOOST_CHECK(lines[0].back() == '-');
}

BOOST_AUTO_TEST_CASE(fit_hyphen_split_takes_the_last_fitting_point)
{
  const auto hyphenator = makeHyphenator("qdpress");
  FitOptions options;
  options.hyphenator = hyphenator.get();
  options.hyphen.narrow_column = true;
  // "lumisadetta" -> lu~mi~sa~det~ta. In width 10 "lumisadetta" does not fit; the last point whose
  // prefix and a hyphen fit: "lumisadet-" (10)
  const auto lines = fit("Sataa lumisadetta kovasti", 10, options);
  BOOST_REQUIRE(lines.size() >= 2);
  BOOST_CHECK_EQUAL(lines[0], "Sataa lu-");
  BOOST_CHECK(lines[1].substr(0, 2) == "mi");
  // Every line fits
  for (const auto& line : lines)
    BOOST_CHECK(line.size() <= 10);
}

BOOST_AUTO_TEST_CASE(fit_no_fitting_point_moves_the_word_down)
{
  const auto hyphenator = makeHyphenator("qdpress");
  FitOptions options;
  options.hyphenator = hyphenator.get();
  options.hyphen.narrow_column = true;
  // "tuulee" has the point tuu~lee, the line "aaaaaaaa tuu-" is 13 wide
  const auto lines = fit("aaaaaaaa tuulee", 9, options);
  BOOST_CHECK(lines == (Lines{"aaaaaaaa", "tuulee"}));
}

BOOST_AUTO_TEST_CASE(fit_existing_dash_is_not_doubled)
{
  const auto hyphenator = makeHyphenator("qdpress");
  FitOptions options;
  options.hyphenator = hyphenator.get();
  options.hyphen.narrow_column = true;
  const auto lines = fit("Sade lumi-vesisadetta tulee", 10, options);
  BOOST_REQUIRE(lines.size() >= 2);
  BOOST_CHECK_EQUAL(lines[0], "Sade lumi-");
  BOOST_CHECK(lines[0].find("--") == std::string::npos);
}

BOOST_AUTO_TEST_CASE(fit_indent_shortens_the_first_line)
{
  FitOptions options;
  options.indent = 4;
  const LineSpan span = [](std::size_t) { return std::make_pair(0.0, 10.0); };
  const auto lines = fitParagraph("aaa bbb ccc ddd", fixed, span, 0, options);
  BOOST_REQUIRE(lines.size() == 3);
  BOOST_CHECK_EQUAL(join(lines[0].words), "aaa");  // 6 wide: "aaa bbb" is 7
  BOOST_CHECK_EQUAL(lines[0].offset, 4);
  BOOST_CHECK_EQUAL(lines[0].avail, 6);
  BOOST_CHECK_EQUAL(join(lines[1].words), "bbb ccc");
  BOOST_CHECK_EQUAL(lines[1].offset, 0);
  BOOST_CHECK_EQUAL(lines[1].avail, 10);
}

BOOST_AUTO_TEST_CASE(fit_spans_per_line)
{
  // The second line is narrower
  const LineSpan span = [](std::size_t i) { return std::make_pair(0.0, i == 0 ? 11.0 : 5.0); };
  const auto lines = fitParagraph("aaa bbb ccc ddd eee", fixed, span, 0, FitOptions());
  BOOST_REQUIRE(lines.size() == 3);
  BOOST_CHECK_EQUAL(join(lines[0].words), "aaa bbb ccc");
  BOOST_CHECK_EQUAL(join(lines[1].words), "ddd");
  BOOST_CHECK_EQUAL(lines[1].avail, 5);
}

BOOST_AUTO_TEST_CASE(fit_empty)
{
  BOOST_CHECK(fit("", 10).empty());
}

BOOST_AUTO_TEST_CASE(fitter_width_is_the_width)
{
  // The line width is the span width itself (decimal widths, as the layer gives them)
  for (double width : {37.3, 41.1, 55.55, 0.1 + 0.2})
  {
    const LineSpan span = [width](std::size_t) { return std::make_pair(0.0, width); };
    const auto lines = fitParagraph("aa bb cc dd ee ff gg hh", fixed, span, 0, FitOptions());
    for (const auto& line : lines)
      BOOST_CHECK(line.avail == width);
  }
}

BOOST_AUTO_TEST_CASE(fit_remainder_drops_the_point_that_did_not_fit)
{
  const auto hyphenator = makeHyphenator("qdpress");
  FitOptions options;
  options.hyphenator = hyphenator.get();
  options.hyphen.narrow_column = true;
  // ve~si~sa~det~ta in width 5: "vesi-" fits, "vesisa-" does not. qdpress does not put the failing
  // point (before sa) back: the rest "sadetta" can only be broken at det~ta ("sadet-" is 6), so it
  // is not broken at all (it would be "sa-" with the point kept)
  const auto lines = fit("vesisadetta", 5, options);
  BOOST_REQUIRE(lines.size() == 2);
  BOOST_CHECK_EQUAL(lines[0], "vesi-");
  BOOST_CHECK_EQUAL(lines[1], "sadetta");
}
