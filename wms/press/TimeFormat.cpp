#include "TimeFormat.h"
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/TimeZoneFactory.h>
#include <unicode/brkiter.h>
#include <unicode/dtfmtsym.h>
#include <unicode/dtptngen.h>
#include <unicode/locid.h>
#include <unicode/smpdtfmt.h>
#include <unicode/timezone.h>
#include <unicode/unistr.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <memory>
#include <mutex>
#include <set>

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
struct Names
{
  std::array<const char*, 7> weekdays;  // Monday first
  std::array<const char*, 7> abbrevs;
  std::array<const char*, 12> months;
  std::array<const char*, 12> month_abbrevs;
  const char* partitiveSuffix;
};

// The compiled-in house-style tables of fi, sv and en; nullptr for other languages
const Names* tableNames(const std::string& lang)
{
  static const Names fi{
      {"maanantai", "tiistai", "keskiviikko", "torstai", "perjantai", "lauantai", "sunnuntai"},
      {"ma", "ti", "ke", "to", "pe", "la", "su"},
      {"tammikuu",
       "helmikuu",
       "maaliskuu",
       "huhtikuu",
       "toukokuu",
       "kesäkuu",
       "heinäkuu",
       "elokuu",
       "syyskuu",
       "lokakuu",
       "marraskuu",
       "joulukuu"},
      {"tammi",
       "helmi",
       "maalis",
       "huhti",
       "touko",
       "kesä",
       "heinä",
       "elo",
       "syys",
       "loka",
       "marras",
       "joulu"},
      "ta"};
  static const Names sv{
      {"måndag", "tisdag", "onsdag", "torsdag", "fredag", "lördag", "söndag"},
      {"må", "ti", "on", "to", "fr", "lö", "sö"},
      {"januari",
       "februari",
       "mars",
       "april",
       "maj",
       "juni",
       "juli",
       "augusti",
       "september",
       "oktober",
       "november",
       "december"},
      {"jan", "feb", "mar", "apr", "maj", "jun", "jul", "aug", "sep", "okt", "nov", "dec"},
      ""};
  static const Names en{
      {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"},
      {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"},
      {"January",
       "February",
       "March",
       "April",
       "May",
       "June",
       "July",
       "August",
       "September",
       "October",
       "November",
       "December"},
      {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"},
      ""};
  if (lang == "fi")
    return &fi;
  if (lang == "sv")
    return &sv;
  if (lang == "en")
    return &en;
  return nullptr;
}

std::string upper(const std::string& s)
{
  std::string out;
  for (std::size_t i = 0; i < s.size(); ++i)
  {
    const auto c = static_cast<unsigned char>(s[i]);
    if (c >= 'a' && c <= 'z')
      out += static_cast<char>(c - 'a' + 'A');
    else if (c == 0xC3 && i + 1 < s.size())
    {
      const auto d = static_cast<unsigned char>(s[i + 1]);
      out += static_cast<char>(c);
      // ä=A4 ö=B6 å=A5 é=A9 -> Ä=84 Ö=96 Å=85 É=89
      if (d == 0xA4 || d == 0xB6 || d == 0xA5 || d == 0xA9)
        out += static_cast<char>(d - 0x20);
      else
        out += static_cast<char>(d);
      ++i;
    }
    else
      out += static_cast<char>(c);
  }
  return out;
}

}  // namespace

// Upper case first letter (ASCII or one of ä ö å é), rest unchanged
std::string capitaliseFirst(const std::string& s)
{
  if (s.empty())
    return s;
  const std::size_t n = (static_cast<unsigned char>(s[0]) == 0xC3 && s.size() > 1) ? 2 : 1;
  return upper(s.substr(0, n)) + s.substr(n);
}

namespace
{
std::string num(int value, int width)
{
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%0*d", width, value);
  return buf;
}

// ----------------------------------------------------------------------
// ICU helpers
// ----------------------------------------------------------------------

std::string toUtf8(const icu::UnicodeString& s)
{
  std::string out;
  s.toUTF8String(out);
  return out;
}

// Locale of a tag; throws on a syntax error or an empty language
icu::Locale parseTag(const std::string& theTag)
{
  UErrorCode status = U_ZERO_ERROR;
  const auto loc = icu::Locale::forLanguageTag(theTag, status);
  if (U_FAILURE(status) || std::string(loc.getLanguage()).empty())
    throw Fmi::Exception(BCP, "Invalid language tag '" + theTag + "'");

  // Only the Unicode extension is accepted (no private use, no other extensions), and in it only
  // the calendar (ca) and numbering system (nu) keywords: nothing else is used
  UErrorCode s2 = U_ZERO_ERROR;
  std::string canonical;
  {
    icu::StringByteSink<std::string> sink(&canonical);
    loc.toLanguageTag(sink, s2);
  }
  if (U_FAILURE(s2))
    throw Fmi::Exception(BCP, "Invalid language tag '" + theTag + "'");
  std::size_t pos = 0;
  while (pos <= canonical.size())
  {
    auto end = canonical.find('-', pos);
    if (end == std::string::npos)
      end = canonical.size();
    if (end - pos == 1 && canonical[pos] != 'u' && pos > 0)
      throw Fmi::Exception(BCP, "Only the -u- extension is allowed in language tag '" + theTag + "'");
    pos = end + 1;
  }
  UErrorCode s3 = U_ZERO_ERROR;
  std::unique_ptr<icu::StringEnumeration> keywords(loc.createKeywords(s3));
  if (U_SUCCESS(s3) && keywords)
  {
    const char* key = nullptr;
    while ((key = keywords->next(nullptr, s3)) != nullptr && U_SUCCESS(s3))
    {
      const std::string name = key;
      if (name != "calendar" && name != "numbers")
        throw Fmi::Exception(BCP,
                             "Only the ca and nu keywords are allowed in language tag '" + theTag +
                                 "'");
    }
  }
  return loc;
}

std::string toTag(const icu::Locale& theLocale)
{
  UErrorCode status = U_ZERO_ERROR;
  std::string out;
  icu::StringByteSink<std::string> sink(&out);
  theLocale.toLanguageTag(sink, status);
  if (U_FAILURE(status))
    throw Fmi::Exception(BCP, "Invalid language tag");
  return out;
}

// Languages ICU has date data for (the language subtags of the available locales)
bool icuHasLanguage(const std::string& theLanguage)
{
  static const std::set<std::string> languages = []
  {
    std::set<std::string> ret;
    int32_t count = 0;
    const icu::Locale* locales = icu::Locale::getAvailableLocales(count);
    for (int32_t i = 0; i < count; i++)
      ret.insert(locales[i].getLanguage());
    return ret;
  }();
  return languages.count(theLanguage) > 0;
}

// The tag without its extensions and private use part: language-script-region(-variants)
std::string baseTag(const icu::Locale& theLocale)
{
  std::string out = theLocale.getLanguage();
  const std::string script = theLocale.getScript();
  const std::string country = theLocale.getCountry();
  if (!script.empty())
    out += "-" + script;
  if (!country.empty())
    out += "-" + country;
  std::string variant = theLocale.getVariant();
  for (auto& c : variant)
    c = (c == '_') ? '-' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  if (!variant.empty())
    out += "-" + variant;
  return out;
}

// ICU data of one language tag, created once and shared; the pattern generator is not thread
// safe, so its use and the pattern cache are guarded by the mutex of the entry
struct IcuLanguage
{
  icu::Locale locale;       // with extensions: calendar and digits for %{...}
  icu::Locale name_locale;  // without extensions: names and case rules
  std::vector<std::string> weekdays;
  std::vector<std::string> abbrevs;
  std::vector<std::string> months;
  std::vector<std::string> month_abbrevs;
  std::vector<std::string> months_in_date;

  std::mutex mutex;  // guards the rest
  std::unique_ptr<icu::DateTimePatternGenerator> generator;
  // skeleton -> formatter in zone GMT (at most max_formatters kept, more are built per call)
  std::map<std::string, std::unique_ptr<icu::SimpleDateFormat>> formatters;
  std::unique_ptr<icu::BreakIterator> graphemes;
};

constexpr std::size_t max_formatters = 64;
constexpr std::size_t max_languages = 256;

std::vector<std::string> collect(
    const icu::UnicodeString* strings, int32_t count, int32_t first, int32_t n)
{
  if (count < first + n)
    throw Fmi::Exception(BCP, "ICU has too few date symbols for the language");
  std::vector<std::string> out;
  for (int32_t i = first; i < first + n; i++)
    out.push_back(toUtf8(strings[i]));
  return out;
}

std::shared_ptr<IcuLanguage> makeIcuLanguage(const std::string& theTag)
{
  auto data = std::make_shared<IcuLanguage>();
  data->locale = parseTag(theTag);
  const std::string lang = data->locale.getLanguage();
  if (!icuHasLanguage(lang))
    throw Fmi::Exception(BCP, "No locale data for language '" + theTag + "'");

  UErrorCode status = U_ZERO_ERROR;
  data->name_locale = icu::Locale::forLanguageTag(baseTag(data->locale), status);
  if (U_FAILURE(status))
    throw Fmi::Exception(BCP, "Invalid language tag '" + theTag + "'");

  status = U_ZERO_ERROR;
  const icu::DateFormatSymbols symbols(data->name_locale, status);
  if (U_FAILURE(status))
    throw Fmi::Exception(BCP, "No date symbols for language '" + theTag + "'");

  int32_t n = 0;
  // ICU weekdays are 1-based, Sunday first: Monday first = 2..7, then 1
  auto weekdays = [&](icu::DateFormatSymbols::DtWidthType width)
  {
    const auto* w = symbols.getWeekdays(n, icu::DateFormatSymbols::STANDALONE, width);
    auto out = collect(w, n, 2, 6);
    out.push_back(toUtf8(w[1]));
    return out;
  };
  auto months = [&](icu::DateFormatSymbols::DtContextType ctx, icu::DateFormatSymbols::DtWidthType width)
  {
    const auto* m = symbols.getMonths(n, ctx, width);
    return collect(m, n, 0, 12);
  };
  data->weekdays = weekdays(icu::DateFormatSymbols::WIDE);
  data->abbrevs = weekdays(icu::DateFormatSymbols::ABBREVIATED);
  data->months = months(icu::DateFormatSymbols::STANDALONE, icu::DateFormatSymbols::WIDE);
  data->month_abbrevs =
      months(icu::DateFormatSymbols::STANDALONE, icu::DateFormatSymbols::ABBREVIATED);
  data->months_in_date = months(icu::DateFormatSymbols::FORMAT, icu::DateFormatSymbols::WIDE);
  return data;
}

// Cache by the canonical tag; thread safe. The objects are built outside the global lock. At the
// size limit new languages are built per call and not kept (nothing is evicted).
std::shared_ptr<IcuLanguage> icuLanguage(const std::string& theTag)
{
  static std::mutex mutex;
  static std::map<std::string, std::shared_ptr<IcuLanguage>> cache;

  const auto key = toTag(parseTag(theTag));
  {
    std::lock_guard<std::mutex> lock(mutex);
    auto it = cache.find(key);
    if (it != cache.end())
      return it->second;
  }
  auto data = makeIcuLanguage(key);
  std::lock_guard<std::mutex> lock(mutex);
  auto it = cache.find(key);
  if (it != cache.end())
    return it->second;
  if (cache.size() < max_languages)
    cache.emplace(key, data);
  return data;
}

// Upper case with the rules of the locale
std::string icuUpper(const std::string& s, const icu::Locale& theLocale)
{
  auto u = icu::UnicodeString::fromUTF8(s);
  u.toUpper(theLocale);
  return toUtf8(u);
}

// Title case of the first grapheme, the rest unchanged
std::string icuCapitalise(const std::string& s, IcuLanguage& theLanguage)
{
  if (s.empty())
    return s;
  auto u = icu::UnicodeString::fromUTF8(s);
  int32_t end = 0;
  {
    std::lock_guard<std::mutex> lock(theLanguage.mutex);
    UErrorCode status = U_ZERO_ERROR;
    if (!theLanguage.graphemes)
      theLanguage.graphemes.reset(
          icu::BreakIterator::createCharacterInstance(theLanguage.name_locale, status));
    if (U_FAILURE(status) || !theLanguage.graphemes)
      throw Fmi::Exception(BCP, "ICU break iterator failed");
    theLanguage.graphemes->setText(u);
    end = theLanguage.graphemes->next();
  }
  if (end == icu::BreakIterator::DONE)
    return s;
  icu::UnicodeString first(u, 0, end);
  icu::UnicodeString rest(u, end);
  first.toTitle(nullptr,
                theLanguage.name_locale,
                U_TITLECASE_NO_LOWERCASE | U_TITLECASE_NO_BREAK_ADJUSTMENT);
  first.append(rest);
  return toUtf8(first);
}

// Days since 1970-01-01 of a Gregorian date (Howard Hinnant's algorithm)
long long daysFromCivil(long long y, unsigned m, unsigned d)
{
  y -= m <= 2;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const auto yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<long long>(doe) - 719468;
}

// ICU date pattern letters accepted in a skeleton
bool validSkeleton(const std::string& s)
{
  static const std::string letters = "GyYuUrQqMLlwWdDFgEecabBhHKkjJCmsS";
  if (s.empty())
    return false;
  for (const char c : s)
    if (letters.find(c) == std::string::npos)
      return false;
  return true;
}

// The ICU skeleton formatted for the local wall clock fields
std::string formatSkeleton(const std::string& theSkeleton,
                           IcuLanguage& theLanguage,
                           int year,
                           int month,
                           int day,
                           int hour,
                           int minute,
                           int second)
{
  // The local wall clock fields as if they were UTC, formatted in zone GMT
  const long long days = daysFromCivil(year, static_cast<unsigned>(month), static_cast<unsigned>(day));
  const double ms = static_cast<double>(days * 86400LL + hour * 3600LL + minute * 60LL + second) * 1000.0;

  std::lock_guard<std::mutex> lock(theLanguage.mutex);
  UErrorCode status = U_ZERO_ERROR;
  icu::SimpleDateFormat* fmt = nullptr;
  std::unique_ptr<icu::SimpleDateFormat> temporary;
  auto it = theLanguage.formatters.find(theSkeleton);
  if (it != theLanguage.formatters.end())
    fmt = it->second.get();
  else
  {
    if (!theLanguage.generator)
    {
      theLanguage.generator.reset(
          icu::DateTimePatternGenerator::createInstance(theLanguage.locale, status));
      if (U_FAILURE(status))
        throw Fmi::Exception(BCP, "ICU pattern generator failed");
    }
    const auto pattern = theLanguage.generator->getBestPattern(
        icu::UnicodeString::fromUTF8(theSkeleton), status);
    if (U_FAILURE(status))
      throw Fmi::Exception(BCP, "No ICU date pattern for skeleton '" + theSkeleton + "'");
    auto made = std::make_unique<icu::SimpleDateFormat>(pattern, theLanguage.locale, status);
    if (U_FAILURE(status))
      throw Fmi::Exception(BCP, "ICU date format failed for skeleton '" + theSkeleton + "'");
    made->setTimeZone(*icu::TimeZone::getGMT());
    fmt = made.get();
    if (theLanguage.formatters.size() < max_formatters)
      theLanguage.formatters.emplace(theSkeleton, std::move(made));
    else
      temporary = std::move(made);
  }
  icu::UnicodeString out;
  fmt->format(ms, out);
  return toUtf8(out);
}

// Overrides: the first tag of the fallback chain that has the list
const std::vector<std::string>* findOverride(
    const NameOverridesMap* theMap,
    const std::vector<std::string>& theTags,
    const std::optional<std::vector<std::string>> NameOverrides::*theMember)
{
  if (theMap == nullptr)
    return nullptr;
  for (const auto& tag : theTags)
  {
    auto it = theMap->find(tag);
    if (it != theMap->end() && (it->second.*theMember))
      return &*(it->second.*theMember);
  }
  return nullptr;
}

std::vector<std::string> parseList(const Json::Value& theJson,
                                   const std::string& theKey,
                                   unsigned theCount)
{
  const auto& json = theJson[theKey];
  if (!json.isArray() || json.size() != theCount)
    throw Fmi::Exception(BCP,
                         "press.names '" + theKey + "' must be an array of " +
                             std::to_string(theCount) + " strings");
  std::vector<std::string> out;
  for (const auto& item : json)
  {
    if (!item.isString())
      throw Fmi::Exception(BCP, "press.names '" + theKey + "' must contain only strings");
    out.push_back(item.asString());
  }
  return out;
}

}  // namespace

// ----------------------------------------------------------------------
// Tags and overrides
// ----------------------------------------------------------------------

std::string canonicalTag(const std::string& theTag)
{
  try
  {
    return toTag(parseTag(theTag));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Language tag check failed").addParameter("language", theTag);
  }
}

std::vector<std::string> tagFallbacks(const std::string& theTag)
{
  try
  {
    // The plain lower case language codes (fi, sv, en, ...) are their own only candidate
    if (theTag.size() >= 2 && theTag.size() <= 3 &&
        theTag.find_first_not_of("abcdefghijklmnopqrstuvwxyz") == std::string::npos)
      return {theTag};
    std::string tag = baseTag(parseTag(theTag));
    std::vector<std::string> out;
    while (true)
    {
      out.push_back(tag);
      const auto pos = tag.rfind('-');
      if (pos == std::string::npos)
        break;
      tag.resize(pos);
    }
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Language tag check failed").addParameter("language", theTag);
  }
}

std::vector<std::string> languageCandidates(const std::string& theTag,
                                            const std::string& theDefaultTag)
{
  std::vector<std::string> out;
  auto add = [&](const std::string& tag)
  {
    if (std::find(out.begin(), out.end(), tag) == out.end())
      out.push_back(tag);
  };
  for (const auto* tag : {&theTag, &theDefaultTag})
  {
    add(*tag);
    try
    {
      for (const auto& t : tagFallbacks(*tag))
        add(t);
    }
    catch (...)
    {
    }
  }
  return out;
}

std::string languageSubtag(const std::string& theTag)
{
  try
  {
    return parseTag(theTag).getLanguage();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Language tag check failed").addParameter("language", theTag);
  }
}

bool tagUsesTable(const std::string& theTag)
{
  const auto lang = languageSubtag(theTag);
  return lang == "fi" || lang == "sv" || lang == "en";
}

void checkTimeFormat(const std::string& theFormat, bool theHasSecondTime)
{
  try
  {
    const Fmi::LocalDateTime t(Fmi::DateTime::from_iso_string("20260615T100000"),
                               Fmi::TimeZoneFactory::instance().time_zone_from_string("UTC"));
    formatTime(t, theFormat, "en", theHasSecondTime ? std::optional<Fmi::LocalDateTime>(t) : std::nullopt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Invalid time format").addParameter("format", theFormat);
  }
}

void checkLanguage(const std::string& theTag)
{
  try
  {
    if (theTag == "fi" || theTag == "sv" || theTag == "en")
      return;
    const auto loc = parseTag(theTag);
    const std::string lang = loc.getLanguage();
    if (lang == "fi" || lang == "sv" || lang == "en")
      return;
    if (!icuHasLanguage(lang))
      throw Fmi::Exception(BCP, "No locale data for language '" + theTag + "'");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Unsupported language").addParameter("language", theTag);
  }
}

NameOverrides parseNameOverrides(const Json::Value& theJson)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "press.names entries must be objects");
    for (const auto& key : theJson.getMemberNames())
      if (key != "weekdays" && key != "weekdays_abbr" && key != "months" &&
          key != "months_abbr" && key != "months_in_date")
        throw Fmi::Exception(BCP, "Unknown press.names key '" + key + "'");

    NameOverrides out;
    if (theJson.isMember("weekdays"))
      out.weekdays = parseList(theJson, "weekdays", 7);
    if (theJson.isMember("weekdays_abbr"))
      out.weekdays_abbr = parseList(theJson, "weekdays_abbr", 7);
    if (theJson.isMember("months"))
      out.months = parseList(theJson, "months", 12);
    if (theJson.isMember("months_abbr"))
      out.months_abbr = parseList(theJson, "months_abbr", 12);
    if (theJson.isMember("months_in_date"))
      out.months_in_date = parseList(theJson, "months_in_date", 12);
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Parsing press.names failed");
  }
}

