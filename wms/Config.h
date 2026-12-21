// ======================================================================
/*!
 * \brief Configuration file API
 */
// ======================================================================

#pragma once

#include <cstddef>
#include <libconfig.h++>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
struct PrecontourSettings
{
  // Usage statistics
  bool statistics = true;           // record contouring usage statistics
  unsigned int max_recipes = 2000;  // max number of recipes tracked
  unsigned int half_life = 3600;    // half life of the statistics in seconds
  double leadtime_coverage = 0.95;  // fraction of requests the lead times cover

  // Contour grid data in its native grid instead of a grid resampled for the request.
  // Applies to all grid producers whether precontoured or not, see docs/precontouring.md.
  bool native_grid = true;

  // Precontouring
  bool enabled = false;                   // global default
  std::map<std::string, bool> producers;  // producer specific overrides
  unsigned int threads = 2;               // contouring threads
  std::size_t max_memory = 4ULL << 30;    // memory store budget in bytes
  double score_threshold = 1.0;           // seconds of contouring per hour
  unsigned int max_recipes_per_producer = 50;
  unsigned int interval = 60;  // seconds between selection rounds
  double max_load = 0;         // load average limit, 0 = number of cores

  // Spatial references: selected recipes are precontoured in the default ones, others
  // only if their own score exceeds the threshold (seconds of contouring per hour)
  std::vector<std::string> crs_default{"EPSG:3857"};
  double crs_threshold = 1.0;

  // Layers always precontoured, in the listed spatial references or the default ones
  struct ForcedLayer
  {
    std::string layer;  // WMS layer name
    std::vector<std::string> crs;
  };
  std::vector<ForcedLayer> force;

  // Optional disk store reused after restarts
  struct Disk
  {
    bool enabled = false;
    std::string path = "/var/cache/smartmet/precontour";
    std::size_t max_size = 50UL * 1024 * 1024 * 1024;
    unsigned int max_age = 86400;  // seconds
    std::size_t min_free = 10UL * 1024 * 1024 * 1024;
    unsigned int cleanup_interval = 300;  // seconds
  };
  Disk disk;

  // Request triggered contouring: a request finding nothing stored queues the full grid
  // contours of its field, so that later requests find them. Never written to disk.
  struct Triggered
  {
    bool enabled = false;
    std::set<std::string> producers;  // empty: all producers
    unsigned int queue = 8;           // max queued jobs, further requests contour their tiles
  };
  Triggered triggered;

  bool triggeredEnabled(const std::string& theProducer) const
  {
    return triggered.enabled &&
           (triggered.producers.empty() || triggered.producers.count(theProducer) > 0);
  }

  bool producerEnabled(const std::string& theProducer) const
  {
    auto pos = producers.find(theProducer);
    return (pos != producers.end() ? pos->second : enabled);
  }

  // True if any producer may be precontoured
  bool anyEnabled() const
  {
    if (enabled || !force.empty() || triggered.enabled)
      return true;
    for (const auto& producer : producers)
      if (producer.second)
        return true;
    return false;
  }
};

class Config
{
 public:
  struct UnitConversion
  {
    double multiplier = 1;
    double offset = 0;
  };

  ~Config() = default;
  explicit Config(const std::string& configfile);

  Config() = delete;
  Config(const Config& other) = delete;
  Config& operator=(const Config& other) = delete;
  Config(Config&& other) = delete;
  Config& operator=(Config&& other) = delete;

  const std::string& defaultUrl() const;
  const std::string& defaultTemplate() const;
  const std::string& defaultCustomer() const;
  const std::string& defaultModel() const;
  const std::string& defaultLanguage() const;
  const std::set<std::string>& languages() const;

  const std::string& templateDirectory() const;
  const std::string& primaryForecastSource() const;

  const std::set<std::string>& regularAttributes() const;
  const std::set<std::string>& presentationAttributes() const;
  bool isValidAttribute(const std::string& theName) const;
  bool isAllowedTag(const std::string& theName) const;

  const std::string& wmsUrl() const;
  const std::string& wmtsUrl() const;
  const std::string& tilesUrl() const;

  const std::string& rootDirectory(bool theWmsFlag) const;

  unsigned long long maxMemoryCacheSize() const;
  unsigned long long maxFilesystemCacheSize() const;
  unsigned int styleSheetCacheSize() const;
  unsigned int flashExpirationSeconds() const;
  unsigned int flashDataLatencySeconds() const;
  unsigned int observationExpirationSeconds() const;
  unsigned int observationDataLatencySeconds() const;

  unsigned int maxImageSize() const;
  unsigned int maxAnimationFrames() const;
  unsigned long long maxAnimationMemory() const;
  unsigned int maxWMSLayers() const;

  // Tile dimensions for WMTS and OGC API - Tiles responses (default 1024×1024).
  unsigned int wmtsTileWidth() const;
  unsigned int wmtsTileHeight() const;

