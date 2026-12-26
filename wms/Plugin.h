// ======================================================================
/*!
 * \brief SmartMet Dali plugin
 */
// ======================================================================

#pragma once

#include "Config.h"
#include "ContourUsage.h"
#include "ParameterInfo.h"
#include "PrecontourWorker.h"
#include "Product.h"
#include "StyleSheet.h"
#include "WarnedURLs.h"
#include "press/ConverterCache.h"
#include <json/value.h>
#include <macgyver/Cache.h>
#include <macgyver/CacheStats.h>
#include <macgyver/TemplateFactory.h>
#include <spine/FileCache.h>
#include <spine/HTTP.h>
#include <spine/JsonCache.h>
#include <spine/SmartMetCache.h>
#include <spine/SmartMetPlugin.h>
#include <spine/Thread.h>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>

namespace SmartMet::Engine::Authentication
{
class Engine;
}  // namespace SmartMet::Engine::Authentication
namespace SmartMet::Engine::Avi
{
class Engine;
}  // namespace SmartMet::Engine::Avi
namespace SmartMet::Engine::Contour
{
class Engine;
}  // namespace SmartMet::Engine::Contour
namespace SmartMet::Engine::Geonames
{
class Engine;
}  // namespace SmartMet::Engine::Geonames
namespace SmartMet::Engine::Gis
{
class Engine;
}  // namespace SmartMet::Engine::Gis
namespace SmartMet::Engine::Grid
{
class Engine;
}  // namespace SmartMet::Engine::Grid
namespace SmartMet::Engine::OSM
{
class Engine;
}  // namespace SmartMet::Engine::OSM
namespace SmartMet::Engine::Observation
{
class Engine;
}  // namespace SmartMet::Engine::Observation
namespace SmartMet::Engine::Querydata
{
class Engine;
}  // namespace SmartMet::Engine::Querydata
namespace SmartMet::Engine::Satellite
{
class Engine;
}  // namespace SmartMet::Engine::Satellite
namespace SmartMet::Plugin::Dali::Gridding
{
class Gridder;
}  // namespace SmartMet::Plugin::Dali::Gridding
namespace SmartMet::Plugin::Dali
{
class State;
}  // namespace SmartMet::Plugin::Dali
namespace SmartMet::Plugin::Tiles
{
class Handler;
}  // namespace SmartMet::Plugin::Tiles
namespace SmartMet::Plugin::WMS
{
class Config;
class Handler;
}  // namespace SmartMet::Plugin::WMS
namespace SmartMet::Plugin::WMTS
{
class Handler;
}  // namespace SmartMet::Plugin::WMTS
namespace SmartMet::Spine
{
class Reactor;
}  // namespace SmartMet::Spine

namespace SmartMet
{

namespace Plugin
{
namespace Dali
{

using ImageCache = Spine::SmartMetCache;

class Plugin : public SmartMetPlugin
{
 public:
  // The cache of the JSON files (mtime checked), also used by the press blocks for their files
  Spine::JsonCache& getJsonCache() const { return itsJsonCache; }

  ~Plugin() override;
  Plugin(Spine::Reactor* theReactor, const char* theConfig);

  Plugin() = delete;
  Plugin(const Plugin& other) = delete;
  Plugin& operator=(const Plugin& other) = delete;
  Plugin(Plugin&& other) = delete;
  Plugin& operator=(Plugin&& other) = delete;

  const std::string& getPluginName() const override;
  int getRequiredAPIVersion() const override;
  bool queryIsFast(const Spine::HTTP::Request& theRequest) const override;

  // Get the engines
  const Engine::Grid::Engine* getGridEngine() const { return itsGridEngine.get(); }
  const Engine::Querydata::Engine& getQEngine() const { return *itsQEngine; }
  const Engine::Contour::Engine& getContourEngine() const { return *itsContourEngine; }
  const Engine::Gis::Engine& getGisEngine() const { return *itsGisEngine; }
#ifndef WITHOUT_OSM
  Engine::OSM::Engine* getOSMEngine() const { return itsOSMEngine.get(); }
#endif
  const Engine::Geonames::Engine& getGeoEngine() const { return *itsGeoEngine; }
  // nullptr if the engine is not loaded
  const Engine::Satellite::Engine* getSatelliteEngine() const { return itsSatelliteEngine.get(); }
  // nullptr if the engine is not loaded
  const Gridding::Gridder* getGridder() const { return itsGridder.get(); }
#ifndef WITHOUT_OBSERVATION
  Engine::Observation::Engine* getObsEngine() const { return itsObsEngine.get(); }
#endif
#ifndef WITHOUT_AVI
  Engine::Avi::Engine* getAviEngine() const { return itsAviEngine.get(); }
#endif
  // Plugin specific public API:

