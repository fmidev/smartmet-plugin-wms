// ======================================================================
/*!
 * \brief Press image layer
 *
 * Replaces qdpress #SubImage and #FixedSymbol: placed artwork (background maps, masks, legends,
 * logos) from the customer symbols directory, scaled per axis and optionally rotated.
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>
#include <cmath>
#include <optional>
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
// The intrinsic size of the artwork
struct ViewBox
{
  double x = 0;
  double y = 0;
  double width = 0;
  double height = 0;
};

// The viewBox of the root element (symbol or svg) of the symbol content, throws if missing/invalid
inline ViewBox parseViewBox(const std::string& theSymbolContent)
{
  // Locate the root element start tag, skipping the XML declaration, comments and doctype
  std::size_t pos = 0;
  while (true)
  {
    pos = theSymbolContent.find('<', pos);
    if (pos == std::string::npos)
      throw Fmi::Exception(BCP, "Symbol has no root element");
    if (pos + 1 < theSymbolContent.size() && theSymbolContent[pos + 1] != '?' &&
        theSymbolContent[pos + 1] != '!')
      break;
    ++pos;
  }
  const auto end = theSymbolContent.find('>', pos);
  if (end == std::string::npos)
    throw Fmi::Exception(BCP, "Symbol root element is not terminated");
  const std::string tag = theSymbolContent.substr(pos, end - pos);

  // The attribute name must be preceded by white space
  std::size_t a = 0;
  while (true)
  {
    a = tag.find("viewBox", a);
    if (a == std::string::npos)
      throw Fmi::Exception(BCP, "Symbol has no viewBox");
    if (a > 0 && std::isspace(static_cast<unsigned char>(tag[a - 1])))
      break;
    ++a;
  }
  a += 7;
  while (a < tag.size() && std::isspace(static_cast<unsigned char>(tag[a])))
    ++a;
  if (a >= tag.size() || tag[a] != '=')
    throw Fmi::Exception(BCP, "Symbol viewBox is invalid");
  ++a;
  while (a < tag.size() && std::isspace(static_cast<unsigned char>(tag[a])))
    ++a;
  if (a >= tag.size() || (tag[a] != '"' && tag[a] != '\''))
    throw Fmi::Exception(BCP, "Symbol viewBox is invalid");
  const char quote = tag[a];
  const auto close = tag.find(quote, a + 1);
  if (close == std::string::npos)
    throw Fmi::Exception(BCP, "Symbol viewBox is invalid");
  std::string value = tag.substr(a + 1, close - a - 1);

  for (auto& c : value)
    if (c == ',')
      c = ' ';

  double n[4];
  std::size_t count = 0;
  std::size_t i = 0;
  while (i < value.size())
  {
    if (std::isspace(static_cast<unsigned char>(value[i])))
    {
      ++i;
      continue;
    }
    auto j = i;
    while (j < value.size() && !std::isspace(static_cast<unsigned char>(value[j])))
      ++j;
    if (count == 4)
      throw Fmi::Exception(BCP, "Symbol viewBox is invalid").addParameter("viewBox", value);
    try
    {
      std::size_t used = 0;
      n[count++] = std::stod(value.substr(i, j - i), &used);
      if (used != j - i)
        throw std::invalid_argument("trailing");
    }
    catch (const std::exception&)
    {
      throw Fmi::Exception(BCP, "Symbol viewBox is invalid").addParameter("viewBox", value);
    }
    i = j;
  }
  if (count != 4 || !(n[2] > 0) || !(n[3] > 0) || !std::isfinite(n[0]) || !std::isfinite(n[1]) ||
      !std::isfinite(n[2]) || !std::isfinite(n[3]))
    throw Fmi::Exception(BCP, "Symbol viewBox is invalid").addParameter("viewBox", value);

  return ViewBox{n[0], n[1], n[2], n[3]};
}

// The transform placing the artwork top left at x,y with the given size; a missing size follows
// the aspect ratio of the other one
inline std::string imageTransform(double x,
                                  double y,
                                  std::optional<double> width,
                                  std::optional<double> height,
                                  double rotate,
                                  const ViewBox& vb)
{
  if (!width && !height)
    throw Fmi::Exception(BCP, "Image needs a width or a height");

  double sx = 0;
  double sy = 0;
  if (width)
    sx = *width / vb.width;
  if (height)
    sy = *height / vb.height;
  if (!width)
    sx = sy;
  if (!height)
    sy = sx;

  auto ret = fmt::format("translate({},{})", x, y);
  if (rotate != 0)
    ret += fmt::format(" rotate({})", rotate);
  ret += fmt::format(" scale({},{})", sx, sy);
  // The <use> has the viewBox size as width and height, so the symbol or svg viewport maps the
  // viewBox origin to the origin of the <use>: no translation by the viewBox origin.
  return ret;
}

class ImageLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  std::string symbol;  // name in the customer symbols directory
  double x = 0;
  double y = 0;
  std::optional<double> width;
  std::optional<double> height;
  double rotate = 0;  // degrees

  // Clip rectangle in the parent coordinates, not rotated or scaled with the image
  struct Clip
  {
    double x = 0;
    double y = 0;
    double width = 0;
    double height = 0;
  };
  std::optional<Clip> clip_rect;  // JSON key "clip" (Properties::clip is the generic boolean)

};  // class ImageLayer

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
