// ======================================================================
// Unit tests for the press page geometry (size, bleed, crop marks).
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressPageTest
#include <boost/test/unit_test.hpp>

#include "press/Page.h"
#include "press/PagePdf.h"

#include <json/json.h>
#include <macgyver/Exception.h>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
PageGeometry parse(const std::string& text)
{
  Json::Value json;
  Json::Reader reader;
  BOOST_REQUIRE_MESSAGE(reader.parse(text, json), "test JSON failed to parse: " << text);
  return parsePage(json);
}

std::size_t count(const std::string& text, const std::string& what)
{
  std::size_t n = 0;
  for (auto pos = text.find(what); pos != std::string::npos; pos = text.find(what, pos + 1))
    ++n;
  return n;
}
}  // namespace

BOOST_AUTO_TEST_CASE(page_mm_to_points)
{
  BOOST_CHECK_CLOSE(toPoints(210, "mm"), 595.2756, 1e-4);
  BOOST_CHECK_EQUAL(toPoints(210, "pt"), 210);
  BOOST_CHECK_THROW(toPoints(1, "in"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(page_parse_defaults)
{
  const auto p = parse(R"({"width":210,"height":297})");
  BOOST_CHECK_CLOSE(p.trim_width, 595.2756, 1e-4);
  BOOST_CHECK_CLOSE(p.trim_height, 841.8898, 1e-4);
  BOOST_CHECK_EQUAL(p.bleed, 0);
  BOOST_CHECK(!p.crop_marks);
}

BOOST_AUTO_TEST_CASE(page_parse_pt_with_bleed)
{
  const auto p = parse(R"({"width":400,"height":600,"unit":"pt","bleed":3,"crop_marks":true})");
  BOOST_CHECK_EQUAL(p.trim_width, 400);
  BOOST_CHECK_EQUAL(p.bleed, 3);
  BOOST_CHECK(p.crop_marks);
  BOOST_CHECK_EQUAL(p.totalWidth(), 406);
  BOOST_CHECK_EQUAL(p.totalHeight(), 606);
}

BOOST_AUTO_TEST_CASE(page_bad_unit)
{
  BOOST_CHECK_THROW(parse(R"({"width":1,"height":1,"unit":"cm"})"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(page_rejects_bad_values)
{
  BOOST_CHECK_THROW(parse(R"({"height":1})"), Fmi::Exception);
  BOOST_CHECK_THROW(parse(R"({"width":0,"height":1})"), Fmi::Exception);
  BOOST_CHECK_THROW(parse(R"({"width":1,"height":1,"bleed":-1})"), Fmi::Exception);
  BOOST_CHECK_THROW(parse(R"({"width":1,"height":1,"colour":1})"), Fmi::Exception);
  BOOST_CHECK_THROW(parse(R"([])"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(page_hash_differs)
{
  const auto a = parse(R"({"width":148,"height":210})");
  const auto b = parse(R"({"width":148,"height":210,"bleed":3})");
  const auto c = parse(R"({"width":148,"height":210,"crop_marks":true})");
  BOOST_CHECK_NE(hashValue(a), hashValue(b));
  BOOST_CHECK_NE(hashValue(a), hashValue(c));
  BOOST_CHECK_EQUAL(hashValue(a), hashValue(parse(R"({"width":148,"height":210})")));
}

BOOST_AUTO_TEST_CASE(page_svg_strings)
{
  const auto p = parse(R"({"width":148,"height":210,"bleed":3,"crop_marks":true})");
  BOOST_CHECK_EQUAL(formatPoints(p.totalWidth()), "436.5354");
  BOOST_CHECK_EQUAL(translateOpen(p), "<g transform=\"translate(8.5039,8.5039)\">");
  const auto marks = cropMarks(p);
  BOOST_CHECK_EQUAL(count(marks, "<line "), 8u);
  BOOST_CHECK_EQUAL(count(marks, "stroke-width=\"0.25\""), 8u);
  // Top left corner: horizontal mark from 1 mm to 4 mm left of the trim, at the trim edge y
  BOOST_CHECK(marks.find("x1=\"5.6693\" y1=\"8.5039\" x2=\"-2.8346\" y2=\"8.5039\"") !=
              std::string::npos);
  BOOST_CHECK_EQUAL(cropMarks(parse(R"({"width":148,"height":210,"bleed":3})")), "");
}

BOOST_AUTO_TEST_CASE(page_pdf_bad_svg_reports_the_rsvg_error)
{
  PageGeometry page;
  try
  {
    pageSvgToPdf("<svg xmlns=\"http://www.w3.org/2000/svg\"><g></svg>", page);
    BOOST_FAIL("Expected an exception");
  }
  catch (const Fmi::Exception& e)
  {
    const auto* ex = e.getExceptionByParameterName("Error");
    BOOST_REQUIRE(ex != nullptr);
    const std::string message = ex->getParameterValue("Error");
    BOOST_CHECK(!message.empty());
    BOOST_CHECK(message != "unknown error");
  }
}
