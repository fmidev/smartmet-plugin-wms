// Unit tests of the sign of a label value rounded to zero: without a press block no sign, with
// the press zero_sign (on by default) the sign of the value as printf and qdpress print it.

#define BOOST_TEST_MODULE LabelZeroSignTest
#include <boost/test/unit_test.hpp>

#include "Config.h"
#include "Label.h"
#include "press/Settings.h"
#include <json/reader.h>
#include <json/value.h>
#include <memory>
#include <sstream>

using SmartMet::Plugin::Dali::Config;
using SmartMet::Plugin::Dali::Label;

namespace
{
Label label(const char* theJson)
{
  Json::Value json;
  Json::CharReaderBuilder builder;
  std::istringstream in(theJson);
  std::string errors;
  if (!Json::parseFromStream(builder, in, &json, &errors))
    throw std::runtime_error(errors);
  static const Config config("");
  Label ret;
  ret.init(json, config);
  return ret;
}
}  // namespace

BOOST_AUTO_TEST_CASE(press_zero_sign_is_on_by_default)
{
  BOOST_CHECK(SmartMet::Plugin::Dali::Press::Settings().zero_sign);
}

BOOST_AUTO_TEST_CASE(plain_labels)
{
  const auto l = label(R"({ "precision": 0 })");
  // Master's behaviour: no sign for a number rounded to zero
  BOOST_CHECK_EQUAL(l.print(-0.2), "0");
  BOOST_CHECK_EQUAL(l.print(-0.2, false), "0");
  // Press zero sign
  BOOST_CHECK_EQUAL(l.print(-0.2, true), "-0");
  BOOST_CHECK_EQUAL(l.print(0.2, true), "0");
  BOOST_CHECK_EQUAL(l.print(-1.2, true), "-1");
  BOOST_CHECK_EQUAL(l.print(-1.2, false), "-1");

  const auto l1 = label(R"({ "precision": 1 })");
  BOOST_CHECK_EQUAL(l1.print(-0.04, false), "0.0");
  BOOST_CHECK_EQUAL(l1.print(-0.04, true), "-0.0");
}

BOOST_AUTO_TEST_CASE(signed_prefixes)
{
  const auto l = label(R"({ "precision": 0, "plusprefix": "+", "minusprefix": "-" })");
  BOOST_CHECK_EQUAL(l.print(-0.2, false), "+0");
  BOOST_CHECK_EQUAL(l.print(-0.2, true), "-0");
  BOOST_CHECK_EQUAL(l.print(0.2, true), "+0");
  BOOST_CHECK_EQUAL(l.print(0.0, true), "+0");
  BOOST_CHECK_EQUAL(l.print(-3.4, true), "-3");
  BOOST_CHECK_EQUAL(l.print(-3.4, false), "-3");
  BOOST_CHECK_EQUAL(l.print(2.6, true), "+3");
}

BOOST_AUTO_TEST_CASE(missing_values)
{
  const auto l = label(R"({ "precision": 0 })");
  BOOST_CHECK_EQUAL(l.print(32700, true), "-");
}
