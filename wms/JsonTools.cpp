#include "JsonTools.h"
#include "CaseInsensitiveComparator.h"
#include "Time.h"
#include <boost/algorithm/string/trim.hpp>
#include <json/json.h>
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeParser.h>
#include <spine/Json.h>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <map>
#include <set>
#include <string>

namespace Fmi
{
class TimeZones;
}  // namespace Fmi

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace JsonTools
{
Json::Value remove(Json::Value& theJson, const std::string& theName)
{
  Json::Value value;
  static_cast<void>(theJson.removeMember(theName, &value));
  return value;
}

void check_format_pattern(const std::string& thePattern)
{
  // A fmt width/precision is a plain integer in the pattern. Any value this large
  // would make one formatted token allocate hundreds of megabytes, so reject it.
  const long max_field = 1000;
  std::size_t i = 0;
  while (i < thePattern.size())
  {
    if (std::isdigit(static_cast<unsigned char>(thePattern[i])) != 0)
    {
      std::size_t j = i;
      long v = 0;
      while (j < thePattern.size() && std::isdigit(static_cast<unsigned char>(thePattern[j])) != 0)
      {
        v = v * 10 + (thePattern[j] - '0');
        if (v > max_field)
          throw Fmi::Exception(BCP, "Format pattern width/precision is too large")
              .addParameter("Pattern", thePattern);
        ++j;
      }
      i = j;
    }
    else
      ++i;
  }
}

void remove_string(std::string& theValue, Json::Value& theJson, const std::string& theName)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asString();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as a string");
  }
}

void remove_string(std::string& theValue,
                   Json::Value& theJson,
                   const std::string& theName,
                   const std::string& theDefault)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asString();
    else
      theValue = theDefault;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as a string");
  }
}

void remove_string(std::optional<std::string>& theValue,
                   Json::Value& theJson,
                   const std::string& theName,
                   const std::optional<std::string>& theDefault)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asString();
    else if (theDefault)
      theValue = theDefault;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as a string");
  }
}

void remove_int(int& theValue, Json::Value& theJson, const std::string& theName)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asInt();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP,
                                "Failed to extract JSON field '" + theName + "' as an integer");
  }
}

void remove_int(int& theValue, Json::Value& theJson, const std::string& theName, int theDefault)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asInt();
    else
      theValue = theDefault;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP,
                                "Failed to extract JSON field '" + theName + "' as an integer");
  }
}

void remove_int(std::optional<int>& theValue,
                Json::Value& theJson,
                const std::string& theName,
                const std::optional<int>& theDefault)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asInt();
    else if (theDefault)
      theValue = theDefault;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP,
                                "Failed to extract JSON field '" + theName + "' as an integer");
  }
}

void remove_uint(uint& theValue, Json::Value& theJson, const std::string& theName)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asUInt();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(
        BCP, "Failed to extract JSON field '" + theName + "' as an unsigned integer");
  }
}

void remove_uint(std::optional<uint>& theValue,
                 Json::Value& theJson,
                 const std::string& theName,
                 const std::optional<uint>& theDefault)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asUInt();
    else if (theDefault)
      theValue = theDefault;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(
        BCP, "Failed to extract JSON field '" + theName + "' as an unsigned integer");
  }
}

void remove_double(double& theValue, Json::Value& theJson, const std::string& theName)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asDouble();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as a double");
  }
}

void check_precision(double theValue, const std::string& theName)
{
  if (!std::isfinite(theValue) || theValue < 0 || theValue > 20)
    throw Fmi::Exception(BCP, "Precision must be a number in the range 0...20")
        .addParameter(theName.c_str(), Fmi::to_string(theValue));
}

void remove_precision(double& theValue, Json::Value& theJson, const std::string& theName)
{
  remove_double(theValue, theJson, theName);
  check_precision(theValue, theName);
}

