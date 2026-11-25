// ======================================================================
// Unit tests for the qdpress hyphenation port.
//
// The fixture press/hyphenation_qdpress.txt was made by running the original
// NFmiHyphenationString over production texts, see its header. The environment variable
// PRESS_HYPHEN_FIXTURE names another file with the same format (a full corpus run).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressHyphenationTest
#include <boost/test/unit_test.hpp>

#include "press/Hyphenation.h"
#include <cstdlib>
#include <fstream>
#include <sstream>

using namespace SmartMet::Plugin::Dali::Press;
using Points = std::vector<std::size_t>;

namespace
{
// The text with ~ at the points
std::string marked(const std::string& theText, const Points& thePoints)
{
  std::string ret;
  std::size_t next = 0;
  for (std::size_t i = 0; i < theText.size(); ++i)
  {
    if (next < thePoints.size() && thePoints[next] == i)
    {
      ret += '~';
      ++next;
    }
    ret += theText[i];
  }
  return ret;
}

std::string stripMarks(const std::string& s)
{
  std::string ret;
  for (char c : s)
    if (c != '~')
      ret += c;
  return ret;
}

std::string hyphenated(const std::string& theText, bool orphans = false, bool narrow = false)
{
  HyphenOptions options;
  options.avoid_orphans = orphans;
  options.narrow_column = narrow;
  return marked(theText, makeHyphenator("qdpress")->points(theText, options));
}
}  // namespace

BOOST_AUTO_TEST_CASE(hyphenation_matches_qdpress)
{
  const char* env = std::getenv("PRESS_HYPHEN_FIXTURE");
  std::ifstream in(env ? env : "press/hyphenation_qdpress.txt", std::ios::binary);
  BOOST_REQUIRE(in.good());

  std::string line;
  int count = 0;
  int bad = 0;
  while (std::getline(in, line))
  {
    if (line.empty() || line[0] == '#')
      continue;
    const auto tab = line.find('\t');
    BOOST_REQUIRE(tab == 2);
    const bool orphans = (line[0] == '1');
    const bool narrow = (line[1] == '1');
    const std::string expected = line.substr(3);
    const std::string text = stripMarks(expected);

    HyphenOptions options;
    options.avoid_orphans = orphans;
    options.narrow_column = narrow;
    const std::string got = marked(text, qdpressMarks(text, options));
    ++count;
    if (got != expected)
    {
      if (++bad <= 10)
        BOOST_ERROR("flags " + line.substr(0, 2) + ": expected " + expected + " got " + got);
    }
  }
  BOOST_CHECK(count >= 100);
  BOOST_CHECK_EQUAL(bad, 0);
}

BOOST_AUTO_TEST_CASE(irregular_words)
{
  // pohjois-osa: the point of the list, not the generic one before the s
  BOOST_CHECK_EQUAL(hyphenated("Tuulee pohjoisosissa ja Pohjoisosassa", true),
                    "Tuulee pohjois~osissa ja Pohjoisosassa");
  // At least 6 characters must follow the word (here: the text ends right after)
  BOOST_CHECK_EQUAL(stripMarks(hyphenated("Tuulee pohjoisosa", false, true)), "Tuulee pohjoisosa");
}

BOOST_AUTO_TEST_CASE(no_point_after_first_letter)
{
  // No point at the start of a word, after its first letter, or after a point of the list
  const auto h = hyphenated("Sade ja pakkas on tulossa huomenna", false, true);
  BOOST_CHECK(h.find(" ~") == std::string::npos);
  BOOST_CHECK(h.find("~ ") == std::string::npos);
  BOOST_CHECK(h.find(" s~a") == std::string::npos);
}

BOOST_AUTO_TEST_CASE(existing_dash)
{
  const auto points = makeHyphenator("qdpress")->points("lumi-tai vesisadetta ja -5 astetta", {});
  // After the dash of "lumi-" (offset 5), not before the digit of "-5"
  BOOST_CHECK(std::find(points.begin(), points.end(), 5u) != points.end());
  const auto minus5 = std::string("lumi-tai vesisadetta ja -").size();
  BOOST_CHECK(std::find(points.begin(), points.end(), minus5) == points.end());
}

BOOST_AUTO_TEST_CASE(utf8_offsets)
{
  // The offsets are byte offsets of the UTF-8 text
  const std::string text = "Aamupäivästä alkaen lumisadetta";
  const auto points = makeHyphenator("qdpress")->points(text, {});
  BOOST_REQUIRE(!points.empty());
  for (auto p : points)
  {
    BOOST_CHECK(p > 0 && p < text.size());
    BOOST_CHECK((static_cast<unsigned char>(text[p]) & 0xC0) != 0x80);  // not inside a character
  }
}

BOOST_AUTO_TEST_CASE(none_and_unknown)
{
  BOOST_CHECK(makeHyphenator("none")->points("Aamupäivästä alkaen", {}).empty());
  BOOST_CHECK_THROW(makeHyphenator("patterns"), std::exception);
}

BOOST_AUTO_TEST_CASE(narrow_column_rule)
{
  BOOST_CHECK(isNarrowColumn(100, 10));
  BOOST_CHECK(!isNarrowColumn(120, 10));
  BOOST_CHECK(!isNarrowColumn(100, 0));
}
