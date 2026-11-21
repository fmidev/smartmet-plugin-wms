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