NameOverridesMap parseNameOverridesMap(const Json::Value& theJson)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "press.names must be an object keyed by language tag");
    NameOverridesMap out;
    for (const auto& tag : theJson.getMemberNames())
    {
      const auto key = baseTag(parseTag(tag));
      if (out.count(key))
        throw Fmi::Exception(BCP, "press.names has the language '" + key + "' twice");
      out.emplace(key, parseNameOverrides(theJson[tag]));
    }
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Parsing press.names failed");
  }
}

std::size_t hashNameOverrides(const NameOverridesMap& theMap)
{
  auto hash = Fmi::hash_value(theMap.size());
  auto add = [&](const char* name, const std::optional<std::vector<std::string>>& list)
  {
    Fmi::hash_combine(hash, Fmi::hash_value(std::string(name)));
    Fmi::hash_combine(hash, Fmi::hash_value(list.has_value()));
    if (list)
      for (const auto& item : *list)
        Fmi::hash_combine(hash, Fmi::hash_value(item));
  };
  for (const auto& tag_names : theMap)
  {
    Fmi::hash_combine(hash, Fmi::hash_value(tag_names.first));
    add("weekdays", tag_names.second.weekdays);
    add("weekdays_abbr", tag_names.second.weekdays_abbr);
    add("months", tag_names.second.months);
    add("months_abbr", tag_names.second.months_abbr);
    add("months_in_date", tag_names.second.months_in_date);
  }
  return hash;
}

