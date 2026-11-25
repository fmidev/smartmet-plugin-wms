#include "press/Names.h"
#include "Config.h"
#include "State.h"
#include "press/ConverterCache.h"
#include "press/Settings.h"
#include <json/json.h>
#include <macgyver/Exception.h>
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
NameOverridesMap loadNameOverrides(const std::string& thePath)
{
  try
  {
    std::ifstream in(thePath, std::ios::binary);
    if (!in)
      throw Fmi::Exception(BCP, "Failed to open the press names file");
    std::ostringstream text;
    text << in.rdbuf();

    Json::Value json;
    Json::Reader reader;
    if (!reader.parse(text.str(), json))
      throw Fmi::Exception(BCP, "Failed to parse the press names file")
          .addParameter("Message", reader.getFormattedErrorMessages());
    return parseNameOverridesMap(json);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Reading press.names failed").addParameter("Path", thePath);
  }
}

const NameOverridesMap* nameOverrides(const State& theState)
{
  try
  {
    const auto* settings = theState.pressSettings();
    if (settings == nullptr)
      return nullptr;
    if (settings->names_file.empty())
      return settings->names.empty() ? nullptr : &settings->names;

    if (!theState.pressNames())
    {
      const auto root = customerRoot(theState.getConfig().rootDirectory(theState.useWms()),
                                     theState.getCustomer());
      const auto path = resolveCustomerPath(root, settings->names_file);
      auto loaded = std::make_shared<LoadedNames>();
      loaded->map = loadNameOverrides(path);
      theState.pressNames(std::move(loaded));
    }
    return &theState.pressNames()->map;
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
