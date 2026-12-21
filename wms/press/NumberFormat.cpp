#include "press/NumberFormat.h"
#include "JsonTools.h"
#include "press/IcuLocale.h"
#include "press/Settings.h"
#include "press/TimeFormat.h"
#include <fmt/format.h>
#include <json/json.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <unicode/decimfmt.h>
#include <unicode/locid.h>
#include <unicode/unistr.h>
#include <cmath>
#include <map>
#include <mutex>
#include <set>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
namespace
{
bool isMissing(double v)
{
  return !std::isfinite(v) || v == 32700.0;
}

// Number with '.' decimal point and ASCII '-' (no affixes); negative tells if '-' leads
std::string rawNumber(double v, const NumberFormat& f, bool& negative)
{
  int precision = f.precision;
  if (f.whole_from && std::abs(v) >= *f.whole_from)
    precision = 0;

  bool plus = (f.plus == PlusRule::Always) || (f.plus == PlusRule::BelowTen && v < 9.5);

  // exact zero: no decimals, no plus, the sign bit is kept
  if (v == 0.0)
  {
    precision = 0;
    plus = false;
  }

  std::string s =
      plus ? fmt::format("{:+.{}f}", v, precision) : fmt::format("{:.{}f}", v, precision);

  negative = (!s.empty() && s[0] == '-');
  if (negative && !f.zero_sign && s.find_first_of("123456789") == std::string::npos)
  {
    s.erase(0, 1);
    negative = false;
  }
  return s;
}

std::string utf8(const icu::UnicodeString& s)
{
  std::string out;
  s.toUTF8String(out);
  return out;
}

struct LocaleSymbols
{
  std::string decimal_separator;
  std::string minus;
  std::vector<std::string> digits;
};

LocaleSymbols makeSymbols(const std::string& theLanguage)
{
  UErrorCode status = U_ZERO_ERROR;
  const auto loc = localeForLanguageTag(theLanguage, status);
  if (U_FAILURE(status))
    throw Fmi::Exception(BCP, "Invalid language tag '" + theLanguage + "'");
  const icu::DecimalFormatSymbols symbols(loc, status);
  if (U_FAILURE(status))
    throw Fmi::Exception(BCP, "No number symbols for language '" + theLanguage + "'");
  LocaleSymbols out;
  out.decimal_separator =
      utf8(symbols.getSymbol(icu::DecimalFormatSymbols::kDecimalSeparatorSymbol));
  out.minus = utf8(symbols.getSymbol(icu::DecimalFormatSymbols::kMinusSignSymbol));
  out.digits.push_back(utf8(symbols.getSymbol(icu::DecimalFormatSymbols::kZeroDigitSymbol)));
  for (int d = 0; d < 9; d++)
    out.digits.push_back(
        utf8(symbols.getSymbol(static_cast<icu::DecimalFormatSymbols::ENumberFormatSymbol>(
            icu::DecimalFormatSymbols::kOneDigitSymbol + d))));
  return out;
}

// The symbols of a language, cached by the canonical tag (at most 256 kept)
LocaleSymbols symbolsOf(const std::string& theLanguage)
{
  checkLanguage(theLanguage);  // no silent root locale, as for the time names
  const auto key = canonicalTag(theLanguage);
  static std::mutex mutex;
  static std::map<std::string, LocaleSymbols> cache;
  {
    std::lock_guard<std::mutex> lock(mutex);
    const auto it = cache.find(key);
    if (it != cache.end())
      return it->second;
  }
  auto made = makeSymbols(key);
  std::lock_guard<std::mutex> lock(mutex);
  if (cache.size() < 256)
    cache.emplace(key, made);
  return made;
}
}  // namespace

void NumberFormat::applyLocale(const std::string& theLanguage)
{
  if (!locale || theLanguage.empty())
    return;
  const auto symbols = symbolsOf(theLanguage);
  decimal_separator = symbols.decimal_separator;
  minus = symbols.minus;
  digits = symbols.digits;
}

