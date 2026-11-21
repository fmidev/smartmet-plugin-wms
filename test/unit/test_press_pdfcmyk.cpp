// ======================================================================
// Unit tests for the press PDF RGB to CMYK rewriter.
//
// Fixtures in press/*.svg are rendered to PDF with Giza::Svg::topdf
// (cairo, always RGB) and then rewritten with pdfToCmyk.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressPdfCmykTest
#include <boost/test/unit_test.hpp>

#include "press/ColourConverter.h"
#include "press/PdfCmyk.h"

#include <giza/Svg.h>
#include <macgyver/Exception.h>
#include <qpdf/Buffer.hh>
#include <qpdf/Pl_Buffer.hh>
#include <qpdf/Pl_QPDFTokenizer.hh>
#include <qpdf/QPDF.hh>
#include <qpdf/QPDFPageDocumentHelper.hh>
#include <qpdf/QPDFPageObjectHelper.hh>
#include <qpdf/QPDFTokenizer.hh>
#include <qpdf/QPDFWriter.hh>

#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
const char* ICC = "/usr/share/ghostscript/iccprofiles/default_cmyk.icc";
const char* PALETTE = R"({ "#336699": [70, 40, 0, 10] })";

std::string readFile(const std::string& path)
{
  std::ifstream in(path, std::ios::binary);
  if (!in)
    throw std::runtime_error("Failed to open " + path);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

std::string renderFixture(const std::string& name)
{
  return Giza::Svg::topdf(readFile("press/" + name + ".svg"));
}

std::string convertFixture(const std::string& name)
{
  ColourConverter conv(PALETTE, ICC);
  return pdfToCmyk(renderFixture(name), conv);
}

void openPdf(QPDF& q, const std::string& pdf)
{
  q.processMemoryFile("test", pdf.data(), pdf.size());
}

// The helpers below use only qpdf API present in both 10.3 (RHEL 9) and 11 (RHEL 10).

// QPDFWriter::getBufferSharedPointer is not available in qpdf 10.3
std::string writeToString(QPDFWriter& w)
{
  w.setOutputMemory();
  w.write();
  std::unique_ptr<Buffer> buf(w.getBuffer());
  return std::string(reinterpret_cast<const char*>(buf->getBuffer()), buf->getSize());
}

// QPDFObjectHandle::isNameAndEquals is not available in qpdf 10.3
bool isName(QPDFObjectHandle obj, const char* name)
{
  return obj.isName() && obj.getName() == name;
}

std::string streamText(QPDFObjectHandle stream)
{
  auto buf = stream.getStreamData(qpdf_dl_generalized);
  return std::string(reinterpret_cast<const char*>(buf->getBuffer()), buf->getSize());
}

std::string pageContent(QPDF& q, int index)
{
  auto pages = QPDFPageDocumentHelper(q).getAllPages();
  auto contents = pages.at(index).getObjectHandle().getKey("/Contents");
  std::string ret;
  if (contents.isArray())
    for (auto& s : contents.getArrayAsVector())
      ret += streamText(s) + "\n";
  else
    ret = streamText(contents);
  return ret;
}

// Collects operators and names. QPDFTokenizer::readToken takes a PointerHolder in qpdf 10 and a
// std::shared_ptr in qpdf 11, the token filter API is the same in both.
class TokenCollector : public QPDFObjectHandle::TokenFilter
{
 public:
  void handleToken(QPDFTokenizer::Token const& t) override
  {
    if (t.getType() == QPDFTokenizer::tt_bad)
      bad = true;
    if (!bad && (t.getType() == QPDFTokenizer::tt_word || t.getType() == QPDFTokenizer::tt_name))
      tokens.push_back(t.getValue());
  }
  std::vector<std::string> tokens;
  bool bad = false;
};

// Operators and names found in a content stream
std::vector<std::string> contentTokens(const std::string& content)
{
  TokenCollector collector;
  Pl_Buffer out("tokens");
  Pl_QPDFTokenizer tokenizer("tokens", &collector, &out);
  // Pl_QPDFTokenizer::write takes a non-const pointer in qpdf 10; it only copies the data
  tokenizer.write(reinterpret_cast<unsigned char*>(const_cast<char*>(content.data())),
                  content.size());
  tokenizer.finish();
  return collector.tokens;
}

// Collect all problems: /DeviceRGB anywhere in object dictionaries, rg/RG or /DeviceRGB in any
// page or Form XObject content stream.
std::vector<std::string> rgbLeftovers(const std::string& pdf)
{
  std::vector<std::string> problems;
  QPDF q;
  openPdf(q, pdf);

  std::vector<std::string> contents;
  for (auto& page : QPDFPageDocumentHelper(q).getAllPages())
  {
    auto c = page.getObjectHandle().getKey("/Contents");
    if (c.isArray())
      for (auto& s : c.getArrayAsVector())
        contents.push_back(streamText(s));
    else
      contents.push_back(streamText(c));
  }

  for (auto& obj : q.getAllObjects())
  {
    auto text = (obj.isStream() ? obj.getDict().unparseResolved() : obj.unparseResolved());
    if (text.find("/DeviceRGB") != std::string::npos)
      problems.push_back("/DeviceRGB in object " + std::to_string(obj.getObjGen().getObj()));
    if (obj.isStream())
    {
      auto dict = obj.getDict();
      if (isName(dict.getKey("/Subtype"), "/Form"))
        contents.push_back(streamText(obj));
    }
  }

  for (const auto& content : contents)
    for (const auto& token : contentTokens(content))
      if (token == "rg" || token == "RG" || token == "/DeviceRGB")
        problems.push_back("content stream contains " + token);

  return problems;
}

}  // namespace

