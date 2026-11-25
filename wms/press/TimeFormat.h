// ======================================================================
/*!
 * \brief Localised strftime-like time formatting for press layers
 *
 * Tokens: %A %a %B %#B %b %d %-d %m %-m %H %-H %M %Y %y %%, the ^ flag (uppercase) and ~ (capitalised
 * first letter) flags for the name tokens, and %{skeleton} (ICU date skeleton, all languages). The
 * flag 2 makes a token show the second time of the text (a timetext with `second`).
 *
 * Languages are BCP 47 tags. fi, sv and en (by the language subtag, so also sv-FI) use the
 * compiled-in house-style names and case code and never ICU for the name tokens and flags; all
 * other languages take the names from ICU. press.names overrides replace single name lists.
 */
// ======================================================================

#pragma once

#include <json/json.h>
#include <macgyver/LocalDateTime.h>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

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

// Canonical BCP 47 form of a language tag ("SV" -> "sv", "pt-br" -> "pt-BR"); throws if the tag does
// not parse or has no language subtag. Does not check that ICU has data for the language.
std::string canonicalTag(const std::string& theTag);

// Canonical tag, then the tag with trailing subtags removed one at a time; Unicode extensions
// (-u-...) and private use are ignored: "sv-FI" -> {"sv-FI","sv"}, "th-u-ca-buddhist" -> {"th"}
std::vector<std::string> tagFallbacks(const std::string& theTag);

// The keys to try for a translation object: the tag as given, its fallbacks, then the same for the
// default language (no duplicates). Never throws: an unparsable tag gives just itself.
std::vector<std::string> languageCandidates(const std::string& theTag,
                                            const std::string& theDefaultTag);

// Language subtag of the tag, lower case ("sv-FI" -> "sv"); throws on a bad tag
std::string languageSubtag(const std::string& theTag);

// True for the tags whose language subtag is fi, sv or en: they use the compiled-in tables
bool tagUsesTable(const std::string& theTag);

// Throws unless the tag parses and ICU has date data for its language (fi, sv and en always pass)
void checkLanguage(const std::string& theTag);

// Throws if the format has an unknown token, a bad flag or a bad %{skeleton} (language independent).
// The flag 2 (the token shows the second time of a timetext) is valid only with a second time.
void checkTimeFormat(const std::string& theFormat, bool theHasSecondTime = false);

// House-style name lists of one language (press.names); empty optional = not overridden
struct NameOverrides
{
  std::optional<std::vector<std::string>> weekdays;       // 7, Monday first, for %A
  std::optional<std::vector<std::string>> weekdays_abbr;  // 7, for %a
  std::optional<std::vector<std::string>> months;         // 12, for %B
  std::optional<std::vector<std::string>> months_abbr;    // 12, for %b
  std::optional<std::vector<std::string>> months_in_date;  // 12, for %#B
};

// Language tag (canonical) -> overrides
using NameOverridesMap = std::map<std::string, NameOverrides>;

// One language's object; throws on unknown keys, non-arrays, wrong lengths, non-strings
NameOverrides parseNameOverrides(const Json::Value& theJson);

// The whole "names" object {tag: {...}}; tags are canonicalised and must be valid
NameOverridesMap parseNameOverridesMap(const Json::Value& theJson);

// Hash of the overrides (part of the product hash)
std::size_t hashNameOverrides(const NameOverridesMap& theMap);

// Language and optional name overrides (not owned) for the formatting
struct TimeLocale
{
  // Implicit: a plain language string means no overrides
  TimeLocale(const char* theTag) : tag(theTag) {}
  TimeLocale(std::string theTag, const NameOverridesMap* theOverrides = nullptr)
      : tag(std::move(theTag)), overrides(theOverrides)
  {
  }

  std::string tag;
  const NameOverridesMap* overrides = nullptr;
};

// A token with the flag 2 (%2d, %2-m, %2{MMMd}) shows theSecond instead of theTime; throws when
// there is no second time
std::string formatTime(const Fmi::LocalDateTime& theTime,
                       const std::string& theFormat,
                       const TimeLocale& theLocale,
                       const std::optional<Fmi::LocalDateTime>& theSecond = std::nullopt);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