void remove_double(std::optional<double>& theValue,
                   Json::Value& theJson,
                   const std::string& theName,
                   const std::optional<double>& theDefault)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asDouble();
    else if (theDefault)
      theValue = theDefault;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as a double");
  }
}

namespace
{
// Kilometres in one degree: one degree of latitude on the mean Earth radius
constexpr double km_per_degree = 6371.0088 * M_PI / 180.0;

struct UnitSuffix
{
  const char* suffix;
  QuantityUnit unit;
  double scale;  // to metres or degrees, for areas to square metres or square degrees
};

// Longer suffixes first so that "km" is not taken as "m"
const UnitSuffix length_units[] = {{"km", QuantityUnit::Metre, 1000.0},
                                   {"m", QuantityUnit::Metre, 1.0},
                                   {"deg", QuantityUnit::Degree, 1.0},
                                   {"\u00b0", QuantityUnit::Degree, 1.0}};

const UnitSuffix area_units[] = {{"km^2", QuantityUnit::Metre, 1e6},
                                 {"km2", QuantityUnit::Metre, 1e6},
                                 {"m^2", QuantityUnit::Metre, 1.0},
                                 {"m2", QuantityUnit::Metre, 1.0},
                                 {"deg^2", QuantityUnit::Degree, 1.0},
                                 {"deg2", QuantityUnit::Degree, 1.0}};

template <std::size_t N>
Quantity parse_quantity(const Json::Value& theJson,
                        const std::string& theName,
                        const UnitSuffix (&theUnits)[N],
                        const char* theExpected)
{
  if (theJson.isNumeric())
  {
    const double value = theJson.asDouble();
    if (!std::isfinite(value))
      throw Fmi::Exception(BCP, "Setting '" + theName + "' must be finite");
    return {value, QuantityUnit::None};
  }

  if (!theJson.isString())
    throw Fmi::Exception(
        BCP, "Setting '" + theName + "' must be a number or a string such as " + theExpected);

  const std::string text = theJson.asString();
  std::string str = text;
  boost::algorithm::trim(str);

  for (const auto& u : theUnits)
  {
    const std::string suffix = u.suffix;
    if (str.size() > suffix.size() &&
        str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0)
    {
      std::string number = str.substr(0, str.size() - suffix.size());
      boost::algorithm::trim(number);
      auto value = Fmi::stod_opt(number);
      if (value)
        return {*value * u.scale, u.unit};
      break;
    }
  }

  // A plain number in a string, for example from the query string
  if (auto value = Fmi::stod_opt(str))
    return {*value, QuantityUnit::None};

  throw Fmi::Exception(BCP,
                       "Setting '" + theName + "' has an invalid value '" + text +
                           "', expected a number or a value such as " + theExpected);
}

}  // namespace

