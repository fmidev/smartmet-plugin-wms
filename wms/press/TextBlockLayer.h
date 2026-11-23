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
  std::string source;                 // name of a text in the plugin configuration (press.texts)
  Text text{"text"};                  // inline text, per language

 private:
  // The text of the source file converted to UTF-8, empty if not available
  std::string readSource(const Config& theConfig) const;

};  // class TextBlockLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