  const Config& getConfig() const;
  Fmi::SharedFormatter getTemplate(const std::string& theName) const;

  Json::Value getProductJson(const Spine::HTTP::Request& theRequest,
                             const State& theState,
                             const std::string& theName,
                             int stage) const;
  std::string getStyle(const std::string& theCustomer,
                       const std::string& theCSS,
                       bool theWmsFlag) const;
  std::map<std::string, std::string> getStyle(const std::string& theCustomer,
                                              const std::string& theCSS,
                                              bool theWmsFlag,
                                              const std::string& theSelector);
  std::size_t getStyleHash(const std::string& theCustomer,
                           const std::string& theCSS,
                           bool theWmsFlag) const;
  std::string searchFilePath(const std::string& theCustomer,
                             const std::string& theSubDir,
                             const std::string& theFileName,
                             bool theWmsFlag,
                             std::list<std::string>& theTestedPaths) const;
  std::string getFilter(const std::string& theCustomer,
                        const std::string& theName,
                        bool theWmsFlag) const;
  std::size_t getFilterHash(const std::string& theCustomer,
                            const std::string& theName,
                            bool theWmsFlag) const;
  std::string getMarker(const std::string& theCustomer,
                        const std::string& theName,
                        bool theWmsFlag) const;
  std::size_t getMarkerHash(const std::string& theCustomer,
                            const std::string& theName,
                            bool theWmsFlag) const;
  std::string getSymbol(const std::string& theCustomer,
                        const std::string& theName,
                        bool theWmsFlag) const;
  std::size_t getSymbolHash(const std::string& theCustomer,
                            const std::string& theName,
                            bool theWmsFlag) const;
  std::string getPattern(const std::string& theCustomer,
                         const std::string& theName,
                         bool theWmsFlag) const;
  std::size_t getPatternHash(const std::string& theCustomer,
                             const std::string& theName,
                             bool theWmsFlag) const;
  std::string getGradient(const std::string& theCustomer,
                          const std::string& theName,
                          bool theWmsFlag) const;
  std::size_t getGradientHash(const std::string& theCustomer,
                              const std::string& theName,
                              bool theWmsFlag) const;
  std::string getColorMap(const std::string& theCustomer,
                          const std::string& theName,
                          bool theWmsFlag) const;
  std::size_t getColorMapHash(const std::string& theCustomer,
                              const std::string& theName,
                              bool theWmsFlag) const;

  void formatResponse(const std::string& theSvg,
                      const std::string& theType,
                      const Spine::HTTP::Request& theRequest,
                      Spine::HTTP::Response& theResponse,
                      bool usetimer,
                      const Product& theProduct,
                      std::size_t theHash,
                      const std::string& theCustomerRoot);

  // Contouring usage statistics, nullptr if disabled
  ContourUsage* getContourUsage() const { return itsContourUsage.get(); }
  PrecontourStore* getPrecontourStore() const { return itsPrecontourStore.load(); }
  PrecontourWorker* getPrecontourWorker() const { return itsPrecontourWorkerPtr.load(); }

  // The querydata producer name of a name or an alias
  std::string resolveProducer(const std::string& theProducer) const;

  // True for the internal requests which record the recipes of forced layers
  bool isPrecontourRequest(const Spine::HTTP::Request& theRequest) const;

  std::shared_ptr<std::string> findInImageCache(std::size_t hash) const;
  void insertInImageCache(std::size_t hash, const std::shared_ptr<std::string>& data);

  static Spine::HTTP::ParamMap extractValidParameters(const Spine::HTTP::ParamMap& theParams);

  // True if the request asks not to log its errors (quiet=1)
  static bool isQuiet(const Spine::HTTP::Request& theRequest);

 private:
  friend class WMS::Handler;

  void init() override;
  void shutdown() override;

  void requestHandler(Spine::Reactor& theReactor,
                      const Spine::HTTP::Request& theRequest,
                      Spine::HTTP::Response& theResponse) override;

  void wmsQuery(Spine::Reactor& theReactor,
                State& state,
                const Spine::HTTP::Request& theRequest,
                Spine::HTTP::Response& theResponse);
  void daliQuery(Spine::Reactor& theReactor,
                 State& theState,
                 const Spine::HTTP::Request& theRequest,
                 Spine::HTTP::Response& theResponse);

