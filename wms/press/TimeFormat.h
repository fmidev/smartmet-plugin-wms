// ======================================================================
/*!
 * \brief Localised strftime-like time formatting for press layers
 *
 * Tokens: %A %a %B %#B %d %-d %m %-m %H %-H %M %Y %y %%, and the ^ flag
 * (uppercase) and ~ (capitalised first letter) flags for the name tokens. Languages: fi, sv, en.
 */
// ======================================================================

#pragma once

#include <macgyver/LocalDateTime.h>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// Upper case the first letter (ASCII, or UTF-8 ä ö å é), the rest unchanged
std::string capitaliseFirst(const std::string& s);

std::string formatTime(const Fmi::LocalDateTime& theTime,
                       const std::string& theFormat,
                       const std::string& theLanguage);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
