// ======================================================================
/*!
 * \brief Implementation of Config
 */
// ======================================================================

#include "Config.h"
#include <boost/algorithm/string.hpp>
#include <macgyver/Exception.h>
#include <macgyver/StringConversion.h>
#include <spine/ConfigTools.h>
#include <spine/Exceptions.h>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <thread>
#include <utility>

using std::string;

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
// Parse a thread count given as an absolute number or as "NN%" of the number of cores.
// The result is always clamped to the number of cores (never more threads than cores).
unsigned int parse_threads(const std::string& str)
{
  try
  {
    unsigned int max_threads = std::max(1U, std::thread::hardware_concurrency());

    unsigned int num = 0;
    if (!boost::algorithm::ends_with(str, "%"))
      num = Fmi::stoi(str);
    else
    {
      auto percent = Fmi::stoi(str.substr(0, str.size() - 1));
      if (percent <= 0)
        return 0;  // disabled
      num = std::max(1U, max_threads * static_cast<unsigned int>(percent) / 100);
    }

    return std::min(num, max_threads);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to parse thread setting").addParameter("Threads", str);
  }
}

// Read a thread-count setting that may be given as an integer or as a "NN%" string.
unsigned int parse_threads(const libconfig::Config& config, const char* name)
{
  if (!config.exists(name))
    return 0;

  const auto& value = config.lookup(name);
  if (value.getType() == libconfig::Setting::TypeString)
    return parse_threads(std::string(static_cast<const char*>(value)));

  int num = value;
  unsigned int max_threads = std::max(1U, std::thread::hardware_concurrency());
  return std::min(static_cast<unsigned int>(std::max(0, num)), max_threads);
}

// Read a floating point setting which may also be given as an integer
void lookup_number(const libconfig::Config& config, const char* name, double& value)
{
  if (!config.exists(name))
    return;
  const auto& setting = config.lookup(name);
  switch (setting.getType())
  {
    case libconfig::Setting::TypeInt:
      value = static_cast<int>(setting);
      break;
    case libconfig::Setting::TypeInt64:
      value = static_cast<double>(static_cast<long long>(setting));
      break;
    case libconfig::Setting::TypeFloat:
      value = static_cast<double>(setting);
      break;
    default:
      throw Fmi::Exception(BCP, "Setting must be a number").addParameter("Setting", name);
  }
}

