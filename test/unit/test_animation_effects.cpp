#define BOOST_TEST_MODULE AnimationEffectsTest
#include <boost/test/unit_test.hpp>

#include "AnimationEffects.h"

#include <json/reader.h>
#include <json/value.h>
#include <macgyver/Exception.h>
#include <sstream>
#include <stdexcept>
#include <string>

using SmartMet::Plugin::Dali::AnimationEffects;

namespace
{
AnimationEffects parse(const std::string& theText)
{
  Json::Value json;
  Json::CharReaderBuilder builder;
  std::string errors;
  std::istringstream input(theText);
  if (!Json::parseFromStream(builder, input, &json, &errors))
    throw std::runtime_error(errors);

  AnimationEffects effects;
  effects.init(json);
  return effects;
}
}  // namespace

BOOST_AUTO_TEST_CASE(hide_effect_hides_its_loop_steps)
{
  const auto effects = parse(R"([{"effect": "hide", "start_step": 5, "end_step": 10}])");
  BOOST_CHECK(!effects.hides(4));
  BOOST_CHECK(effects.hides(5));
  BOOST_CHECK(effects.hides(10));
  BOOST_CHECK(!effects.hides(11));
}

BOOST_AUTO_TEST_CASE(enabled_effect_hides)
{
  const auto effects = parse(R"([{"effect": "hide", "enabled": true, "start_step": 5}])");
  BOOST_CHECK(effects.hides(5));
}

BOOST_AUTO_TEST_CASE(disabled_effect_does_not_hide)
{
  const auto effects = parse(R"([{"effect": "hide", "enabled": false, "start_step": 5}])");
  BOOST_CHECK(!effects.hides(5));
}

BOOST_AUTO_TEST_CASE(unknown_effect_is_an_error)
{
  BOOST_CHECK_THROW(parse(R"([{"effect": "hidden", "start_step": 5}])"), Fmi::Exception);
  BOOST_CHECK_THROW(parse(R"([{"start_step": 5}])"), Fmi::Exception);
}
