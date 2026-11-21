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

  // The page settings (if any) provide the defaults of zero_sign and decimal_separator
  void init(const Json::Value& theJson, const Settings* thePage);
  std::size_t hash_value() const;
};

std::string format(double theValue, const NumberFormat& theFormat);

// True if the printed text of the value carries the minus sign
bool printsNegative(double theValue, const NumberFormat& theFormat);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
