// ======================================================================
/*!
 * \brief qdpress-compatible number formatting for press layers
 */
// ======================================================================

#pragma once

#include <json/forwards.h>
#include <cstddef>
#include <optional>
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
struct Settings;

enum class PlusRule
{
  None,
  Always,
  BelowTen  // qdpress "%(+)": no '+' when v >= 9.5
};

struct NumberFormat
{
  int precision = 0;
  std::optional<double> whole_from;  // qdpress "%.(1)f": precision 0 when |v| >= whole_from
  PlusRule plus = PlusRule::None;
  bool zero_sign = true;  // printf sign semantics; false = never print "-0"
  std::string minus = "-";
  std::string decimal_separator = ".";
  std::string missing = "-";
  std::string prefix;
  std::string suffix;
  bool locale = false;  // decimal separator, minus and digits of the language (ICU)
  std::vector<std::string> digits;  // the ten digits 0-9 of the language, empty = ASCII

  // The page settings (if any) provide the defaults of zero_sign, decimal_separator and locale.
  // With locale the decimal separator, minus and digits come from the number symbols of
  // theLanguage (a BCP 47 tag; its -u-nu- extension picks the digits); the format's own
  // decimal_separator and minus still win. Without a language the locale is not applied.
  void init(const Json::Value& theJson, const Settings* thePage, const std::string& theLanguage = "");
  std::size_t hash_value() const;

  // With locale: take the decimal separator, minus and digits from the language (no-op without
  // locale or language). Throws for a language ICU has no data for.
  void applyLocale(const std::string& theLanguage);
};

std::string format(double theValue, const NumberFormat& theFormat);

// True if the printed text of the value carries the minus sign
bool printsNegative(double theValue, const NumberFormat& theFormat);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
