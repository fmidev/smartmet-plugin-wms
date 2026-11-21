// ======================================================================
/*!
 * \brief Rewrite an RGB PDF (as produced by cairo) into a CMYK PDF
 */
// ======================================================================

// This file compiles against qpdf 10.3 (RHEL 9) and qpdf 11 (RHEL 10). It uses only API present
// in both, so qpdf 11.x conveniences such as isNameAndEquals, getBufferSharedPointer and
// QPDFObjGen::unparse(char) are avoided. Results of getStreamData are only dereferenced, so the
// code works whether it returns PointerHolder<Buffer> (10.x) or std::shared_ptr<Buffer> (11.x).
// POINTERHOLDER_TRANSITION 4 selects the std::shared_ptr API in qpdf 11 without deprecation
// warnings; qpdf 10 ignores it.
#ifndef POINTERHOLDER_TRANSITION
#define POINTERHOLDER_TRANSITION 4
#endif

#include "PdfCmyk.h"
#include "ColourConverter.h"
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <qpdf/Buffer.hh>
#include <qpdf/Pl_Buffer.hh>
#include <qpdf/Pl_QPDFTokenizer.hh>
#include <qpdf/QPDF.hh>
#include <qpdf/QPDFObjectHandle.hh>
#include <qpdf/QPDFPageDocumentHelper.hh>
#include <qpdf/QPDFPageObjectHelper.hh>
#include <qpdf/QPDFWriter.hh>
#include <charconv>
#include <cmath>
#include <memory>
#include <set>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
namespace
{
// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

// Takes a copy since the qpdf 10 accessors are not const
std::string objectName(QPDFObjectHandle obj)
{
  if (obj.isIndirect())
    return fmt::format("object {} {}", obj.getObjGen().getObj(), obj.getObjGen().getGen());
  return "direct object";
}

// QPDFObjectHandle::isNameAndEquals is not available in qpdf 10.3
bool isName(QPDFObjectHandle obj, const char* name)
{
  return obj.isName() && obj.getName() == name;
}

[[noreturn]] void fail(const std::string& what, const std::string& where)
{
  throw Fmi::Exception(BCP, "Cannot convert PDF to CMYK: " + what + " in " + where);
}

// Compact number formatting for content streams: at most 4 decimals, no trailing zeros
std::string num(double value)
{
  double v = std::round(value * 10000.0) / 10000.0;
  if (v == 0)
    return "0";  // also avoids "-0"
  auto s = fmt::format("{:.4f}", v);
  s.erase(s.find_last_not_of('0') + 1);
  if (s.back() == '.')
    s.pop_back();
  return s;
}

std::string cmykOperands(const Cmyk& c)
{
  return num(c.c) + " " + num(c.m) + " " + num(c.y) + " " + num(c.k);
}

QPDFObjectHandle cmykArray(const Cmyk& c)
{
  auto arr = QPDFObjectHandle::newArray();
  for (double v : {c.c, c.m, c.y, c.k})
    arr.appendItem(QPDFObjectHandle::newReal(v, 4, true));
  return arr;
}

bool isNumber(const QPDFTokenizer::Token& t)
{
  return t.getType() == QPDFTokenizer::tt_integer || t.getType() == QPDFTokenizer::tt_real;
}

// Locale independent number parsing (PDF numbers may have a leading '+' or '.')
double tokenNumber(const QPDFTokenizer::Token& t)
{
  const auto& str = t.getValue();
  const char* begin = str.data();
  const char* end = begin + str.size();
  if (begin != end && *begin == '+')
    ++begin;
  double value = 0;
  auto result = std::from_chars(begin, end, value);
  if (result.ec != std::errc() || result.ptr != end)
    throw Fmi::Exception(BCP, "Invalid number in PDF content stream: '" + str + "'");
  return value;
}

bool isRgbName(const std::string& name)
{
  return name == "/DeviceRGB" || name == "/RGB" || name == "/CalRGB";
}

// Converts a 3-component RGB array (e.g. C0, C1, Background, BC) to CMYK in place
void convertRgbKey(QPDFObjectHandle dict,
                   const std::string& key,
                   const ColourConverter& conv,
                   const std::string& where)
{
  auto arr = dict.getKey(key);
  if (arr.isNull())
    return;
  if (!arr.isArray() || arr.getArrayNItems() != 3)
    fail(key + " is not an RGB triplet", where);
  double rgb[3];
  for (int i = 0; i < 3; i++)
  {
    auto item = arr.getArrayItem(i);
    if (!item.isNumber())
      fail(key + " contains a non-numeric value", where);
    rgb[i] = item.getNumericValue();
  }
  dict.replaceKey(key, cmykArray(conv.convert(rgb[0], rgb[1], rgb[2])));
}

std::string bufferString(const Buffer& buf)
{
  return std::string(reinterpret_cast<const char*>(buf.getBuffer()), buf.getSize());
}

// Pl_Buffer/QPDFWriter::getBufferSharedPointer is not available in qpdf 10.3. getBuffer() exists
// in both and transfers ownership to the caller.
template <typename T>
std::string takeBuffer(T& source)
{
  std::unique_ptr<Buffer> buf(source.getBuffer());
  return bufferString(*buf);
}

// Pl_QPDFTokenizer::write takes a non-const pointer in qpdf 10 (const in 11); it only copies.
void writeTokenizer(Pl_QPDFTokenizer& tokenizer, const std::string& data)
{
  tokenizer.write(reinterpret_cast<unsigned char*>(const_cast<char*>(data.data())), data.size());
}

// ----------------------------------------------------------------------
// Content stream rewriting
// ----------------------------------------------------------------------

class CmykTokenFilter : public QPDFObjectHandle::TokenFilter
{
 public:
  CmykTokenFilter(const ColourConverter& conv, std::string where)
      : itsConv(conv), itsWhere(std::move(where))
  {
  }