  Fmi::Cache::CacheStatistics getCacheStats() const override;
  std::string resolveFilePath(const std::string& theCustomer,
                              const std::string& theSubDir,
                              const std::string& theFileName,
                              bool theWmsFlag,
                              std::list<std::string>& theTestedPaths) const;
  std::string resolveSvgPath(const std::string& theCustomer,
                             const std::string& theSubDir,
                             const std::string& theFileName,
                             bool theWmsFlag) const;

  static void print(const ParameterInfos& infos);

  // Plugin configuration
  const std::string itsModuleName;
  Config itsConfig;

  // Cache server and engine instances
  Spine::Reactor* itsReactor;
  std::shared_ptr<Engine::Grid::Engine> itsGridEngine;
  std::shared_ptr<Engine::Querydata::Engine> itsQEngine;
  std::shared_ptr<Engine::Contour::Engine> itsContourEngine;
  std::shared_ptr<Engine::Gis::Engine> itsGisEngine;
#ifndef WITHOUT_OSM
  std::shared_ptr<Engine::OSM::Engine> itsOSMEngine;
#endif
  std::shared_ptr<Engine::Satellite::Engine> itsSatelliteEngine;
  std::shared_ptr<Gridding::Gridder> itsGridder;
  std::shared_ptr<Engine::Geonames::Engine> itsGeoEngine;
  std::shared_ptr<Engine::Authentication::Engine> authEngine;
#ifndef WITHOUT_OBSERVATION
  std::shared_ptr<Engine::Observation::Engine> itsObsEngine;
#endif
#ifndef WITHOUT_AVI
  std::shared_ptr<Engine::Avi::Engine> itsAviEngine;
#endif

  // Cache templates
  Fmi::TemplateFactory itsTemplateFactory;

  // Cache files
  mutable Spine::FileCache itsFileCache;
  mutable Spine::JsonCache itsJsonCache;

  // Cache of resolved resource paths. Resolving a path probes up to four
  // candidate locations with filesystem::exists, and the ETag hash value of a
  // product resolves the path of every style sheet and symbol it uses. The
  // paths are revalidated at the same rate as the contents of the files
  // themselves, hence a resource appearing in a higher priority location is
  // used only after the revalidation interval has passed.
  struct CachedPath
  {
    std::string path;
    std::chrono::steady_clock::time_point checked;
  };
  mutable Spine::MutexType itsPathCacheMutex;
  mutable std::map<std::string, CachedPath> itsPathCache;
  const std::size_t itsPathCacheMaxSize = 10000;

  // Matches the default revalidation interval of Spine::FileCache, so a path and
  // the contents of the file behind it go stale at the same rate
  const std::chrono::steady_clock::duration itsPathCacheMaxAge = std::chrono::seconds(10);

  // Style sheet cache
  Fmi::Cache::Cache<std::size_t, StyleSheet> itsStyleSheetCache;

  // Colour converters of CMYK press products
  mutable Press::ConverterCache itsPressConverters;

  // Cache results
  mutable std::unique_ptr<ImageCache> itsImageCache;

  // Contouring usage statistics and precontouring, see docs/precontouring.md
  std::unique_ptr<ContourUsage> itsContourUsage;
  std::unique_ptr<ProducerAliases> itsProducerAliases;
  std::unique_ptr<PrecontourWorker> itsPrecontourWorker;
  std::atomic<PrecontourStore*> itsPrecontourStore{nullptr};       // null unless running
  std::atomic<PrecontourWorker*> itsPrecontourWorkerPtr{nullptr};  // null unless running
  std::string itsPrecontourToken;  // marks the internal requests for forced layers
  void initPrecontouring();
  std::optional<CrsVariant> precontourCRS(const std::string& theName) const;
  bool requestPrecontour(const std::string& theLayer, const std::string& theCRS);

  // WMS handler (owns WMS configuration and state)
  std::unique_ptr<WMS::Handler> itsWMSHandler;
  WMS::Config* itsWMSConfig = nullptr;  // non-owning pointer into itsWMSHandler

  // WMTS handler (shares WMS layer registry via itsWMSConfig)
  std::unique_ptr<WMTS::Handler> itsWMTSHandler;

  // OGC API - Tiles handler (shares WMS layer registry via itsWMSConfig)
  std::unique_ptr<Tiles::Handler> itsTilesHandler;

  // URLs which have already generated a warning or qid duplicates or on some other problem. We do
  // not wish to fill the logs with the same warnings again and again.
  WarnedURLs itsWarnedURLs;

};  // class Plugin

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
