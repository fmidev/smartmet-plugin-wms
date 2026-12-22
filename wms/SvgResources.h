// ======================================================================
/*!
 * \brief References to SVG resources such as patterns and filters
 *
 * A resource is referenced as url(#name) or with parameters as
 * url(#name?a=1&b=2), whose values replace the $(a) and $(b)
 * placeholders of the resource file.
 */
// ======================================================================

#pragma once

#include <map>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace SvgResources
{
// Split "url(#name?a=1&b=2)" into the name and the parameters. Returns false if the value is not
// a local IRI. Throws if a parameter name has other characters than letters, digits, '_' and '-',
// or a value other characters than letters, digits and "#.,%+_-".
bool parseLocalIri(const std::string& theValue,
                   std::string& theName,
                   std::map<std::string, std::string>& theParameters);

}  // namespace SvgResources
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