  void handleToken(QPDFTokenizer::Token const& token) override
  {
    switch (token.getType())
    {
      case QPDFTokenizer::tt_word:
        handleOperator(token);
        break;
      case QPDFTokenizer::tt_inline_image:
        // Inline image data following ID; the dictionary was checked when ID was seen
        flush();
        writeToken(token);
        break;
      case QPDFTokenizer::tt_bad:
        fail("unparseable content", itsWhere);
      default:
        itsOperands.push_back(token);
    }
  }

  void handleEOF() override { flush(); }

 private:
  struct State
  {
    bool fillRgb = false;
    bool strokeRgb = false;
  };

  void flush()
  {
    for (const auto& t : itsOperands)
      writeToken(t);
    itsOperands.clear();
  }

  // Numeric operands (whitespace and comments ignored); false if anything else is found
  bool numericOperands(std::vector<double>& values) const
  {
    for (const auto& t : itsOperands)
    {
      if (t.getType() == QPDFTokenizer::tt_space || t.getType() == QPDFTokenizer::tt_comment)
        continue;
      if (!isNumber(t))
        return false;
      values.push_back(tokenNumber(t));
    }
    return true;
  }

  // Emit the operands' leading whitespace so that line structure is roughly kept. Anything else
  // (e.g. a comment) is dropped, and a space keeps the text apart from the preceding token.
  void replaceWith(const std::string& text)
  {
    if (!itsOperands.empty() && itsOperands.front().getType() == QPDFTokenizer::tt_space)
      writeToken(itsOperands.front());
    else
      write(" ");
    itsOperands.clear();
    write(text);
  }

