// ======================================================================
/*!
 * \brief Localised strftime-like time formatting for press layers
 *
 * Tokens: %A %a %B %#B %d %-d %m %-m %H %-H %M %Y %y %%, and the ^ flag
 * (uppercase) for the name tokens. Languages: fi, sv, en.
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
std::string formatTime(const Fmi::LocalDateTime& theTime,
                       const std::string& theFormat,
                       const std::string& theLanguage);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
