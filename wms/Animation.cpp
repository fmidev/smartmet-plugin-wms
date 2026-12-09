#include "Animation.h"
#include "Config.h"
#include "JsonTools.h"
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <algorithm>
#include <limits>
#include <string>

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

void Animation::init(Json::Value& theJson, const Config& theConfig)
{
  try
  {
    if (theJson.isNull())
      return;

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Animation JSON is not a JSON object");


    enabled = false;
    timesteps = 1;
    timestep_interval = 0;
    data_timestep = 60; // Minutes
    loopsteps = 1;
    loopstep_interval = 0;

    JsonTools::remove_bool(enabled, theJson, "enabled");
    JsonTools::remove_int(timesteps, theJson, "timesteps");
    JsonTools::remove_int(timestep_interval, theJson, "timestep_interval");
    JsonTools::remove_int(data_timestep, theJson, "data_timestep");
    JsonTools::remove_int(loopsteps, theJson, "loopsteps");
    JsonTools::remove_int(loopstep_interval, theJson, "loopstep_interval");

    // All frames are kept in memory, and the counts can be set in the query string
    const long long maxframes =
        std::min<long long>(theConfig.maxAnimationFrames(), std::numeric_limits<int>::max());
    if (timesteps < 1 || loopsteps < 1 ||
        static_cast<long long>(timesteps) * loopsteps > maxframes)
      throw Fmi::Exception(BCP, "Animation frame count out of range")
          .addParameter("timesteps", std::to_string(timesteps))
          .addParameter("loopsteps", std::to_string(loopsteps))
          .addParameter("max_animation_frames", std::to_string(maxframes));
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value for the layer
 */
// ----------------------------------------------------------------------

std::size_t Animation::hash_value(const State& /* theState */) const
{
  try
  {
    auto hash = Fmi::hash_value(enabled);
    Fmi::hash_combine(hash, Fmi::hash_value(timesteps));
    Fmi::hash_combine(hash, Fmi::hash_value(timestep_interval));
    Fmi::hash_combine(hash, Fmi::hash_value(data_timestep));
    Fmi::hash_combine(hash, Fmi::hash_value(loopsteps));
    Fmi::hash_combine(hash, Fmi::hash_value(loopstep_interval));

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
