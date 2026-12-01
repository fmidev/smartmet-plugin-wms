// ======================================================================
/*!
 * \brief Resolution of press palette/profile paths and a cache of colour converters
 *
 * Paths in a product are relative to the customer directory, with the shared resources
 * directory as a fallback. Absolute paths and any '..' component are rejected.
 */
// ======================================================================

#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <tuple>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
class ColourConverter;
struct Settings;

// Default output ICC profile when a product does not name one
extern const char* DEFAULT_ICC_PROFILE;

// The customer directory <root>/customers/<customer>. Throws for a customer name with '..' or
// './', as Plugin.cpp check_attack.
std::string customerRoot(const std::string& theRoot, const std::string& theCustomer);

// Join a relative path to the customer root. If the customer has no such file but the shared
// resources <root>/resources/<path> of the customer root <root>/customers/<customer> have one,
// the resources path is returned instead. Throws for an empty, absolute or '..' path.
std::string resolveCustomerPath(const std::string& theCustomerRoot, const std::string& thePath);

struct ResolvedPaths
{
  std::string palette;      // empty if the product names no palette
  std::string icc_profile;  // never empty, the default profile if the product names none
  std::string settings;     // customer switches file, empty if the product names none
  std::string names;        // press.names file, empty if the product has none
};

// Throws on bad paths. Does not check that the files exist.
ResolvedPaths resolvePaths(const std::string& theCustomerRoot, const Settings& theSettings);

// Hash of the identity (path, modification time, size) of the palette and profile files.
// Throws naming the path if a file is missing.
std::size_t filesHash(const ResolvedPaths& thePaths);

// Hash of the identity (path, modification time, size) of the press.names file; 0 without one.
// Throws naming the path if the file is missing.
std::size_t namesFileHash(const ResolvedPaths& thePaths);

// Thread safe cache keyed by paths and file modification times
class ConverterCache
{
 public:
  std::shared_ptr<const ColourConverter> get(const ResolvedPaths& thePaths);

 private:
  using Key = std::tuple<std::string, long long, long long, std::string, long long, long long>;
  std::mutex itsMutex;
  std::map<Key, std::shared_ptr<const ColourConverter>> itsConverters;
};

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
