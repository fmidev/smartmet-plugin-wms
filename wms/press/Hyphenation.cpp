#include "press/Hyphenation.h"
#include <macgyver/Exception.h>
#include <algorithm>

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
// qdpress works on ISO-8859-1 bytes of one text. Here the text is the same bytes as a string
// (code points above U+00FF become byte 1, '~' too) and a mark is '~'. A position outside the text
// reads as NUL, as NFmiString::GetChars of qdpress does for a string of one character: it is not
// a space, a letter or a punctuation mark.
const char kMark = '~';
const char kUnknown = '\x01';

// The irregular hyphenation points, from NFmiHyphenationString::InitIrregularHyphens, in UTF-8
const char* const kIrregular[] = {
    "pohjois-os",   "etelä-os",    "itä-os",       "länsi-os",     "maan-os",     "kaakkois-os",
    "lounais-os",   "luoteis-os",  "koillis-os",   "keski-os",     "sää-ennuste", "sade-alue",
    "kuuro-alue",   "meri-alue",   "alu-ei",       "pakkas-aste",  "lämpö-aste",  "pää-osin",
    "pakkas-aamu",  "pakkas-yö",   "pakkas-öi",    "halla-yö",     "tai-yö",      "tai-aamu",
    "tai-il",       "huomis-aamu", "huomis-il",    "huomis-yö",    "syd-ost",     "syd-östra",
    "nord-ost",     "nord-östra",  "nord-sjö",     "öster-sjö",    "öster-i-från", "väster-i-från",
    "fin-ska ",     "nor-ska ",    "sven-ska ",    "om-kring",     "snö-blandat", "halv-klar",
    "annor-städes", "annan-stans", "regn-skur",    "åsk-skur",     "gan-ska",     "land-skape",
    "meller-sta",   "skogs-brand", "väder-utsikt", "väder-prognos", "kust-område", "havs-område",
    "land-område",  "regn-område", "börds-område", "falls-område", "köld-grad",   "värme-grad",
    "öst-gräns",    "väst-gräns",  "sol-sken",     "ru-dzi",       "kau-dze",     "rk-st",
    "nk-st",        "n-gr",        "k-st",         "pa-dsmit"};

struct Latin1Text
{
  std::string bytes;
  std::vector<std::size_t> offsets;  // UTF-8 offset of every character, and the length at the end
};

Latin1Text toLatin1(const std::string& theText)
{
  Latin1Text ret;
  std::size_t i = 0;
  while (i < theText.size())
  {
    const auto c = static_cast<unsigned char>(theText[i]);
    std::size_t len = 1;
    unsigned cp = c;
    if (c >= 0xF0)
      len = 4;
    else if (c >= 0xE0)
      len = 3;
    else if (c >= 0xC0)
      len = 2;
    if (c >= 0x80)
    {
      bool ok = (c >= 0xC0) && i + len <= theText.size();
      for (std::size_t k = 1; ok && k < len; ++k)
        ok = (static_cast<unsigned char>(theText[i + k]) & 0xC0) == 0x80;
      if (!ok)
        len = 1;
      else if (len == 2)
        cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(theText[i + 1]) & 0x3F);
      else
        cp = 0x100;
    }
    ret.offsets.push_back(i);
    if (cp == '~' || cp == 0 || cp > 0xFF || (len == 1 && c >= 0x80))
      ret.bytes += kUnknown;
    else
      ret.bytes += static_cast<char>(cp);
    i += len;
  }
  ret.offsets.push_back(theText.size());
  return ret;
}

std::string latin1Literal(const char* theUtf8)
{
  return toLatin1(theUtf8).bytes;
}

// Reads like GetChars(pos, 1): 1-based, NUL outside the text
char at(const std::string& s, long pos)
{
  if (pos < 1 || pos > static_cast<long>(s.size()))
    return '\0';
  return s[static_cast<std::size_t>(pos - 1)];
}

bool isConsonant(char c)
{
  static const std::string consonants = "bcdfghjklmnpqrstvwxzBCDFGHJKLMNPQRSTVWXZ";
  return c != '\0' && consonants.find(c) != std::string::npos;
}

bool isVowel(char c)
{
  static const std::string vowels = latin1Literal("aeiouyäöåAEIOUYÄÖÅ");
  return c != '\0' && vowels.find(c) != std::string::npos;
}

bool isPunctuation(const std::string& s, long pos)
{
  const char c = at(s, pos);
  return c == ' ' || c == ',' || c == '.' || c == '-' || c == ':';
}

char upper(char c)
{
  if (c >= 'a' && c <= 'z')
    return static_cast<char>(c - 'a' + 'A');
  const auto u = static_cast<unsigned char>(c);
  if (u == 0xF6 || u == 0xE4 || u == 0xE5)  // ö ä å
    return static_cast<char>(u - 0x20);
  return c;
}

// CreateIrregularHyphens: marks the places listed in kIrregular, if at least 6 characters follow
void irregularHyphens(std::string& s)
{
  static const std::vector<std::pair<std::string, std::string>> words = []
  {
    std::vector<std::pair<std::string, std::string>> ret;
    for (const char* entry : kIrregular)
    {
      const auto hyph_word = latin1Literal(entry);
      std::string word;
      std::string marked;
      for (char c : hyph_word)
      {
        if (c == '-')
          marked += kMark;
        else
        {
          word += c;
          marked += c;
        }
      }
      ret.emplace_back(word, marked);
    }
    return ret;
  }();

  for (const auto& entry : words)
  {
    for (int pass = 0; pass < 2; ++pass)
    {
      std::string word = entry.first;
      std::string marked = entry.second;
      if (pass == 1)
      {
        // The same words starting with a capital letter
        word[0] = upper(word[0]);
        marked[0] = upper(marked[0]);
      }
      auto pos = s.find(word);
      while (pos != std::string::npos)
      {
        const auto last = pos;
        if (s.size() - pos - word.size() >= 6)
          s.replace(pos, word.size(), marked);
        pos = s.find(word, last + 1);
      }
    }
  }
}