  void handleOperator(QPDFTokenizer::Token const& token)
  {
    const auto& op = token.getValue();

    // No DeviceRGB name may survive anywhere except as handled cs/CS operands
    for (const auto& t : itsOperands)
      if (t.getType() == QPDFTokenizer::tt_name && isRgbName(t.getValue()) && op != "cs" &&
          op != "CS")
        fail("RGB colour space name " + t.getValue() + " used with operator " + op, itsWhere);

    if (op == "q")
      itsStack.push_back(itsState);
    else if (op == "Q")
    {
      if (!itsStack.empty())
      {
        itsState = itsStack.back();
        itsStack.pop_back();
      }
    }
    else if (op == "rg" || op == "RG")
    {
      std::vector<double> v;
      if (!numericOperands(v) || v.size() != 3)
        fail("operator " + op + " without 3 numeric operands", itsWhere);
      (op == "rg" ? itsState.fillRgb : itsState.strokeRgb) = false;
      replaceWith(cmykOperands(itsConv.convert(v[0], v[1], v[2])) + (op == "rg" ? " k" : " K"));
      return;
    }
    else if (op == "g" || op == "G")
    {
      std::vector<double> v;
      if (!numericOperands(v) || v.size() != 1)
        fail("operator " + op + " without 1 numeric operand", itsWhere);
      (op == "g" ? itsState.fillRgb : itsState.strokeRgb) = false;
      replaceWith(cmykOperands(itsConv.convertGray(v[0])) + (op == "g" ? " k" : " K"));
      return;
    }
    else if (op == "cs" || op == "CS")
    {
      bool rgb = false;
      for (const auto& t : itsOperands)
        if (t.getType() == QPDFTokenizer::tt_name)
        {
          if (t.getValue() == "/DeviceRGB")
            rgb = true;
          else if (isRgbName(t.getValue()))
            fail("colour space " + t.getValue(), itsWhere);
        }
      (op == "cs" ? itsState.fillRgb : itsState.strokeRgb) = rgb;
      if (rgb)
      {
        replaceWith("/DeviceCMYK " + op);
        return;
      }
    }
    else if (op == "sc" || op == "scn" || op == "SC" || op == "SCN")
    {
      const bool rgb = (op == "sc" || op == "scn") ? itsState.fillRgb : itsState.strokeRgb;
      if (rgb)
      {
        std::vector<double> v;
        if (!numericOperands(v) || v.size() != 3)
          fail("operator " + op + " in DeviceRGB without 3 numeric operands", itsWhere);
        replaceWith(cmykOperands(itsConv.convert(v[0], v[1], v[2])) + " " + op);
        return;
      }
    }
    else if (op == "k")
      itsState.fillRgb = false;
    else if (op == "K")
      itsState.strokeRgb = false;
    else if (op == "ID")
    {
      // Inline image dictionary: BI <operands> ID
      for (const auto& t : itsOperands)
        if (t.getType() == QPDFTokenizer::tt_name && isRgbName(t.getValue()))
          fail("inline image in RGB colour space", itsWhere);
    }

    flush();
    writeToken(token);
  }