// ----------------------------------------------------------------------
// Formatting
// ----------------------------------------------------------------------

std::string formatTime(const Fmi::LocalDateTime& theTime,
                       const std::string& theFormat,
                       const TimeLocale& theLocale,
                       const std::optional<Fmi::LocalDateTime>& theSecond)
{
  try
  {
    // Exactly fi, sv and en: the tables without touching ICU at all
    const std::string& lang = theLocale.tag;
    const Names* table = tableNames(lang);
    std::shared_ptr<IcuLanguage> icu;
    std::vector<std::string> fallbacks;
    if (table == nullptr)
    {
      const auto subtag = languageSubtag(lang);
      table = tableNames(subtag);  // sv-FI, SV, en-GB: the same tables
      if (table == nullptr)
        icu = icuLanguage(lang);
    }
    if (theLocale.overrides != nullptr)
      fallbacks = tagFallbacks(lang);

    const auto* ov_weekdays = findOverride(theLocale.overrides, fallbacks, &NameOverrides::weekdays);
    const auto* ov_abbrevs =
        findOverride(theLocale.overrides, fallbacks, &NameOverrides::weekdays_abbr);
    const auto* ov_months = findOverride(theLocale.overrides, fallbacks, &NameOverrides::months);
    const auto* ov_month_abbrevs =
        findOverride(theLocale.overrides, fallbacks, &NameOverrides::months_abbr);
    const auto* ov_in_date =
        findOverride(theLocale.overrides, fallbacks, &NameOverrides::months_in_date);

    // The date and time fields of a time
    struct Fields
    {
      int year;
      int month;
      int day;
      int hour;
      int minute;
      int second;
      int wday;  // Monday = 0
    };
    auto fields = [](const Fmi::LocalDateTime& theLocal)
    {
      const auto t = theLocal.local_time();
      const auto date = t.date();
      Fields f;
      f.year = date.year();
      f.month = date.month();
      f.day = date.day();
      f.hour = static_cast<int>(t.time_of_day().hours());
      f.minute = static_cast<int>(t.time_of_day().minutes());
      f.second = static_cast<int>(t.time_of_day().seconds());
      f.wday = (static_cast<int>(date.day_of_week().c_encoding()) + 6) % 7;
      return f;
    };
    const Fields first_fields = fields(theTime);
    std::optional<Fields> second_fields;
    if (theSecond)
      second_fields = fields(*theSecond);

    auto upperCase = [&](const std::string& s)
    { return icu ? icuUpper(s, icu->name_locale) : upper(s); };
    auto capitalise = [&](const std::string& s)
    { return icu ? icuCapitalise(s, *icu) : capitaliseFirst(s); };

    std::string out;
    for (std::size_t i = 0; i < theFormat.size(); ++i)
    {
      const char c = theFormat[i];
      if (c != '%')
      {
        out += c;
        continue;
      }
      bool up = false;
      bool capital = false;
      bool unpadded = false;
      bool partitive = false;
      bool second_time = false;
      ++i;
      for (; i < theFormat.size(); ++i)
      {
        if (theFormat[i] == '2')
          second_time = true;
        else if (theFormat[i] == '^')
          up = true;
        else if (theFormat[i] == '~')
          capital = true;
        else if (theFormat[i] == '-')
          unpadded = true;
        else if (theFormat[i] == '#')
          partitive = true;
        else
          break;
      }
      if (i >= theFormat.size())
        throw Fmi::Exception(BCP, "Time format '" + theFormat + "' ends with a lone '%'");

      const char tok = theFormat[i];
      std::string piece;
      bool isName = false;

      // The time the token shows: the first, or with the flag 2 the second
      if (second_time && !second_fields)
        throw Fmi::Exception(BCP, "Time format '" + theFormat +
                                      "' uses the flag '2' of the second time, but there is none");
      const Fields& f = second_time ? *second_fields : first_fields;
      const int year = f.year;
      const int month = f.month;
      const int day = f.day;
      const int hour = f.hour;
      const int minute = f.minute;
      const int second = f.second;
      const int wday = f.wday;
      switch (tok)
      {
        case 'A':
          piece = ov_weekdays ? (*ov_weekdays)[wday]
                              : (table ? std::string(table->weekdays[wday]) : icu->weekdays[wday]);
          isName = true;
          break;
        case 'a':
          piece = ov_abbrevs ? (*ov_abbrevs)[wday]
                             : (table ? std::string(table->abbrevs[wday]) : icu->abbrevs[wday]);
          isName = true;
          break;
        case 'B':
          if (partitive && ov_in_date)
            piece = (*ov_in_date)[month - 1];
          else
          {
            piece = ov_months ? (*ov_months)[month - 1]
                              : (table ? std::string(table->months[month - 1])
                                       : icu->months[month - 1]);
            if (partitive)
            {
              if (table)
                piece += table->partitiveSuffix;
              else if (!ov_months)
                piece = icu->months_in_date[month - 1];
            }
          }
          isName = true;
          break;
        case 'b':
          piece = ov_month_abbrevs ? (*ov_month_abbrevs)[month - 1]
                                   : (table ? std::string(table->month_abbrevs[month - 1])
                                            : icu->month_abbrevs[month - 1]);
          isName = true;
          break;
        case 'd':
          piece = num(day, unpadded ? 1 : 2);
          break;
        case 'm':
          piece = num(month, unpadded ? 1 : 2);
          break;
        case 'H':
          piece = num(hour, unpadded ? 1 : 2);
          break;
        case 'M':
          piece = num(minute, 2);
          break;
        case 'Y':
          piece = num(year, 4);
          break;
        case 'y':
          piece = num(year % 100, 2);
          break;
        case '%':
          piece = "%";
          break;
        case '{':
        {
          const auto end = theFormat.find('}', i);
          if (end == std::string::npos)
            throw Fmi::Exception(BCP, "Time format '" + theFormat + "' has an unterminated '%{'");
          const auto skeleton = theFormat.substr(i + 1, end - i - 1);
          if (!validSkeleton(skeleton))
            throw Fmi::Exception(BCP, "Invalid ICU date skeleton '" + skeleton + "' in '%{...}'");
          // Any language: the pattern generator of the tag (fi, sv and en included)
          std::shared_ptr<IcuLanguage> data = icu;
          if (!data)
            data = icuLanguage(lang);
          piece = formatSkeleton(skeleton, *data, year, month, day, hour, minute, second);
          i = end;
          isName = true;  // the case flags apply to the whole output
          break;
        }
        default:
          throw Fmi::Exception(BCP, std::string("Unknown time format token '%") + tok + "'");
      }
      if (up && !isName)
        throw Fmi::Exception(BCP, std::string("Flag '^' not allowed for token '%") + tok + "'");
      if (capital && !isName)
        throw Fmi::Exception(BCP, std::string("Flag '~' not allowed for token '%") + tok + "'");
      if (up)
        out += upperCase(piece);
      else if (capital)
        out += capitalise(piece);
      else
        out += piece;
    }
    return out;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Time formatting failed");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
