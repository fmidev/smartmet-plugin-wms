#include "press/TextMeasure.h"
#include <boost/functional/hash.hpp>
#include <macgyver/Exception.h>
#include <macgyver/LRUCache.h>
#include <algorithm>
#include <cairo.h>
#include <cctype>
#include <cmath>
#include <memory>
#include <mutex>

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
Fmi::LRUCache<TextExtents> g_cache(10000);
std::mutex g_cairo_mutex;

bool isBold(const std::string& theWeight)
{
  if (theWeight == "bold" || theWeight == "bolder")
    return true;
  try
  {
    std::size_t used = 0;
    const int w = std::stoi(theWeight, &used);
    return used == theWeight.size() && w >= 600;
  }
  catch (...)
  {
    return false;
  }
}

TextExtents measureWithCairo(const std::string& theText,
                             const std::string& theFamily,
                             double theSize,
                             const std::string& theStyle,
                             const std::string& theWeight)
{
  cairo_font_slant_t slant = CAIRO_FONT_SLANT_NORMAL;
  if (theStyle == "italic")
    slant = CAIRO_FONT_SLANT_ITALIC;
  else if (theStyle == "oblique")
    slant = CAIRO_FONT_SLANT_OBLIQUE;
  const cairo_font_weight_t weight =
      (isBold(theWeight) ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);

  cairo_surface_t* cs = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
  cairo_t* cr = cairo_create(cs);
  cairo_select_font_face(cr, theFamily.c_str(), slant, weight);
  cairo_set_font_size(cr, theSize);
  cairo_text_extents_t extents;
  cairo_text_extents(cr, theText.c_str(), &extents);
  cairo_destroy(cr);
  cairo_surface_destroy(cs);

  return TextExtents{std::max(extents.width, extents.x_advance), extents.height};
}
}  // namespace

double parseFontSize(const std::string& theSize)
{
  std::string s = theSize;
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
    s.pop_back();
  std::size_t first = 0;
  while (first < s.size() && std::isspace(static_cast<unsigned char>(s[first])))
    ++first;
  s = s.substr(first);

  double factor = 1;
  if (s.size() > 2 && s.compare(s.size() - 2, 2, "px") == 0)
    s.resize(s.size() - 2);
  else if (s.size() > 2 && s.compare(s.size() - 2, 2, "pt") == 0)
  {
    s.resize(s.size() - 2);
    factor = 4.0 / 3.0;
  }

  double value = 0;
  try
  {
    std::size_t used = 0;
    value = std::stod(s, &used);
    if (used != s.size())
      throw std::invalid_argument("trailing characters");
  }
  catch (...)
  {
    throw Fmi::Exception(BCP, "Font size must be a number of px or pt")
        .addParameter("font-size", theSize);
  }
  if (!(value > 0) || !std::isfinite(value))
    throw Fmi::Exception(BCP, "Font size must be positive").addParameter("font-size", theSize);
  return value * factor;
}

TextExtents measureText(const std::string& theText,
                        const std::string& theFamily,
                        double theSize,
                        const std::string& theStyle,
                        const std::string& theWeight)
{
  std::size_t key = 0;
  boost::hash_combine(key, theText);
  boost::hash_combine(key, theFamily);
  boost::hash_combine(key, theSize);
  boost::hash_combine(key, theStyle);
  boost::hash_combine(key, theWeight);

  if (auto hit = g_cache.get(key))
    return **hit;

  std::scoped_lock lock(g_cairo_mutex);
  if (auto hit = g_cache.get(key))
    return **hit;

  const auto ret = measureWithCairo(theText, theFamily, theSize, theStyle, theWeight);
  g_cache.put(key, std::make_shared<TextExtents>(ret));
  return ret;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
