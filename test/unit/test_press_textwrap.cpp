// ======================================================================
// Unit tests for the press textblock line wrapping.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressTextWrapTest
#include <boost/test/unit_test.hpp>

#include "press/TextWrap.h"

using namespace SmartMet::Plugin::Dali::Press;
using Lines = std::vector<std::string>;

namespace
{
// Each character is one unit wide
double fixed(const std::string& s)
{
  return static_cast<double>(s.size());
}
}  // namespace

BOOST_AUTO_TEST_CASE(wrap_basic)
{
  BOOST_CHECK(wrapText("aa bb cc dd", 5, fixed) == (Lines{"aa bb", "cc dd"}));
}

BOOST_AUTO_TEST_CASE(wrap_paragraphs)
{
  BOOST_CHECK(wrapText("aa\n\nbb", 5, fixed) == (Lines{"aa", "", "bb"}));
}

BOOST_AUTO_TEST_CASE(wrap_long_word)
{
  BOOST_CHECK(wrapText("a verylongword b", 4, fixed) == (Lines{"a", "verylongword", "b"}));
}

BOOST_AUTO_TEST_CASE(wrap_empty)
{
  BOOST_CHECK(wrapText("", 5, fixed).empty());
}

BOOST_AUTO_TEST_CASE(wrap_newline_within_paragraph_is_a_space)
{
  BOOST_CHECK(wrapText("aa\nbb", 10, fixed) == (Lines{"aa bb"}));
}

BOOST_AUTO_TEST_CASE(wrap_multiline_paragraphs)
{
  BOOST_CHECK(wrapText("aa bb cc\n\n\n\ndd ee ff\n", 5, fixed) ==
              (Lines{"aa bb", "cc", "", "dd ee", "ff"}));
}

BOOST_AUTO_TEST_CASE(split_words)
{
  BOOST_CHECK(splitWords("aa bb  cc") == (Lines{"aa", "bb", "cc"}));
  BOOST_CHECK(splitWords("").empty());
}

BOOST_AUTO_TEST_CASE(justify_distributes_the_missing_width)
{
  // "aa bb cc" is 8 wide, 4 units missing from 12 go to the two gaps
  const auto x = justifyWords({"aa", "bb", "cc"}, 12, fixed);
  BOOST_REQUIRE_EQUAL(x.size(), 3U);
  BOOST_CHECK_CLOSE(x[0] + 1, 1, 1e-9);
  BOOST_CHECK_CLOSE(x[1], 5, 1e-9);   // 3 natural + 2
  BOOST_CHECK_CLOSE(x[2], 10, 1e-9);  // 6 natural + 4, ends at the width
}

BOOST_AUTO_TEST_CASE(justify_single_word_and_overflow)
{
  const auto one = justifyWords({"aa"}, 12, fixed);
  BOOST_REQUIRE_EQUAL(one.size(), 1U);
  BOOST_CHECK_CLOSE(one[0] + 1, 1, 1e-9);
  // Wider than the box: natural spacing
  const auto wide = justifyWords({"aaaa", "bbbb"}, 5, fixed);
  BOOST_REQUIRE_EQUAL(wide.size(), 2U);
  BOOST_CHECK_CLOSE(wide[1], 5, 1e-9);
  BOOST_CHECK(justifyWords({}, 5, fixed).empty());
}

BOOST_AUTO_TEST_CASE(split_paragraphs_basic)
{
  BOOST_CHECK(splitParagraphs("\n\naa  bb\ncc\n\n\n\tdd\t ee \n\n") == (Lines{"aa bb cc", "dd ee"}));
  BOOST_CHECK(splitParagraphs("").empty());
  BOOST_CHECK(splitParagraphs(" \n \n").empty());
}