// Read the precontour settings, see docs/precontouring.md
void parse_precontour(const libconfig::Config& config, PrecontourSettings& settings)
{
  try
  {
    config.lookupValue("precontour.statistics", settings.statistics);
    config.lookupValue("precontour.statistics_max_recipes", settings.max_recipes);
    config.lookupValue("precontour.statistics_half_life", settings.half_life);
    lookup_number(config, "precontour.leadtime_coverage", settings.leadtime_coverage);
    if (settings.leadtime_coverage <= 0 || settings.leadtime_coverage > 1)
      throw Fmi::Exception(BCP, "precontour.leadtime_coverage must be in the range (0,1]");
    if (settings.half_life == 0)
      throw Fmi::Exception(BCP, "precontour.statistics_half_life must be positive");

    config.lookupValue("precontour.native_grid", settings.native_grid);
    config.lookupValue("precontour.enabled", settings.enabled);
    config.lookupValue("precontour.threads", settings.threads);
    Spine::lookupSizeSetting(config, settings.max_memory, "precontour.max_memory");
    lookup_number(config, "precontour.score_threshold", settings.score_threshold);
    config.lookupValue("precontour.max_recipes_per_producer", settings.max_recipes_per_producer);
    config.lookupValue("precontour.interval", settings.interval);
    lookup_number(config, "precontour.max_load", settings.max_load);

    if (settings.threads == 0)
      throw Fmi::Exception(BCP, "precontour.threads must be positive");
    if (settings.interval == 0)
      throw Fmi::Exception(BCP, "precontour.interval must be positive");

    if (config.exists("precontour.crs.default"))
    {
      const auto& crs = config.lookup("precontour.crs.default");
      if (!crs.isArray())
        throw Fmi::Exception(BCP, "precontour.crs.default must be an array of strings");
      settings.crs_default.clear();
      for (int i = 0; i < crs.getLength(); i++)
        settings.crs_default.emplace_back(static_cast<const char*>(crs[i]));
    }
    lookup_number(config, "precontour.crs.threshold", settings.crs_threshold);

    if (config.exists("precontour.force"))
    {
      const auto& force = config.lookup("precontour.force");
      if (!force.isList())
        throw Fmi::Exception(BCP, "precontour.force must be a list of groups");
      for (int i = 0; i < force.getLength(); i++)
      {
        const auto& item = force[i];
        PrecontourSettings::ForcedLayer forced;
        if (!item.lookupValue("layer", forced.layer) || forced.layer.empty())
          throw Fmi::Exception(BCP, "precontour.force items must have a layer name");
        if (item.exists("crs"))
        {
          const auto& crs = item.lookup("crs");
          if (!crs.isArray())
            throw Fmi::Exception(BCP, "precontour.force crs must be an array of strings")
                .addParameter("Layer", forced.layer);
          for (int j = 0; j < crs.getLength(); j++)
            forced.crs.emplace_back(static_cast<const char*>(crs[j]));
        }
        settings.force.push_back(std::move(forced));
      }
    }

    config.lookupValue("precontour.triggered.enabled", settings.triggered.enabled);
    config.lookupValue("precontour.triggered.queue", settings.triggered.queue);
    if (settings.triggered.queue == 0)
      throw Fmi::Exception(BCP, "precontour.triggered.queue must be positive");
    if (config.exists("precontour.triggered.producers"))
    {
      const auto& producers = config.lookup("precontour.triggered.producers");
      if (!producers.isArray())
        throw Fmi::Exception(BCP, "precontour.triggered.producers must be an array of strings");
      for (int i = 0; i < producers.getLength(); i++)
        settings.triggered.producers.insert(static_cast<const char*>(producers[i]));
    }

    config.lookupValue("precontour.disk.enabled", settings.disk.enabled);
    config.lookupValue("precontour.disk.path", settings.disk.path);
    Spine::lookupSizeSetting(config, settings.disk.max_size, "precontour.disk.max_size");
    config.lookupValue("precontour.disk.max_age", settings.disk.max_age);
    Spine::lookupSizeSetting(config, settings.disk.min_free, "precontour.disk.min_free");
    config.lookupValue("precontour.disk.cleanup_interval", settings.disk.cleanup_interval);
    if (settings.disk.enabled)
    {
      if (settings.disk.path.empty() || settings.disk.path == "/")
        throw Fmi::Exception(BCP, "precontour.disk.path must be a dedicated directory");
      if (settings.disk.max_age == 0)
        throw Fmi::Exception(BCP, "precontour.disk.max_age must be positive");
      if (settings.disk.cleanup_interval == 0)
        throw Fmi::Exception(BCP, "precontour.disk.cleanup_interval must be positive");
    }

    if (config.exists("precontour.producers"))
    {
      const auto& producers = config.lookup("precontour.producers");
      if (!producers.isGroup())
        throw Fmi::Exception(BCP, "precontour.producers must be a group");
      for (int i = 0; i < producers.getLength(); i++)
      {
        const auto& producer = producers[i];
        bool enabled = settings.enabled;
        producer.lookupValue("enabled", enabled);
        settings.producers[producer.getName()] = enabled;
      }
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to parse the precontour settings");
  }
}

}  // namespace
// ----------------------------------------------------------------------
/*!
 * \brief Constructor
 */
// ----------------------------------------------------------------------

