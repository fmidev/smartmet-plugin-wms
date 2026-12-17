#include "AnimationEffects.h"
#include "JsonTools.h"
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>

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

void AnimationEffects::init(Json::Value &theJson)
{
  try
  {
    if (theJson.isNull())
      return;

    if (!theJson.isArray())
      throw Fmi::Exception(BCP, "Animation effects JSON is not a JSON array");

    for (auto& json : theJson)
    {
      if (!json.isNull())
        initEffect(json);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}




void AnimationEffects::initEffect(Json::Value& theJson)
{
  try
  {
    if (theJson.isNull())
      return;

    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Effects JSON is not a JSON object");

    Effect effect;

    JsonTools::remove_bool(effect.enabled, theJson, "enabled");
    JsonTools::remove_string(effect.effect, theJson, "effect");
    JsonTools::remove_int(effect.start_step, theJson, "start_step");
    JsonTools::remove_int(effect.end_step, theJson, "end_step");

    // An unknown effect would do nothing without telling why
    if (effect.effect != "hide")
      throw Fmi::Exception(BCP, "Unknown animation effect, the only effect is 'hide'")
          .addParameter("effect", effect.effect);

    effects.push_back(effect);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Does an enabled "hide" effect hide the layer in the animation loop step?
 */
// ----------------------------------------------------------------------

bool AnimationEffects::hides(int theLoopStep) const
{
  for (const auto& effect : effects)
  {
    if (effect.enabled && effect.effect == "hide" && theLoopStep >= effect.start_step &&
        theLoopStep <= effect.end_step)
      return true;
  }
  return false;
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value for the layer
 */
// ----------------------------------------------------------------------

std::size_t AnimationEffects::hash_value() const
{
  try
  {
    std::size_t hash = 0;
    for (const auto& effect : effects)
    {
      Fmi::hash_combine(hash, Fmi::hash_value(effect.enabled));
      Fmi::hash_combine(hash, Fmi::hash_value(effect.effect));
      Fmi::hash_combine(hash, Fmi::hash_value(effect.start_step));
      Fmi::hash_combine(hash, Fmi::hash_value(effect.end_step));
    }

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
