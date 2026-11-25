// ======================================================================
// Unit tests for the pango text measuring of the unicode layout. Needs the fonts Droid Arabic
// Kufi, Droid Sans Thai and Noto Sans CJK SC (and Roboto for the fallback test).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressPangoMeasureTest
#include <boost/test/unit_test.hpp>

#include "press/PangoMeasure.h"
#include <cmath>
#include <thread>
#include <vector>

using namespace SmartMet::Plugin::Dali::Press;

BOOST_AUTO_TEST_CASE(pango_arabic_shaped)
{
  // A joined word is narrower than the isolated forms of its letters
  const std::string word = "سلام";
  const double joined = pangoWidth(word, "Droid Arabic Kufi", 20, "normal", "normal", "ar");
  double isolated = 0;
  for (const char* letter : {"س", "ل", "ا", "م"})
    isolated += pangoWidth(letter, "Droid Arabic Kufi", 20, "normal", "normal", "ar");
  BOOST_CHECK(joined > 0);
  BOOST_CHECK_LT(joined, isolated);
}

BOOST_AUTO_TEST_CASE(pango_fallback)
{
  // Roboto has no Chinese glyphs: fontconfig falls back, as the renderer does
  const std::string text = "天气预报";
  const double fallback = pangoWidth(text, "Roboto", 20, "normal", "normal", "zh-Hans");
  const double direct = pangoWidth(text, "Noto Sans CJK SC", 20, "normal", "normal", "zh-Hans");
  BOOST_CHECK(fallback > 0);
  BOOST_CHECK_SMALL(fallback - direct, 0.5);
}

BOOST_AUTO_TEST_CASE(pango_size_style_and_empty)
{
  const double small = pangoWidth("Ag Ag", "Roboto", 10, "normal", "normal", "en");
  const double big = pangoWidth("Ag Ag", "Roboto", 20, "normal", "normal", "en");
  BOOST_CHECK_CLOSE(big, 2 * small, 2.0);
  const double bold = pangoWidth("Ag Ag", "Roboto", 10, "normal", "bold", "en");
  BOOST_CHECK(bold > small);
  BOOST_CHECK_EQUAL(pangoWidth("", "Roboto", 10, "normal", "normal", "en"), 0);
  BOOST_CHECK(pangoWidth(" ", "Roboto", 10, "normal", "normal", "en") > 0);
}

BOOST_AUTO_TEST_CASE(pango_line_height)
{
  const double h = pangoLineHeight("Droid Sans Thai", 20, "normal", "normal", "th");
  BOOST_CHECK(h > 20);
  BOOST_CHECK(h < 60);
  const double h2 = pangoLineHeight("Droid Sans Thai", 40, "normal", "normal", "th");
  BOOST_CHECK_CLOSE(h2, 2 * h, 3.0);
}

BOOST_AUTO_TEST_CASE(pango_measure_threads)
{
  struct Case
  {
    const char* text;
    const char* family;
    const char* tag;
  };
  const std::vector<Case> cases{{"سلام عليكم", "Droid Arabic Kufi", "ar"},
                                {"ภาษาไทย", "Droid Sans Thai", "th"},
                                {"天气预报", "Noto Sans CJK SC", "zh-Hans"},
                                {"Hello world", "Roboto", "en"}};
  std::vector<double> expected;
  for (const auto& c : cases)
    expected.push_back(pangoWidth(c.text, c.family, 17, "normal", "normal", c.tag));

  std::vector<double> bad(8, 0);
  std::vector<std::thread> threads;
  for (int t = 0; t < 8; ++t)
    threads.emplace_back(
        [&, t]()
        {
          for (int round = 0; round < 200; ++round)
          {
            const auto i = static_cast<std::size_t>(t + round) % cases.size();
            const auto w = pangoWidth(cases[i].text, cases[i].family, 17, "normal", "normal", cases[i].tag);
            if (std::fabs(w - expected[i]) > 1e-9)
              bad[static_cast<std::size_t>(t)] += 1;
          }
        });
  for (auto& th : threads)
    th.join();
  for (double b : bad)
    BOOST_CHECK_EQUAL(b, 0);
}
