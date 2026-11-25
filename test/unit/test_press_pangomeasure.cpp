// ======================================================================
// Unit tests for the pango text measuring of the unicode layout. Needs the fonts Droid Arabic
// Kufi, Droid Sans Thai and Noto Sans CJK SC (and Roboto for the fallback test).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressPangoMeasureTest
#include <boost/test/unit_test.hpp>

#include "press/PangoMeasure.h"
#include "press/UnicodeLayout.h"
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

namespace
{
// Every piece of every line inside the box, measured with the measurer the layout used
void checkWithin(const std::vector<LaidLine>& lines, const Measure& measure, double x0, double x1)
{
  for (const auto& line : lines)
    for (const auto& p : line.pieces)
    {
      const double w = measure(p.text);
      const double left = p.rtl ? p.x - w : p.x;
      BOOST_CHECK_GE(left, x0 - 1e-6);
      BOOST_CHECK_LE(left + w, x1 + 1e-6);
    }
}
}  // namespace

BOOST_AUTO_TEST_CASE(thai_wraps_within_width_pango)
{
  const Measure measure = [](const std::string& s)
  { return pangoWidth(s, "Droid Sans Thai", 12, "normal", "normal", "th"); };
  const std::string text =
      "พรุ่งนี้อากาศแจ่มใสเป็นส่วนใหญ่มีเมฆบางส่วนและอาจมีฝนตกเล็กน้อยในช่วงเย็นอุณหภูมิสูงสุดประมาณ 25 องศา";
  for (const char* align : {"start", "justify"})
  {
    const auto lines = layoutParagraph(
        text, "th", Direction::Auto, align,
        [](std::size_t) { return std::make_pair(10.0, 210.0); }, measure, 0);
    BOOST_CHECK(lines.size() > 1);
    checkWithin(lines, measure, 10, 210);
  }
}

BOOST_AUTO_TEST_CASE(arabic_and_chinese_within_width_pango)
{
  const Measure arabic = [](const std::string& s)
  { return pangoWidth(s, "Droid Arabic Kufi", 12, "normal", "normal", "ar"); };
  const auto lines = layoutParagraph(
      "غدا يكون الطقس غائما جزئيا مع أمطار متفرقة في المساء، وتنخفض درجة الحرارة إلى 25 درجة",
      "ar", Direction::Auto, "justify",
      [](std::size_t) { return std::make_pair(10.0, 210.0); }, arabic, 0);
  BOOST_CHECK(lines.size() > 1);
  checkWithin(lines, arabic, 10, 210);
  // A justified Arabic line fills the box: its rightmost piece ends at 210 and its leftmost at 10
  BOOST_CHECK_CLOSE(lines[0].pieces.back().x, 210, 1e-6);
  const auto& first = lines[0].pieces.front();
  BOOST_CHECK_CLOSE(first.x - arabic(first.text), 10, 1e-6);

  const Measure chinese = [](const std::string& s)
  { return pangoWidth(s, "Noto Sans CJK SC", 12, "normal", "normal", "zh-Hans"); };
  const auto cn = layoutParagraph(
      "明天大部分地区多云，傍晚有零星小雨，最高气温约25度，西南风轻微到中等，夜间气温下降。",
      "zh-Hans", Direction::Auto, "justify",
      [](std::size_t) { return std::make_pair(10.0, 210.0); }, chinese, 0);
  BOOST_CHECK(cn.size() > 1);
  checkWithin(cn, chinese, 10, 210);
  const auto& cl = cn[0].pieces.back();
  BOOST_CHECK_CLOSE(cl.x + chinese(cl.text), 210, 1e-6);
}

BOOST_AUTO_TEST_CASE(pango_numeric_weights)
{
  const std::string text = "The quick brown fox jumps over the lazy dog";
  const double w300 = pangoWidth(text, "Roboto", 14, "normal", "300", "en");
  const double w400 = pangoWidth(text, "Roboto", 14, "normal", "400", "en");
  const double w500 = pangoWidth(text, "Roboto", 14, "normal", "500", "en");
  const double w700 = pangoWidth(text, "Roboto", 14, "normal", "700", "en");
  BOOST_CHECK_CLOSE(w400, pangoWidth(text, "Roboto", 14, "normal", "normal", "en"), 1e-9);
  BOOST_CHECK_CLOSE(w700, pangoWidth(text, "Roboto", 14, "normal", "bold", "en"), 1e-9);
  BOOST_CHECK(w300 != w400);
  BOOST_CHECK(w500 != w400);
  BOOST_CHECK(w700 > w500);
}
