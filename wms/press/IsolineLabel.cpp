#include "press/IsolineLabel.h"
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <newbase/NFmiGlobals.h>
#include <cmath>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
IsolineLabelSpec IsolineLabelSpec::parse(const Json::Value& theJson)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Pointgrid layer: cell 'isoline_label' must be an object");
    IsolineLabelSpec spec;
    bool has_step = false;
    bool has_radius = false;
    bool has_tolerance = false;
    for (const auto& name : theJson.getMemberNames())
    {
      const auto& j = theJson[name];
      if (name == "step" || name == "radius" || name == "tolerance")
      {
        if (!j.isNumeric() || !std::isfinite(j.asDouble()) || !(j.asDouble() > 0))
          throw Fmi::Exception(BCP,
                               "Pointgrid layer: isoline_label." + name + " must be positive");
        const double v = j.asDouble();
        if (name == "step")
        {
          spec.step = v;
          has_step = true;
        }
        else if (name == "radius")
        {
          spec.radius = v;
          has_radius = true;
        }
        else
        {
          spec.tolerance = v;
          has_tolerance = true;
        }
      }
      else if (name == "mode")
      {
        if (!j.isString() || (j.asString() != "adjust" && j.asString() != "snap"))
          throw Fmi::Exception(BCP,
                               "Pointgrid layer: isoline_label.mode must be \"adjust\" or \"snap\"");
        spec.snap = (j.asString() == "snap");
      }
      else
        throw Fmi::Exception(BCP,
                             "Pointgrid layer: unknown setting '" + name + "' in isoline_label");
    }
    if (!has_step)
      throw Fmi::Exception(BCP, "Pointgrid layer: isoline_label needs step");
    if (spec.snap && !has_tolerance)
      throw Fmi::Exception(BCP, "Pointgrid layer: isoline_label mode snap needs tolerance");
    if (!spec.snap && !has_radius)
      throw Fmi::Exception(BCP, "Pointgrid layer: isoline_label mode adjust needs radius");
    return spec;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t IsolineLabelSpec::hash_value() const
{
  std::size_t hash = Fmi::hash_value(std::string("isoline_label"));
  Fmi::hash_combine(hash, Fmi::hash_value(step));
  Fmi::hash_combine(hash, Fmi::hash_value(snap));
  Fmi::hash_combine(hash, Fmi::hash_value(snap ? tolerance : radius));
  return hash;
}

double isolineRound(double theValue, double theStep)
{
  return std::trunc((theValue + theStep / 2) / theStep) * theStep;
}

std::optional<IsolineCrossing> isolineCrossing(double theValue,
                                               double thePlot,
                                               const std::array<float, 4>& theSampled,
                                               double theRadius)
{
  std::optional<IsolineCrossing> best;
  for (int i = 0; i < 4; i++)
  {
    if (theSampled[i] == kFloatMissing)
      continue;
    const double s = theSampled[i];
    double dist = 0;
    if (thePlot < theValue && thePlot > s)
      dist = (theValue - thePlot) / (theValue - s) * theRadius;
    else if (thePlot > theValue && thePlot < s)
      dist = (thePlot - theValue) / (s - theValue) * theRadius;
    else
      continue;
    if (!best || dist < best->distance)
      best = IsolineCrossing{i, dist};
  }
  return best;
}

IsolineResult isolineLabel(const IsolineLabelSpec& theSpec,
                           float theValue,
                           const std::function<float(int)>& theSample)
{
  IsolineResult result;
  if (theValue == kFloatMissing)
    return result;

  const double plot = isolineRound(theValue, theSpec.step);
  if (theSpec.snap)
  {
    if (std::abs(plot - theValue) < theSpec.tolerance)
    {
      result.drawn = true;
      result.value = static_cast<float>(plot);
    }
    return result;
  }

  std::array<float, 4> sampled{};
  for (int i = 0; i < 4; i++)
    sampled[i] = theSample(i);
  const auto crossing = isolineCrossing(theValue, plot, sampled, theSpec.radius);
  if (!crossing)
    return result;

  result.drawn = true;
  result.value = static_cast<float>(plot);
  switch (crossing->direction)
  {
    case 0:
      result.dy = -crossing->distance;
      break;
    case 1:
      result.dx = crossing->distance;
      break;
    case 2:
      result.dy = crossing->distance;
      break;
    default:
      result.dx = -crossing->distance;
      break;
  }
  return result;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
