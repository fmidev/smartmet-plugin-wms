// ======================================================================
/*!
 * \brief Configuration file API
 */
// ======================================================================

#pragma once

#include <libconfig.h++>
#include <map>
#include <set>
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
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

  // Contouring usage statistics for precontouring, see docs/precontouring.md
  bool precontourStatistics() const { return itsPrecontourStatistics; }
  unsigned int precontourMaxRecipes() const { return itsPrecontourMaxRecipes; }
  unsigned int precontourHalfLife() const { return itsPrecontourHalfLife; }
  double precontourLeadtimeCoverage() const { return itsPrecontourLeadtimeCoverage; }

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
  unsigned int itsFlashExpirationSeconds = 30;   // Expires for frames with open flash windows
  unsigned int itsFlashDataLatencySeconds = 120;  // flash windows ending earlier are closed
  unsigned int itsObservationExpirationSeconds = 60;  // Expires for frames with open observation windows
  unsigned int itsObservationDataLatencySeconds = 10800;  // observation windows ending earlier are closed

  unsigned int itsMaxImageSize = 20 * 1024 * 1024;  // 20M pixels
  unsigned int itsMaxAnimationFrames = 400;
  unsigned long long itsMaxAnimationMemory = 512ULL * 1024 * 1024;
  unsigned int itsMaxWMSLayers = 10;  // no more than 10 layers, ddos protection
  unsigned itsMaxHeatmapPoints = 2000 * 2000;
  unsigned int itsWmtsTileWidth = 1024;
  unsigned int itsWmtsTileHeight = 1024;
  double itsFeatureInfoSearchRadius = 50;  // km; 0 disables place-name lookup

  unsigned int itsContourWorkerThreads = 0;  // Trax worker pool size (0 = disabled)
  bool itsPrecontourStatistics = true;          // record contouring usage statistics
  unsigned int itsPrecontourMaxRecipes = 2000;  // max number of recipes tracked
  unsigned int itsPrecontourHalfLife = 3600;    // half life of the statistics in seconds
  double itsPrecontourLeadtimeCoverage = 0.95;  // fraction of requests the lead times cover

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
