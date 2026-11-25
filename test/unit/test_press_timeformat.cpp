// ======================================================================
// Unit tests for the localised press time formatting.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressTimeFormatTest
#include <boost/test/unit_test.hpp>

#include "press/TimeFormat.h"

#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/TimeZoneFactory.h>
#include <json/json.h>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
Fmi::LocalDateTime helsinki(const char* iso)
{
  auto tz = Fmi::TimeZoneFactory::instance().time_zone_from_string("Europe/Helsinki");
  return Fmi::LocalDateTime(Fmi::DateTime::from_iso_string(iso), tz);
}
}  // namespace

BOOST_AUTO_TEST_CASE(time_format_fi)
{
  // 12:00 local = 10:00 UTC
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%A %-d.%-m.", "fi"), "sunnuntai 22.11.");
  BOOST_CHECK_EQUAL(formatTime(t, "%^a", "fi"), "SU");
  BOOST_CHECK_EQUAL(formatTime(t, "%-d. %#B %Y", "fi"), "22. marraskuuta 2026");
  BOOST_CHECK_EQUAL(formatTime(t, "%B %y %%", "fi"), "marraskuu 26 %");
  auto k = helsinki("20260615T100000");
  BOOST_CHECK_EQUAL(formatTime(k, "%^B", "fi"), "KESÄKUU");
}

BOOST_AUTO_TEST_CASE(time_format_sv)
{
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%a %-d.%-m.", "sv"), "sö 22.11.");
  BOOST_CHECK_EQUAL(formatTime(t, "%^A", "sv"), "SÖNDAG");
  BOOST_CHECK_EQUAL(formatTime(t, "%#B", "sv"), "november");
}

BOOST_AUTO_TEST_CASE(time_format_en)
{
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%A %a %B", "en"), "Sunday Sun November");
}

BOOST_AUTO_TEST_CASE(time_format_padding)
{
  auto t = helsinki("20260305T050400");  // 07:04 local (EET)
  BOOST_CHECK_EQUAL(formatTime(t, "%d.%m. %H:%M", "fi"), "05.03. 07:04");
  BOOST_CHECK_EQUAL(formatTime(t, "%-H", "fi"), "7");
}

