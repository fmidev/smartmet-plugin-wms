#include "press/TextBlockLayer.h"
#include "Config.h"
#include "Hash.h"
#include "JsonTools.h"
#include "State.h"
#include "TextUtility.h"
#include "press/Hyphenation.h"
#include "press/ParagraphFitter.h"
#include "press/Settings.h"
#include "press/PangoMeasure.h"
#include "press/TextMeasure.h"
#include "press/TextWrap.h"
#include "press/TimeFormat.h"
#include "press/UnicodeLayout.h"
#include <ctpp2/CDT.hpp>
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <spine/Convenience.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <algorithm>
#include <cctype>
#include <cmath>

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
// SVG coordinate with at most two decimals
std::string coord(double theValue)
{
  auto s = fmt::format("{:.2f}", theValue);
  while (s.back() == '0')
    s.pop_back();
  if (s.back() == '.')
    s.pop_back();
  if (s == "-0")
    s = "0";
  return s;
}

std::string latin1_to_utf8(const std::string& theText)
{
  std::string ret;
  ret.reserve(theText.size() + theText.size() / 8);
  for (unsigned char c : theText)
  {
    if (c < 0x80)
      ret += static_cast<char>(c);
    else
    {
      ret += static_cast<char>(0xC0 | (c >> 6));
      ret += static_cast<char>(0x80 | (c & 0x3F));
    }
  }
  return ret;
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void TextBlockLayer::init(Json::Value& theJson,
                          const State& theState,
                          const Config& theConfig,
                          const Properties& theProperties)
{
  try
  {
    requireEnabled(theConfig, "textblock");

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Textblock-layer JSON is not a JSON object");

    // "source" names a configured text here, Properties would take it as a data source
    JsonTools::remove_string(source, theJson, "source", source);

    Layer::init(theJson, theState, theConfig, theProperties);

    type = "textblock";

    JsonTools::remove_double(x, theJson, "x");
    JsonTools::remove_double(y, theJson, "y");
    JsonTools::remove_double(width, theJson, "width");
    if (width <= 0)
      throw Fmi::Exception(BCP, "Textblock layer: width must be positive");

    double lh = 0;
    if (theJson.isMember("line_height"))
    {
      JsonTools::remove_double(lh, theJson, "line_height");
      if (lh <= 0)
        throw Fmi::Exception(BCP, "Textblock layer: line_height must be positive");
      line_height = lh;
    }

    JsonTools::remove_string(align, theJson, "align", align);
    if (align == "justify")
      justify = true;
    else if (!align.empty() && align != "left" && align != "start" && align != "right")
      throw Fmi::Exception(
                BCP, "Textblock layer: align must be 'start', 'left', 'right' or 'justify'")
          .addParameter("align", align);

    JsonTools::remove_string(layout, theJson, "layout", layout);
    if (!layout.empty() && layout != "classic" && layout != "unicode")
      throw Fmi::Exception(BCP, "Textblock layer: layout must be 'classic' or 'unicode'")
          .addParameter("layout", layout);

    JsonTools::remove_string(direction, theJson, "direction", direction);
    if (!direction.empty() && direction != "auto" && direction != "ltr" && direction != "rtl")
      throw Fmi::Exception(BCP, "Textblock layer: direction must be 'auto', 'ltr' or 'rtl'")
          .addParameter("direction", direction);

    if (layout == "classic")
      checkClassic();

    // qdpress paragraphs: polygon, hyphenation, tolerance, indent
    auto shape_json = JsonTools::remove(theJson, "shape");
    if (!shape_json.isNull())
    {
      if (!shape_json.isArray() || shape_json.size() < 3)
        throw Fmi::Exception(BCP, "Textblock layer: shape must be an array of at least 3 [x, y] points");
      for (const auto& point : shape_json)
      {
        if (!point.isArray() || point.size() != 2 || !point[0].isNumeric() || !point[1].isNumeric())
          throw Fmi::Exception(BCP, "Textblock layer: a shape point must be an array [x, y] of numbers");
        if (!std::isfinite(point[0].asDouble()) || !std::isfinite(point[1].asDouble()))
          throw Fmi::Exception(BCP, "Textblock layer: a shape point must be finite");
        shape.emplace_back(point[0].asDouble(), point[1].asDouble());
      }
    }

    JsonTools::remove_string(hyphenate, theJson, "hyphenate", hyphenate);
    if (hyphenate != "none" && hyphenate != "qdpress")
      throw Fmi::Exception(BCP, "Textblock layer: hyphenate must be 'none' or 'qdpress'")
          .addParameter("hyphenate", hyphenate);

    JsonTools::remove_bool(avoid_orphans, theJson, "avoid_orphans", false);
    if (avoid_orphans && hyphenate != "qdpress")
      throw Fmi::Exception(BCP, "Textblock layer: avoid_orphans needs hyphenate 'qdpress'");

    if (theJson.isMember("tolerance"))
    {
      JsonTools::remove_double(tolerance, theJson, "tolerance");
      if (!std::isfinite(tolerance) || tolerance < 0)
        throw Fmi::Exception(BCP, "Textblock layer: tolerance must not be negative");
    }
    if (theJson.isMember("indent"))
    {
      JsonTools::remove_double(indent, theJson, "indent");
      if (!std::isfinite(indent))
        throw Fmi::Exception(BCP, "Textblock layer: indent must be finite");
    }

    auto json = JsonTools::remove(theJson, "text");
    if (!json.isNull())
      text.init(json, theConfig);
    json = JsonTools::remove(theJson, "prefix");
    if (!json.isNull())
      prefix.init(json, theConfig);

    if (!source.empty() && !text.empty())
      throw Fmi::Exception(BCP, "Textblock layer: give either text or source, not both");
    if (source.empty() && text.empty())
      throw Fmi::Exception(BCP, "Textblock layer: either text or source is required");

    if (!source.empty() && theConfig.pressTexts().find(source) == theConfig.pressTexts().end())
      throw Fmi::Exception(BCP, "Textblock layer: unknown source, not in press.texts")
          .addParameter("source", source);

    // The font size must be measurable: px or pt
    if (!attributes.value("font-size").empty())
      parseFontSize(attributes.value("font-size"));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Read the named source text
 */
// ----------------------------------------------------------------------

std::string TextBlockLayer::readSource(const Config& theConfig) const
{
  const auto& texts = theConfig.pressTexts();
  const auto it = texts.find(source);
  if (it == texts.end())
    return {};

  std::ifstream in(it->second.path, std::ios::binary);
  if (!in)
  {
    std::cerr << Spine::log_time_str() << " Warning: press textblock source '" << source
              << "' is not readable, text dropped\n";
    return {};
  }
  std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

  if (it->second.encoding == "ISO-8859-1")
    return latin1_to_utf8(content);
  return content;
}

// ----------------------------------------------------------------------
/*!
 * \brief The classic layout has no right alignment and no direction
 */
// ----------------------------------------------------------------------

void TextBlockLayer::checkClassic() const
{
  if (align == "right")
    throw Fmi::Exception(BCP, "Textblock layer: align 'right' needs the unicode layout");
  if (!direction.empty())
    throw Fmi::Exception(BCP, "Textblock layer: direction needs the unicode layout");
}

// ----------------------------------------------------------------------
/*!
 * \brief The text of the layer in the language, empty if unavailable
 */
// ----------------------------------------------------------------------

std::string TextBlockLayer::content(const std::string& theLanguage, const Config& theConfig) const
{
  // The prefix of the text (qdpress AddInFront), in the same language rules as the text
  std::string front;
  if (!prefix.empty())
  {
    const std::string* found_prefix = nullptr;
    for (const auto& tag : languageCandidates(theLanguage, theConfig.defaultLanguage()))
      if ((found_prefix = prefix.find(tag)) != nullptr)
        break;
    front = found_prefix ? *found_prefix : prefix.translate(theLanguage, theConfig.defaultLanguage());
  }

  if (!source.empty())
  {
    const auto body = readSource(theConfig);
    // A prefix needs a text to be in front of
    return body.empty() ? body : front + body;
  }

  // Regional tags (sv-FI) find the texts of their fallbacks (sv) first
  const std::string* found = nullptr;
  for (const auto& tag : languageCandidates(theLanguage, theConfig.defaultLanguage()))
    if ((found = text.find(tag)) != nullptr)
      break;
  return front + (found ? *found : text.translate(theLanguage, theConfig.defaultLanguage()));
}

// ----------------------------------------------------------------------
/*!
 * \brief Which layout path lays out the text
 *
 * Without the layout key the classic path (toy font measuring, space wrapping) serves text in
 * Latin, Greek and Cyrillic script, the unicode path everything with another script or a strong
 * right-to-left character.
 */
// ----------------------------------------------------------------------

bool TextBlockLayer::useUnicodeLayout(const std::string& theContent) const
{
  if (layout == "unicode")
    return true;
  if (layout == "classic")
    return false;
  return needsUnicodeLayout(theContent);
}

// ----------------------------------------------------------------------
/*!
 * \brief The qdpress paragraph rules of the layer
 */
// ----------------------------------------------------------------------

TextBlockLayer::FitSetup TextBlockLayer::fitOptions(double theFontSize) const
{
  FitSetup ret;
  ret.options.tolerance = tolerance;
  ret.options.indent = indent;
  if (hyphenate != "none")
  {
    ret.hyphenator = makeHyphenator(hyphenate);
    ret.options.hyphenator = ret.hyphenator.get();
    ret.options.hyphen.avoid_orphans = avoid_orphans;
    // As in qdpress, a column of a rectangle is narrow below 12 font sizes; a polygon never
    ret.options.hyphen.narrow_column = shape.empty() && isNarrowColumn(width, theFontSize);
  }
  return ret;
}

LineSpan TextBlockLayer::lineSpans(double theStep) const
{
  if (shape.empty())
  {
    const double x0 = x;
    const double x1 = x + width;
    return [x0, x1](std::size_t) { return std::make_pair(x0, x1); };
  }
  return shapeLineSpans(shape, firstBaseline(theStep), theStep);
}

double TextBlockLayer::firstBaseline(double theStep) const
{
  return shape.empty() ? y : polygonTop(shape) + theStep / 2;
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void TextBlockLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    const auto& config = theState.getConfig();
    const auto lang = language ? *language : config.defaultLanguage();

    const std::string content = this->content(lang, config);

    // An unavailable text is dropped
    if (content.empty())
      return;

    if (useUnicodeLayout(content))
    {
      generateUnicode(content, lang, theGlobals, theLayersCdt, theState);
      return;
    }
    checkClassic();

    // The text is measured with the font of the attributes. The size may be fractional px or pt;
    // without one the default size is measured, and emitted below so that the rendering matches.
    const auto style = getTextStyle(attributes, text_style_t());
    const bool has_size = !attributes.value("font-size").empty();
    const double size = has_size ? parseFontSize(attributes.value("font-size")) : default_font_size;
    const auto measure = [&style, size](const std::string& s)
    { return measureText(s, style.fontfamily, size, style.fontstyle, style.fontweight).width; };

    const double step =
        line_height
            ? *line_height
            : 1.2 * measureText("Ag", style.fontfamily, size, style.fontstyle, style.fontweight)
                        .height;

    const auto fit = fitOptions(size);
    const double y0 = firstBaseline(step);

    // Without a shape the lines are 0..width from x, so that the width is the width itself
    const double origin = shape.empty() ? x : 0.0;
    const LineSpan spans =
        shape.empty() ? LineSpan([w = width](std::size_t) { return std::make_pair(0.0, w); })
                      : lineSpans(step);

    // The lines of the paragraphs, an empty line between the paragraphs
    struct Line
    {
      std::vector<std::string> words;
      double x = 0;
      double avail = 0;
      bool last = false;
    };
    std::vector<Line> lines;
    {
      bool first_paragraph = true;
      for (const auto& paragraph : paragraphTexts(content))
      {
        if (!first_paragraph)
          lines.emplace_back();
        first_paragraph = false;
        const auto fitted = fitParagraph(paragraph, measure, spans, lines.size(), fit.options);
        for (std::size_t k = 0; k < fitted.size(); ++k)
        {
          Line line;
          line.words = fitted[k].words;
          line.x = origin + spans(lines.size()).first + fitted[k].offset;
          line.avail = fitted[k].avail;
          line.last = (k + 1 == fitted.size());
          lines.push_back(std::move(line));
        }
      }
    }
    if (lines.empty())
      return;

    // One group with the layer attributes, the qid is the default id
    Attributes attrs = attributes;
    if (!qid.empty() && attrs.value("id").empty())
      attrs.add("id", qid);
    if (!has_size)
      attrs.add("font-size", fmt::format("{}px", default_font_size));

    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";
    group_cdt["end"] = "</g>";
    group_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
    theState.addAttributes(theGlobals, group_cdt, attrs);

    for (std::size_t i = 0; i < lines.size(); ++i)
    {
      if (lines[i].words.empty())
        continue;
      std::string joined;
      for (const auto& word : lines[i].words)
        joined += (joined.empty() ? "" : " ") + word;

      CTPP::CDT text_cdt(CTPP::CDT::HASH_VAL);
      text_cdt["start"] = "<text";
      text_cdt["end"] = ">" + Fmi::safexmlescape(joined) + "</text>";
      text_cdt["attributes"]["x"] = coord(lines[i].x);
      text_cdt["attributes"]["y"] = coord(y0 + static_cast<double>(i) * step);

      // Justified: every line but the last of a paragraph fills the width. Each word is placed
      // by a tspan, librsvg ignores textLength and lengthAdjust.
      if (justify && !lines[i].last)
      {
        const auto& words = lines[i].words;
        if (words.size() > 1)
        {
          const auto offsets = justifyWords(words, lines[i].avail, measure);
          std::string spans_text;
          for (std::size_t w = 0; w < words.size(); ++w)
            spans_text += "<tspan x=\"" + coord(lines[i].x + offsets[w]) + "\">" +
                          Fmi::safexmlescape(words[w]) + "</tspan>";
          text_cdt["end"] = ">" + spans_text + "</text>";
        }
      }
      group_cdt["tags"].PushBack(text_cdt);
    }

    theLayersCdt.PushBack(group_cdt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The unicode layout: ICU line breaks and bidi, pango widths, positioned pieces
 *
 * Each line is a <text y> with one <tspan x direction unicode-bidi="bidi-override"> per piece, so
 * no renderer needs to reorder or justify anything.
 */
// ----------------------------------------------------------------------

void TextBlockLayer::generateUnicode(const std::string& theContent,
                                     const std::string& theLanguage,
                                     CTPP::CDT& theGlobals,
                                     CTPP::CDT& theLayersCdt,
                                     State& theState) const
{
  const auto style = getTextStyle(attributes, text_style_t());
  const bool has_size = !attributes.value("font-size").empty();
  const double size = has_size ? parseFontSize(attributes.value("font-size")) : default_font_size;
  const Measure measure = [&](const std::string& s)
  { return pangoWidth(s, style.fontfamily, size, style.fontstyle, style.fontweight, theLanguage); };

  const auto dir = (direction == "ltr" ? Direction::Ltr
                                       : (direction == "rtl" ? Direction::Rtl : Direction::Auto));
  const std::string alignment = align.empty() ? "start" : align;

  const double step =
      line_height ? *line_height
                  : pangoLineHeight(
                        style.fontfamily, size, style.fontstyle, style.fontweight, theLanguage);
  const LineSpan span = lineSpans(step);
  const double y0 = firstBaseline(step);
  const auto fit = fitOptions(size);

  // Paragraphs are separated by one empty line, as in the classic layout
  std::vector<LaidLine> lines;
  bool first = true;
  for (const auto& paragraph : splitUnicodeParagraphs(theContent))
  {
    if (!first)
      lines.emplace_back();
    first = false;
    auto laid = layoutParagraph(
        paragraph, theLanguage, dir, alignment, span, measure, lines.size(), &fit.options);
    lines.insert(lines.end(), laid.begin(), laid.end());
  }
  if (lines.empty())
    return;

  Attributes attrs = attributes;
  if (!qid.empty() && attrs.value("id").empty())
    attrs.add("id", qid);
  if (!has_size)
    attrs.add("font-size", fmt::format("{}px", default_font_size));

  CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
  group_cdt["start"] = "<g";
  group_cdt["end"] = "</g>";
  group_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
  theState.addAttributes(theGlobals, group_cdt, attrs);

  for (std::size_t i = 0; i < lines.size(); ++i)
  {
    if (lines[i].pieces.empty())
      continue;
    std::string spans;
    for (const auto& piece : lines[i].pieces)
      spans += "<tspan x=\"" + coord(piece.x) + "\" direction=\"" + (piece.rtl ? "rtl" : "ltr") +
               "\" unicode-bidi=\"bidi-override\">" + Fmi::safexmlescape(piece.text) +
               "</tspan>";
    CTPP::CDT text_cdt(CTPP::CDT::HASH_VAL);
    text_cdt["start"] = "<text";
    text_cdt["end"] = ">" + spans + "</text>";
    text_cdt["attributes"]["y"] = coord(y0 + static_cast<double>(i) * step);
    text_cdt["attributes"]["text-anchor"] = "start";
    group_cdt["tags"].PushBack(text_cdt);
  }
  theLayersCdt.PushBack(group_cdt);
}

void TextBlockLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t TextBlockLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
    Fmi::hash_combine(hash, Fmi::hash_value(x));
    Fmi::hash_combine(hash, Fmi::hash_value(y));
    Fmi::hash_combine(hash, Fmi::hash_value(width));
    Fmi::hash_combine(hash, Fmi::hash_value(line_height.has_value()));
    if (line_height)
      Fmi::hash_combine(hash, Fmi::hash_value(*line_height));
    Fmi::hash_combine(hash, Fmi::hash_value(source));
    if (justify)
      Fmi::hash_combine(hash, Fmi::hash_value(justify));

    // The qdpress paragraph keys are in the hash only when used (what it always was otherwise)
    if (!shape.empty())
    {
      Fmi::hash_combine(hash, Fmi::hash_value(std::string("shape")));
      for (const auto& point : shape)
      {
        Fmi::hash_combine(hash, Fmi::hash_value(point.first));
        Fmi::hash_combine(hash, Fmi::hash_value(point.second));
      }
    }
    if (hyphenate != "none")
      Fmi::hash_combine(hash, Fmi::hash_value(hyphenate));
    if (avoid_orphans)
      Fmi::hash_combine(hash, Fmi::hash_value(std::string("avoid_orphans")));
    if (tolerance != 0)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(std::string("tolerance")));
      Fmi::hash_combine(hash, Fmi::hash_value(tolerance));
    }
    if (indent != 0)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(std::string("indent")));
      Fmi::hash_combine(hash, Fmi::hash_value(indent));
    }
    Fmi::hash_combine(hash, text.hash_value(theState));
    // Set only with the key prefix, other hashes stay the same
    if (!prefix.empty())
      Fmi::hash_combine(hash, prefix.hash_value(theState));

    const auto& config = theState.getConfig();
    const auto lang = language ? *language : config.defaultLanguage();
    Fmi::hash_combine(hash, Fmi::hash_value(lang));

    // The classic path ignores these (and its hash is what it always was)
    std::string chosen;
    if (layout.empty())
    {
      try
      {
        chosen = content(lang, config);
      }
      catch (...)
      {
        // generate reports the missing text
      }
    }
    if (useUnicodeLayout(chosen))
    {
      Fmi::hash_combine(hash, Fmi::hash_value(std::string("unicode")));
      Fmi::hash_combine(hash, Fmi::hash_value(direction.empty() ? std::string("auto") : direction));
      Fmi::hash_combine(hash, Fmi::hash_value(align.empty() ? std::string("start") : align));
    }

    // The source file changes between renders, the cached output must follow
    if (!source.empty())
    {
      const auto it = config.pressTexts().find(source);
      if (it != config.pressTexts().end())
      {
        Fmi::hash_combine(hash, Fmi::hash_value(it->second.encoding));
        std::error_code ec;
        const auto size = std::filesystem::file_size(it->second.path, ec);
        if (!ec)
          Fmi::hash_combine(hash, Fmi::hash_value(static_cast<std::size_t>(size)));
        const auto mtime = std::filesystem::last_write_time(it->second.path, ec);
        if (!ec)
          Fmi::hash_combine(
              hash, Fmi::hash_value(static_cast<long long>(mtime.time_since_epoch().count())));
      }
    }
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Calculating hash_value for the layer failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
