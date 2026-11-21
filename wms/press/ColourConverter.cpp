#include "ColourConverter.h"
#include <json/json.h>
#include <macgyver/Exception.h>
#include <algorithm>
#include <cmath>
#include <lcms2.h>
#include <memory>
#include <sstream>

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
int to8bit(double v)
{
  if (std::isnan(v))
    throw Fmi::Exception(BCP, "Cannot convert a NaN colour component to CMYK");
  return static_cast<int>(std::clamp(std::lround(v * 255), 0L, 255L));
}

unsigned parseKey(const std::string& key)
{
  if (key.size() != 7 || key[0] != '#')
    throw Fmi::Exception(BCP, "Invalid palette colour key '" + key + "', expected #rrggbb");
  unsigned value = 0;
  for (std::size_t i = 1; i < 7; i++)
  {
    char ch = key[i];
    unsigned d;
    if (ch >= '0' && ch <= '9')
      d = ch - '0';
    else if (ch >= 'a' && ch <= 'f')
      d = ch - 'a' + 10;
    else if (ch >= 'A' && ch <= 'F')
      d = ch - 'A' + 10;
    else
      throw Fmi::Exception(BCP, "Invalid palette colour key '" + key + "', expected #rrggbb");
    value = value * 16 + d;
  }
  return value;
}

struct ProfileCloser
{
  void operator()(void* p) const
  {
    if (p != nullptr)
      cmsCloseProfile(static_cast<cmsHPROFILE>(p));
  }
};
using ProfilePtr = std::unique_ptr<void, ProfileCloser>;
}  // namespace

ColourConverter::ColourConverter(const std::string& palette_json_text,
                                 const std::string& icc_profile_path)
{
  try
  {
    Json::Value root;
    Json::CharReaderBuilder builder;
    builder["rejectDupKeys"] = true;
    std::string errors;
    std::istringstream in(palette_json_text);
    if (!Json::parseFromStream(builder, in, &root, &errors))
      throw Fmi::Exception(BCP, "Failed to parse CMYK palette JSON: " + errors);
    if (!root.isObject())
      throw Fmi::Exception(BCP, "CMYK palette JSON must be an object");

    for (const auto& name : root.getMemberNames())
    {
      const unsigned key = parseKey(name);
      const auto& v = root[name];
      if (!v.isArray() || v.size() != 4)
        throw Fmi::Exception(BCP, "Palette value for '" + name + "' must be an array of 4 numbers");
      double x[4];
      for (Json::ArrayIndex i = 0; i < 4; i++)
      {
        if (!v[i].isNumeric())
          throw Fmi::Exception(BCP, "Palette value for '" + name + "' must contain only numbers");
        x[i] = v[i].asDouble();
        if (!(x[i] >= 0 && x[i] <= 100))
          throw Fmi::Exception(BCP, "Palette value for '" + name + "' must be in range 0-100");
      }
      // Keys are case insensitive: "#ffea80" and "#FFEA80" would silently overwrite each other
      if (!itsPalette.emplace(key, Cmyk{x[0] / 100, x[1] / 100, x[2] / 100, x[3] / 100}).second)
        throw Fmi::Exception(BCP, "Duplicate palette colour key '" + name + "'");
    }

    ProfilePtr cmyk(cmsOpenProfileFromFile(icc_profile_path.c_str(), "r"));
    if (!cmyk)
      throw Fmi::Exception(BCP, "Failed to read ICC profile '" + icc_profile_path + "'");
    if (cmsGetColorSpace(static_cast<cmsHPROFILE>(cmyk.get())) != cmsSigCmykData)
      throw Fmi::Exception(BCP, "ICC profile '" + icc_profile_path + "' is not a CMYK profile");

    ProfilePtr srgb(cmsCreate_sRGBProfile());
    if (!srgb)
      throw Fmi::Exception(BCP, "Failed to create sRGB profile");

    cmsHTRANSFORM t = cmsCreateTransform(static_cast<cmsHPROFILE>(srgb.get()),
                                         TYPE_RGB_DBL,
                                         static_cast<cmsHPROFILE>(cmyk.get()),
                                         TYPE_CMYK_DBL,
                                         INTENT_RELATIVE_COLORIMETRIC,
                                         0);
    if (t == nullptr)
      throw Fmi::Exception(BCP, "Failed to create ICC transform for '" + icc_profile_path + "'");
    itsTransform = t;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Colour converter construction failed");
  }
}

ColourConverter::~ColourConverter()
{
  if (itsTransform != nullptr)
    cmsDeleteTransform(static_cast<cmsHTRANSFORM>(itsTransform));
}

Cmyk ColourConverter::convert8(int r, int g, int b) const
{
  const unsigned key = (static_cast<unsigned>(r) << 16) | (g << 8) | b;
  auto it = itsPalette.find(key);
  if (it != itsPalette.end())
    return it->second;

  if (key == 0)
    return Cmyk{0, 0, 0, 1};

  if (r == g && g == b)
    return Cmyk{0, 0, 0, 1 - r / 255.0};

  const double in[3] = {r / 255.0, g / 255.0, b / 255.0};
  double out[4];
  cmsDoTransform(static_cast<cmsHTRANSFORM>(itsTransform), in, out, 1);
  auto f = [](double v) { return std::clamp(v / 100.0, 0.0, 1.0); };
  return Cmyk{f(out[0]), f(out[1]), f(out[2]), f(out[3])};
}

Cmyk ColourConverter::convert(double r, double g, double b) const
{
  return convert8(to8bit(r), to8bit(g), to8bit(b));
}

Cmyk ColourConverter::convertGray(double gray) const
{
  const int v = to8bit(gray);
  return convert8(v, v, v);
}

void ColourConverter::convertPixels(const unsigned char* rgb,
                                    unsigned char* cmyk,
                                    std::size_t npixels) const
{
  for (std::size_t i = 0; i < npixels; i++)
  {
    const auto c = convert8(rgb[3 * i], rgb[3 * i + 1], rgb[3 * i + 2]);
    cmyk[4 * i] = static_cast<unsigned char>(to8bit(c.c));
    cmyk[4 * i + 1] = static_cast<unsigned char>(to8bit(c.m));
    cmyk[4 * i + 2] = static_cast<unsigned char>(to8bit(c.y));
    cmyk[4 * i + 3] = static_cast<unsigned char>(to8bit(c.k));
  }
}
}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
