#include "press/PangoMeasure.h"
#include <macgyver/Exception.h>
#include <cairo.h>
#include <pango/pangocairo.h>
#include <algorithm>
#include <memory>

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
struct ObjectDeleter
{
  void operator()(gpointer p) const
  {
    if (p != nullptr)
      g_object_unref(p);
  }
};

struct FontDescDeleter
{
  void operator()(PangoFontDescription* p) const { pango_font_description_free(p); }
};

struct FontOptionsDeleter
{
  void operator()(cairo_font_options_t* p) const { cairo_font_options_destroy(p); }
};

// One font map and context per thread: nothing is shared between the rendering threads
struct ThreadContext
{
  std::unique_ptr<PangoFontMap, ObjectDeleter> fontmap;
  std::unique_ptr<PangoContext, ObjectDeleter> context;

  ThreadContext()
  {
    fontmap.reset(pango_cairo_font_map_new());
    if (!fontmap)
      throw Fmi::Exception(BCP, "Creating the pango font map failed");
    context.reset(pango_font_map_create_context(fontmap.get()));
    if (!context)
      throw Fmi::Exception(BCP, "Creating the pango context failed");

    // Unhinted metrics: fractional advances, as the text is drawn at its exact size
    std::unique_ptr<cairo_font_options_t, FontOptionsDeleter> options(cairo_font_options_create());
    cairo_font_options_set_hint_metrics(options.get(), CAIRO_HINT_METRICS_OFF);
    cairo_font_options_set_hint_style(options.get(), CAIRO_HINT_STYLE_NONE);
    pango_cairo_context_set_font_options(context.get(), options.get());
    pango_cairo_context_set_resolution(context.get(), 96);
#if PANGO_VERSION_CHECK(1, 44, 0)
    pango_context_set_round_glyph_positions(context.get(), FALSE);
#endif
  }
};

PangoContext* threadContext()
{
  thread_local ThreadContext tc;
  return tc.context.get();
}

// CSS font-weight as a pango weight (numeric, 100..1000): numbers as they are, bold and bolder 700,
// lighter 300, anything else normal
int pangoWeight(const std::string& theWeight)
{
  if (theWeight == "bold" || theWeight == "bolder")
    return PANGO_WEIGHT_BOLD;
  if (theWeight == "lighter")
    return PANGO_WEIGHT_LIGHT;
  try
  {
    std::size_t used = 0;
    const int w = std::stoi(theWeight, &used);
    if (used == theWeight.size())
      return std::clamp(w, 100, 1000);
  }
  catch (...)
  {
  }
  return PANGO_WEIGHT_NORMAL;
}

std::unique_ptr<PangoFontDescription, FontDescDeleter> describe(const std::string& theFamily,
                                                               double theSize,
                                                               const std::string& theStyle,
                                                               const std::string& theWeight)
{
  // CSS family names may be quoted
  std::string family = theFamily;
  family.erase(std::remove_if(family.begin(), family.end(), [](char c) { return c == '\'' || c == '"'; }),
               family.end());

  std::unique_ptr<PangoFontDescription, FontDescDeleter> desc(pango_font_description_new());
  pango_font_description_set_family(desc.get(), family.c_str());
  pango_font_description_set_absolute_size(desc.get(), theSize * PANGO_SCALE);
  pango_font_description_set_weight(desc.get(), static_cast<PangoWeight>(pangoWeight(theWeight)));
  pango_font_description_set_style(desc.get(),
                                   theStyle == "italic"    ? PANGO_STYLE_ITALIC
                                   : theStyle == "oblique" ? PANGO_STYLE_OBLIQUE
                                                           : PANGO_STYLE_NORMAL);
  return desc;
}
}  // namespace

double pangoWidth(const std::string& theText,
                  const std::string& theFamily,
                  double theSize,
                  const std::string& theStyle,
                  const std::string& theWeight,
                  const std::string& theTag)
{
  if (theText.empty())
    return 0;

  auto* context = threadContext();
  pango_context_set_language(context, pango_language_from_string(theTag.c_str()));

  // The layout and its font description are reused while the font stays the same
  struct Cached
  {
    std::string key;
    std::unique_ptr<PangoLayout, ObjectDeleter> layout;
  };
  thread_local Cached cached;
  const auto key = theFamily + '\n' + std::to_string(theSize) + '\n' + theStyle + '\n' + theWeight +
                   '\n' + theTag;
  if (!cached.layout || cached.key != key)
  {
    const auto desc = describe(theFamily, theSize, theStyle, theWeight);
    cached.layout.reset(pango_layout_new(context));
    pango_layout_set_font_description(cached.layout.get(), desc.get());
    cached.key = key;
  }
  auto* layout = cached.layout.get();
  pango_layout_context_changed(layout);
  pango_layout_set_text(layout, theText.c_str(), static_cast<int>(theText.size()));

  PangoRectangle logical;
  pango_layout_get_extents(layout, nullptr, &logical);
  return static_cast<double>(logical.width) / PANGO_SCALE;
}

double pangoLineHeight(const std::string& theFamily,
                       double theSize,
                       const std::string& theStyle,
                       const std::string& theWeight,
                       const std::string& theTag)
{
  auto* context = threadContext();
  const auto language = pango_language_from_string(theTag.c_str());
  pango_context_set_language(context, language);

  const auto desc = describe(theFamily, theSize, theStyle, theWeight);
  std::unique_ptr<PangoFontMetrics, void (*)(PangoFontMetrics*)> metrics(
      pango_context_get_metrics(context, desc.get(), language), pango_font_metrics_unref);
  const double height =
      static_cast<double>(pango_font_metrics_get_ascent(metrics.get()) +
                          pango_font_metrics_get_descent(metrics.get())) /
      PANGO_SCALE;
  return 1.2 * height;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
