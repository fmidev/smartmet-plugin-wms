#include "Heatmap.h"
#include "Config.h"
#include "JsonTools.h"
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <algorithm>
#include <cmath>

namespace
{
float linearKernel(float d)
{
  return 1 - d;
}

float sqrtKernel(float d)
{
  return 1 - sqrtf(d);
}

// 1 at the centre, decaying outwards, and zero outside the radius as with the other kernels
float expKernel(float d, double deviation)
{
  return (d < 1 ? static_cast<float>(exp(-0.5 * sqrtf(d / deviation))) : 0.0F);
}
}  // namespace

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void Heatmap::init(Json::Value& theJson, const Config& theConfig)
{
  try
  {
    if (theJson.isNull())
      return;

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Heatmap JSON is not map");

    // Iterate through all the members.

    const auto members = theJson.getMemberNames();
    for (const auto& name : members)
    {
      Json::Value& json = theJson[name];

      if (name == "resolution")
        resolution = JsonTools::parse_length_km(json, name);
      else if (name == "radius")
        radius = JsonTools::parse_length_km(json, name);
      else if (name == "kernel")
        kernel = json.asString();
      else if (name == "deviation")
        deviation = json.asDouble();
      else
        throw Fmi::Exception(BCP, "Heatmap does not have a setting named '" + name + "'");
    }

    if (!resolution)
      throw Fmi::Exception(BCP, "Heatmap resolution is not set");
    // A non-positive resolution is used as a divisor when computing the grid size
    // (width = datawidth / resolution), so resolution=0 would divide by zero and a
    // negative value would produce a bogus/huge size. Reject both.
    if (*resolution <= 0)
      throw Fmi::Exception(BCP, "Heatmap resolution must be positive");
    if (!radius)
      throw Fmi::Exception(BCP, "Heatmap radius is not set");

    if (!kernel)
      kernel = "exp";
    if (!deviation)
      deviation = 10.0;

    max_points = std::min(theConfig.maxHeatmapPoints(), max_max_points);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Get stamp using the selected kernel and radius
 */
// ----------------------------------------------------------------------

HeatmapStamp Heatmap::getStamp(unsigned r) const
{
  try
  {
    if (*kernel == "linear")
      return {r, linearKernel};
    if (*kernel == "sqrt")
      return {r, sqrtKernel};
    if (*kernel == "exp")
      return {r, [this](float d) { return expKernel(d, *deviation); }};

    throw Fmi::Exception(BCP, "Heatmap does not support kernel '" + *kernel + "'");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t Heatmap::hash_value(const State& /* theState */) const
{
  try
  {
    std::size_t hash = 0;

    Fmi::hash_combine(hash, Fmi::hash_value(resolution));
    Fmi::hash_combine(hash, Fmi::hash_value(radius));
    Fmi::hash_combine(hash, Fmi::hash_value(kernel));
    if (kernel && (*kernel == "exp"))
      Fmi::hash_combine(hash, Fmi::hash_value(deviation));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
