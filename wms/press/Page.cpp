#include "press/Page.h"
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <cmath>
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
constexpr double mm_to_pt = 72.0 / 25.4;

// Crop mark geometry in mm: offset from the trim corner and length
constexpr double mark_offset_mm = 1.0;
constexpr double mark_length_mm = 3.0;
}  // namespace

double toPoints(double theValue, const std::string& theUnit)
{
  if (theUnit == "mm")
    return theValue * mm_to_pt;
  if (theUnit == "pt")
    return theValue;
  throw Fmi::Exception(BCP, "Press page 'unit' must be 'mm' or 'pt'")
      .addParameter("Value", theUnit);
}

PageGeometry parsePage(const Json::Value& theJson)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Press 'page' is not a JSON object");

    std::string unit = "mm";
    double width = 0;
    double height = 0;
    double bleed = 0;
    bool has_width = false;
    bool has_height = false;
    PageGeometry page;

    for (const auto& name : theJson.getMemberNames())
    {
      const auto& json = theJson[name];
      if (name == "width")
      {
        width = json.asDouble();
        has_width = true;
      }
      else if (name == "height")
      {
        height = json.asDouble();
        has_height = true;
      }
      else if (name == "unit")
        unit = json.asString();
      else if (name == "bleed")
        bleed = json.asDouble();
      else if (name == "crop_marks")
        page.crop_marks = json.asBool();
      else
        throw Fmi::Exception(BCP, "Press page does not have a setting named '" + name + "'");
    }

    if (!has_width || !has_height)
      throw Fmi::Exception(BCP, "Press page requires 'width' and 'height'");
    if (!(width > 0) || !(height > 0))
      throw Fmi::Exception(BCP, "Press page 'width' and 'height' must be positive");
    if (!(bleed >= 0))
      throw Fmi::Exception(BCP, "Press page 'bleed' must not be negative");

    page.trim_width = toPoints(width, unit);
    page.trim_height = toPoints(height, unit);
    page.bleed = toPoints(bleed, unit);
    return page;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t hashValue(const PageGeometry& thePage)
{
  auto hash = Fmi::hash_value(thePage.trim_width);
  Fmi::hash_combine(hash, Fmi::hash_value(thePage.trim_height));
  Fmi::hash_combine(hash, Fmi::hash_value(thePage.bleed));
  Fmi::hash_combine(hash, Fmi::hash_value(thePage.crop_marks));
  return hash;
}

std::string formatPoints(double theValue)
{
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%.4f", theValue);
  std::string out = buffer;
  while (out.back() == '0')
    out.pop_back();
  if (out.back() == '.')
    out.pop_back();
  if (out == "-0")
    out = "0";
  return out;
}

std::string translateOpen(const PageGeometry& thePage)
{
  const auto b = formatPoints(thePage.bleed);
  return "<g transform=\"translate(" + b + "," + b + ")\">";
}

std::string cropMarks(const PageGeometry& thePage)
{
  if (!thePage.crop_marks)
    return "";

  const double o = mark_offset_mm * mm_to_pt;
  const double l = mark_length_mm * mm_to_pt;
  const double b = thePage.bleed;

  std::string out;
  auto line = [&out](double x1, double y1, double x2, double y2)
  {
    out += "<line x1=\"" + formatPoints(x1) + "\" y1=\"" + formatPoints(y1) + "\" x2=\"" +
           formatPoints(x2) + "\" y2=\"" + formatPoints(y2) +
           "\" stroke=\"black\" stroke-width=\"0.25\"/>\n";
  };

  for (int ix = 0; ix < 2; ix++)
    for (int iy = 0; iy < 2; iy++)
    {
      const double cx = b + (ix ? thePage.trim_width : 0);
      const double cy = b + (iy ? thePage.trim_height : 0);
      const double sx = ix ? 1 : -1;
      const double sy = iy ? 1 : -1;
      line(cx + sx * o, cy, cx + sx * (o + l), cy);
      line(cx, cy + sy * o, cx, cy + sy * (o + l));
    }
  return out;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
