#include "GroupLayer.h"
#include "JsonTools.h"
#include "Layer.h"
#include "Layers.h"
#include "State.h"
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <ctpp2/CDT.hpp>
#include <macgyver/StringConversion.h>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void GroupLayer::init(Json::Value& theJson,
                      const State& theState,
                      const Config& theConfig,
                      const Properties& theProperties)
{
  try
  {
    Layer::init(theJson, theState, theConfig, theProperties);

    // The setting has never been used, it is accepted so that products which have it are
    // not reported to have unknown settings
    theJson.removeMember("compression");

    JsonTools::remove_double(x, theJson, "x");
    JsonTools::remove_double(y, theJson, "y");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Write the opening <g>
 *
 * The group carries the layer attributes. A translation by x and y, if given, is written in front
 * of the transform attribute. The element is the first one the layer adds, so Layers::generate
 * marks it with the data-qid of the group.
 */
// ----------------------------------------------------------------------

bool GroupLayer::generateStart(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  if (!validLayer(theState))
    return false;

  addCss(theGlobals, theState);

  Attributes attrs = attributes;
  if (x || y)
  {
    std::string transform = "translate(" + Fmi::to_string(x ? *x : 0.0) + "," +
                            Fmi::to_string(y ? *y : 0.0) + ")";
    const std::string old = attrs.value("transform");
    if (!old.empty())
      transform += " " + old;
    attrs.add("transform", transform);
  }

  CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
  group_cdt["start"] = "<g";
  group_cdt["end"] = "";
  group_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
  theState.addAttributes(theGlobals, group_cdt, attrs);
  theLayersCdt.PushBack(group_cdt);
  // Page positions of the layers inside (press pointgrid thin.group)
  theState.pushTranslation(x ? *x : 0.0, y ? *y : 0.0);
  return true;
}

void GroupLayer::generateEnd(CTPP::CDT& theLayersCdt, State& theState) const
{
  theState.popTranslation();
  CTPP::CDT end_cdt(CTPP::CDT::HASH_VAL);
  end_cdt["start"] = "";
  end_cdt["end"] = "</g>";
  end_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);
  theLayersCdt.PushBack(end_cdt);
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void GroupLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!generateStart(theGlobals, theLayersCdt, theState))
      return;

    layers.generate(theGlobals, theLayersCdt, theState);

    generateEnd(theLayersCdt, theState);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Count the qids of the inner layers too
 */
// ----------------------------------------------------------------------

void GroupLayer::check_warnings(Warnings& warnings) const
{
  Layer::check_warnings(warnings);
  layers.check_warnings(warnings);
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo
 */
// ----------------------------------------------------------------------

void GroupLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // not implemented yet
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t GroupLayer::hash_value(const State& theState) const
{
  try
  {
    std::size_t hash = 0;
    Fmi::hash_combine(hash, Layer::hash_value(theState));
    // The group writes a <g> since the press blocks: cached responses of the old output are stale
    Fmi::hash_combine(hash, Fmi::hash_value(std::string("group g v2")));
    // The new keys only when set
    if (x)
      Fmi::hash_combine(hash, Fmi::hash_value("group x " + Fmi::to_string(*x)));
    if (y)
      Fmi::hash_combine(hash, Fmi::hash_value("group y " + Fmi::to_string(*y)));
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
