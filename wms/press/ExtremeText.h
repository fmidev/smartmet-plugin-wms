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

struct ExtremeTextFormat
{
  NumberFormat value;
  std::map<std::string, NumberFormat> companions;
  std::string time_format = "%H:%M";
  Fmi::TimeZonePtr zone;  // zone of {time}, UTC if empty
  std::string language = "fi";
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

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
