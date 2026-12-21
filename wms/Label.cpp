#include "Label.h"
#include "Config.h"
#include "JsonTools.h"
#include "State.h"
#include "press/Settings.h"
#include <boost/locale.hpp>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <cfenv>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
// This is thread safe
void set_rounding(const std::string& rounding)
{
  if (rounding == "tonearest")
    std::fesetround(FE_TONEAREST);
  else if (rounding == "towardzero")
    std::fesetround(FE_TOWARDZERO);
  else if (rounding == "upward")
    std::fesetround(FE_UPWARD);
  else if (rounding == "downward")
    std::fesetround(FE_DOWNWARD);
}
// Throw if the rounding mode is unknown
void check_rounding(const std::string& rounding)
{
  if (rounding != "tonearest" && rounding != "upward" && rounding != "downward" &&
      rounding != "towardzero")
    throw Fmi::Exception(BCP, "Unknown label rounding mode '" + rounding + "'");
}

// Throw if the orientation is unknown
void check_orientation(const std::string& orientation)
{
  if (orientation != "horizontal" && orientation != "vertical" && orientation != "auto" &&
      orientation != "gradient")
    throw Fmi::Exception(BCP, "Unknown label orientation '" + orientation + "'");
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Set the locale
 *
 * Generating a locale is slow, hence locale and formatter are data members
 */
// ----------------------------------------------------------------------

void Label::setLocale(const std::string& theLocale)
{
  try
  {
    locale = theLocale;
    if (!theLocale.empty())
    {
      boost::locale::generator gen;
      formatter->imbue(gen(theLocale));
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Format the value
 */
// ----------------------------------------------------------------------

std::string Label::print(double theValue) const
{
  return print(theValue, false);
}

// ----------------------------------------------------------------------
/*!
 * \brief Format the value, the press zero_sign of the product decides the sign of a zero
 */
// ----------------------------------------------------------------------

std::string Label::print(double theValue, const State& theState) const
{
  const auto* press = theState.pressSettings();
  return print(theValue, press != nullptr && press->zero_sign);
}

// ----------------------------------------------------------------------
/*!
 * \brief Format the value
 *
 * With theZeroSign a negative value rounded to zero keeps its sign (-0, -0.0) as with printf.
 */
// ----------------------------------------------------------------------

std::string Label::print(double theValue, bool theZeroSign) const
{
  try
  {
    // TODO(mheiskan): querydata should return NaN for kFloatMissing

    if (theValue == 32700 || !std::isfinite(theValue))
      return missing;

    double value = multiplier * theValue + offset;

    auto old_rounding = std::fegetround();

    try
    {
      set_rounding(rounding);

      if (multiple > 0)
        value = multiple * std::rint(value / multiple);

      formatter->str("");

      if (plusprefix.empty() && minusprefix.empty())
      {
        // Standard case has no sign manipulations
        *formatter << std::fixed << std::setprecision(precision) << value;
        std::fesetround(old_rounding);

        // No sign for a number rounded to zero: -0, -0.0, -0.00 ...
        std::string ret = formatter->str();
        if (!theZeroSign && ret[0] == '-' && ret.find_first_not_of("-0.,") == std::string::npos)
          ret.erase(0, 1);

        ret = (prefix + ret + suffix);
        if (ret.length() < padding_length && padding_char != 0)
        {
          auto repeat = (padding_length - ret.length());
          ret.insert(0, repeat, padding_char);
        }
        return ret;
        //        return prefix + ret + suffix;
      }

      // Handle special sign selections
      *formatter << std::fixed << std::setprecision(precision) << std::abs(value);
      std::fesetround(old_rounding);

      // A negative number rounded to zero is not negative any more
      std::string ret = formatter->str();
      if (value < 0 && (theZeroSign || ret.find_first_not_of("0.,") != std::string::npos))
        return prefix + minusprefix + ret + suffix;
      return prefix + plusprefix + ret + suffix;
    }
    catch (...)
    {
      std::fesetround(old_rounding);
      throw Fmi::Exception::Trace(BCP, "Operation failed!");
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Set a single setting from JSON
 */
// ----------------------------------------------------------------------

void Label::initSetting(const std::string& name, const Json::Value& json)
{
  if (name == "dx")
    dx = json.asInt();
  else if (name == "dy")
    dy = json.asInt();
  else if (name == "unit_conversion")
    unit_conversion = json.asString();
  else if (name == "multiplier")
    multiplier = json.asDouble();
  else if (name == "offset")
    offset = json.asDouble();
  else if (name == "format")
  {
    std::cerr << "Warning: label.format has been deprecated, use label.precision instead\n";
  }
  else if (name == "missing")
    missing = json.asString();
  else if (name == "locale")
    this->setLocale(json.asString());
  else if (name == "precision")
  {
    precision = json.asInt();
    JsonTools::check_precision(precision, "precision");
  }
  else if (name == "multiple")
    multiple = json.asDouble();
  else if (name == "rounding")
  {
    rounding = json.asString();
    check_rounding(rounding);
  }
  else if (name == "prefix")
    prefix = json.asString();
  else if (name == "suffix")
    suffix = json.asString();
  else if (name == "plusprefix")
    plusprefix = json.asString();
  else if (name == "minusprefix")
    minusprefix = json.asString();
  else if (name == "orientation")
  {
    orientation = json.asString();
    check_orientation(orientation);
  }
  else if (name == "padding_char")
  {
    auto padding_str = json.asString();
    if (!padding_str.empty())
      padding_char = padding_str.front();
  }
  else if (name == "padding_length")
  {
    // Every label is padded to this length, hence a limit
    const auto length = json.asInt();
    if (length < 0 || length > 100)
      throw Fmi::Exception(BCP, "Label padding_length must be in the range 0...100")
          .addParameter("padding_length", Fmi::to_string(length));
    padding_length = length;
  }
  else
    throw Fmi::Exception(BCP, "Unknown setting '" + name + "'!");
}

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void Label::init(Json::Value& theJson, const Config& theConfig)
{
  try
  {
    if (theJson.isNull())
      return;

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "JSON is not a JSON object");

    // Iterate through all the members

    const auto members = theJson.getMemberNames();
    for (const auto& name : members)
    {
      initSetting(name, theJson[name]);
    }

    if (!unit_conversion.empty())
    {
      auto conv = theConfig.unitConversion(unit_conversion);
      multiplier = conv.multiplier;
      offset = conv.offset;
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t Label::hash_value(const State& /* theState */) const
{
  try
  {
    auto hash = Fmi::hash_value(dx);
    Fmi::hash_combine(hash, Fmi::hash_value(dy));
    Fmi::hash_combine(hash, Fmi::hash_value(orientation));
    Fmi::hash_combine(hash, Fmi::hash_value(unit_conversion));
    Fmi::hash_combine(hash, Fmi::hash_value(multiplier));
    Fmi::hash_combine(hash, Fmi::hash_value(offset));
    Fmi::hash_combine(hash, Fmi::hash_value(missing));
    Fmi::hash_combine(hash, Fmi::hash_value(locale));
    Fmi::hash_combine(hash, Fmi::hash_value(precision));
    Fmi::hash_combine(hash, Fmi::hash_value(multiple));
    Fmi::hash_combine(hash, Fmi::hash_value(rounding));
    Fmi::hash_combine(hash, Fmi::hash_value(prefix));
    Fmi::hash_combine(hash, Fmi::hash_value(suffix));
    Fmi::hash_combine(hash, Fmi::hash_value(plusprefix));
    Fmi::hash_combine(hash, Fmi::hash_value(minusprefix));
    Fmi::hash_combine(hash, Fmi::hash_value(padding_char));
    Fmi::hash_combine(hash, Fmi::hash_value(padding_length));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
