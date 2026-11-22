#include "press/ExtremeText.h"
#include "press/TimeFormat.h"
#include <macgyver/Exception.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/TimeZoneFactory.h>
#include <newbase/NFmiGlobals.h>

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
bool builtin(const std::string& theName)
{
  return theName == "value" || theName == "place" || theName == "time";
}

}  // namespace

bool validPlaceholderName(const std::string& theName)
{
  if (theName.empty() || (theName[0] >= '0' && theName[0] <= '9'))
    return false;
  for (char c : theName)
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
      return false;
  return true;
}

std::optional<std::size_t> pickExtreme(const std::vector<float>& theValues, Modifier m)
{
  if (m != Modifier::Min && m != Modifier::Max)
    throw Fmi::Exception(BCP, "pickExtreme requires a Min or Max modifier");

  std::optional<std::size_t> best;
  for (std::size_t i = 0; i < theValues.size(); i++)
  {
    const float v = theValues[i];
    if (v == kFloatMissing)
      continue;
    if (!best || (m == Modifier::Max ? v > theValues[*best] : v < theValues[*best]))
      best = i;
  }
  return best;
}

std::vector<std::string> templatePlaceholders(const std::string& theTemplate)
{
  std::vector<std::string> names;
  std::size_t pos = 0;
  while ((pos = theTemplate.find('{', pos)) != std::string::npos)
  {
    const auto end = theTemplate.find('}', pos);
    if (end == std::string::npos)
      throw Fmi::Exception(BCP, "Extreme layer: unterminated '{' in text")
          .addParameter("text", theTemplate);
    auto name = theTemplate.substr(pos + 1, end - pos - 1);
    if (!validPlaceholderName(name))
      throw Fmi::Exception(BCP, "Extreme layer: invalid placeholder '{" + name + "}' in text");
    names.push_back(std::move(name));
    pos = end + 1;
  }
  return names;
}

void checkExtremeTemplate(const std::string& theTemplate,
                          const std::set<std::string>& theCompanions)
{
  for (const auto& name : templatePlaceholders(theTemplate))
    if (!builtin(name) && theCompanions.count(name) == 0)
      throw Fmi::Exception(BCP, "Extreme layer: unknown placeholder '{" + name + "}' in text");
}

std::string renderExtremeText(const std::string& theTemplate,
                              const ExtremeResult& theResult,
                              const ExtremeTextFormat& theFormat)
{
  std::set<std::string> companions;
  for (const auto& name_format : theFormat.companions)
    companions.insert(name_format.first);
  checkExtremeTemplate(theTemplate, companions);

  if (theResult.value == kFloatMissing)
    return theFormat.missing;

  std::string out;
  std::size_t pos = 0;
  while (true)
  {
    const auto start = theTemplate.find('{', pos);
    if (start == std::string::npos)
    {
      out += theTemplate.substr(pos);
      return out;
    }
    const auto end = theTemplate.find('}', start);
    out += theTemplate.substr(pos, start - pos);
    const auto name = theTemplate.substr(start + 1, end - start - 1);
    pos = end + 1;

    if (name == "value")
      out += format(theResult.value, theFormat.value);
    else if (name == "place")
      out += theResult.place.value_or("");
    else if (name == "time")
    {
      if (theResult.time)
      {
        const auto zone = theFormat.zone
                              ? theFormat.zone
                              : Fmi::TimeZoneFactory::instance().time_zone_from_string("UTC");
        out += formatTime(
            Fmi::LocalDateTime(*theResult.time, zone), theFormat.time_format, theFormat.language);
      }
    }
    else
    {
      const auto& f = theFormat.companions.at(name);
      const auto it = theResult.companions.find(name);
      out += format(it == theResult.companions.end() ? kFloatMissing : it->second, f);
    }
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