BOOST_AUTO_TEST_CASE(time_format_bad_language)
{
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_THROW(formatTime(t, "%A", "xx"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(time_format_bad_tokens)
{
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_THROW(formatTime(t, "%Q", "fi"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "abc%", "fi"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "%^d", "fi"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(time_format_capitalised)
{
  auto t = helsinki("20261122T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%~a", "fi"), "Su");
  BOOST_CHECK_EQUAL(formatTime(t, "%~A", "fi"), "Sunnuntai");
  BOOST_CHECK_EQUAL(formatTime(t, "%~B", "fi"), "Marraskuu");
  BOOST_CHECK_EQUAL(formatTime(t, "%~#B", "fi"), "Marraskuuta");
  BOOST_CHECK_EQUAL(formatTime(t, "%#~B", "fi"), "Marraskuuta");
  BOOST_CHECK_EQUAL(formatTime(t, "%~A %-d.%-m.", "sv"), "Söndag 22.11.");
  BOOST_CHECK_EQUAL(formatTime(t, "%~a", "sv"), "Sö");
  BOOST_CHECK_EQUAL(formatTime(t, "%~A", "en"), "Sunday");
  // Finnish and Swedish first letters
  auto l = helsinki("20261121T100000");  // Saturday
  BOOST_CHECK_EQUAL(formatTime(l, "%~A", "sv"), "Lördag");
  BOOST_CHECK_EQUAL(formatTime(l, "%~a", "sv"), "Lö");
  auto m = helsinki("20261123T100000");  // Monday
  BOOST_CHECK_EQUAL(formatTime(m, "%~a", "sv"), "Må");
  // ^ wins over ~
  BOOST_CHECK_EQUAL(formatTime(t, "%^~A", "fi"), "SUNNUNTAI");
  BOOST_CHECK_THROW(formatTime(t, "%~d", "fi"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(capitalise_utf8_first_letter)
{
  BOOST_CHECK_EQUAL(capitaliseFirst("äiti"), "Äiti");
  BOOST_CHECK_EQUAL(capitaliseFirst("öljy"), "Öljy");
  BOOST_CHECK_EQUAL(capitaliseFirst("åbo"), "Åbo");
  BOOST_CHECK_EQUAL(capitaliseFirst("élan"), "Élan");
  BOOST_CHECK_EQUAL(capitaliseFirst("söndag"), "Söndag");
  BOOST_CHECK_EQUAL(capitaliseFirst(""), "");
}

BOOST_AUTO_TEST_CASE(time_format_month_abbreviations)
{
  // %b: short month names of the bar chart x labels
  const std::vector<std::string> fi{"tammi",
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
                                    "joulu"};
  const std::vector<std::string> sv{
      "jan", "feb", "mar", "apr", "maj", "jun", "jul", "aug", "sep", "okt", "nov", "dec"};
  const std::vector<std::string> en{
      "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  for (int m = 1; m <= 12; m++)
  {
    char iso[32];
    std::snprintf(iso, sizeof(iso), "2026%02d15T100000", m);
    const auto t = helsinki(iso);
    BOOST_CHECK_EQUAL(formatTime(t, "%b", "fi"), fi[m - 1]);
    BOOST_CHECK_EQUAL(formatTime(t, "%b", "sv"), sv[m - 1]);
    BOOST_CHECK_EQUAL(formatTime(t, "%b", "en"), en[m - 1]);
  }
  const auto t = helsinki("20260615T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%~b", "fi"), "Kesä");
  BOOST_CHECK_EQUAL(formatTime(t, "%^b", "fi"), "KESÄ");
  BOOST_CHECK_EQUAL(formatTime(t, "%~b %Y", "sv"), "Jun 2026");
  // The partitive flag applies to %B only
  BOOST_CHECK_EQUAL(formatTime(t, "%#b", "fi"), "kesä");
}

// ----------------------------------------------------------------------
// Languages other than fi, sv and en (ICU), tags, overrides, skeletons
// ----------------------------------------------------------------------

namespace
{
Fmi::LocalDateTime utc(const char* iso)
{
  auto tz = Fmi::TimeZoneFactory::instance().time_zone_from_string("UTC");
  return Fmi::LocalDateTime(Fmi::DateTime::from_iso_string(iso), tz);
}
}  // namespace

BOOST_AUTO_TEST_CASE(tables_unchanged)
{
  // fi, sv and en: every token and flag for all weekdays and months equals the compiled-in names
  const std::vector<std::string> fiw{
      "maanantai", "tiistai", "keskiviikko", "torstai", "perjantai", "lauantai", "sunnuntai"};
  const std::vector<std::string> fia{"ma", "ti", "ke", "to", "pe", "la", "su"};
  const std::vector<std::string> svw{
      "måndag", "tisdag", "onsdag", "torsdag", "fredag", "lördag", "söndag"};
  const std::vector<std::string> sva{"må", "ti", "on", "to", "fr", "lö", "sö"};
  const std::vector<std::string> enw{
      "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
  const std::vector<std::string> ena{"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
  for (int d = 0; d < 7; d++)  // 2026-11-23 is a Monday
  {
    char iso[32];
    std::snprintf(iso, sizeof(iso), "202611%02dT100000", 23 + d);
    const auto t = helsinki(iso);
    BOOST_CHECK_EQUAL(formatTime(t, "%A", "fi"), fiw[d]);
    BOOST_CHECK_EQUAL(formatTime(t, "%a", "fi"), fia[d]);
    BOOST_CHECK_EQUAL(formatTime(t, "%A", "sv"), svw[d]);
    BOOST_CHECK_EQUAL(formatTime(t, "%a", "sv"), sva[d]);
    BOOST_CHECK_EQUAL(formatTime(t, "%A", "en"), enw[d]);
    BOOST_CHECK_EQUAL(formatTime(t, "%a", "en"), ena[d]);
    BOOST_CHECK_EQUAL(formatTime(t, "%~a", "sv"), capitaliseFirst(sva[d]));
    BOOST_CHECK_EQUAL(formatTime(t, "%~A", "sv"), capitaliseFirst(svw[d]));
  }
  const std::vector<std::string> fim{"tammikuu",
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
                                     "joulukuu"};
  const std::vector<std::string> svm{"januari",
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
                                     "december"};
  for (int m = 1; m <= 12; m++)
  {
    char iso[32];
    std::snprintf(iso, sizeof(iso), "2026%02d15T100000", m);
    const auto t = helsinki(iso);
    BOOST_CHECK_EQUAL(formatTime(t, "%B", "fi"), fim[m - 1]);
    BOOST_CHECK_EQUAL(formatTime(t, "%#B", "fi"), fim[m - 1] + "ta");
    BOOST_CHECK_EQUAL(formatTime(t, "%B", "sv"), svm[m - 1]);
    BOOST_CHECK_EQUAL(formatTime(t, "%#B", "sv"), svm[m - 1]);
    BOOST_CHECK_EQUAL(formatTime(t, "%^B", "sv"), formatTime(t, "%^B", TimeLocale{"sv", nullptr}));
  }
  const auto t = helsinki("20260615T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%^B", "fi"), "KESÄKUU");
  BOOST_CHECK_EQUAL(formatTime(t, "%~b", "sv"), "Jun");
}

BOOST_AUTO_TEST_CASE(tag_uses_table)
{
  const auto t = helsinki("20261123T100000");  // Monday
  for (const char* tag : {"sv-FI", "SV", "sv-fi", "sv-SE"})
  {
    BOOST_CHECK(tagUsesTable(tag));
    BOOST_CHECK_EQUAL(formatTime(t, "%a %A %b %~a", tag), "må måndag nov Må");
  }
  for (const char* tag : {"en-GB", "EN", "en-US"})
  {
    BOOST_CHECK(tagUsesTable(tag));
    BOOST_CHECK_EQUAL(formatTime(t, "%a %A %b", tag), "Mon Monday Nov");
  }
  BOOST_CHECK(tagUsesTable("fi-FI"));
  BOOST_CHECK_EQUAL(formatTime(t, "%#B", "fi-FI"), "marraskuuta");
  BOOST_CHECK(!tagUsesTable("ru"));
  BOOST_CHECK(!tagUsesTable("no"));
}

BOOST_AUTO_TEST_CASE(tag_handling)
{
  BOOST_CHECK_EQUAL(canonicalTag("SV"), "sv");
  BOOST_CHECK_EQUAL(canonicalTag("pt-br"), "pt-BR");
  BOOST_CHECK_EQUAL(canonicalTag("th-u-ca-buddhist"), "th-u-ca-buddhist");
  BOOST_CHECK_THROW(canonicalTag("fi_FI"), Fmi::Exception);
  BOOST_CHECK_THROW(canonicalTag("not a tag"), Fmi::Exception);
  BOOST_CHECK_THROW(canonicalTag(""), Fmi::Exception);

  const std::vector<std::string> a{"sv-FI", "sv"};
  BOOST_CHECK(tagFallbacks("sv-FI") == a);
  const std::vector<std::string> b{"zh-Hant-TW", "zh-Hant", "zh"};
  BOOST_CHECK(tagFallbacks("zh-Hant-TW") == b);
  const std::vector<std::string> c{"th"};
  BOOST_CHECK(tagFallbacks("th-u-ca-buddhist") == c);
  const std::vector<std::string> d{"fi"};
  BOOST_CHECK(tagFallbacks("fi") == d);
}

BOOST_AUTO_TEST_CASE(unknown_language_throws)
{
  const auto t = helsinki("20261123T100000");
  BOOST_CHECK_THROW(formatTime(t, "%A", "xx"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "%A", "qaa"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "%A", "xx-u-ca-buddhist"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "%{d}", "xx"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "%A", "bad tag"), Fmi::Exception);
  BOOST_CHECK_THROW(checkLanguage("xx"), Fmi::Exception);
  BOOST_CHECK_THROW(checkLanguage("qaa"), Fmi::Exception);
  BOOST_CHECK_NO_THROW(checkLanguage("fi"));
  BOOST_CHECK_NO_THROW(checkLanguage("sv-FI"));
  BOOST_CHECK_NO_THROW(checkLanguage("ru"));
  BOOST_CHECK_NO_THROW(checkLanguage("th-u-ca-buddhist"));
  BOOST_CHECK_NO_THROW(checkLanguage("pt-BR"));
}

BOOST_AUTO_TEST_CASE(ru_names)
{
  const auto t = helsinki("20261123T100000");  // Monday 23 November
  BOOST_CHECK_EQUAL(formatTime(t, "%A", "ru"), "понедельник");
  BOOST_CHECK_EQUAL(formatTime(t, "%a", "ru"), "пн");
  BOOST_CHECK_EQUAL(formatTime(t, "%B", "ru"), "ноябрь");
  BOOST_CHECK_EQUAL(formatTime(t, "%#B", "ru"), "ноября");
  BOOST_CHECK_EQUAL(formatTime(t, "%b", "ru"), "нояб.");
  BOOST_CHECK_EQUAL(formatTime(t, "%~A", "ru"), "Понедельник");
  BOOST_CHECK_EQUAL(formatTime(t, "%^A", "ru"), "ПОНЕДЕЛЬНИК");
  BOOST_CHECK_EQUAL(formatTime(t, "%-d. %#B %Y", "ru"), "23. ноября 2026");
  // Sunday is the last weekday
  BOOST_CHECK_EQUAL(formatTime(helsinki("20261122T100000"), "%A", "ru"), "воскресенье");
}

BOOST_AUTO_TEST_CASE(other_language_samples)
{
  const auto t = helsinki("20261123T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%A", "de"), "Montag");
  BOOST_CHECK_EQUAL(formatTime(t, "%A", "pt-BR"), "segunda-feira");
  BOOST_CHECK_EQUAL(formatTime(t, "%B", "vi"), "Tháng 11");
  BOOST_CHECK_EQUAL(formatTime(t, "%A", "sw"), "Jumatatu");
  BOOST_CHECK_EQUAL(formatTime(t, "%A", "ja"), "月曜日");
  // No case in CJK: the flags change nothing
  BOOST_CHECK_EQUAL(formatTime(t, "%^A", "ja"), "月曜日");
  BOOST_CHECK_EQUAL(formatTime(t, "%~A", "ja"), "月曜日");
  BOOST_CHECK_EQUAL(formatTime(t, "%A", "ar"), "الاثنين");
}

BOOST_AUTO_TEST_CASE(turkish_upper)
{
  // Turkish upper case of i is the dotted capital I, ICU rules of the language
  const auto t = helsinki("20261123T100000");  // Monday: Pazartesi
  BOOST_CHECK_EQUAL(formatTime(t, "%A", "tr"), "Pazartesi");
  BOOST_CHECK_EQUAL(formatTime(t, "%^A", "tr"), "PAZARTESİ");
  const auto s = helsinki("20261121T100000");  // Saturday: Cumartesi
  BOOST_CHECK_EQUAL(formatTime(s, "%^A", "tr"), "CUMARTESİ");
  BOOST_CHECK_EQUAL(formatTime(s, "%^A", "en"), "SATURDAY");
}

BOOST_AUTO_TEST_CASE(overrides_apply)
{
  const auto t = helsinki("20261123T100000");
  Json::Value json;
  Json::Reader reader;
  BOOST_REQUIRE(reader.parse(
      R"({"ru": {"months_abbr": ["янв","фев","мар","апр","май","июн","июл","авг","сен","окт","ноя","дек"]},
          "fi": {"months_abbr": ["T","H","M","H","T","K","H","E","S","L","M","J"]},
          "sv": {"weekdays": ["a","b","c","d","e","f","g"]}})",
      json));
  const auto map = parseNameOverridesMap(json);
  BOOST_CHECK_EQUAL(formatTime(t, "%b", TimeLocale{"ru", &map}), "ноя");
  BOOST_CHECK_EQUAL(formatTime(t, "%B", TimeLocale{"ru", &map}), "ноябрь");  // not overridden
  BOOST_CHECK_EQUAL(formatTime(t, "%b", TimeLocale{"fi", &map}), "M");
  BOOST_CHECK_EQUAL(formatTime(t, "%B %b", TimeLocale{"fi", &map}), "marraskuu M");
  BOOST_CHECK_EQUAL(formatTime(t, "%A", TimeLocale{"sv-FI", &map}), "a");  // tag fallback
  BOOST_CHECK_EQUAL(formatTime(t, "%a", TimeLocale{"sv", &map}), "må");
  // No overrides for en
  BOOST_CHECK_EQUAL(formatTime(t, "%b", TimeLocale{"en", &map}), "Nov");
  // %{...} ignores the overrides
  BOOST_CHECK_EQUAL(formatTime(t, "%{MMMMd}", TimeLocale{"ru", &map}), "23 ноября");

  const auto h1 = hashNameOverrides(map);
  Json::Value json2 = json;
  json2["ru"]["months_abbr"][0] = "ЯНВ";
  BOOST_CHECK(h1 != hashNameOverrides(parseNameOverridesMap(json2)));
  BOOST_CHECK_EQUAL(h1, hashNameOverrides(parseNameOverridesMap(json)));
}

BOOST_AUTO_TEST_CASE(overrides_in_date)
{
  const auto t = helsinki("20261123T100000");
  Json::Value json;
  Json::Reader reader;
  BOOST_REQUIRE(reader.parse(R"({"ru": {"months_in_date": ["a","b","c","d","e","f","g","h","i","j","k","l"]}})", json));
  const auto map = parseNameOverridesMap(json);
  BOOST_CHECK_EQUAL(formatTime(t, "%#B", TimeLocale{"ru", &map}), "k");
  BOOST_CHECK_EQUAL(formatTime(t, "%B", TimeLocale{"ru", &map}), "ноябрь");
}

BOOST_AUTO_TEST_CASE(overrides_invalid)
{
  auto parse = [](const char* text)
  {
    Json::Value json;
    Json::Reader reader;
    BOOST_REQUIRE(reader.parse(text, json));
    return parseNameOverridesMap(json);
  };
  BOOST_CHECK_THROW(
      parse(R"({"ru": {"months": ["a","b","c","d","e","f","g","h","i","j","k"]}})"),
      Fmi::Exception);
  BOOST_CHECK_THROW(parse(R"({"ru": {"weekdays": ["a","b","c","d","e","f"]}})"), Fmi::Exception);
  BOOST_CHECK_THROW(parse(R"({"ru": {"weekdays": ["a","b","c","d","e","f",1]}})"), Fmi::Exception);
  BOOST_CHECK_THROW(parse(R"({"ru": {"weekday": []}})"), Fmi::Exception);
  BOOST_CHECK_THROW(parse(R"({"ru": []})"), Fmi::Exception);
  BOOST_CHECK_THROW(parse(R"([])"), Fmi::Exception);
  BOOST_CHECK_THROW(parse(R"({"not a tag": {}})"), Fmi::Exception);
  BOOST_CHECK_NO_THROW(parse(R"({"ru": {}})"));
}

BOOST_AUTO_TEST_CASE(skeleton_fi_sv_en_ru)
{
  const auto t = helsinki("20261123T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%{MMMMd}", "fi"), "23. marraskuuta");
  BOOST_CHECK_EQUAL(formatTime(t, "%{MMMMd}", "sv"), "23 november");
  BOOST_CHECK_EQUAL(formatTime(t, "%{MMMMd}", "en"), "November 23");
  BOOST_CHECK_EQUAL(formatTime(t, "%{MMMMd}", "ru"), "23 ноября");
  // Always ICU style, also in sv (our own tokens remain the house style)
  BOOST_CHECK_EQUAL(formatTime(t, "%{MMMd}", "sv"), "23 nov.");
  BOOST_CHECK_EQUAL(formatTime(t, "%{yMMMMEEEEd}", "ru"), "понедельник, 23 ноября 2026\u202fг.");
  BOOST_CHECK_EQUAL(formatTime(t, "%{Hm}", "fi"), "12.00");
  BOOST_CHECK_EQUAL(formatTime(t, "x%{d}y%{d}", "sv"), "x23y23");
  BOOST_CHECK_EQUAL(formatTime(t, "%A %{MMMMd}", "sv"), "måndag 23 november");
}

BOOST_AUTO_TEST_CASE(skeleton_flags)
{
  const auto t = helsinki("20261123T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%~{EEEE}", "fi"), "Maanantai");
  BOOST_CHECK_EQUAL(formatTime(t, "%^{EEEE}", "fi"), "MAANANTAI");
  BOOST_CHECK_EQUAL(formatTime(t, "%~{EEEE}", "ru"), "Понедельник");
  BOOST_CHECK_EQUAL(formatTime(t, "%^{EEEE}", "tr"), "PAZARTESİ");
}

BOOST_AUTO_TEST_CASE(skeleton_buddhist)
{
  const auto t = helsinki("20261123T100000");
  // The year in the Buddhist era (ICU prefixes the Thai era for the plain year skeleton)
  BOOST_CHECK_EQUAL(formatTime(t, "%{y}", "th-u-ca-buddhist"), "พ.ศ. 2569");
  BOOST_CHECK_EQUAL(formatTime(t, "%{y}", "en-u-ca-buddhist"), "2569 BE");
  BOOST_CHECK_EQUAL(formatTime(t, "%{y}", "en"), "2026");
  // Plain %Y stays Gregorian
  BOOST_CHECK_EQUAL(formatTime(t, "%Y", "th-u-ca-buddhist"), "2026");
}

BOOST_AUTO_TEST_CASE(skeleton_arab_digits)
{
  const auto t = helsinki("20261123T100000");
  BOOST_CHECK_EQUAL(formatTime(t, "%{d}", "ar-u-nu-arab"), "٢٣");
  BOOST_CHECK_EQUAL(formatTime(t, "%d", "ar-u-nu-arab"), "23");
}

BOOST_AUTO_TEST_CASE(skeleton_local_time)
{
  // 2026-11-23 23:30 UTC is 24 November 01:30 in Helsinki: the local fields are formatted
  const auto t = helsinki("20261123T233000");
  BOOST_CHECK_EQUAL(formatTime(t, "%{d}", "en"), "24");
  BOOST_CHECK_EQUAL(formatTime(t, "%d", "en"), "24");
  BOOST_CHECK_EQUAL(formatTime(t, "%{Hm}", "en"), "01:30");
  BOOST_CHECK_EQUAL(formatTime(utc("20261123T233000"), "%{d}", "en"), "23");
}

BOOST_AUTO_TEST_CASE(skeleton_invalid)
{
  const auto t = helsinki("20261123T100000");
  BOOST_CHECK_THROW(formatTime(t, "%{MMMMd", "en"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "%{}", "en"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "%{MMMM d}", "en"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "%{MM1}", "fi"), Fmi::Exception);
  BOOST_CHECK_THROW(formatTime(t, "%{'x'}", "en"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(icu_cache_threads)
{
  // The first use of a new language from several threads at once
  const auto t = helsinki("20261123T100000");
  std::vector<std::thread> threads;
  std::vector<std::string> results(8);
  for (int i = 0; i < 8; i++)
    threads.emplace_back(
        [&, i]
        {
          std::string s;
          for (int k = 0; k < 20; k++)
            s = formatTime(t, "%A %#B %{MMMMd}", "ru");
          results[i] = s;
        });
  for (auto& th : threads)
    th.join();
  for (const auto& r : results)
    BOOST_CHECK_EQUAL(r, "понедельник ноября 23 ноября");
}

BOOST_AUTO_TEST_CASE(tags_variants_and_extensions)
{
  BOOST_CHECK_EQUAL(canonicalTag("ca-ES-valencia"), "ca-ES-valencia");
  const std::vector<std::string> v{"ca-ES-valencia", "ca-ES", "ca"};
  BOOST_CHECK(tagFallbacks("ca-ES-valencia") == v);
  BOOST_CHECK_THROW(canonicalTag("ru-x-private"), Fmi::Exception);
  BOOST_CHECK_THROW(canonicalTag("ru-t-fi"), Fmi::Exception);
  BOOST_CHECK_THROW(canonicalTag("ru-u-co-phonebk"), Fmi::Exception);
  BOOST_CHECK_NO_THROW(canonicalTag("ar-u-ca-islamic-nu-arab"));
  const auto t = helsinki("20261123T100000");
  BOOST_CHECK_THROW(formatTime(t, "%A", "ru-x-a1"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(skeleton_zone_letters_rejected)
{
  const auto t = helsinki("20261123T100000");
  for (const char* sk : {"%{Hmz}", "%{HmZ}", "%{Hmv}", "%{HmV}", "%{HmO}", "%{HmX}", "%{Hmx}"})
    BOOST_CHECK_THROW(formatTime(t, sk, "en"), Fmi::Exception);
  BOOST_CHECK_THROW(checkTimeFormat("%{Hmz}"), Fmi::Exception);
}

BOOST_AUTO_TEST_CASE(capitalise_is_title_case)
{
  const auto t = helsinki("20261124T100000");  // Tuesday
  // Greek: the accent of the first letter stays (upper case would drop it)
  BOOST_CHECK_EQUAL(formatTime(t, "%~A", "el"), "Τρίτη");
}

// The flag 2: a token shows the second time of a timetext
BOOST_AUTO_TEST_CASE(second_time_flag)
{
  const auto a = helsinki("20261116T100000");
  const std::optional<Fmi::LocalDateTime> b = helsinki("20261221T100000");
  BOOST_CHECK_EQUAL(formatTime(a, "%-d.%-m.–%2-d.%2-m.", "fi", b), "16.11.–21.12.");
  // another year, names, ICU skeleton, 4 digit year, two digit hour
  const std::optional<Fmi::LocalDateTime> c = helsinki("20270105T060000");
  BOOST_CHECK_EQUAL(formatTime(a, "%-d.%-m.%Y–%2-d.%2-m.%2Y", "fi", c), "16.11.2026–5.1.2027");
  BOOST_CHECK_EQUAL(formatTime(a, "%~a–%2~a klo %2-H", "fi", c), "Ma–Ti klo 8");
  BOOST_CHECK_EQUAL(formatTime(a, "%{MMMMd}–%2{MMMMd}", "en", c), "November 16–January 5");
  // flags in any order, %% stays a percent sign
  BOOST_CHECK_EQUAL(formatTime(a, "%-d%%%2-d%-2d", "fi", c), "16%55");
  // without a second time the flag is an error, in the format check as well
  BOOST_CHECK_THROW(formatTime(a, "%2d", "fi"), Fmi::Exception);
  BOOST_CHECK_THROW(checkTimeFormat("%2d"), Fmi::Exception);
  BOOST_CHECK_NO_THROW(checkTimeFormat("%2d", true));
  BOOST_CHECK_THROW(checkTimeFormat("%2Q", true), Fmi::Exception);
  // a first time only format is as before with a second time given
  BOOST_CHECK_EQUAL(formatTime(a, "%-d.%-m.", "fi", c), "16.11.");
}