Config::Config(const string& configfile)
{
  if (configfile.empty())
    return;

  try
  {
    // Enable sensible relative include paths
    std::filesystem::path p = configfile;
    p.remove_filename();
    itsConfig.setIncludeDir(p.c_str());

    itsConfig.readFile(configfile.c_str());
    Spine::expandVariables(itsConfig);

    // required parameters
    std::string root = itsConfig.lookup("root");
    std::string wmsroot = itsConfig.lookup("wms.root");
    itsRootDirectory = root;
    itsWmsRootDirectory = wmsroot;

    // optional parameters
    itsConfig.lookupValue("url", itsDefaultUrl);
    itsConfig.lookupValue("model", itsDefaultModel);
    itsConfig.lookupValue("language", itsDefaultLanguage);

    {
      std::string langs;
      itsConfig.lookupValue("languages", langs);
      boost::algorithm::split(itsLanguages, langs, boost::is_any_of(","));
      itsLanguages.insert(itsDefaultLanguage);
    }

    itsConfig.lookupValue("primaryForecastSource", itsPrimaryForecastSource);

    itsConfig.lookupValue("template", itsDefaultTemplate);
    itsConfig.lookupValue("templatedir", itsTemplateDirectory);
    itsConfig.lookupValue("customer", itsDefaultCustomer);

    itsConfig.lookupValue("css_cache_size", itsStyleSheetCacheSize);
    itsConfig.lookupValue("flash_expiration_seconds", itsFlashExpirationSeconds);
    itsConfig.lookupValue("flash_data_latency_seconds", itsFlashDataLatencySeconds);
    itsConfig.lookupValue("observation_expiration_seconds", itsObservationExpirationSeconds);
    itsConfig.lookupValue("observation_data_latency_seconds", itsObservationDataLatencySeconds);

    itsConfig.lookupValue("cache.directory", itsFilesystemCacheDirectory);

    itsMaxMemoryCacheSize =
        Spine::lookupSizeSetting(itsConfig, "cache.memory_bytes", itsMaxMemoryCacheSize);
    itsMaxFilesystemCacheSize =
        Spine::lookupSizeSetting(itsConfig, "cache.filesystem_bytes", itsMaxFilesystemCacheSize);

    itsConfig.lookupValue("max_image_size", itsMaxImageSize);
    itsConfig.lookupValue("max_animation_frames", itsMaxAnimationFrames);
    itsMaxAnimationMemory =
        Spine::lookupSizeSetting(itsConfig, "max_animation_memory_bytes", itsMaxAnimationMemory);
    itsConfig.lookupValue("wms.max_layers", itsMaxWMSLayers);
    itsConfig.lookupValue("wmts.tile_width", itsWmtsTileWidth);
    itsConfig.lookupValue("wmts.tile_height", itsWmtsTileHeight);
    itsConfig.lookupValue("featureinfo.location_search_radius", itsFeatureInfoSearchRadius);

    itsConfig.lookupValue("heatmap.max_points", itsMaxHeatmapPoints);

    // Trax contouring worker pool size: absolute count or "NN%" of cores, capped to cores.
    itsContourWorkerThreads = parse_threads(itsConfig, "contour.worker_threads");

    parse_precontour(itsConfig, itsPrecontour);

    itsConfig.lookupValue("wms.url", itsWmsUrl);
    itsConfig.lookupValue("wmts.url", itsWmtsUrl);
    itsConfig.lookupValue("tiles.url", itsTilesUrl);
    itsConfig.lookupValue("wms.quiet", itsQuiet);

#ifndef WITHOUT_AUTHENTICATION
    itsConfig.lookupValue("authenticate", itsAuthenticate);
#endif

#ifndef WITHOUT_OBSERVATION
    itsConfig.lookupValue("observation_disabled", itsObsEngineDisabled);
#endif
    itsConfig.lookupValue("gridengine_disabled", itsGridEngineDisabled);
    itsConfig.lookupValue("press.enabled", itsPressEnabled);

    // Named texts for press textblock layers: press.texts.<name> = { path = ""; encoding = ""; }
    if (itsConfig.exists("press.texts"))
    {
      const auto& texts = itsConfig.lookup("press.texts");
      if (!texts.isGroup())
        throw Fmi::Exception::Trace(BCP, "Configuration error!")
            .addParameter("Configuration file", configfile)
            .addDetail("Configured value of 'press.texts' must be a group");

      const std::filesystem::path configdir = std::filesystem::path(configfile).parent_path();
      for (int i = 0; i < texts.getLength(); ++i)
      {
        const auto& setting = texts[i];
        const std::string name = setting.getName();
        PressText text;
        if (!setting.isGroup() || !setting.lookupValue("path", text.path) || text.path.empty())
          throw Fmi::Exception::Trace(BCP, "Configuration error!")
              .addParameter("Configuration file", configfile)
              .addDetail("press.texts." + name + " must be a group with a path");
        setting.lookupValue("encoding", text.encoding);
        if (text.encoding != "UTF-8" && text.encoding != "ISO-8859-1")
          throw Fmi::Exception::Trace(BCP, "Configuration error!")
              .addParameter("Configuration file", configfile)
              .addDetail("press.texts." + name + ".encoding must be UTF-8 or ISO-8859-1");
        std::filesystem::path path = text.path;
        if (path.is_relative())
          path = configdir / path;
        text.path = path.string();
        itsPressTexts[name] = text;
      }
    }

    // Default templates for various types

    {
      const auto& templates = itsConfig.lookup("templates");
      if (!templates.isGroup())
      {
        throw Fmi::Exception::Trace(BCP, "Configuration error!")
            .addParameter("Configuration file", configfile)
            .addDetail("Configured value of 'templates' must be a group");
      }

      for (int i = 0; i < templates.getLength(); ++i)
      {
        const auto& setting = templates[i];
        std::string name = setting.getName();
        std::string value = setting;
        itsDefaultTemplates[name] = value;
      }
    }

    // Default precisions for various layers

    if (itsConfig.exists("precision"))
    {
      const auto& precisions = itsConfig.lookup("precision");
      if (!precisions.isGroup())
      {
        throw Fmi::Exception::Trace(BCP, "Configuration error!")
            .addParameter("Configuration file", configfile)
            .addDetail("Configured value of 'precisions' must be a group");
      }

      for (int i = 0; i < precisions.getLength(); ++i)
      {
        const auto& setting = precisions[i];
        std::string name = setting.getName();
        double value = setting;
        itsDefaultPrecisions[name] = value;
      }
    }

    // Optional unit conversion definitions

    if (itsConfig.exists("unit_conversion"))
    {
      const auto& conversions = itsConfig.lookup("unit_conversion");
      if (!conversions.isGroup())
      {
        throw Fmi::Exception::Trace(BCP, "Configuration error!")
            .addParameter("Configuration file", configfile)
            .addDetail("Configured value of 'unit_conversions' must be an array");
      }
      for (int i = 0; i < conversions.getLength(); ++i)
      {
        const auto& conversion = conversions[i];
        if (!conversion.isGroup())
        {
          throw Fmi::Exception::Trace(BCP, "Configuration error!")
              .addParameter("Configuration file", configfile)
              .addDetail(
                  "Configured value of a unit_conversion must be a group containing "
                  "multiplier/offset");
        }

        UnitConversion uconversion;  // initialized to 1*x+0
        conversion.lookupValue("multiplier", uconversion.multiplier);
        conversion.lookupValue("offset", uconversion.offset);
        itsUnitConversionMap[conversion.getName()] = uconversion;
      }
    }

    // Store array of SVG attribute names into a set for looking up valid names
    {
      const auto& attributes = itsConfig.lookup("regular_attributes");
      if (!attributes.isArray())
      {
        throw Fmi::Exception::Trace(BCP, "Configuration error!")
            .addParameter("Configuration file", configfile)
            .addDetail("Configured value of 'regular_attributes' must be an array");
      }
      for (int i = 0; i < attributes.getLength(); ++i)
        itsRegularAttributes.insert(attributes[i]);
    }

    {
      const auto& attributes = itsConfig.lookup("presentation_attributes");
      if (!attributes.isArray())
      {
        throw Fmi::Exception::Trace(BCP, "Configuration error!")
            .addParameter("Configuration file", configfile)
            .addDetail("Configured value of 'presentation_attributes' must be an array");
      }

      for (int i = 0; i < attributes.getLength(); ++i)
        itsPresentationAttributes.insert(attributes[i]);
    }

    // Optional list of element names allowed in tag layers
    if (itsConfig.exists("allowed_tags"))
    {
      const auto& tags = itsConfig.lookup("allowed_tags");
      if (!tags.isArray())
      {
        throw Fmi::Exception::Trace(BCP, "Configuration error!")
            .addParameter("Configuration file", configfile)
            .addDetail("Configured value of 'allowed_tags' must be an array");
      }
      for (int i = 0; i < tags.getLength(); ++i)
        itsAllowedTags.insert(tags[i]);
      itsAllowedTagsConfigured = true;
    }
  }

  catch (...)
  {
    Spine::Exceptions::handle("WMS plugin");
  }
}

