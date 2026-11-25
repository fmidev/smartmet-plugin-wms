// ======================================================================
/*!
 * \brief Pure parts of the press extreme layer: selection and text
 *
 * The extreme among candidate values (stations or locations) and the
 * text template with {value}, {place}, {time} and companion placeholders.
 */
// ======================================================================

#pragma once

#include "press/Aggregation.h"
#include "press/NumberFormat.h"
#include "press/TableModel.h"
#include <macgyver/DateTime.h>
#include <macgyver/TimeZones.h>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
struct ExtremeResult
{
  float value;                              // kFloatMissing if all candidates are missing
  std::optional<std::string> place;         // display name of the extreme's station/location
  std::optional<Fmi::DateTime> time;        // UTC time of the extreme in the window, if known
  std::map<std::string, float> companions;  // companion values at the place and time
};

// How {place} is written (the layer key `place`; qdpress #ExtremePlace MaxLength, Capitalize,
// FillWithUnderScore). The default changes nothing.
struct ExtremePlaceFormat
{
  int max_length = 0;       // 0: no limit; else qdpress CutOffString (characters, not bytes)
  bool capitalize = false;  // qdpress FirstInWordToUpper: lower case, then a capital after a space
  std::string fill;         // one character: the place is padded to max_length with it
  std::string none;         // the text of an extreme without a place (qdpress "-"), default empty

  bool Default() const
  {
    return max_length == 0 && !capitalize && fill.empty() && none.empty();
  }
};

// The text of {place}: none when the place is not known, cut to max_length (the longest
// separator, a comma or a space, that leaves at most max_length characters: the text up to it
// without trailing commas and spaces; without any separator the first max_length characters
// and a '.'), padded with fill, then capitalised
std::string formatExtremePlace(const std::optional<std::string>& thePlace,
                               const ExtremePlaceFormat& theFormat);

struct ExtremeTextFormat
{
  ExtremePlaceFormat place;
  NumberFormat value;
  std::map<std::string, NumberFormat> companions;
  std::string time_format = "%H:%M";
  Fmi::TimeZonePtr zone;  // zone of {time}, UTC if empty
  std::string language = "fi";
  const NameOverridesMap* names = nullptr;  // press.names
  std::string missing = "-";  // the whole text when the value is missing
};

// Index of the first minimum or maximum among the non-missing values (m must be Min or Max),
// none if all are missing. Ties: the first one wins.
std::optional<std::size_t> pickExtreme(const std::vector<float>& theValues, Modifier m);

// True for a placeholder (and companion) name: letters, digits and '_', not starting with a digit
bool validPlaceholderName(const std::string& theName);

// The placeholder names of a template in order of appearance. Throws on an unterminated '{' or
// an empty or invalid name (letters, digits and '_', not starting with a digit).
std::vector<std::string> templatePlaceholders(const std::string& theTemplate);

// Throws if the template has a placeholder other than value, place, time and the companions
void checkExtremeTemplate(const std::string& theTemplate,
                          const std::set<std::string>& theCompanions);

// The text of the result. A missing value gives the missing text. {place} and {time} are empty
// when not known, a missing companion prints the missing text of its format.
std::string renderExtremeText(const std::string& theTemplate,
                              const ExtremeResult& theResult,
                              const ExtremeTextFormat& theFormat);

// One piece of the text: a literal (empty name) or a placeholder with its rendered text
struct ExtremePart
{
  std::string name;  // placeholder name, empty for literal template text
  std::string text;  // the literal, or the rendered placeholder (empty until rendered)
};

// The template as the ordered literal and placeholder parts (no empty literals). Placeholder
// syntax errors throw as in templatePlaceholders.
std::vector<ExtremePart> splitExtremeTemplate(const std::string& theTemplate);

// The parts of the text with the placeholders rendered as renderExtremeText does; a missing value
// gives one literal part with the missing text.
std::vector<ExtremePart> renderExtremeParts(const std::string& theTemplate,
                                            const ExtremeResult& theResult,
                                            const ExtremeTextFormat& theFormat);

// The class of the first matching rule for the value, with the sign as printed in theFormat (so
// -0.0 prints a minus and counts as negative, as in table cells). None for a missing value.
std::optional<std::string> extremeValueClass(const std::vector<ClassRule>& theRules,
                                             float theValue,
                                             const NumberFormat& theFormat);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
