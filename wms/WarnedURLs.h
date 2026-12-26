// ======================================================================
/*!
 * \brief Names of the products whose configuration errors have already been logged
 *
 * Shared by all the request threads.
 */
// ======================================================================

#pragma once

#include <mutex>
#include <set>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class WarnedURLs
{
 public:
  bool contains(const std::string& theName) const
  {
    std::lock_guard<std::mutex> lock(itsMutex);
    return itsNames.find(theName) != itsNames.end();
  }

  // Returns true if the name was not known before
  bool insert(const std::string& theName)
  {
    std::lock_guard<std::mutex> lock(itsMutex);
    return itsNames.insert(theName).second;
  }

 private:
  mutable std::mutex itsMutex;
  std::set<std::string> itsNames;
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
