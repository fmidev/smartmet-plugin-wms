#include "press/ImageLayer.h"
#include "Config.h"
#include "Hash.h"
#include "Iri.h"
#include "JsonTools.h"
#include "State.h"
#include "press/Settings.h"
#include <ctpp2/CDT.hpp>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void ImageLayer::init(Json::Value& theJson,
                      const State& theState,
                      const Config& theConfig,
                      const Properties& theProperties)
{
  try
  {
    requireEnabled(theConfig, "image");

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Image-layer JSON is not a JSON object");

    // Take the symbol before Layer::init, which would not know it
    JsonTools::remove_string(symbol, theJson, "symbol", symbol);

    Layer::init(theJson, theState, theConfig, theProperties);

    type = "image";

    if (symbol.empty())
      throw Fmi::Exception(BCP, "Image layer: symbol is required");

    JsonTools::remove_double(x, theJson, "x");
    JsonTools::remove_double(y, theJson, "y");
    JsonTools::remove_double(rotate, theJson, "rotate");

    double value = 0;
    if (theJson.isMember("width"))
    {
      JsonTools::remove_double(value, theJson, "width");
      if (!(value > 0))
        throw Fmi::Exception(BCP, "Image layer: width must be positive");
      width = value;
    }
    if (theJson.isMember("height"))
    {
      JsonTools::remove_double(value, theJson, "height");
      if (!(value > 0))
        throw Fmi::Exception(BCP, "Image layer: height must be positive");
      height = value;
    }
    if (!width && !height)
      throw Fmi::Exception(BCP, "Image layer: width or height is required");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void ImageLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    // The size is read at generate time, the symbol content may change
    const auto content = theState.getSymbol(symbol);
    ViewBox vb;
    try
    {
      vb = parseViewBox(content);
    }
    catch (...)
    {
      throw Fmi::Exception::Trace(BCP, "Image symbol has no usable viewBox")
          .addParameter("symbol", symbol);
    }

    const auto IRI = Iri::normalize(symbol);
    if (theState.addId(IRI))
      theGlobals["includes"][symbol] = content;

    // The layer attributes go to the use, the qid is the default id
    Attributes attrs = attributes;
    if (!qid.empty() && attrs.value("id").empty())
      attrs.add("id", qid);

    CTPP::CDT use_cdt(CTPP::CDT::HASH_VAL);
    use_cdt["start"] = "<use";
    use_cdt["end"] = "</use>";  // a layer is printed as start attributes ">" end
    use_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
    theState.addAttributes(theGlobals, use_cdt, attrs);
    use_cdt["attributes"]["xlink:href"] = "#" + IRI;
    use_cdt["attributes"]["transform"] = imageTransform(x, y, width, height, rotate, vb);
    // Without width and height the viewport of a symbol or svg would be the whole page (100%)
    use_cdt["attributes"]["width"] = fmt::format("{}", vb.width);
    use_cdt["attributes"]["height"] = fmt::format("{}", vb.height);

    theLayersCdt.PushBack(use_cdt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

void ImageLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t ImageLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
    Fmi::hash_combine(hash, Fmi::hash_value(symbol));
    Fmi::hash_combine(hash, theState.getSymbolHash(symbol));
    Fmi::hash_combine(hash, Fmi::hash_value(x));
    Fmi::hash_combine(hash, Fmi::hash_value(y));
    Fmi::hash_combine(hash, Fmi::hash_value(width.has_value()));
    if (width)
      Fmi::hash_combine(hash, Fmi::hash_value(*width));
    Fmi::hash_combine(hash, Fmi::hash_value(height.has_value()));
    if (height)
      Fmi::hash_combine(hash, Fmi::hash_value(*height));
    Fmi::hash_combine(hash, Fmi::hash_value(rotate));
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