  const ColourConverter& itsConv;
  std::string itsWhere;
  std::vector<QPDFTokenizer::Token> itsOperands;
  State itsState;
  std::vector<State> itsStack;
};

std::string filterContent(const std::string& content,
                          const ColourConverter& conv,
                          const std::string& where)
{
  CmykTokenFilter filter(conv, where);
  Pl_Buffer out("cmyk content");
  // Run the tokenizer directly so that exceptions from the filter propagate (qpdf turns
  // exceptions thrown while piping stream data into warnings)
  Pl_QPDFTokenizer tokenizer("cmyk tokenizer", &filter, &out);
  writeTokenizer(tokenizer, content);
  tokenizer.finish();
  return takeBuffer(out);
}

void convertContentStream(QPDFObjectHandle stream, const ColourConverter& conv)
{
  const auto where = objectName(stream);
  auto data = bufferString(*stream.getStreamData(qpdf_dl_generalized));
  stream.replaceStreamData(
      filterContent(data, conv, where), QPDFObjectHandle::newNull(), QPDFObjectHandle::newNull());
}

void convertPageContents(QPDF& qpdf, QPDFObjectHandle page, const ColourConverter& conv)
{
  const auto where = "page " + objectName(page);
  auto contents = page.getKey("/Contents");
  std::string data;
  if (contents.isStream())
    data = bufferString(*contents.getStreamData(qpdf_dl_generalized));
  else if (contents.isArray())
  {
    // Concatenate first, operators may be split across the streams
    for (auto& s : contents.getArrayAsVector())
    {
      if (!s.isStream())
        fail("/Contents array item is not a stream", where);
      data += bufferString(*s.getStreamData(qpdf_dl_generalized));
      data += '\n';
    }
  }
  else if (contents.isNull())
    return;
  else
    fail("unexpected /Contents type", where);

  page.replaceKey("/Contents",
                  QPDFObjectHandle::newStream(&qpdf, filterContent(data, conv, where)));
}

// ----------------------------------------------------------------------
// Images, shadings, groups
// ----------------------------------------------------------------------

void convertImage(QPDFObjectHandle image, const ColourConverter& conv)
{
  auto dict = image.getDict();
  if (!isName(dict.getKey("/ColorSpace"), "/DeviceRGB"))
    return;  // Anything else naming DeviceRGB is caught by the postcondition

  const auto where = "image " + objectName(image);
  auto bpc = dict.getKey("/BitsPerComponent");
  if (!bpc.isInteger() || bpc.getIntValue() != 8)
    fail("RGB image with other than 8 bits per component", where);
  if (!dict.getKey("/Decode").isNull())
    fail("RGB image with a /Decode array", where);
  if (dict.getKey("/Mask").isArray())
    fail("RGB image with a colour key /Mask", where);

  auto width = dict.getKey("/Width");
  auto height = dict.getKey("/Height");
  if (!width.isInteger() || !height.isInteger() || width.getIntValue() <= 0 ||
      height.getIntValue() <= 0)
    fail("invalid image size", where);
  const auto npixels = static_cast<std::size_t>(width.getIntValue()) *
                       static_cast<std::size_t>(height.getIntValue());

  auto data = image.getStreamData(qpdf_dl_all);
  if (data->getSize() < npixels * 3)
    fail("image data is truncated", where);

  std::string cmyk(npixels * 4, '\0');
  conv.convertPixels(data->getBuffer(), reinterpret_cast<unsigned char*>(&cmyk[0]), npixels);

  // Unfiltered data is Flate-compressed by QPDFWriter
  image.replaceStreamData(cmyk, QPDFObjectHandle::newNull(), QPDFObjectHandle::newNull());
  dict.replaceKey("/ColorSpace", QPDFObjectHandle::newName("/DeviceCMYK"));
  dict.removeKey("/DecodeParms");
}

void convertType2Function(QPDFObjectHandle fun,
                          const ColourConverter& conv,
                          std::set<QPDFObjGen>& done,
                          const std::string& where)
{
  if (fun.isIndirect() && !done.insert(fun.getObjGen()).second)
    return;
  if (!fun.isDictionary() || !fun.getKey("/FunctionType").isInteger() ||
      fun.getKey("/FunctionType").getIntValue() != 2)
    fail("stitched shading function is not of Type 2", where);
  if (fun.getKey("/C0").isNull() || fun.getKey("/C1").isNull())
    fail("Type 2 function without /C0 and /C1", where);
  convertRgbKey(fun, "/C0", conv, where);
  convertRgbKey(fun, "/C1", conv, where);
  fun.removeKey("/Range");
}

void convertShading(QPDFObjectHandle shading,
                    const ColourConverter& conv,
                    std::set<QPDFObjGen>& done)
{
  auto dict = shading.isStream() ? shading.getDict() : shading;
  if (!isName(dict.getKey("/ColorSpace"), "/DeviceRGB"))
    return;

  const auto where = "shading " + objectName(shading);
  auto type = dict.getKey("/ShadingType");
  if (!type.isInteger() || type.getIntValue() < 1 || type.getIntValue() > 3)
    fail("unsupported shading type", where);

  auto fun = dict.getKey("/Function");
  if (!fun.isDictionary() && !fun.isStream())
    fail("shading /Function is not a single function", where);
  auto fdict = fun.isStream() ? fun.getDict() : fun;
  auto ftype = fdict.getKey("/FunctionType");
  if (!ftype.isInteger())
    fail("shading function without /FunctionType", where);

  if (ftype.getIntValue() == 2)
    convertType2Function(fun, conv, done, where);
  else if (ftype.getIntValue() == 3)
  {
    if (!fun.isIndirect() || done.insert(fun.getObjGen()).second)
    {
      auto functions = fun.getKey("/Functions");
      if (!functions.isArray())
        fail("Type 3 function without /Functions", where);
      for (auto& f : functions.getArrayAsVector())
        convertType2Function(f, conv, done, where);
      fun.removeKey("/Range");
    }
  }
  else
    fail("unsupported shading function type " + std::to_string(ftype.getIntValue()), where);

  convertRgbKey(dict, "/Background", conv, where);
  dict.replaceKey("/ColorSpace", QPDFObjectHandle::newName("/DeviceCMYK"));
}

// ----------------------------------------------------------------------
// Object graph traversal
// ----------------------------------------------------------------------

class Rewriter
{
 public:
  Rewriter(QPDF& qpdf, const ColourConverter& conv) : itsQpdf(qpdf), itsConv(conv) {}

