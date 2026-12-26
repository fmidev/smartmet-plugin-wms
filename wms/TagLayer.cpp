#include "TagLayer.h"
#include "Attributes.h"
#include "Config.h"
#include "Hash.h"
#include "JsonTools.h"
#include "Layer.h"
#include "Layers.h"
#include "LonLatToXYTransformation.h"
#include "Projection.h"
#include "State.h"
#include <ctpp2/CDT.hpp>
#include <gis/Box.h>
#include <grid-files/common/GeneralFunctions.h>
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <algorithm>
#include <list>
#include <memory>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
// The tag name may come from the query string and is printed into the SVG as such
void check_tag(const std::string& theTag, const Config& theConfig)
{
  if (!theConfig.isAllowedTag(theTag))
    throw Fmi::Exception(BCP, "TagLayer: tag '" + theTag + "' is not allowed");
}

// Every octave of the noise is calculated for every pixel. An octave has half the amplitude of
// the previous one, hence more than eight make no visible difference with eight bit colours.
// The noise filters of a product add up, hence there is a limit for the total too.
void check_tag_attributes(const std::string& theTag,
                          const Attributes& theAttributes,
                          const State& theState)
{
  if (theTag != "feTurbulence")
    return;

  const std::string octaves = theAttributes.value("numOctaves");
  const double n = (octaves.empty() ? 1 : Fmi::stod(octaves));
  if (!(n >= 0 && n <= 8))
    throw Fmi::Exception(BCP, "TagLayer: feTurbulence numOctaves must be in the range 0...8")
        .addParameter("numOctaves", octaves);

  if (theState.addNoiseOctaves(std::max(n, 1.0)) > 32)
    throw Fmi::Exception(BCP, "TagLayer: too many feTurbulence octaves in the product (> 32)");
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void TagLayer::init(Json::Value& theJson,
                    const State& theState,
                    const Config& theConfig,
                    const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Symbol-layer JSON is not a JSON object");

    Layer::init(theJson, theState, theConfig, theProperties);

    // Extract member values

    type = "tag";

    JsonTools::remove_string(tag, theJson, "tag");
    if (tag)
    {
      check_tag(*tag, theConfig);
      check_tag_attributes(*tag, attributes, theState);
    }

    auto json = JsonTools::remove(theJson, "cdata");
    if (!json.isNull())
      (cdata = Text("TagLayer"))->init(json, theConfig);

    json = JsonTools::remove(theJson, "tags");
    if (!json.isNull())
    {
      if (!json.isArray())
        throw Fmi::Exception(BCP, "TagLayer: 'tags' must be an array");

      if (tag)
        throw Fmi::Exception(BCP, "TagLayer: 'tag' and 'tags' are mutually exclusive");

      if (!layers.empty())
        throw Fmi::Exception(BCP, "TagLayer: 'tags' cannot be combined with inner 'layers'");

      if (cdata)
        throw Fmi::Exception(BCP, "TagLayer: 'tags' cannot be combined with 'cdata'");

      for (Json::ArrayIndex i = 0; i < json.size(); i++)
      {
        auto& entry = json[i];
        if (!entry.isObject())
          throw Fmi::Exception(BCP, "TagLayer: tags[" + Fmi::to_string(i) + "] is not an object");

        TagEntry e;
        auto tmp = JsonTools::remove(entry, "tag");
        if (!tmp.isString() || tmp.asString().empty())
          throw Fmi::Exception(
              BCP, "TagLayer: tags[" + Fmi::to_string(i) + "] must have a non-empty 'tag'");
        e.tag = tmp.asString();
        check_tag(e.tag, theConfig);

        tmp = JsonTools::remove(entry, "attributes");
        e.attributes.init(tmp, theConfig);
        check_tag_attributes(e.tag, e.attributes, theState);

        tmp = JsonTools::remove(entry, "cdata");
        if (!tmp.isNull())
          (e.cdata = Text("TagLayer"))->init(tmp, theConfig);

        tags.push_back(std::move(e));
      }
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Negative-as-edge-relative rewrite of the x and y attributes
 */
// ----------------------------------------------------------------------

void TagLayer::resolveEdgeRelativePosition(const State& theState)
{
  std::string x = attributes.value("x");
  std::string y = attributes.value("y");

  if (!x.empty() && !y.empty() && !theState.inDefs())
  {
    // Negative-as-edge-relative rewrite: "x=-3" on a body tag means
    // "3 px from the right edge of the view".  Skip this inside <defs>
    // because symbol contents must keep their literal coordinates —
    // WMS symbols are required to be centred on (0, 0) with negative
    // coordinates indicating the symbol's left/top edge, and getting
    // rewritten to canvas-relative would push the geometry off-screen.
    double xx = toDouble(x.c_str());
    double yy = toDouble(y.c_str());

    if (xx < 0 || yy < 0)
    {
      // Projection may not be available. We should really not require a projection
      // here, but just check the size and position of the view.

      const auto& box = projection.getBox();

      if (xx < 0)
        attributes.add("x", Fmi::to_string(box.width() + xx));

      if (yy < 0)
        attributes.add("y", Fmi::to_string(box.height() + yy));
    }
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Position the sublayers relative to the given coordinate
 */
// ----------------------------------------------------------------------

void TagLayer::positionSublayers(const std::string& longitude, const std::string& latitude)
{
  for (const auto& layer : layers.layers)
  {
    std::string x = layer->attributes.value("x");
    std::string y = layer->attributes.value("y");
    if (!x.empty() && !y.empty())
    {
      double xCoord = 0;
      double yCoord = 0;
      LonLatToXYTransformation transformation(projection);
      if (!transformation.transform(Fmi::stod(longitude), Fmi::stod(latitude), xCoord, yCoord))
        throw Fmi::Exception(BCP, "Invalid lonlat for tag");
      xCoord += Fmi::stod(x);
      yCoord += Fmi::stod(y);
      layer->attributes.add("x", Fmi::to_string(xCoord));
      layer->attributes.add("y", Fmi::to_string(yCoord));
    }
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void TagLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!tags.empty())
    {
      if (tag)
        throw Fmi::Exception(BCP, "TagLayer: 'tag' and 'tags' are mutually exclusive");
      if (!layers.empty())
        throw Fmi::Exception(BCP, "TagLayer: 'tags' cannot be combined with inner 'layers'");
    }
    else if (!tag || tag->empty())
      throw Fmi::Exception(BCP, "TagLayer tag must be defined and be non-empty");

    if (!validLayer(theState))
      return;

    // Update projection specs from querydata in case crs=data
    projection.update(getModel(theState));

    // longitude & latitude
    std::string longitude = attributes.value("longitude");
    std::string latitude = attributes.value("latitude");
    if (!longitude.empty() && !latitude.empty())
    {
      double xCoord = 0;
      double yCoord = 0;
      LonLatToXYTransformation transformation(projection);
      if (!transformation.transform(Fmi::stod(longitude), Fmi::stod(latitude), xCoord, yCoord))
        throw Fmi::Exception(BCP, "Invalid lonlat for tag");
      attributes.add("x", Fmi::to_string(xCoord));
      attributes.add("y", Fmi::to_string(yCoord));
      attributes.remove("latitude");
      attributes.remove("longitude");
    }

    resolveEdgeRelativePosition(theState);

    // Update the globals

    addCss(theGlobals, theState);

    // Detect whether we're defining a composite tag such as
    // clipPath or mask or a normal element such as circle
    // or polyline based on the presence of child elements
    // or cdata to be embedded in the tag.

    bool composite = !layers.empty() || cdata;

    if (!tags.empty())
    {
      // Array of plain elements inside one group carrying the layer attributes

      CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
      group_cdt["start"] = "<g";
      group_cdt["end"] = "</g>";
      group_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
      theState.addAttributes(theGlobals, group_cdt, attributes);

      const bool mark_entries = (theState.qidAttributes() && !theState.inDefs() && !qid.empty());
      std::size_t index = 0;

      for (const auto& entry : tags)
      {
        CTPP::CDT tag_cdt(CTPP::CDT::HASH_VAL);
        tag_cdt["start"] = "<" + entry.tag;
        if (entry.cdata)
          tag_cdt["end"] = ">" +
                           Fmi::safexmlescape(entry.cdata->translate(
                               language, theState.getConfig().defaultLanguage())) +
                           "</" + entry.tag + ">";
        else
          tag_cdt["end"] = "/>";
        theState.addAttributes(theGlobals, tag_cdt, entry.attributes);
        if (mark_entries)
        {
          if (tag_cdt["attributes"].GetType() != CTPP::CDT::HASH_VAL)
            tag_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
          tag_cdt["attributes"]["data-qid"] = Fmi::safexmlescape(qid + "/" + Fmi::to_string(index));
        }
        ++index;
        group_cdt["tags"].PushBack(tag_cdt);
      }

      theLayersCdt.PushBack(group_cdt);
    }
    else if (!composite)
    {
      // Do not group this layer and use attributes in tag instead

      CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
      group_cdt["start"] = "";
      group_cdt["end"] = "";
      group_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);

      // Use tag inside layer instead

      CTPP::CDT tag_cdt(CTPP::CDT::HASH_VAL);
      tag_cdt["start"] = "<" + *tag;
      tag_cdt["end"] = "/>";
      theState.addAttributes(theGlobals, tag_cdt, attributes);

      group_cdt["tags"].PushBack(tag_cdt);

      theLayersCdt.PushBack(group_cdt);
    }
    else
    {
      // The tag is a composite
      // Update coordinates of sublayers
      if (!longitude.empty() && !latitude.empty())
        positionSublayers(longitude, latitude);

      CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
      group_cdt["start"] = "<" + *tag;
      group_cdt["end"] = "";
      group_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
      if (cdata)
        group_cdt["cdata"] =
            Fmi::safexmlescape(cdata->translate(language, theState.getConfig().defaultLanguage()));
      theState.addAttributes(theGlobals, group_cdt, attributes);

      theLayersCdt.PushBack(group_cdt);

      // Then expand the inner layers

      layers.generate(theGlobals, theLayersCdt, theState);

      // Add the extra terminator to end the composite element as well once
      // the last layer has has been terminated.

      std::string end;

      if (layers.empty() && cdata)
        ;  // for example <text>Foo bar</text>
      else
      {
        end += "\n";
        if (!theState.inDefs())  // ident in body, not in defs
          end += "  ";
      }
      end += "</" + *tag + ">";

      theLayersCdt[theLayersCdt.Size() - 1]["end"].Concat(end);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo
 */
// ----------------------------------------------------------------------

void TagLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t TagLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
    Fmi::hash_combine(hash, Fmi::hash_value(tag));
    Fmi::hash_combine(hash, Dali::hash_value(cdata, theState));
    for (const auto& entry : tags)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(entry.tag));
      Fmi::hash_combine(hash, Dali::hash_value(entry.attributes, theState));
      Fmi::hash_combine(hash, Dali::hash_value(entry.cdata, theState));
    }
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
