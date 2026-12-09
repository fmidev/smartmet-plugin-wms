#include "CSSs.h"
#include <json/value.h>
#include <macgyver/Exception.h>
#include <spine/HTTP.h>
#include <string>
#include <vector>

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

void CSSs::init(Json::Value& theJson, const State& /* theState */)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Styles JSON must be a JSON object (name-value pairs)");

    // Iterate through all the members

    const auto csss_members = theJson.getMemberNames();
    for (const auto& name : csss_members)
    {
      const Json::Value& css_json = theJson[name];

      if (!css_json.isString())
        throw Fmi::Exception(BCP,
                             "Invalid object type in defs.csss initialization, expecting "
                             "name-value pair for css '" +
                                 name + "'");

      std::string value = Spine::HTTP::urldecode(css_json.asString());
      if (value.substr(0, 6) != "data:,")
        throw Fmi::Exception(BCP,
                             "Only RFC2397 data-URLs supported: URL incorrect '" + value +
                                 "' for css '" + name + "'");
      value = value.substr(6);  // Cut away data:,
      // The style is printed inside a CDATA section of the SVG and may come from the
      // query string: it must not be able to end the section or to start new elements
      if (value.find('<') != std::string::npos || value.find("]]>") != std::string::npos)
        throw Fmi::Exception(BCP, "Markup is not allowed in the css '" + name + "'");
      if (csss.count(name) > 0)
        throw Fmi::Exception(BCP, "defs.csss css '" + name + "' defined multiple times");
      csss[name] = value;
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