  void run()
  {
    for (auto& page : QPDFPageDocumentHelper(itsQpdf).getAllPages())
      convertPageContents(itsQpdf, page.getObjectHandle(), itsConv);
    visit(itsQpdf.getTrailer());
  }

 private:
  void visit(QPDFObjectHandle obj)
  {
    if (obj.isIndirect() && !itsVisited.insert(obj.getObjGen()).second)
      return;

    if (obj.isArray())
    {
      for (auto& item : obj.getArrayAsVector())
        visit(item);
      return;
    }

    if (!obj.isDictionary() && !obj.isStream())
      return;

    auto dict = obj.isStream() ? obj.getDict() : obj;
    process(obj, dict);

    for (const auto& key : dict.getKeys())
      if (key != "/Parent")
        visit(dict.getKey(key));
  }

  void process(QPDFObjectHandle obj, QPDFObjectHandle dict)
  {
    auto subtype = dict.getKey("/Subtype");

    if (obj.isStream())
    {
      if (isName(subtype, "/Form"))
        convertContentStream(obj, itsConv);
      else if (isName(subtype, "/Image"))
        convertImage(obj, itsConv);
      else if (dict.getKey("/PatternType").isInteger() &&
               dict.getKey("/PatternType").getIntValue() == 1)
        convertContentStream(obj, itsConv);  // tiling pattern
    }

    if (!dict.getKey("/ShadingType").isNull())
      convertShading(obj, itsConv, itsFunctions);

    // Type 3 font glyph procedures
    if (isName(subtype, "/Type3"))
    {
      auto procs = dict.getKey("/CharProcs");
      if (procs.isDictionary())
        for (const auto& key : procs.getKeys())
        {
          auto proc = procs.getKey(key);
          if (proc.isStream() && (!proc.isIndirect() || itsVisited.insert(proc.getObjGen()).second))
            convertContentStream(proc, itsConv);
        }
    }

    // Transparency groups
    if (isName(dict.getKey("/S"), "/Transparency") && isName(dict.getKey("/CS"), "/DeviceRGB"))
      dict.replaceKey("/CS", QPDFObjectHandle::newName("/DeviceCMYK"));

    // Soft mask backdrop colour, expressed in the (now CMYK) group colour space
    if ((isName(dict.getKey("/S"), "/Luminosity") || isName(dict.getKey("/S"), "/Alpha")) &&
        dict.getKey("/BC").isArray() && dict.getKey("/BC").getArrayNItems() == 3)
      convertRgbKey(dict, "/BC", itsConv, "soft mask " + objectName(obj));
  }