void NumberFormat::init(const Json::Value& theJson,
                        const Settings* thePage,
                        const std::string& theLanguage)
{
  try
  {
    if (thePage)
    {
      zero_sign = thePage->zero_sign;
      decimal_separator = thePage->decimal_separator;
      locale = thePage->number_locale;
    }

    if (theJson.isNull())
    {
      applyLocale(theLanguage);
      return;
    }
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Number format JSON is not a JSON object");

    static const std::set<std::string> known = {"precision",
                                                "whole_from",
                                                "plus",
                                                "zero_sign",
                                                "minus",
                                                "decimal_separator",
                                                "missing",
                                                "prefix",
                                                "suffix",
                                                "locale"};
    for (const auto& name : theJson.getMemberNames())
      if (known.count(name) == 0)
        throw Fmi::Exception(BCP, "Table layer: unknown setting '" + name + "' in format");

    if (const auto& j = theJson["precision"]; !j.isNull())
    {
      precision = j.asInt();
      JsonTools::check_precision(precision, "precision");
    }
    if (const auto& j = theJson["whole_from"]; !j.isNull())
      whole_from = j.asDouble();
    if (const auto& j = theJson["plus"]; !j.isNull())
    {
      const auto name = j.asString();
      if (name == "none")
        plus = PlusRule::None;
      else if (name == "always")
        plus = PlusRule::Always;
      else if (name == "below_ten")
        plus = PlusRule::BelowTen;
      else
        throw Fmi::Exception(BCP, "Unknown number format plus value '" + name + "'");
    }
    if (const auto& j = theJson["locale"]; !j.isNull())
    {
      if (!j.isBool())
        throw Fmi::Exception(BCP, "Number format 'locale' must be true or false");
      locale = j.asBool();
    }
    if (const auto& j = theJson["zero_sign"]; !j.isNull())
      zero_sign = j.asBool();

    // The symbols of the language first, the explicit keys of the format win
    applyLocale(theLanguage);

    if (const auto& j = theJson["minus"]; !j.isNull())
      minus = j.asString();
    if (const auto& j = theJson["decimal_separator"]; !j.isNull())
      decimal_separator = j.asString();
    if (const auto& j = theJson["missing"]; !j.isNull())
      missing = j.asString();
    if (const auto& j = theJson["prefix"]; !j.isNull())
      prefix = j.asString();
    if (const auto& j = theJson["suffix"]; !j.isNull())
      suffix = j.asString();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t NumberFormat::hash_value() const
{
  try
  {
    auto hash = Fmi::hash_value(precision);
    Fmi::hash_combine(hash, Fmi::hash_value(whole_from.has_value()));
    if (whole_from)
      Fmi::hash_combine(hash, Fmi::hash_value(*whole_from));
    Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(plus)));
    Fmi::hash_combine(hash, Fmi::hash_value(zero_sign));
    Fmi::hash_combine(hash, Fmi::hash_value(minus));
    Fmi::hash_combine(hash, Fmi::hash_value(decimal_separator));
    Fmi::hash_combine(hash, Fmi::hash_value(missing));
    Fmi::hash_combine(hash, Fmi::hash_value(prefix));
    Fmi::hash_combine(hash, Fmi::hash_value(suffix));
    // Only when set, so that the hash of a format without locale is what it was before
    if (locale)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(locale));
      for (const auto& digit : digits)
        Fmi::hash_combine(hash, Fmi::hash_value(digit));
    }
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::string format(double theValue, const NumberFormat& theFormat)
{
  try
  {
    if (isMissing(theValue))
      return theFormat.missing;

    bool negative = false;
    auto s = rawNumber(theValue, theFormat, negative);

    std::string out = theFormat.prefix;
    std::size_t start = 0;
    if (!s.empty() && s[0] == '-')
    {
      out += theFormat.minus;
      start = 1;
    }
    for (std::size_t i = start; i < s.size(); ++i)
    {
      if (s[i] == '.')
        out += theFormat.decimal_separator;
      else if (s[i] >= '0' && s[i] <= '9' && !theFormat.digits.empty())
        out += theFormat.digits[static_cast<std::size_t>(s[i] - '0')];
      else
        out += s[i];
    }
    out += theFormat.suffix;
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

bool printsNegative(double theValue, const NumberFormat& theFormat)
{
  try
  {
    if (isMissing(theValue))
      return false;
    bool negative = false;
    rawNumber(theValue, theFormat, negative);
    return negative;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
