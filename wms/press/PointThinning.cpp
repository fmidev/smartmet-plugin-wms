#include "press/PointThinning.h"
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <newbase/NFmiGlobals.h>
#include <cmath>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
PointThinSpec PointThinSpec::parse(const Json::Value& theJson)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Pointgrid layer: 'thin' must be an object");
    PointThinSpec spec;
    bool has_dx = false;
    bool has_dy = false;
    for (const auto& name : theJson.getMemberNames())
    {
      const auto& j = theJson[name];
      if (name == "dx" || name == "dy" || name == "round")
      {
        if (!j.isNumeric())
          throw Fmi::Exception(BCP, "Pointgrid layer: thin." + name + " must be a number");
        const double v = j.asDouble();
        if (name == "round")
        {
          if (!(v > 0))
            throw Fmi::Exception(BCP, "Pointgrid layer: thin.round must be positive");
          spec.round = v;
        }
        else
        {
          if (!(v > 0))
            throw Fmi::Exception(BCP, "Pointgrid layer: thin." + name + " must be positive");
          (name == "dx" ? spec.dx : spec.dy) = v;
          (name == "dx" ? has_dx : has_dy) = true;
        }
      }
      else if (name == "by")
      {
        if (!j.isString() || (j.asString() != "value" && j.asString() != "any"))
          throw Fmi::Exception(BCP, "Pointgrid layer: thin.by must be \"value\" or \"any\"");
        spec.by_value = (j.asString() == "value");
      }
      else if (name == "group")
      {
        if (!j.isString() || j.asString().empty())
          throw Fmi::Exception(BCP, "Pointgrid layer: thin.group must be a non-empty string");
        spec.group = j.asString();
      }
      else if (name == "cell")
      {
        if (!j.isIntegral() || j.asInt64() < 0)
          throw Fmi::Exception(BCP, "Pointgrid layer: thin.cell must be an integer >= 0");
        spec.cell = static_cast<std::size_t>(j.asInt64());
      }
      else
        throw Fmi::Exception(BCP, "Pointgrid layer: unknown setting '" + name + "' in thin");
    }
    if (!has_dx || !has_dy)
      throw Fmi::Exception(BCP, "Pointgrid layer: thin needs dx and dy");
    return spec;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t PointThinSpec::hash_value() const
{
  std::size_t hash = Fmi::hash_value(std::string("thin"));
  Fmi::hash_combine(hash, Fmi::hash_value(dx));
  Fmi::hash_combine(hash, Fmi::hash_value(dy));
  Fmi::hash_combine(hash, Fmi::hash_value(by_value));
  Fmi::hash_combine(hash, Fmi::hash_value(static_cast<int>(cell)));
  Fmi::hash_combine(hash, Fmi::hash_value(round));
  // Only when set: the hash of the layers without a group stays the same
  if (!group.empty())
    Fmi::hash_combine(hash, Fmi::hash_value(group));
  return hash;
}

bool PointThinner::accept(double theX, double theY, float theKey)
{
  const bool missing = (theKey == kFloatMissing);
  double key = 0;
  if (spec.by_value)
  {
    if (missing)
      return true;  // never dropped, never remembered
    key = std::round(theKey / spec.round) * spec.round;
  }
  for (const auto& p : memory->points)
    if ((!spec.by_value || (p.keyed && p.key == key)) && std::abs(p.x - theX) < spec.dx &&
        std::abs(p.y - theY) < spec.dy)
      return false;
  memory->points.push_back({theX, theY, key, spec.by_value});
  return true;
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