  QPDF& itsQpdf;
  const ColourConverter& itsConv;
  std::set<QPDFObjGen> itsVisited;
  std::set<QPDFObjGen> itsFunctions;
};

// ----------------------------------------------------------------------
// Postcondition: no RGB left
// ----------------------------------------------------------------------

class RgbCheckFilter : public QPDFObjectHandle::TokenFilter
{
 public:
  explicit RgbCheckFilter(std::string where) : itsWhere(std::move(where)) {}

  void handleToken(QPDFTokenizer::Token const& token) override
  {
    if (token.getType() == QPDFTokenizer::tt_word &&
        (token.getValue() == "rg" || token.getValue() == "RG"))
      fail("operator " + token.getValue() + " left after conversion", itsWhere);
    if (token.getType() == QPDFTokenizer::tt_name && isRgbName(token.getValue()))
      fail("name " + token.getValue() + " left after conversion", itsWhere);
  }

 private:
  std::string itsWhere;
};

void checkContent(QPDFObjectHandle stream, const std::string& where)
{
  RgbCheckFilter filter(where);
  Pl_Buffer out("check");
  Pl_QPDFTokenizer tokenizer("check tokenizer", &filter, &out);
  auto data = stream.getStreamData(qpdf_dl_generalized);
  tokenizer.write(data->getBuffer(), data->getSize());
  tokenizer.finish();
}

void checkNoRgb(QPDF& qpdf)
{
  for (auto& page : QPDFPageDocumentHelper(qpdf).getAllPages())
  {
    auto contents = page.getObjectHandle().getKey("/Contents");
    if (contents.isStream())
      checkContent(contents, "page " + objectName(page.getObjectHandle()));
    else if (contents.isArray())
      for (auto& s : contents.getArrayAsVector())
        checkContent(s, "page " + objectName(page.getObjectHandle()));
  }

  for (auto& obj : qpdf.getAllObjects())
  {
    const bool stream = obj.isStream();
    auto dict = stream ? obj.getDict() : obj;
    const auto text = dict.unparseResolved();
    for (const auto* name : {"/DeviceRGB", "/CalRGB"})
      if (text.find(name) != std::string::npos)
        fail(std::string("colour space ") + name + " left after conversion", objectName(obj));

    if (!dict.isDictionary())
      continue;
    auto subtype = dict.getKey("/Subtype");
    if (isName(subtype, "/Type3") && dict.getKey("/CharProcs").isDictionary())
    {
      auto procs = dict.getKey("/CharProcs");
      for (const auto& key : procs.getKeys())
        if (procs.getKey(key).isStream())
          checkContent(procs.getKey(key), "Type 3 glyph " + key + " of " + objectName(obj));
    }
    if (stream && (isName(subtype, "/Form") || (dict.getKey("/PatternType").isInteger() &&
                                                dict.getKey("/PatternType").getIntValue() == 1)))
      checkContent(obj, objectName(obj));
  }
}

std::string writePdf(QPDF& qpdf)
{
  QPDFWriter writer(qpdf);
  writer.setOutputMemory();
  writer.setCompressStreams(true);
  writer.setDeterministicID(true);
  writer.write();
  return takeBuffer(writer);
}

}  // namespace

std::string pdfToCmyk(const std::string& pdf, const ColourConverter& conv)
{
  try
  {
    QPDF qpdf;
    qpdf.setSuppressWarnings(true);
    qpdf.processMemoryFile("cairo pdf", pdf.data(), pdf.size());

    Rewriter(qpdf, conv).run();
    auto ret = writePdf(qpdf);

    // Verify the written result, not the in-memory state
    checkPdfIsCmyk(ret);

    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "PDF RGB to CMYK conversion failed");
  }
}

void checkPdfIsCmyk(const std::string& pdf)
{
  try
  {
    QPDF check;
    check.setSuppressWarnings(true);
    check.processMemoryFile("cmyk pdf", pdf.data(), pdf.size());
    checkNoRgb(check);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "PDF is not pure CMYK");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
