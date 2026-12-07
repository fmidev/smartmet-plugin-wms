// BCP 47 language tag conversions with the ICU C API. icu::Locale::forLanguageTag and
// icu::Locale::toLanguageTag require ICU 63, and RHEL8 has ICU 60.

#pragma once

#include <unicode/locid.h>
#include <unicode/uloc.h>
#include <array>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// As icu::Locale::forLanguageTag: the whole tag must parse
inline icu::Locale localeForLanguageTag(const std::string& theTag, UErrorCode& theStatus)
{
  icu::Locale bogus;
  bogus.setToBogus();
  if (U_FAILURE(theStatus))
    return bogus;

  std::array<char, ULOC_FULLNAME_CAPACITY> name{};
  int32_t parsed = 0;
  const auto len =
      uloc_forLanguageTag(theTag.c_str(), name.data(), name.size() - 1, &parsed, &theStatus);
  if (U_FAILURE(theStatus))
    return bogus;
  if (parsed != static_cast<int32_t>(theTag.size()) || len >= static_cast<int32_t>(name.size()))
  {
    theStatus = U_ILLEGAL_ARGUMENT_ERROR;
    return bogus;
  }

  icu::Locale loc(name.data());
  if (loc.isBogus())
    theStatus = U_ILLEGAL_ARGUMENT_ERROR;
  return loc;
}

// As icu::Locale::toLanguageTag
inline std::string localeToLanguageTag(const icu::Locale& theLocale, UErrorCode& theStatus)
{
  if (U_FAILURE(theStatus))
    return {};
  if (theLocale.isBogus())
  {
    theStatus = U_ILLEGAL_ARGUMENT_ERROR;
    return {};
  }

  std::array<char, ULOC_FULLNAME_CAPACITY> tag{};
  const auto len =
      uloc_toLanguageTag(theLocale.getName(), tag.data(), tag.size() - 1, 0, &theStatus);
  if (U_FAILURE(theStatus))
    return {};
  return {tag.data(), static_cast<std::size_t>(len)};
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
