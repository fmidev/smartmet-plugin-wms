// ======================================================================
/*!
 * \brief JSON parsing of the press table layer settings
 *
 * Unknown keys inside the nested objects are errors: the JSON is written
 * by the qdpress converter, and a typo would otherwise silently change
 * the table.
 */
// ======================================================================

#pragma once

#include "press/TableLayer.h"
#include <json/value.h>
#include <set>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class Config;

namespace Press
{
namespace TableJson
{
void checkKeys(const Json::Value& theJson,
               const std::set<std::string>& theAllowed,
               const std::string& theContext);

double getDouble(const Json::Value& theJson, const char* theName, double theDefault);
std::string getString(const Json::Value& theJson, const char* theName);

// With thePlace the pointgrid 'place' key is allowed, with theOffset the table 'dx' and 'dy',
// with theFmisid the chart 'fmisid' of the observation station
TableLocation parseLocation(const Json::Value& theJson,
                            bool thePlace = false,
                            bool theOffset = false,
                            bool theFmisid = false);
LocalTimeMode parseLocalTime(const std::string& theName);
TableLayer::Times parseTimes(const Json::Value& theJson);
// The 'at' object {day, hour, localtime}; errors start with theLayerName, e.g. "Pointgrid layer"
AtTime parseAt(const Json::Value& theJson, const std::string& theLayerName);
// The cell 'classes' array (null: no rules)
// theLayerName starts the error messages
std::vector<ClassRule> parseClasses(const Json::Value& theJson,
                                    const std::string& theLayerName = "Table layer");
TableLayer::Aggregate parseAggregate(const Json::Value& theJson);
TableLayer::Header parseHeader(const Json::Value& theJson, const std::string& theName);
TableLayer::Cell parseCell(Json::Value& theJson, const Config& theConfig);

}  // namespace TableJson
}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