// CreateHyphens: a mark before a consonant followed by a vowel, with the exceptions of qdpress.
// theText ends with a space; the result lacks its last character, as in qdpress.
std::string createHyphens(const std::string& theText, bool theNarrowColumn)
{
  std::string s = theText;
  irregularHyphens(s);
  const long n = static_cast<long>(s.size());

  std::string out;
  long cur = 1;
  long last = 1;
  while (true)
  {
    // NextConsonant: the first character checked is the second one
    bool found = false;
    while (++cur <= n)
    {
      if (isConsonant(at(s, cur)))
      {
        found = true;
        break;
      }
    }
    if (!found)
      break;

    out += s.substr(static_cast<std::size_t>(last - 1), static_cast<std::size_t>(cur - last));
    ++cur;  // the consonant is at cur - 1

    bool enough = true;
    if (!theNarrowColumn)
      for (long k = 3; k <= 7; ++k)
        enough = enough && at(s, cur + k) != '\0';  // qdpress compares with NFmiString('\r'),
                                                    // an empty string: false outside the text

    if (at(s, cur - 2) != ' ' &&  // not at the start of a word
        at(s, cur - 3) != ' ' &&  // nor after the first letter
        at(s, cur - 2) != kMark && at(s, cur - 3) != kMark &&  // 2 characters after a given point
        !(at(s, cur - 4) == ' ' && isConsonant(at(s, cur - 3)) &&
          isConsonant(at(s, cur - 2))) &&  // not after 3 consonants at the start of a word
        at(s, cur - 2) != '-' && enough && isVowel(at(s, cur)))
      out += kMark;
    last = --cur;
  }
  if (n - last > 0)
    out += s.substr(static_cast<std::size_t>(last - 1), static_cast<std::size_t>(n - last));
  return out;
}

// DeleteShortSyllables: drops the marks that leave 1-3 characters next to a word end or a
// punctuation mark, or are within 4 characters of the ends of the text
std::string deleteShortSyllables(const std::string& s)
{
  const long n = static_cast<long>(s.size());
  std::string out;
  long cur = 1;
  long last = 1;
  while (true)
  {
    bool found = false;
    while (++cur <= n)
    {
      if (at(s, cur) == kMark)
      {
        found = true;
        break;
      }
    }
    if (!found)
      break;
    out += s.substr(static_cast<std::size_t>(last - 1), static_cast<std::size_t>(cur - last));
    if (cur <= 4 || isPunctuation(s, cur - 3) || isPunctuation(s, cur - 4) ||
        isPunctuation(s, cur + 3) || isPunctuation(s, cur + 4) || n - cur <= 4)
      last = cur + 1;
    else
      last = cur;
  }
  if (n - last > 0)
    out += s.substr(static_cast<std::size_t>(last - 1), static_cast<std::size_t>(n - last + 1));
  return out;
}

class QdpressHyphenator : public Hyphenator
{
 public:
  std::vector<std::size_t> points(const std::string& theText,
                                  const HyphenOptions& theOptions) const override
  {
    const auto latin = toLatin1(theText);
    auto result = marks(latin, theOptions);

    // The points after a hyphen of the text, but not before a digit ("-5")
    const auto& b = latin.bytes;
    for (std::size_t i = 0; i + 1 < b.size(); ++i)
      if (b[i] == '-' && b[i + 1] != ' ' && !(b[i + 1] >= '0' && b[i + 1] <= '9'))
        result.push_back(latin.offsets[i + 1]);
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
  }

  static std::vector<std::size_t> marks(const Latin1Text& theLatin, const HyphenOptions& theOptions)
  {
    std::string hyphenated = createHyphens(theLatin.bytes + " ", theOptions.narrow_column);
    if (theOptions.avoid_orphans)
      hyphenated = deleteShortSyllables(hyphenated);

    // A mark stands before the character with the index of the characters counted so far
    std::vector<std::size_t> ret;
    std::size_t index = 0;
    for (char c : hyphenated)
    {
      if (c == kMark)
      {
        if (index > 0 && index < theLatin.bytes.size())
          ret.push_back(theLatin.offsets[index]);
      }
      else
        ++index;
    }
    return ret;
  }
};

class NoHyphenator : public Hyphenator
{
 public:
  std::vector<std::size_t> points(const std::string&, const HyphenOptions&) const override
  {
    return {};
  }
};
}  // namespace

Hyphenator::~Hyphenator() = default;

std::unique_ptr<Hyphenator> makeHyphenator(const std::string& theName)
{
  if (theName == "none")
    return std::make_unique<NoHyphenator>();
  if (theName == "qdpress")
    return std::make_unique<QdpressHyphenator>();
  throw Fmi::Exception(BCP, "Unknown hyphenation, expected 'none' or 'qdpress'")
      .addParameter("hyphenate", theName);
}

std::vector<std::size_t> qdpressMarks(const std::string& theText, const HyphenOptions& theOptions)
{
  return QdpressHyphenator::marks(toLatin1(theText), theOptions);
}

bool isNarrowColumn(double theWidth, double theFontSize)
{
  return theFontSize > 0 && theWidth / theFontSize < 12.0;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