  // GetFeatureInfo names the clicked point via the geonames engine; nearest
  // place search radius in kilometers (featureinfo.location_search_radius,
  // 0 disables the lookup).
  double featureInfoSearchRadius() const;

  const std::string& filesystemCacheDirectory() const;

  unsigned maxHeatmapPoints() const;

  // Size of the process-wide Trax contouring worker pool (0 = disabled). Capped to the number
  // of cores. Configured via "contour.worker_threads" (absolute count or "NN%" of cores).
  unsigned int contourWorkerThreads() const { return itsContourWorkerThreads; }

  // Precontouring and its usage statistics, see docs/precontouring.md
  const PrecontourSettings& precontour() const { return itsPrecontour; }

  const libconfig::Config& getConfig() const { return itsConfig; }
  bool quiet() const;

  std::string defaultTemplate(const std::string& theType) const;

  double defaultPrecision(const std::string& theType, const std::string& theName) const;

  UnitConversion unitConversion(const std::string& theUnitConversion) const;

#ifndef WITHOUT_AUTHENTICATION
  bool authenticate() const;
#endif

#ifndef WITHOUT_OBSERVATION
  bool obsEngineDisabled() const { return itsObsEngineDisabled; }
#endif
  bool gridEngineDisabled() const { return itsGridEngineDisabled; }

  // Press (newspaper) products are served only when press.enabled = true
  bool pressEnabled() const { return itsPressEnabled; }

  // Named server side texts of press textblock layers, from press.texts
  struct PressText
  {
    std::string path;
    std::string encoding = "UTF-8";  // UTF-8 or ISO-8859-1
  };
  const std::map<std::string, PressText>& pressTexts() const { return itsPressTexts; }

 private:
  libconfig::Config itsConfig;
  std::string itsDefaultUrl = "/dali";
  std::string itsDefaultTemplate = "svg";
  std::string itsDefaultCustomer = "fmi";
  std::string itsDefaultModel = "pal_skandinavia";
  std::string itsDefaultLanguage = "en";
  std::string itsPrimaryForecastSource = "querydata";
  std::set<std::string> itsLanguages;

  std::string itsTemplateDirectory = "/usr/share/smartmet/wms";
  std::string itsRootDirectory;

  std::string itsFilesystemCacheDirectory = "/var/smartmet/imagecache";

  unsigned long long itsMaxMemoryCacheSize = 104857600;      // 100 MB
  unsigned long long itsMaxFilesystemCacheSize = 209715200;  // 200 MB
  unsigned int itsStyleSheetCacheSize = 1000;                // 1000 objects
  unsigned int itsFlashExpirationSeconds = 30;    // Expires for frames with open flash windows
  unsigned int itsFlashDataLatencySeconds = 120;  // flash windows ending earlier are closed
  unsigned int itsObservationExpirationSeconds =
      60;  // Expires for frames with open observation windows
  unsigned int itsObservationDataLatencySeconds =
      10800;  // observation windows ending earlier are closed

  unsigned int itsMaxImageSize = 20 * 1024 * 1024;  // 20M pixels
  unsigned int itsMaxAnimationFrames = 400;
  unsigned long long itsMaxAnimationMemory = 512ULL * 1024 * 1024;
  unsigned int itsMaxWMSLayers = 10;  // no more than 10 layers, ddos protection
  unsigned itsMaxHeatmapPoints = 2000 * 2000;
  unsigned int itsWmtsTileWidth = 1024;
  unsigned int itsWmtsTileHeight = 1024;
  double itsFeatureInfoSearchRadius = 50;  // km; 0 disables place-name lookup

  unsigned int itsContourWorkerThreads = 0;  // Trax worker pool size (0 = disabled)
  PrecontourSettings itsPrecontour;

  std::string itsWmsUrl = "/wms";
  std::string itsWmtsUrl = "/wmts";
  std::string itsTilesUrl = "/tiles";
  std::string itsWmsRootDirectory;

  std::set<std::string> itsRegularAttributes;
  std::set<std::string> itsPresentationAttributes;

  // Element names allowed in tag layers. If not configured, a default list is used.
  bool itsAllowedTagsConfigured = false;
  std::set<std::string> itsAllowedTags;

  std::map<std::string, std::string> itsDefaultTemplates;  // data type to template name

  std::map<std::string, double> itsDefaultPrecisions;  // path precision for SVG etc

  bool itsQuiet = false;

#ifndef WITHOUT_AUTHENTICATION
  bool itsAuthenticate = true;
#endif

#ifndef WITHOUT_OBSERVATION
  bool itsObsEngineDisabled = false;
#endif
  bool itsGridEngineDisabled = false;
  bool itsPressEnabled = false;
  std::map<std::string, PressText> itsPressTexts;

  std::map<std::string, UnitConversion> itsUnitConversionMap;

};  // class Config

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet

// ======================================================================