Quantity parse_length(const Json::Value& theJson, const std::string& theName)
{
  try
  {
    return parse_quantity(theJson, theName, length_units, "\"5000m\", \"5km\" or \"0.01deg\"");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

Quantity parse_area(const Json::Value& theJson, const std::string& theName)
{
  try
  {
    return parse_quantity(theJson, theName, area_units, "\"2km2\", \"5000m2\" or \"0.001deg2\"");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

double parse_length_km(const Json::Value& theJson, const std::string& theName)
{
  try
  {
    const auto q = parse_length(theJson, theName);
    switch (q.unit)
    {
      case QuantityUnit::None:
        return q.value;
      case QuantityUnit::Metre:
        return q.value / 1000.0;
      case QuantityUnit::Degree:
        return q.value * km_per_degree;
    }
    return q.value;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

double parse_area_km2(const Json::Value& theJson, const std::string& theName)
{
  try
  {
    const auto q = parse_area(theJson, theName);
    switch (q.unit)
    {
      case QuantityUnit::None:
        return q.value;
      case QuantityUnit::Metre:
        return q.value / 1e6;
      case QuantityUnit::Degree:
        return q.value * km_per_degree * km_per_degree;
    }
    return q.value;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void remove_length_km(double& theValue, Json::Value& theJson, const std::string& theName)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = parse_length_km(json, theName);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as a length");
  }
}

void remove_length_km(std::optional<double>& theValue,
                      Json::Value& theJson,
                      const std::string& theName)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = parse_length_km(json, theName);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as a length");
  }
}

void remove_area_km2(std::optional<double>& theValue,
                     Json::Value& theJson,
                     const std::string& theName)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = parse_area_km2(json, theName);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as an area");
  }
}

void remove_contour_minarea(std::optional<double>& theMinArea,
                            std::string& theAreaUnit,
                            Json::Value& theJson)
{
  try
  {
    auto json = remove(theJson, "minarea");
    auto unitjson = remove(theJson, "areaunit");
    const bool has_areaunit = !unitjson.isNull();
    if (has_areaunit)
      theAreaUnit = unitjson.asString();

    if (theAreaUnit != "km^2" && theAreaUnit != "px^2")
      throw Fmi::Exception(BCP, "Unknown areaunit '" + theAreaUnit + "'");

    if (json.isNull())
      return;

    // Pixel areas
    if (json.isString())
    {
      std::string str = json.asString();
      boost::algorithm::trim(str);
      for (const std::string suffix : {"px^2", "px2"})
      {
        if (str.size() > suffix.size() &&
            str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0)
        {
          std::string number = str.substr(0, str.size() - suffix.size());
          boost::algorithm::trim(number);
          auto value = Fmi::stod_opt(number);
          if (!value)
            throw Fmi::Exception(BCP, "Invalid minarea value '" + json.asString() + "'");
          if (has_areaunit && theAreaUnit != "px^2")
            throw Fmi::Exception(BCP, "minarea is in pixels but areaunit is " + theAreaUnit);
          theMinArea = *value;
          theAreaUnit = "px^2";
          return;
        }
      }
    }

    const auto q = parse_area(json, "minarea");
    if (q.unit == QuantityUnit::None)
    {
      theMinArea = q.value;
      return;
    }
    if (has_areaunit && theAreaUnit != "km^2")
      throw Fmi::Exception(
          BCP, "minarea '" + json.asString() + "' has a unit but areaunit is " + theAreaUnit);
    theMinArea = parse_area_km2(json, "minarea");
    theAreaUnit = "km^2";
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract the minarea setting");
  }
}

void remove_bool(bool& theValue, Json::Value& theJson, const std::string& theName)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asBool();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as a boolean");
  }
}

void remove_bool(bool& theValue, Json::Value& theJson, const std::string& theName, bool theDefault)
{
  try
  {
    auto json = remove(theJson, theName);
    if (!json.isNull())
      theValue = json.asBool();
    else
      theValue = theDefault;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as a boolean");
  }
}

void remove_tz(Fmi::TimeZonePtr& theZone,
               Json::Value& theJson,
               const std::string& theName,
               const Fmi::TimeZones& theTimeZones,
               const Fmi::TimeZonePtr& theDefault)
{
  try
  {
    auto json = remove(theJson, theName);
    if (json.isString())
      theZone = parse_timezone(json.asString(), theTimeZones);
    else if (!json.isNull())
      throw Fmi::Exception(BCP, "Failed to parse tz setting: '" + json.asString());
    else if (theDefault)
      theZone = theDefault;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP,
                                "Failed to extract JSON field '" + theName + "' as a timezone");
  }
}

void remove_time(std::optional<Fmi::DateTime>& theTime,
                 Json::Value& theJson,
                 const std::string& theName,
                 const std::optional<Fmi::DateTime>& theDefault)
{
  try
  {
    auto json = remove(theJson, theName);
    if (json.isString())
    {
      WMS::CaseInsensitiveComparator cicomp;
      auto str = json.asString();
      if (cicomp(str, "current"))
        theTime = Fmi::SecondClock::universal_time();
      else
        theTime = parse_time(str);
    }
    else if (json.isUInt64())
    {
      // A timestamp may look like an integer in a query string
      std::size_t tmp = json.asUInt64();
      theTime = parse_time(Fmi::to_string(tmp));
    }
    else if (!json.isNull())
      throw Fmi::Exception(BCP, "Failed to parse time setting: '" + json.asString());
    else if (theDefault)
      theTime = theDefault;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as a time");
  }
}