// ----------------------------------------------------------------------
/*
 * Accessors
 */
// ----------------------------------------------------------------------

const std::string& Config::defaultUrl() const
{
  return itsDefaultUrl;
}
const std::string& Config::defaultModel() const
{
  return itsDefaultModel;
}
const std::string& Config::defaultLanguage() const
{
  return itsDefaultLanguage;
}
const std::set<std::string>& Config::languages() const
{
  return itsLanguages;
}
const std::string& Config::defaultTemplate() const
{
  return itsDefaultTemplate;
}
const std::string& Config::defaultCustomer() const
{
  return itsDefaultCustomer;
}
const std::string& Config::primaryForecastSource() const
{
  return itsPrimaryForecastSource;
}
const std::string& Config::templateDirectory() const
{
  return itsTemplateDirectory;
}
const std::string& Config::rootDirectory(bool theWmsFlag) const
{
  if (theWmsFlag)
    return itsWmsRootDirectory;
  return itsRootDirectory;
}
const std::string& Config::filesystemCacheDirectory() const
{
  return itsFilesystemCacheDirectory;
}
const std::set<std::string>& Config::regularAttributes() const
{
  return itsRegularAttributes;
}
const std::set<std::string>& Config::presentationAttributes() const
{
  return itsPresentationAttributes;
}

