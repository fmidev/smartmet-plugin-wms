// ======================================================================
/*!
 * \brief Animation details
 */
// ======================================================================

#pragma once

#include <json/forwards.h>
#include <cstddef>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{

class AnimationEffects
{
 public:
  class Effect
  {
   public:
    Effect() = default;

    bool enabled{true};
    std::string effect;
    int start_step{0};
    int end_step{10000};
  };

  void init(Json::Value& theJson);
  void initEffect(Json::Value& theJson);
  std::size_t hash_value() const;

  // Does an enabled "hide" effect hide the layer in the animation loop step?
  bool hides(int theLoopStep) const;

  std::vector<Effect> effects;

};  // class AnimationEffect

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
