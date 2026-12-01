#include "press/ConverterCache.h"
#include "press/ColourConverter.h"
#include "press/Settings.h"
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
const char* DEFAULT_ICC_PROFILE = "/usr/share/ghostscript/iccprofiles/default_cmyk.icc";

namespace
{
// Stamp of a file: modification time and size. Throws naming the path if missing.
std::pair<long long, long long> stamp(const std::string& thePath)
{
  std::error_code ec;
  const auto mtime = std::filesystem::last_write_time(thePath, ec);
  if (ec)
    throw Fmi::Exception(BCP, "Press file not found or not readable").addParameter("Path", thePath);
  const auto size = std::filesystem::file_size(thePath, ec);
  if (ec)
    throw Fmi::Exception(BCP, "Press file not found or not readable").addParameter("Path", thePath);
  return {static_cast<long long>(mtime.time_since_epoch().count()), static_cast<long long>(size)};
}

std::string readFile(const std::string& thePath)
{
  std::ifstream in(thePath, std::ios::binary);
  if (!in)
    throw Fmi::Exception(BCP, "Failed to open press file").addParameter("Path", thePath);
  std::ostringstream out;
  out << in.rdbuf();
  return out.str();
}
}  // namespace

std::string customerRoot(const std::string& theRoot, const std::string& theCustomer)
{
  if (theCustomer.find("./") != std::string::npos || theCustomer.find("..") != std::string::npos)
    throw Fmi::Exception(
        BCP, "Attack IRI detected, relative paths upwards are not safe: '" + theCustomer + "'");
  return theRoot + "/customers/" + theCustomer;
}

std::string resolveCustomerPath(const std::string& theCustomerRoot, const std::string& thePath)
{
  try
  {
    if (thePath.empty())
      throw Fmi::Exception(BCP, "Empty press path");

    const std::filesystem::path path(thePath);
    if (path.is_absolute() || thePath.front() == '/')
      throw Fmi::Exception(BCP, "Press paths must be relative to the customer directory")
          .addParameter("Path", thePath);

    for (const auto& part : path)
      if (part == "..")
        throw Fmi::Exception(BCP, "Press paths must not contain '..'")
            .addParameter("Path", thePath);

    // The customer's own file first, then the same path in the shared resources
    // <root>/resources of a customer root <root>/customers/<customer>, as Plugin::searchFilePath
    // does for symbols and layers. Without either the customer path is returned so that errors
    // name it.
    auto path_in_customer = theCustomerRoot + "/" + thePath;
    if (std::filesystem::exists(path_in_customer))
      return path_in_customer;

    const auto pos = theCustomerRoot.rfind("/customers/");
    if (pos != std::string::npos &&
        theCustomerRoot.find('/', pos + std::string("/customers/").size()) == std::string::npos)
    {
      auto path_in_resources = theCustomerRoot.substr(0, pos) + "/resources/" + thePath;
      if (std::filesystem::exists(path_in_resources))
        return path_in_resources;
    }
    return path_in_customer;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

ResolvedPaths resolvePaths(const std::string& theCustomerRoot, const Settings& theSettings)
{
  try
  {
    ResolvedPaths ret;
    if (!theSettings.palette.empty())
      ret.palette = resolveCustomerPath(theCustomerRoot, theSettings.palette);
    ret.icc_profile = theSettings.icc_profile.empty()
                          ? std::string(DEFAULT_ICC_PROFILE)
                          : resolveCustomerPath(theCustomerRoot, theSettings.icc_profile);
    if (!theSettings.settings.empty())
      ret.settings = resolveCustomerPath(theCustomerRoot, theSettings.settings);
    if (!theSettings.names_file.empty())
      ret.names = resolveCustomerPath(theCustomerRoot, theSettings.names_file);
    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t filesHash(const ResolvedPaths& thePaths)
{
  try
  {
    std::size_t hash = 0;
    for (const auto* path : {&thePaths.palette, &thePaths.icc_profile})
    {
      if (path->empty())
        continue;
      const auto s = stamp(*path);
      Fmi::hash_combine(hash, Fmi::hash_value(*path));
      Fmi::hash_combine(hash, Fmi::hash_value(s.first));
      Fmi::hash_combine(hash, Fmi::hash_value(s.second));
    }
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::size_t namesFileHash(const ResolvedPaths& thePaths)
{
  try
  {
    if (thePaths.names.empty())
      return 0;
    const auto s = stamp(thePaths.names);
    std::size_t hash = Fmi::hash_value(thePaths.names);
    Fmi::hash_combine(hash, Fmi::hash_value(s.first));
    Fmi::hash_combine(hash, Fmi::hash_value(s.second));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

std::shared_ptr<const ColourConverter> ConverterCache::get(const ResolvedPaths& thePaths)
{
  try
  {
    Key key;
    if (!thePaths.palette.empty())
    {
      const auto s = stamp(thePaths.palette);
      std::get<0>(key) = thePaths.palette;
      std::get<1>(key) = s.first;
      std::get<2>(key) = s.second;
    }
    {
      const auto s = stamp(thePaths.icc_profile);
      std::get<3>(key) = thePaths.icc_profile;
      std::get<4>(key) = s.first;
      std::get<5>(key) = s.second;
    }

    std::lock_guard<std::mutex> lock(itsMutex);

    auto it = itsConverters.find(key);
    if (it != itsConverters.end())
      return it->second;

    const std::string palette = thePaths.palette.empty() ? "{}" : readFile(thePaths.palette);
    auto conv = std::make_shared<const ColourConverter>(palette, thePaths.icc_profile);

    // Stale entries (old mtimes) are dropped by bounding the size
    if (itsConverters.size() >= 100)
      itsConverters.clear();
    itsConverters.emplace(key, conv);
    return conv;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
