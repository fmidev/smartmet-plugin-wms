// ======================================================================
// Unit tests for press path resolution (customer directory confinement)
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressPathsTest
#include <boost/test/unit_test.hpp>

#include "press/ConverterCache.h"
#include "press/Settings.h"

using namespace SmartMet::Plugin::Dali::Press;

BOOST_AUTO_TEST_CASE(relative_paths_resolve_inside_customer)
{
  BOOST_CHECK_EQUAL(resolveCustomerPath("/c/test", "palettes/p.json"), "/c/test/palettes/p.json");
  BOOST_CHECK_EQUAL(resolveCustomerPath("/c/test", "a..b/p.json"), "/c/test/a..b/p.json");
}

BOOST_AUTO_TEST_CASE(unsafe_paths_are_rejected)
{
  for (const char* bad : {"", "/etc/passwd", "../x.json", "a/../../x.json", "a/..", "..", "./../x"})
    BOOST_CHECK_THROW(resolveCustomerPath("/c/test", bad), std::exception);
}

BOOST_AUTO_TEST_CASE(resolve_paths_applies_default_profile)
{
  Settings s;
  s.palette = "palettes/p.json";
  auto r = resolvePaths("/c/test", s);
  BOOST_CHECK_EQUAL(r.palette, "/c/test/palettes/p.json");
  BOOST_CHECK_EQUAL(r.icc_profile, DEFAULT_ICC_PROFILE);

  s.icc_profile = "icc/my.icc";
  BOOST_CHECK_EQUAL(resolvePaths("/c/test", s).icc_profile, "/c/test/icc/my.icc");

  s.icc_profile = "/usr/share/ghostscript/iccprofiles/default_cmyk.icc";
  BOOST_CHECK_THROW(resolvePaths("/c/test", s), std::exception);

  s.icc_profile.clear();
  s.palette = "../x.json";
  BOOST_CHECK_THROW(resolvePaths("/c/test", s), std::exception);
}

BOOST_AUTO_TEST_CASE(missing_files_name_the_path)
{
  ResolvedPaths p{"/nonexistent/palette.json", DEFAULT_ICC_PROFILE};
  try
  {
    filesHash(p);
    BOOST_FAIL("expected exception");
  }
  catch (const std::exception& e)
  {
    BOOST_CHECK(std::string(e.what()).find("Press file not found") != std::string::npos);
  }
}

BOOST_AUTO_TEST_CASE(customer_root_rejects_attacks)
{
  BOOST_CHECK_EQUAL(customerRoot("/srv/dali", "test"), "/srv/dali/customers/test");
  for (const char* bad : {"..", "../x", "a/../b", "./x"})
    BOOST_CHECK_THROW(customerRoot("/srv/dali", bad), std::exception);
}
