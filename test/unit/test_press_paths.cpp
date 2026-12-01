// ======================================================================
// Unit tests for press path resolution (customer directory confinement)
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressPathsTest
#include <boost/test/unit_test.hpp>

#include "press/ConverterCache.h"
#include "press/Settings.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <unistd.h>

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

BOOST_AUTO_TEST_CASE(names_file_hash_follows_the_file)
{
  const std::string path = "/tmp/test_press_paths_names_" + std::to_string(getpid()) + ".json";
  {
    std::ofstream out(path);
    out << "{}";
  }
  ResolvedPaths p;
  p.names = path;
  const auto h1 = namesFileHash(p);
  BOOST_CHECK_EQUAL(h1, namesFileHash(p));
  {
    std::ofstream out(path);
    out << "{\"ru\": {}}";  // another size
  }
  BOOST_CHECK_NE(h1, namesFileHash(p));
  std::remove(path.c_str());
  BOOST_CHECK_THROW(namesFileHash(p), std::exception);

  ResolvedPaths none;
  BOOST_CHECK_EQUAL(namesFileHash(none), 0u);

  Settings s;
  s.names_file = "press/names.json";
  BOOST_CHECK_EQUAL(resolvePaths("/c/test", s).names, "/c/test/press/names.json");
  s.names_file = "../names.json";
  BOOST_CHECK_THROW(resolvePaths("/c/test", s), std::exception);
}

BOOST_AUTO_TEST_CASE(missing_customer_files_fall_back_to_resources)
{
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / ("test_press_paths_" + std::to_string(getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "customers" / "c" / "areas");
  fs::create_directories(root / "resources" / "areas");
  fs::create_directories(root / "resources" / "press");
  for (const auto& f : {root / "customers/c/areas/own.json",
                        root / "resources/areas/own.json",
                        root / "resources/areas/shared.json",
                        root / "resources/press/settings.json"})
    std::ofstream(f) << "{}";

  const auto croot = customerRoot(root.string(), "c");
  // The customer's own file wins over the resources
  BOOST_CHECK_EQUAL(resolveCustomerPath(croot, "areas/own.json"), croot + "/areas/own.json");
  // A file only in the resources is found there, at the same relative path
  BOOST_CHECK_EQUAL(resolveCustomerPath(croot, "areas/shared.json"),
                    root.string() + "/resources/areas/shared.json");
  // Missing everywhere: the customer path, so that errors name it
  BOOST_CHECK_EQUAL(resolveCustomerPath(croot, "areas/none.json"), croot + "/areas/none.json");

  Settings s;
  s.settings = "press/settings.json";
  BOOST_CHECK_EQUAL(resolvePaths(croot, s).settings,
                    root.string() + "/resources/press/settings.json");

  // Unsafe paths are rejected before any lookup
  BOOST_CHECK_THROW(resolveCustomerPath(croot, "../../resources/areas/shared.json"),
                    std::exception);
  fs::remove_all(root);
}