void remove_time(std::optional<Fmi::DateTime>& theTime,
                 Json::Value& theJson,
                 const std::string& theName,
                 const Fmi::TimeZonePtr& theZone,
                 const std::optional<Fmi::DateTime>& theDefault)
{
  try
  {
    auto json = remove(theJson, theName);
    if (json.isString())
    {
      WMS::CaseInsensitiveComparator cicomp;
      auto str = json.asString();
      if (cicomp(str, "current"))
        theTime = Fmi::SecondClock::universal_time();
      else
        theTime = parse_time(str, theZone);
    }
    else if (json.isUInt64())
    {
      // A timestamp may look like an integer in a query string
      std::size_t tmp = json.asUInt64();
      theTime = parse_time(Fmi::to_string(tmp), theZone);
    }
    else if (!json.isNull())
      throw Fmi::Exception(BCP, "Failed to parse time setting: '" + json.asString());
    else if (theDefault)
      theTime = theDefault;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to extract JSON field '" + theName + "' as a time");
  }
}

void remove_duration(std::optional<Fmi::TimeDuration>& theDuration,
                     Json::Value& theJson,
                     const std::string& theName)
{
  try
  {
    auto json = remove(theJson, theName);
    if (json.isString())
      theDuration = Fmi::TimeParser::parse_duration(json.asString());
    else if (json.isUInt64())
      theDuration = Fmi::Minutes(json.asUInt64());
    else if (!json.isNull())
      throw Fmi::Exception(BCP, "Failed to parse time duration setting: '" + json.asString());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(
        BCP, "Failed to extract JSON field '" + theName + "' as a time duration");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Extract a set of strings
 *
 * Allowed: "string" and ["string1" ... ]
 */
// ----------------------------------------------------------------------

void extract_set(const std::string& theName,
                 std::set<std::string>& theSet,
                 const Json::Value& theJson)
{
  try
  {
    if (theJson.isString())
      theSet.insert(theJson.asString());
    else if (theJson.isArray())
    {
      for (const auto& json : theJson)
      {
        if (json.isString())
          theSet.insert(json.asString());
        else
          throw Fmi::Exception(BCP, "The '" + theName + "' array must contain strings only!");
      }
    }
    else
      throw Fmi::Exception(
          BCP, "The '" + theName + "' setting must be a string or an array of strings!");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Extract a set of integers
 *
 * Allowed: int and [int1 ... ]
 * Note that we do not allow doubles, whereas the function below for doubles allows integers.
 */
// ----------------------------------------------------------------------

void extract_set(const std::string& theName, std::set<int>& theSet, const Json::Value& theJson)
{
  try
  {
    if (theJson.isInt())
      theSet.insert(theJson.asInt());
    else if (theJson.isArray())
    {
      for (const auto& json : theJson)
      {
        if (json.isInt())
          theSet.insert(json.asInt());
        else
          throw Fmi::Exception(BCP, "The '" + theName + "' array must contain integers only");
      }
    }
    else
      throw Fmi::Exception(
          BCP, "The '" + theName + "' setting must be an integer or an array of integers");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Extract a set of doubles
 *
 * Allowed: int/double and [int1/double1 ... ]
 */
// ----------------------------------------------------------------------

void extract_set(const std::string& theName, std::set<double>& theSet, const Json::Value& theJson)
{
  try
  {
    if (theJson.isInt() || theJson.isDouble())
      theSet.insert(theJson.asDouble());
    else if (theJson.isArray())
    {
      for (const auto& json : theJson)
        theSet.insert(json.asDouble());
    }
    else
      throw Fmi::Exception(BCP,
                           "The '" + theName + "' setting must be a double or an array of doubles");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Extract a vector of doubles
 */
// ----------------------------------------------------------------------

void extract_vector(const std::string& theName,
                    std::vector<double>& theVector,
                    const Json::Value& theJson)
{
  try
  {
    if (theJson.isNull())
      return;

    if (theJson.isInt() || theJson.isDouble())
      theVector.push_back(theJson.asDouble());
    else if (theJson.isArray())
    {
      for (const auto& json : theJson)
        theVector.push_back(json.asDouble());
    }
    else
      throw Fmi::Exception(BCP,
                           "The '" + theName + "' setting must be a double or an array of doubles");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Extract a vector of integers
 */
// ----------------------------------------------------------------------

void extract_vector(const std::string& theName,
                    std::vector<int>& theVector,
                    const Json::Value& theJson)
{
  try
  {
    if (theJson.isNull())
      return;

    if (theJson.isInt())
      theVector.push_back(theJson.asInt());
    else if (theJson.isArray())
    {
      for (const auto& json : theJson)
        theVector.push_back(json.asInt());
    }
    else
      throw Fmi::Exception(
          BCP, "The '" + theName + "' setting must be an integer or an array of integers");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Extract a vector of unsigned integers
 */
// ----------------------------------------------------------------------

void extract_vector(const std::string& theName,
                    std::vector<unsigned int>& theVector,
                    const Json::Value& theJson)
{
  try
  {
    if (theJson.isNull())
      return;

    if (theJson.isUInt())
      theVector.push_back(theJson.asUInt());
    else if (theJson.isArray())
    {
      for (const auto& json : theJson)
        theVector.push_back(json.asUInt());
    }
    else
      throw Fmi::Exception(
          BCP,
          "The '" + theName +
              "' setting must be an unsigned integer or an array of unsigned integers");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Apply the named variant of a product
 *
 * One product file may advertise several WMS layers which differ only
 * in a few settings, see "WMS layer variants" in the documentation. The
 * layer name selects the variant, and its members are substitutions of
 * the form the query string would make: "producer" replaces the top
 * level setting, "l1.parameter" the parameter of the layer with qid l1.
 * Every request path which renders a product by its layer name must do
 * this, WMTS and OGC API Tiles as well as WMS, or the variant renders
 * with the defaults of the file.
 */
// ----------------------------------------------------------------------

namespace
{
// Collect the substitutions of the variant named theLayerName. Returns false
// if the product has no variants (or no layer name is given), throws if the
// product has variants but none matches.
bool variant_substitutions(const Json::Value& theJson,
                           const std::string& theLayerName,
                           std::map<std::string, Json::Value>& theSubstitutes)
{
  const auto& variants = theJson["variants"];
  if (variants.isNull() || theLayerName.empty())
    return false;

  for (const auto& variant : variants)
  {
    if (variant.get("name", "").asString() != theLayerName)
      continue;

    for (const auto& member : variant.getMemberNames())
      if (member != "name")
        theSubstitutes.insert({member, variant[member]});

    return true;
  }

  throw Fmi::Exception(BCP, "Desired WMS layer variant not found")
      .addParameter("name", theLayerName);
}
}  // namespace

void apply_variant_references(Json::Value& theJson, const std::string& theLayerName)
{
  try
  {
    std::map<std::string, Json::Value> substitutes;
    if (variant_substitutions(theJson, theLayerName, substitutes))
      Spine::JSON::replaceReferences(theJson, substitutes);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void apply_variant(Json::Value& theJson, const std::string& theLayerName)
{
  try
  {
    std::map<std::string, Json::Value> substitutes;
    const bool found = variant_substitutions(theJson, theLayerName, substitutes);

    theJson.removeMember("variants");

    if (found)
      Spine::JSON::expand(theJson, substitutes);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace JsonTools
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