BOOST_AUTO_TEST_CASE(flat_colours_use_palette)
{
  auto pdf = convertFixture("flat");
  QPDF q;
  openPdf(q, pdf);
  auto content = pageContent(q, 0);
  BOOST_TEST_MESSAGE(content);
  BOOST_CHECK(content.find("0.7 0.4 0 0.1 k") != std::string::npos);
  BOOST_CHECK(content.find("0 0 0 1 k") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(pdf_has_no_rgb_after_conversion)
{
  for (const auto* name : {"flat", "gradient", "opacity", "image"})
  {
    BOOST_TEST_CONTEXT(name)
    {
      // Sanity check: the fixture really is RGB before conversion
      BOOST_CHECK(!rgbLeftovers(renderFixture(name)).empty());

      auto problems = rgbLeftovers(convertFixture(name));
      for (const auto& p : problems)
        BOOST_ERROR(p);
      BOOST_CHECK(problems.empty());
    }
  }
}

BOOST_AUTO_TEST_CASE(image_becomes_cmyk)
{
  auto pdf = convertFixture("image");
  QPDF q;
  openPdf(q, pdf);
  int images = 0;
  for (auto& obj : q.getAllObjects())
  {
    if (!obj.isStream())
      continue;
    auto dict = obj.getDict();
    if (!isName(dict.getKey("/Subtype"), "/Image"))
      continue;
    ++images;
    BOOST_CHECK(isName(dict.getKey("/ColorSpace"), "/DeviceCMYK"));
    BOOST_CHECK_EQUAL(dict.getKey("/Width").getIntValue(), 4);
    BOOST_CHECK_EQUAL(dict.getKey("/Height").getIntValue(), 4);
    auto data = obj.getStreamData(qpdf_dl_all);
    BOOST_CHECK_EQUAL(data->getSize(), 4U * 4U * 4U);
    // First pixel is #336699 which the palette maps to 70/40/0/10
    const auto* p = data->getBuffer();
    BOOST_CHECK_EQUAL(int(p[0]), 179);  // round(0.7*255)
    BOOST_CHECK_EQUAL(int(p[1]), 102);
    BOOST_CHECK_EQUAL(int(p[2]), 0);
    BOOST_CHECK_EQUAL(int(p[3]), 26);
  }
  BOOST_CHECK_EQUAL(images, 1);
}

BOOST_AUTO_TEST_CASE(gradient_endpoints_are_cmyk)
{
  auto pdf = convertFixture("gradient");
  QPDF q;
  openPdf(q, pdf);
  int functions = 0;
  for (auto& obj : q.getAllObjects())
  {
    if (!obj.isDictionary() || !obj.getKey("/FunctionType").isInteger())
      continue;
    if (obj.getKey("/FunctionType").getIntValue() != 2)
      continue;
    ++functions;
    BOOST_CHECK_EQUAL(obj.getKey("/C0").getArrayNItems(), 4);
    BOOST_CHECK_EQUAL(obj.getKey("/C1").getArrayNItems(), 4);
  }
  BOOST_CHECK(functions > 0);
}

namespace
{
// A page painting an axial shading whose function is the given Type 4 or Type 0 stream
std::string pdfWithShadingFunction(const std::string& function_dict, const std::string& program)
{
  QPDF q;
  q.emptyPDF();
  auto fun = QPDFObjectHandle::newStream(&q, program);
  auto fdict = QPDFObjectHandle::parse(function_dict);
  for (const auto& key : fdict.getKeys())
    fun.getDict().replaceKey(key, fdict.getKey(key));
  auto shading = q.makeIndirectObject(QPDFObjectHandle::parse(
      "<< /ShadingType 2 /ColorSpace /DeviceRGB /Coords [0 0 1 0] /Extend [true true] >>"));
  shading.replaceKey("/Function", fun);
  auto resources = QPDFObjectHandle::parse("<< /Shading << >> >>");
  resources.getKey("/Shading").replaceKey("/Sh1", shading);
  auto page =
      q.makeIndirectObject(QPDFObjectHandle::parse("<< /Type /Page /MediaBox [0 0 100 100] >>"));
  page.replaceKey("/Resources", resources);
  page.replaceKey("/Contents", QPDFObjectHandle::newStream(&q, "100 0 0 100 0 0 cm /Sh1 sh\n"));
  QPDFPageDocumentHelper(q).addPage(QPDFPageObjectHelper(page), false);
  QPDFWriter w(q);
  return writeToString(w);
}
}  // namespace

BOOST_AUTO_TEST_CASE(unsupported_shading_throws)
{
  auto pdf = pdfWithShadingFunction("<< /FunctionType 4 /Domain [0 1] /Range [0 1 0 1 0 1] >>",
                                    "{ dup dup }");
  ColourConverter conv(PALETTE, ICC);
  BOOST_CHECK_THROW(pdfToCmyk(pdf, conv), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(replacement_after_comment_is_separated)
{
  // A comment before the operands is dropped; the replacement must not be glued to the previous
  // token ("q0.7 0.4 0 0.1 k" would be a single unknown operator)
  QPDF q;
  q.emptyPDF();
  auto page =
      q.makeIndirectObject(QPDFObjectHandle::parse("<< /Type /Page /MediaBox [0 0 100 100] >>"));
  page.replaceKey("/Resources", QPDFObjectHandle::parse("<< >>"));
  page.replaceKey("/Contents",
                  QPDFObjectHandle::newStream(&q, "q%note\n0.2 0.4 0.6 rg 0 0 10 10 re f Q\n"));
  QPDFPageDocumentHelper(q).addPage(QPDFPageObjectHelper(page), false);
  QPDFWriter w(q);
  const auto pdf = writeToString(w);

  ColourConverter conv(PALETTE, ICC);
  auto out = pdfToCmyk(pdf, conv);
  QPDF result;
  openPdf(result, out);
  const auto tokens = contentTokens(pageContent(result, 0));
  const std::vector<std::string> expected{"q", "k", "re", "f", "Q"};
  BOOST_CHECK_EQUAL_COLLECTIONS(tokens.begin(), tokens.end(), expected.begin(), expected.end());
}

BOOST_AUTO_TEST_CASE(check_pdf_is_cmyk)
{
  // The cairo output is RGB and must be rejected, the converted one accepted
  BOOST_CHECK_THROW(checkPdfIsCmyk(renderFixture("flat")), Fmi::Exception);
  BOOST_CHECK_NO_THROW(checkPdfIsCmyk(convertFixture("flat")));
}

BOOST_AUTO_TEST_CASE(indexed_rgb_image_throws)
{
  // An Indexed colour space over DeviceRGB is not converted and must not be left behind silently
  QPDF q;
  q.emptyPDF();
  auto image = QPDFObjectHandle::newStream(&q, std::string(4, '\0'));
  auto idict = QPDFObjectHandle::parse(
      "<< /Type /XObject /Subtype /Image /Width 2 /Height 2 /BitsPerComponent 8 "
      "/ColorSpace [/Indexed /DeviceRGB 0 <ff0000>] >>");
  for (const auto& key : idict.getKeys())
    image.getDict().replaceKey(key, idict.getKey(key));
  auto resources = QPDFObjectHandle::parse("<< /XObject << >> >>");
  resources.getKey("/XObject").replaceKey("/Im1", image);
  auto page =
      q.makeIndirectObject(QPDFObjectHandle::parse("<< /Type /Page /MediaBox [0 0 100 100] >>"));
  page.replaceKey("/Resources", resources);
  page.replaceKey("/Contents", QPDFObjectHandle::newStream(&q, "100 0 0 100 0 0 cm /Im1 Do\n"));
  QPDFPageDocumentHelper(q).addPage(QPDFPageObjectHelper(page), false);
  QPDFWriter w(q);
  const auto pdf = writeToString(w);

  ColourConverter conv(PALETTE, ICC);
  BOOST_CHECK_THROW(pdfToCmyk(pdf, conv), Fmi::Exception);
}
