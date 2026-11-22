#include "TimeFormat.h"
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <array>
#include <cstdio>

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

const Names& names(const std::string& lang)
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
    return fi;
  if (lang == "sv")
    return sv;
  if (lang == "en")
    return en;
  throw Fmi::Exception(BCP, "Unsupported time format language '" + lang + "'");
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
}  // namespace

std::string formatTime(const Fmi::LocalDateTime& theTime,
                       const std::string& theFormat,
                       const std::string& theLanguage)
{
  try
  {
    const Names& n = names(theLanguage);
    const auto t = theTime.local_time();
    const auto date = t.date();
    const int year = date.year();
    const int month = date.month();
    const int day = date.day();
    const int hour = static_cast<int>(t.time_of_day().hours());
    const int minute = static_cast<int>(t.time_of_day().minutes());
    const int wday = (static_cast<int>(date.day_of_week().c_encoding()) + 6) % 7;  // Monday = 0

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
      ++i;
      for (; i < theFormat.size(); ++i)
      {
        if (theFormat[i] == '^')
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
      switch (tok)
      {
        case 'A':
          piece = n.weekdays[wday];
          isName = true;
          break;
        case 'a':
          piece = n.abbrevs[wday];
          isName = true;
          break;
        case 'B':
          piece = n.months[month - 1];
          if (partitive)
            piece += n.partitiveSuffix;
          isName = true;
          break;
        case 'b':
          piece = n.month_abbrevs[month - 1];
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
        default:
          throw Fmi::Exception(BCP, std::string("Unknown time format token '%") + tok + "'");
      }
      if (up && !isName)
        throw Fmi::Exception(BCP, std::string("Flag '^' not allowed for token '%") + tok + "'");
      if (capital && !isName)
        throw Fmi::Exception(BCP, std::string("Flag '~' not allowed for token '%") + tok + "'");
      if (up)
        out += upper(piece);
      else if (capital)
        out += capitaliseFirst(piece);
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
