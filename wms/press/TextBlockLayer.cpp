#include "press/TextBlockLayer.h"
#include "Config.h"
#include "Hash.h"
#include "JsonTools.h"
#include "State.h"
#include "TextUtility.h"
#include "press/Settings.h"
#include "press/TextMeasure.h"
#include "press/TextWrap.h"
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

    std::string align = "left";
    JsonTools::remove_string(align, theJson, "align", align);
    if (align == "justify")
      justify = true;
    else if (align != "left")
      throw Fmi::Exception(BCP, "Textblock layer: align must be 'left' or 'justify'")
          .addParameter("align", align);

    auto json = JsonTools::remove(theJson, "text");
    if (!json.isNull())
      text.init(json, theConfig);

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

    std::string content;
    if (source.empty())
    {
      // Regional tags (sv-FI) find the texts of their fallbacks (sv) first
      const std::string* found = nullptr;
      for (const auto& tag : languageCandidates(lang, config.defaultLanguage()))
        if ((found = text.find(tag)) != nullptr)
          break;
      content = found ? *found : text.translate(lang, config.defaultLanguage());
    }
    else
      content = readSource(config);

    // An unavailable text is dropped
    if (content.empty())
      return;

    // The text is measured with the font of the attributes. The size may be fractional px or pt;
    // without one the default size is measured, and emitted below so that the rendering matches.
    const auto style = getTextStyle(attributes, text_style_t());
    const bool has_size = !attributes.value("font-size").empty();
    const double size = has_size ? parseFontSize(attributes.value("font-size")) : default_font_size;
    const auto measure = [&style, size](const std::string& s)
    { return measureText(s, style.fontfamily, size, style.fontstyle, style.fontweight).width; };

    const auto lines = wrapText(content, width, measure);
    if (lines.empty())
      return;

    const double step =
        line_height
            ? *line_height
            : 1.2 * measureText("Ag", style.fontfamily, size, style.fontstyle, style.fontweight)
                        .height;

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
      if (lines[i].empty())
        continue;
      CTPP::CDT text_cdt(CTPP::CDT::HASH_VAL);
      text_cdt["start"] = "<text";
      text_cdt["end"] = ">" + Fmi::safexmlescape(lines[i]) + "</text>";
      text_cdt["attributes"]["x"] = coord(x);
      text_cdt["attributes"]["y"] = coord(y + static_cast<double>(i) * step);

      // Justified: every line but the last of a paragraph fills the width. Each word is placed
      // by a tspan, librsvg ignores textLength and lengthAdjust.
      const bool last = (i + 1 == lines.size() || lines[i + 1].empty());
      if (justify && !last)
      {
        const auto words = splitWords(lines[i]);
        if (words.size() > 1)
        {
          const auto offsets = justifyWords(words, width, measure);
          std::string spans;
          for (std::size_t w = 0; w < words.size(); ++w)
            spans += "<tspan x=\"" + coord(x + offsets[w]) + "\">" + Fmi::safexmlescape(words[w]) +
                     "</tspan>";
          text_cdt["end"] = ">" + spans + "</text>";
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
    Fmi::hash_combine(hash, text.hash_value(theState));

    const auto& config = theState.getConfig();
    const auto lang = language ? *language : config.defaultLanguage();
    Fmi::hash_combine(hash, Fmi::hash_value(lang));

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
