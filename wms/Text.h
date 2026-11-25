// ======================================================================
/*!
 * \brief Text
 */
// ======================================================================

#pragma once

#include "Attributes.h"
#include <json/forwards.h>
#include <cstddef>
#include <map>
#include <optional>
#include <string>

namespace SmartMet::Plugin::Dali
{
class State;
}  // namespace SmartMet::Plugin::Dali

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class Config;

class Text
{
 public:
  Text() = delete;
  explicit Text(std::string name);
  explicit Text(const char* name);
  Text(std::string name, const std::string& value);

  void init(Json::Value& theJson, const Config& theConfig);

  std::size_t hash_value(const State& theState) const;

  Attributes attributes;

  std::string translate(const std::string& theLanguage,
                        const std::string& theDefaultLanguage) const;
  std::string translate(const std::optional<std::string>& theLanguage,
                        const std::string& theDefaultLanguage) const;

  bool empty() const { return translations.empty(); }

  // The translation of exactly the given language key, nullptr if none
  const std::string* find(const std::string& theLanguage) const
  {
    const auto it = translations.find(theLanguage);
    return it == translations.end() ? nullptr : &it->second;
  }
  std::string dump() const;

 private:
  std::string tag;
  std::map<std::string, std::string> translations;

};  // class Text

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
