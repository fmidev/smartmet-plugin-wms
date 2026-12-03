#include "Isoband.h"
#include "Hash.h"
#include "State.h"
#include <json/value.h>
#include <limits>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <vector>

namespace SmartMet::Plugin::Dali
{
class Config;
}  // namespace SmartMet::Plugin::Dali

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

void Isoband::init(Json::Value& theJson, const Config& theConfig)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Isoband JSON is not a JSON object");

    // Iterate through all the members

    const auto members = theJson.getMemberNames();
    for (const auto& name : members)
    {
      Json::Value& json = theJson[name];

      if (name == "qid")
        qid = json.asString();
      else if (name == "lolimit")
        lolimit = json.asDouble();
      else if (name == "hilimit")
        hilimit = json.asDouble();
      else if (name == "value")
      {
        lolimit = json.asDouble();
        hilimit = lolimit;
      }
      else if (name == "attributes")
        attributes.init(json, theConfig);
      else if (name == "label")
      {
        label = Text("Isoband");
        label->init(json, theConfig);
      }
      else
        throw Fmi::Exception(BCP, "Isoband does not have a setting named '" + name + "'");
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get unique QID for the isoband
 */
// ----------------------------------------------------------------------

std::string Isoband::getQid(const State& theState) const
{
  if (!qid.empty())
    return qid;

  generated_qid = theState.makeQid("isoband");
  return generated_qid;
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t Isoband::hash_value(const State& theState) const
{
  try
  {
    auto hash = Fmi::hash_value(qid);
    // A missing lower limit means -inf and a missing upper limit +inf
    const auto inf = std::numeric_limits<double>::infinity();
    Fmi::hash_combine(hash, Fmi::hash_value(lolimit ? *lolimit : -inf));
    Fmi::hash_combine(hash, Fmi::hash_value(hilimit ? *hilimit : inf));
    Fmi::hash_combine(hash, Dali::hash_value(attributes, theState));
    Fmi::hash_combine(hash, Dali::hash_value(label, theState));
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
