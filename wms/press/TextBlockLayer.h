// ======================================================================
/*!
 * \brief Press text block layer
 *
 * Replaces qdpress #Text and #ColumnText: a static text or a named server side text (for example
 * a textgen forecast) wrapped into a box of the given width.
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include "Text.h"
#include "press/Hyphenation.h"
#include "press/ParagraphFitter.h"
#include "press/ShapeSpans.h"
#include <memory>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class State;

namespace Press
{
class TextBlockLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  double x = 0;
  double y = 0;
  double width = 100;
  std::optional<double> line_height;  // default is derived from the font
  bool justify = false;               // align "justify": lines but the paragraph last fill width
  std::string align;                  // as given: left, start, right or justify; empty if not given
  std::string layout;                 // as given: classic or unicode; empty = by language
  std::string direction;              // as given: auto, ltr or rtl; empty if not given
  Polygon shape;                      // lines are laid out inside this polygon; empty = the box
  std::string hyphenate = "none";     // hyphenation of broken words: none or qdpress
  bool avoid_orphans = false;         // qdpress AvoidOrphanSyllables (hyphenate qdpress only)
  double tolerance = 0;               // a line missing at most this much is output as it is
  double indent = 0;                  // the first line of a paragraph starts this much later
  std::string source;                 // name of a text in the plugin configuration (press.texts)
  Text text{"text"};                  // inline text, per language
  Text prefix{"prefix"};              // put in front of the text or source text, per language

 private:
  // The paragraph fitter options of the layer; keeps the hyphenator they point to
  struct FitSetup
  {
    std::unique_ptr<Hyphenator> hyphenator;
    FitOptions options;
  };
  FitSetup fitOptions(double theFontSize) const;

  // The span of every line: the box, or the polygon at the baseline of the line
  LineSpan lineSpans(double theStep) const;

  // The baseline of the first line: y, or half a line below the top of the polygon
  double firstBaseline(double theStep) const;

  // The text of the source file converted to UTF-8, empty if not available
  std::string readSource(const Config& theConfig) const;

  // The text of the layer in the language, empty if unavailable
  std::string content(const std::string& theLanguage, const Config& theConfig) const;

  // True if the text is laid out by the unicode path (see press-layers.md 6)
  bool useUnicodeLayout(const std::string& theContent) const;

  // Right alignment and a direction only exist in the unicode layout
  void checkClassic() const;

  void generateUnicode(const std::string& theContent,
                       const std::string& theLanguage,
                       CTPP::CDT& theGlobals,
                       CTPP::CDT& theLayersCdt,
                       State& theState) const;

};  // class TextBlockLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
