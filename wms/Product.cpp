#include "Product.h"
#include "AnimationMemory.h"
#include "CSSs.h"
#include "Config.h"
#include "Hash.h"
#include "JsonTools.h"
#include "Layer.h"
#include "Layers.h"
#include "MapboxVectorTile.h"
#include "Projection.h"
#include "State.h"
#include "View.h"
#include "Warnings.h"
#include <ctpp2/CDT.hpp>
#include <fmt/format.h>
#include <gis/Box.h>
#include <giza/ColorMapOptions.h>
#include <json/value.h>
#include <macgyver/Cancellation.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <cmath>
#include <iostream>
#include <list>
#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
Product::~Product() = default;

namespace
{
// Whether the JSON tree holds a layer of the given type, at any depth
bool contains_layer_type(const Json::Value& theJson, const std::string& theType)
{
  if (theJson.isObject())
  {
    const auto& type = theJson["layer_type"];
    if (type.isString() && type.asString() == theType)
      return true;
    for (const auto& name : theJson.getMemberNames())
      if (contains_layer_type(theJson[name], theType))
        return true;
    return false;
  }
  if (theJson.isArray())
  {
    for (const auto& item : theJson)
      if (contains_layer_type(item, theType))
        return true;
  }
  return false;
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize the product from JSON
 */
// ----------------------------------------------------------------------

void Product::init(Json::Value& theJson, const State& theState, const Config& theConfig)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Product JSON is not a JSON object (name-value pairs)");

    // Extract all members

    Properties::init(theJson, theState, theConfig);

    JsonTools::remove_string(svg_tmpl, theJson, "svg_tmpl");
    JsonTools::remove_string(type, theJson, "type");
    JsonTools::remove_int(width, theJson, "width");
    JsonTools::remove_int(height, theJson, "height");

    auto json = JsonTools::remove(theJson, "title");
    if (!json.isNull())
    {
      title = Text("Product");
      title->init(json, theConfig);
    }

    json = JsonTools::remove(theJson, "defs");
    if (!json.isNull())
      defs.init(json, theState, theConfig, *this);

    json = JsonTools::remove(theJson, "attributes");
    if (!json.isNull())
      attributes.init(json, theConfig);

    json = JsonTools::remove(theJson, "views");
    const bool has_satellite = contains_layer_type(json, "satellite");
    if (!json.isNull())
      views.init(json, theState, theConfig, *this);

    json = JsonTools::remove(theJson, "png");
    const bool truecolor_given = (json.isObject() && json.isMember("truecolor"));
    if (!json.isNull())
      png.init(json, theConfig);

    // Satellite imagery arrives coloured, and quantizing it to a palette
    // costs more than the rest of the rendering while losing colours the
    // producer chose. Such products are therefore true colour unless the
    // product says otherwise with png.truecolor = false.
    if (has_satellite && !truecolor_given)
      png.options.truecolor = true;

    json = JsonTools::remove(theJson, "webp");
    if (!json.isNull())
      webp.init(json, theConfig);

    json = JsonTools::remove(theJson, "press");
    if (!json.isNull())
    {
      press.emplace();
      press->init(json, theConfig);

      // The page defines the size of the SVG; the integer sizes are rounded up and the exact
      // point values are written to the SVG root in generate()
      if (press->page)
      {
        if (width || height)
          throw Fmi::Exception(BCP, "Product 'width' and 'height' cannot be used with press.page");
        width = static_cast<int>(std::ceil(press->page->totalWidth()));
        height = static_cast<int>(std::ceil(press->page->totalHeight()));
      }
    }

    // Let time-animating layers (flash symbols) know the animation frame count
    if (webp.frames)
      theState.time_animation_frames = webp.frames;

    // refs is also allowed here

    // If SVG sizes are missing, take them from the top level projection if possible

    json = JsonTools::remove(theJson, "animation");
    if (!json.isNull())
      animation.init(json, theConfig);

    if (!width && projection.xsize)
      width = projection.xsize;

    if (!height && projection.ysize)
      height = projection.ysize;

    if (width && height)
      Projection::checkSize(*width, *height, theConfig.maxImageSize());

#if 0
    // WMS layers may not define either directly, since the desired size is given in the query string
    if (!width || !height)
      throw Fmi::Exception(BCP, "SVG width or height is undefined");
#endif
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Product init failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the product into the template hash tables
 */
// ----------------------------------------------------------------------

void Product::generate(CTPP::CDT& theGlobals, State& theState)
{
  try
  {
    theState.setPressSettings(press ? &*press : nullptr);

    // Initialize the structure

    theGlobals["styles"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
    theGlobals["css"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
    theGlobals["includes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
    theGlobals["layers"] = CTPP::CDT(CTPP::CDT::ARRAY_VAL);
    theGlobals["paths"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
    theGlobals["views"] = CTPP::CDT(CTPP::CDT::ARRAY_VAL);

    // And build the product itself

    theGlobals["start"] = "<g";
    theGlobals["end"] = "</g>";

    if (svg_tmpl)
      theGlobals["svg_tmpl"] = *svg_tmpl;
    // A projection with only one of xsize and ysize derives the other one from the aspect of
    // the bounding box, the SVG gets the derived size too
    auto svg_width = width;
    auto svg_height = height;
    if ((!svg_width || !svg_height) && (projection.xsize || projection.ysize) &&
        !(projection.xsize && projection.ysize))
    {
      const auto& box = projection.getBox();
      if (!svg_width)
        svg_width = static_cast<int>(box.width());
      if (!svg_height)
        svg_height = static_cast<int>(box.height());
    }

    itsRenderedWidth.reset();
    itsRenderedHeight.reset();
    if (svg_width && svg_height && *svg_width > 0 && *svg_height > 0)
    {
      itsRenderedWidth = static_cast<std::uint64_t>(*svg_width);
      itsRenderedHeight = static_cast<std::uint64_t>(*svg_height);
    }
    std::uint64_t animation_frames = 0;
    if (theState.animation_enabled && animation.enabled)
      animation_frames = static_cast<std::uint64_t>(animation.timesteps) * animation.loopsteps;
    else if (type == "webp" && webp.frames)
      animation_frames = *webp.frames;
    checkAnimationMemory(theState.getConfig(), animation_frames, 0, 0);

    if (svg_width)
      theGlobals["width"] = *svg_width;
    if (svg_height)
      theGlobals["height"] = *svg_height;
    if (press && press->page)
    {
      const auto& page = *press->page;
      const auto w = Press::formatPoints(page.totalWidth());
      const auto h = Press::formatPoints(page.totalHeight());
      theGlobals["width"] = w;
      theGlobals["height"] = h;
      theGlobals["viewbox"] = "0 0 " + w + " " + h;
      theGlobals["page_open"] = Press::translateOpen(page);
      theGlobals["page_close"] = "</g>";
      if (page.crop_marks)
        theGlobals["page_marks"] = Press::cropMarks(page);
    }
    if (title)
      theGlobals["title"] =
          Fmi::safexmlescape(title->translate(language, theState.getConfig().defaultLanguage()));

    // We must process the defs section before processing the
    // product attributes or views in case they refer to some
    // of the objects defined in the defs section.

    defs.generate(theGlobals, theState);

    // The order of these two should not matter, but this
    // is the logical order.

    theState.addAttributes(theGlobals, attributes);

    views.generate(theGlobals, theState);
    if (!defs.csss.csss.empty())
      for (const auto& e : defs.csss.csss)
        theGlobals["css"][e.first + ".css"] = e.second;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Enforce the aggregate memory budget of a server-side animation
 */
// ----------------------------------------------------------------------

void Product::checkAnimationMemory(const Config& theConfig,
                                   std::uint64_t theFrames,
                                   std::size_t theSvgBytes,
                                   std::size_t theSvgCopies) const
{
  if (theFrames == 0)
    return;

  if (!itsRenderedWidth || !itsRenderedHeight)
    throw Fmi::Exception(BCP, "Animation dimensions must be positive and fully defined");

  const auto estimate = animationMemoryEstimate(
      *itsRenderedWidth, *itsRenderedHeight, theFrames, theSvgBytes, theSvgCopies);
  const auto limit = theConfig.maxAnimationMemory();
  if (!estimate || *estimate > limit)
  {
    Fmi::Exception exception(BCP, "Animation memory limit exceeded");
    exception.addParameter("width", std::to_string(*itsRenderedWidth))
        .addParameter("height", std::to_string(*itsRenderedHeight))
        .addParameter("frames", std::to_string(theFrames))
        .addParameter("max_animation_memory_bytes", std::to_string(limit));
    if (estimate)
      exception.addParameter("estimated_bytes", std::to_string(*estimate));
    else
      exception.addParameter("estimated_bytes", "overflow");
    throw exception;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Check for configuration errors
 */
// ----------------------------------------------------------------------

void Product::check_errors(const std::string& name, WarnedURLs& warnedURLs) const
{
  try
  {
    if (warnedURLs.contains(name))
      return;

    // For now these checks are not comprehensive. The qids used by Isoband, Isoline and Title
    // objects are not included in the check. The checks can be added if it turns out JSON
    // developers make too frequent mistakes on them too.

    Warnings warnings;
    defs.check_warnings(warnings);
    views.check_warnings(warnings);

    std::list<std::string> errors;
    for (const auto& qid_count : warnings.qid_counts)
    {
      const auto& qid = qid_count.first;
      int count = qid_count.second;
      if (count > 1)
        errors.emplace_back(fmt::format("- qid '{}' used {} times", qid, count));
    }
    if (!errors.empty())
    {
      std::string message = fmt::format("Product '{}' has the following errors:", name);
      for (const auto& err : errors)
        message += "\n" + err;
      message += '\n';

      // Another thread may have warned about the same product meanwhile
      if (warnedURLs.insert(name))
        std::cerr << message;
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Gather information on used grid parameters
 */
// ----------------------------------------------------------------------

ParameterInfos Product::getGridParameterInfo(const State& theState) const
{
  ParameterInfos infos;
  views.addGridParameterInfo(infos, theState);
  return infos;
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo
 */
// ----------------------------------------------------------------------

void Product::getFeatureInfo(CTPP::CDT& theInfo, const State& theState)
{
  views.getFeatureInfo(theInfo, theState);
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t Product::hash_value(const State& theState) const
{
  try
  {
    // Note: Fmi::hash_combine propagates Fmi::bad_hash results to final hash value
    auto hash = Fmi::hash_value(svg_tmpl);
    Fmi::hash_combine(hash, Fmi::hash_value(svg_tmpl));
    Fmi::hash_combine(hash, Fmi::hash_value(type));
    Fmi::hash_combine(hash, Fmi::hash_value(width));
    Fmi::hash_combine(hash, Fmi::hash_value(height));
    Fmi::hash_combine(hash, Dali::hash_value(title, theState));
    Fmi::hash_combine(hash, Dali::hash_value(defs, theState));
    Fmi::hash_combine(hash, Dali::hash_value(attributes, theState));
    Fmi::hash_combine(hash, Dali::hash_value(views, theState));
    Fmi::hash_combine(hash, Dali::hash_value(png, theState));
    Fmi::hash_combine(hash, Dali::hash_value(webp, theState));
    Fmi::hash_combine(hash, press ? press->hash_value() : 0);
    Fmi::hash_combine(hash, animation.hash_value(theState));
    // Editor previews carry data-qid attributes and must be cached separately
    if (theState.qidAttributes())
      Fmi::hash_combine(hash, Fmi::hash_value(std::string("qidattributes")));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate GeoTiff output by finding the first geotiff layer
 */
// ----------------------------------------------------------------------

std::string Product::generateGeoTiff(State& theState)
{
  try
  {
    for (const auto& view : views.views)
    {
      for (const auto& layer : view->layers.layers)
      {
        Fmi::check_cancelled();
        auto bytes = layer->generateGeoTiff(theState);
        if (!bytes.empty())
          return bytes;
      }
    }
    throw Fmi::Exception(BCP, "No layer supporting GeoTiff output found in product");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Product::generateGeoTiff failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Assemble a Mapbox Vector Tile from all MVT-capable layers
 */
// ----------------------------------------------------------------------

std::string Product::generateMVT(State& theState)
{
  try
  {
    // Fast path: if any layer provides pre-encoded MVT bytes (e.g. PMTiles
    // backend), return them directly without going through the tile builder.
    // This is only used when the product consists of a single PMTiles layer
    // and tile coordinates have been stored in State by the request handler.
    if (theState.hasTileCoords())
    {
      for (const auto& view : views.views)
        for (const auto& layer : view->layers.layers)
        {
          auto raw = layer->getRawMVTBytes(theState);
          if (raw)
            return std::move(*raw);
        }
    }

    const auto& box = projection.getBox();
    MVTTileBuilder tile(box.xmin(), box.ymin(), box.xmax(), box.ymax());

    for (const auto& view : views.views)
      for (const auto& layer : view->layers.layers)
      {
        Fmi::check_cancelled();
        layer->addMVTLayer(tile, theState);
      }

    return tile.serialize();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Product::generateMVT failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate datatile output by finding the first datatile layer
 */
// ----------------------------------------------------------------------

std::string Product::generateDataTile(State& theState)
{
  try
  {
    for (const auto& view : views.views)
    {
      for (const auto& layer : view->layers.layers)
      {
        Fmi::check_cancelled();
        auto bytes = layer->generateDataTile(theState);
        if (!bytes.empty())
          return bytes;
      }
    }
    throw Fmi::Exception(BCP, "No layer supporting datatile output found in product");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Product::generateDataTile failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
