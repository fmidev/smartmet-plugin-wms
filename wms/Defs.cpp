// ======================================================================

#include "Defs.h"
#include "Hash.h"
#include "State.h"
#include "Symbols.h"
#include "Warnings.h"
#include <ctpp2/CDT.hpp>
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <map>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
Defs::~Defs() = default;

// ----------------------------------------------------------------------
/*!
 * \brief Initialize the product from JSON
 */
// ----------------------------------------------------------------------

void Defs::init(Json::Value& theJson,
                const State& theState,
                const Config& theConfig,
                const Properties& theParent)
{
  try
  {
    // Inherit properties
    Properties::init(theJson, theState, theConfig, theParent);

    if (theJson.isNull())
      return;

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Defs JSON is not a JSON object (name-value pairs)");

    // Extract member values

    Json::Value nulljson;

    auto json = theJson.get("qid", nulljson);
    if (!json.isNull())
      qid = json.asString();

    json = theJson.get("styles", nulljson);
    if (!json.isNull())
      styles.init(json, theConfig);

    json = theJson.get("layers", nulljson);
    if (!json.isNull())
      layers.init(json, theState, theConfig, *this);

    json = theJson.get("symbols", nulljson);
    if (!json.isNull())
      symbols.init(json, theState);
    json = theJson.get("filters", nulljson);
    if (!json.isNull())
      filters.init(json, theState);
    json = theJson.get("markers", nulljson);
    if (!json.isNull())
      markers.init(json, theState);
    json = theJson.get("patterns", nulljson);
    if (!json.isNull())
      patterns.init(json, theState);
    json = theJson.get("gradients", nulljson);
    if (!json.isNull())
      gradients.init(json, theState);
    json = theJson.get("css", nulljson);
    if (!json.isNull())
      csss.init(json, theState);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate warnings if needed
 */
// ----------------------------------------------------------------------

void Defs::check_warnings(Warnings& warnings) const
{
  try
  {
    if (!qid.empty())
      ++warnings.qid_counts[qid];
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the definitions into the template hash tables
 */
// ----------------------------------------------------------------------

void Defs::generate(CTPP::CDT& theGlobals, State& theState)
{
  try
  {
    theState.inDefs(true);
    styles.generate(theGlobals, theState);
    theGlobals["layers"] = CTPP::CDT(CTPP::CDT::ARRAY_VAL);
    layers.generate(theGlobals, theGlobals["layers"], theState);
    theState.inDefs(false);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t Defs::hash_value(const State& theState) const
{
  try
  {
    std::size_t hash = 0;
    Fmi::hash_combine(hash, Fmi::hash_value(qid));
    Fmi::hash_combine(hash, Dali::hash_value(styles, theState));
    Fmi::hash_combine(hash, Dali::hash_value(layers, theState));
    for (const auto& name_css : csss.csss)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(name_css.first));
      Fmi::hash_combine(hash, Fmi::hash_value(name_css.second));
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