bool Config::isValidAttribute(const std::string& theName) const
{
  try
  {
    return (itsRegularAttributes.find(theName) != itsRegularAttributes.end() ||
            itsPresentationAttributes.find(theName) != itsPresentationAttributes.end());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Test whether a tag layer may generate the given SVG element
 *
 * The element name of a tag layer may come from the query string and is printed
 * into the SVG as such. If setting 'allowed_tags' is configured, only the listed
 * names are allowed. Otherwise the default is to allow the graphical SVG elements
 * and the filter primitives (feBlend, feGaussianBlur, ...), but no scripts, foreign
 * objects, links, animations or style elements.
 */
// ----------------------------------------------------------------------

bool Config::isAllowedTag(const std::string& theName) const
{
  if (itsAllowedTagsConfigured)
    return itsAllowedTags.find(theName) != itsAllowedTags.end();

  static const std::set<std::string> default_tags = {
      "circle",  "clipPath", "defs",           "desc",   "ellipse", "filter", "g",
      "image",   "line",     "linearGradient", "marker", "mask",    "path",   "pattern",
      "polygon", "polyline", "radialGradient", "rect",   "stop",    "svg",    "switch",
      "symbol",  "text",     "textPath",       "title",  "tspan",   "use"};

  if (default_tags.find(theName) != default_tags.end())
    return true;

  return theName.size() > 2 && theName.compare(0, 2, "fe") == 0 &&
         std::all_of(
             theName.begin(), theName.end(), [](unsigned char c) { return std::isalpha(c) != 0; });
}

std::string Config::defaultTemplate(const std::string& theType) const
{
  auto pos = itsDefaultTemplates.find(theType);
  if (pos != itsDefaultTemplates.end())
    return pos->second;

  pos = itsDefaultTemplates.find("default");
  if (pos != itsDefaultTemplates.end())
    return pos->second;

  // Backward compatibility in case the settings are missing
  return "svg";
}

double Config::defaultPrecision(const std::string& theType, const std::string& theName) const
{
  auto it = itsDefaultPrecisions.find(theType);
  if (it != itsDefaultPrecisions.end())
    return it->second;

  it = itsDefaultPrecisions.find(theName);
  if (it != itsDefaultPrecisions.end())
    return it->second;

  it = itsDefaultPrecisions.find("default");
  if (it != itsDefaultPrecisions.end())
    return it->second;

  // default precision is one decimal
  return 1.0;
}

Config::UnitConversion Config::unitConversion(const std::string& theUnitConversion) const
{
  auto pos = itsUnitConversionMap.find(theUnitConversion);
  if (pos == itsUnitConversionMap.end())
    throw Fmi::Exception(BCP, "Unknown unit conversion '" + theUnitConversion + "'");
  return pos->second;
}

const std::string& Config::wmsUrl() const
{
  return itsWmsUrl;
}
const std::string& Config::wmtsUrl() const
{
  return itsWmtsUrl;
}
const std::string& Config::tilesUrl() const
{
  return itsTilesUrl;
}
unsigned long long Config::maxMemoryCacheSize() const
{
  return itsMaxMemoryCacheSize;
}
unsigned long long Config::maxFilesystemCacheSize() const
{
  return itsMaxFilesystemCacheSize;
}

unsigned int Config::styleSheetCacheSize() const
{
  return itsStyleSheetCacheSize;
}

unsigned int Config::flashExpirationSeconds() const
{
  return itsFlashExpirationSeconds;
}

unsigned int Config::flashDataLatencySeconds() const
{
  return itsFlashDataLatencySeconds;
}

unsigned int Config::observationExpirationSeconds() const
{
  return itsObservationExpirationSeconds;
}

unsigned int Config::observationDataLatencySeconds() const
{
  return itsObservationDataLatencySeconds;
}

bool Config::quiet() const
{
  return itsQuiet;
}

unsigned int Config::maxImageSize() const
{
  return itsMaxImageSize;
}

unsigned int Config::maxAnimationFrames() const
{
  return itsMaxAnimationFrames;
}

unsigned long long Config::maxAnimationMemory() const
{
  return itsMaxAnimationMemory;
}

unsigned int Config::maxWMSLayers() const
{
  return itsMaxWMSLayers;
}

unsigned int Config::wmtsTileWidth() const
{
  return itsWmtsTileWidth;
}

unsigned int Config::wmtsTileHeight() const
{
  return itsWmtsTileHeight;
}

double Config::featureInfoSearchRadius() const
{
  return itsFeatureInfoSearchRadius;
}

unsigned Config::maxHeatmapPoints() const
{
  return itsMaxHeatmapPoints;
}

#ifndef WITHOUT_AUTHENTICATION
bool Config::authenticate() const
{
  return itsAuthenticate;
}
#endif

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet

// ======================================================================
