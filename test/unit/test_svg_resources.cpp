// References to parameterised SVG resources

#define BOOST_TEST_MODULE SvgResources
#include "SvgResources.h"
#include <boost/test/unit_test.hpp>
#include <macgyver/Exception.h>
#include <map>
#include <string>

using SmartMet::Plugin::Dali::SvgResources::parseLocalIri;

using Parameters = std::map<std::string, std::string>;

BOOST_AUTO_TEST_CASE(references_without_parameters)
{
  std::string name;
  Parameters parameters;
  BOOST_CHECK(parseLocalIri("url(#halo)", name, parameters));
  BOOST_CHECK_EQUAL(name, "halo");
  BOOST_CHECK(parameters.empty());

  BOOST_CHECK(!parseLocalIri("black", name, parameters));
  BOOST_CHECK(!parseLocalIri("url(halo)", name, parameters));
  BOOST_CHECK(!parseLocalIri("url(#halo", name, parameters));
}

BOOST_AUTO_TEST_CASE(parameters_are_split_into_names_and_values)
{
  std::string name;
  Parameters parameters;
  BOOST_CHECK(parseLocalIri("url(#halo?color=#1a1a1a&radius=1.5&opacity=50%&dx=-0.5e-1&border_width=1)",
                            name,
                            parameters));
  BOOST_CHECK_EQUAL(name, "halo");
  const Parameters expected{{"color", "#1a1a1a"},
                            {"radius", "1.5"},
                            {"opacity", "50%"},
                            {"dx", "-0.5e-1"},
                            {"border_width", "1"}};
  BOOST_CHECK(parameters == expected);

  // Pairs without a value are ignored
  parameters.clear();
  BOOST_CHECK(parseLocalIri("url(#halo?radius&color=)", name, parameters));
  BOOST_CHECK(parameters.empty());
}

BOOST_AUTO_TEST_CASE(parameter_values_must_be_plain)
{
  std::string name;
  Parameters parameters;
  for (const char* value : {"url(#halo?color=a<b)",
                            "url(#halo?color=a>b)",
                            "url(#halo?color=a\"b)",
                            "url(#halo?color=a'b)",
                            "url(#halo?color=a b)",
                            "url(#halo?color=a;b)",
                            "url(#halo?color=$x)",
                            "url(#halo?radius=$(radius))",
                            "url(#halo?color=rgb(0,0,0))",
                            "url(#halo?color=a\nb)",
                            "url(#halo?radius<=1)",
                            "url(#halo?=1)"})
  {
    BOOST_TEST_CONTEXT(value)
    {
      BOOST_CHECK_THROW(parseLocalIri(value, name, parameters), Fmi::Exception);
    }
  }
}
