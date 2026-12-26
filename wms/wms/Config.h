// ======================================================================
/*!
 * \brief Configuration file API for WMS
 */
// ======================================================================

#pragma once

#include "../ogc/Layer.h"
#include "../ogc/LayerConfig.h"
#include "../ogc/LayerHierarchy.h"
#include "../ogc/LayerProxy.h"
#include "../ogc/LegendGraphicSettings.h"
#include "../ogc/SupportedReference.h"
#include <ctpp2/CDT.hpp>
#include <json/value.h>
#include <macgyver/AtomicSharedPtr.h>
#include <macgyver/Cache.h>
#include <macgyver/DateTime.h>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace Fmi
{
class AsyncTask;
}  // namespace Fmi
namespace SmartMet::Engine::Gis
{
class Engine;
}  // namespace SmartMet::Engine::Gis
namespace SmartMet::Engine::Grid
{
class Engine;
}  // namespace SmartMet::Engine::Grid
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
class Config;
}  // namespace SmartMet::Plugin::Dali
namespace SmartMet::Spine::HTTP
{
class Request;
}  // namespace SmartMet::Spine::HTTP
namespace SmartMet::Spine
{
class JsonCache;
}  // namespace SmartMet::Spine
namespace libconfig
{
class Config;
}  // namespace libconfig

namespace SmartMet
{
#ifndef WITHOUT_AUTHENTICATION
namespace Engine
{
namespace Authentication
{
class Engine;
}
}  // namespace Engine
#endif

namespace Plugin
{
namespace OGC
{
class LayerFactory;
}  // namespace OGC
namespace Dali
{
class Product;
class State;
}  // namespace Dali
namespace WMS
{
using OGC::LayerHierarchy;
using OGC::LayerProxy;
using OGC::LegendGraphicSettings;
using OGC::SharedLayer;
using OGC::SupportedReference;

class Config
{
 public:
  Config(const Plugin::Dali::Config& daliConfig,
         const Spine::JsonCache& theJsonCache,
         Engine::Querydata::Engine* qEngine,
#ifndef WITHOUT_AUTHENTICATION
         Engine::Authentication::Engine* authEngine,
#endif
#ifndef WITHOUT_OBSERVATION
         Engine::Observation::Engine* obsEngine,
#endif
         Engine::Gis::Engine* gisEngine,
         Engine::Grid::Engine* gridEngine);

  virtual ~Config();

  // The satellite engine is optional and is set separately to avoid
  // multiplying the constructor variants
  void setSatelliteEngine(const Engine::Satellite::Engine* theEngine)
  {
    itsSatelliteEngine = theEngine;
  }

  void setGridder(const Dali::Gridding::Gridder* theEngine) { itsGridder = theEngine; }

  Config() = delete;
  Config(const Config& other) = delete;
  Config operator=(const Config& other) = delete;
  Config(Config&& other) = delete;
  Config operator=(Config&& other) = delete;

#ifndef WITHOUT_AUTHENTICATION
  CTPP::CDT getCapabilities(const std::optional<std::string>& apikey,
                            const std::string& language,
                            const std::optional<Fmi::DateTime>& starttime,
                            const std::optional<Fmi::DateTime>& endtime,
                            const std::optional<Fmi::DateTime>& reference_time,
                            const std::optional<std::string>& wms_namespace,
                            LayerHierarchy::HierarchyType hierarchy_type,
                            bool show_hidden,
                            bool multiple_intervals,
                            bool authenticate = true) const;
#else
  CTPP::CDT getCapabilities(const std::optional<std::string>& apikey,
                            const std::string& language,
                            const std::optional<Fmi::DateTime>& starttime,
                            const std::optional<Fmi::DateTime>& endtime,
                            const std::optional<Fmi::DateTime>& reference_time,
                            const std::optional<std::string>& wms_namespace,
                            LayerHierarchy::HierarchyType hierarchy_type,
                            bool show_hidden,
                            bool multiple_intervals) const;
#endif

  void init();

  std::string layerCustomer(const std::string& theLayerName) const;
  const std::set<std::string>& supportedMapFormats() const;
  const std::set<std::string>& supportedWMSVersions() const;
  const std::set<std::string>& supportedWMSExceptions() const;
  const std::set<std::string>& supportedWMSGetCapabilityFormats() const;
  const std::map<std::string, SupportedReference>& supportedWMSReferences() const;
  std::string getCRSDefinition(const std::string& theCRS) const;
  bool isValidMapFormat(const std::string& theMapFormat) const;
  bool isValidVersion(const std::string& theVersion) const;
  bool isValidLayer(const std::string& theLayer, bool theAcceptHiddenLayerFlag = true) const;
  bool isValidStyle(const std::string& theLayer, const std::string& theStyle) const;
  bool isValidCRS(const std::string& theLayer, const std::string& theCRS) const;
  bool isValidInterval(const std::string& theLayer, int interval_start, int interval_end) const;
  std::pair<std::string, std::string> getDefaultInterval(const std::string& theLayer) const;

#ifndef WITHOUT_AUTHENTICATION
  bool validateGetMapAuthorization(const Spine::HTTP::Request& theRequest) const;
#endif

  bool isValidElevation(const std::string& theLayer, int theElevation) const;

  // Select an ensemble member into the product JSON of a layer with a member dimension,
  // using the default member if none is requested. Other layers are left unchanged.
  void applyMember(const std::string& theLayer,
                   const std::optional<std::string>& theMember,
                   Json::Value& theJson) const;
  bool isValidTime(const std::string& theLayer,
                   const Fmi::DateTime& theTime,
                   const std::optional<Fmi::DateTime>& theReferenceTime) const;
  bool isValidReferenceTime(const std::string& theLayer,
                            const Fmi::DateTime& theReferenceTime) const;

  bool isTemporal(const std::string& theLayer) const;
  bool currentValue(const std::string& theLayer) const;
  Fmi::DateTime mostCurrentTime(const std::string& theLayer,
                                const std::optional<Fmi::DateTime>& reference_time) const;
  Json::Value json(const std::string& theLayerName) const;

  SharedLayer getLayer(const std::string& theLayerName) const;

  // The layer whose dimensions apply to the expanded product of the named layer. Query string
  // substitutions such as a different producer may change the available times, in which case
  // a temporary layer is created for the expanded product.
  SharedLayer effectiveLayer(const std::string& theLayerName,
                             const Json::Value& theExpandedProduct,
                             bool theDimensionsChanged) const;

  // Expand a preprocessed product (includes, references and variants handled) with the
  // query string settings except the time, and return the layer whose dimensions apply.
  // The time should be resolved using the returned layer and then set with expandTime.
  SharedLayer expandProduct(const std::string& theLayerName,
                            Json::Value& theProduct,
                            const Spine::HTTP::Request& theRequest) const;
  static void expandTime(Json::Value& theProduct, const Spine::HTTP::Request& theRequest);

  // The layer whose dimensions apply when the layer is requested with the given query string.
  // The product is expanded only if the query string may change the dimensions.
  SharedLayer requestedLayer(const std::string& theLayerName,
                             const Spine::HTTP::Request& theRequest) const;

  std::vector<Json::Value> getLegendGraphic(const std::string& theLayerName,
                                            const std::string& theStyleName,
                                            std::size_t& width,
                                            std::size_t& height,
                                            const std::string& language) const;

  bool inspireExtensionSupported() const;
  CTPP::CDT getCapabilitiesResponseVariables() const;

  void shutdown();

  void getLegendGraphic(const std::string& theLayerName,
                        const std::string& theStyleName,
                        Dali::Product& theProduct,
                        const Dali::State& theState,
                        const std::string& language) const;

  const Spine::JsonCache& getJsonCache() const { return itsJsonCache; }
  const Plugin::Dali::Config& getDaliConfig() const { return itsDaliConfig; }
  const Engine::Querydata::Engine* qEngine() const { return itsQEngine; }
  const Engine::Gis::Engine* gisEngine() const { return itsGisEngine; }
  const Engine::Grid::Engine* gridEngine() const { return itsGridEngine; }
#ifndef WITHOUT_OBSERVATION
  const Engine::Observation::Engine* obsEngine() const { return itsObsEngine; }
#endif

  const LegendGraphicSettings& getLegendGraphicSettings() const;
  OGC::LayerConfig layerConfig() const;

  int getMargin() const { return itsMargin; }
  LayerHierarchy::HierarchyType getLayerHierarchyType() const { return itsLayerHierarchyType; }
  bool multipleIntervals() const { return itsMultipleIntervals; }
  // Expiration time of capabilities listing the layers in the namespace (all if not given)
  Fmi::DateTime getCapabilitiesExpirationTime(
      const std::optional<std::string>& wms_namespace = std::nullopt) const;
  // Expiration time of capabilities describing a single layer
  Fmi::DateTime getLayerCapabilitiesExpirationTime(const std::string& theLayerName) const;
  Fmi::DateTime getCapabilitiesModificationTime() const
  {
    std::lock_guard<std::mutex> lock(itsCapabilitiesModificationMutex);
    return itsCapabilitiesModificationTime;
  }

#ifndef WITHOUT_OBSERVATION
  std::set<std::string> getObservationProducers() const;
#endif

 private:
  void parse_references();
  void parse_length_units(const libconfig::Config& config);
  void parse_auto2_references(const libconfig::Config& config);
  CTPP::CDT get_capabilities(const libconfig::Config& config) const;
  CTPP::CDT get_request(const libconfig::Config& config,
                        const std::string& prefix,
                        const std::string& variable) const;

  const Plugin::Dali::Config& itsDaliConfig;
  const Spine::JsonCache& itsJsonCache;

  // Engines for GetCapabilities, not owned pointers
  Engine::Querydata::Engine* itsQEngine = nullptr;
  Engine::Gis::Engine* itsGisEngine = nullptr;
  Engine::Grid::Engine* itsGridEngine = nullptr;
  const Engine::Satellite::Engine* itsSatelliteEngine = nullptr;
  const Dali::Gridding::Gridder* itsGridder = nullptr;

#ifndef WITHOUT_AUTHENTICATION
  // For GetCapabilities and GetMap Authentication
  Engine::Authentication::Engine* itsAuthEngine = nullptr;
#endif
#ifndef WITHOUT_OBSERVATION
  Engine::Observation::Engine* itsObsEngine = nullptr;
#endif

  // supported map formats
  std::set<std::string> itsSupportedMapFormats;
  // supported wms versions
  std::set<std::string> itsSupportedWMSVersions;
  // supported wms exceptions
  std::set<std::string> itsSupportedWMSExceptions;
  // supported wms getcapability formats
  std::set<std::string> itsSupportedWMSGetCapabilityFormats;

  std::map<std::string, SupportedReference> itsSupportedReferences;

  // supported length units and their conversion factor to meters
  std::map<std::string, double> itsLengthUnits;

  // supported AUTO2 spatial references
  std::map<int, std::string> itsAutoProjections;

  bool itsCapabilityUpdatesDisabled = false;  // disable updates after initial scan?
  int itsCapabilityUpdateInterval = 5;        // scan interval in seconds
  int itsCapabilityExpirationTime = 60;

  // Maximum length of a GetCapabilities namespace regex, 0 = long enough to list all layers
  int itsMaxNamespaceLength = 0;

  bool itsInspireExtensionSupported = false;

  // Valid WMS layers (name -> layer proxy). This must be a shared pointer
  // and must be used via atomic_load and atomic_store, since CTPP::CDT is not thread safe.

  using LayerMap = std::map<std::string, LayerProxy>;
  Fmi::AtomicSharedPtr<LayerMap> itsLayers;

  // Layers created for products changed by query string substitutions. An entry is valid
  // as long as the configured layer it was derived from is in use and the metadata is fresh.
  struct ExpandedLayer
  {
    SharedLayer layer;
    std::weak_ptr<OGC::Layer> base;
  };
  mutable Fmi::Cache::Cache<std::string, ExpandedLayer> itsExpandedLayers{1000};

  std::unique_ptr<Fmi::AsyncTask> itsGetCapabilitiesTask;

  void capabilitiesUpdateLoop();

  void updateLayerMetaData();

  void updateLayerMetaDataForCustomer(
      const std::filesystem::directory_iterator& dir,
      const std::shared_ptr<LayerMap>& mylayers,
      LayerMap& newProxies,
      std::map<SharedLayer, std::map<std::string, std::string>>& externalLegends);

  void updateLayerMetaDataForCustomerLayer(
      const std::filesystem::recursive_directory_iterator& itr,
      const std::string& customer,
      const std::string& productdir,
      const std::shared_ptr<LayerMap>& mylayers,
      LayerMap& newProxies,
      std::map<SharedLayer, std::map<std::string, std::string>>& externalLegends);

  void updateModificationTime();

  // For locking purposes
  bool isValidLayerImpl(const std::string& theLayer, bool theAcceptHiddenLayerFlag = true) const;

  friend class OGC::LayerFactory;

  std::map<std::string, Json::Value> itsLegendGraphicLayers;

  // configuration info for legend (parameter names, units, legend size)
  LegendGraphicSettings itsLegendGraphicSettings;

  // Keep track of product file modification times and report if time is changed
  std::map<std::string, std::time_t> itsProductFileModificationTime;

  // Default margin for arrows, symbols, numbers etc is 0 pixels for backward
  // compatibility. This value should be about half of the size of the biggest
  // symbol in use. Layers using bigger symbols should probably use a layer specific
  // setting so that processing other layers will not slow down unnecessarily.
  int itsMargin = 0;

  // Mode of layer hierarchy
  LayerHierarchy::HierarchyType itsLayerHierarchyType = LayerHierarchy::HierarchyType::flat;

  // Flag indicates if multiple intervals are allowed
  bool itsMultipleIntervals = false;

  // Set of files for which a warning has already been printed
  std::set<std::string> itsWarnedFiles;

  // What one pass over the product files cost, for the log. Touched by
  // the update thread only.
  struct UpdateStats
  {
    std::chrono::steady_clock::time_point start;
    std::size_t files_created = 0;
    std::size_t layers_created = 0;
    std::size_t reused = 0;
    std::vector<std::pair<double, std::string>> durations;  // seconds, product file
  };
  UpdateStats itsUpdateStats;
  bool itsFirstUpdateReported = false;
  bool itsReportMetadataUpdates = true;  // wms.report_metadata_updates
  void reportUpdateStats();

  // Number of layers created from each product file. Touched by the update thread only.
  std::map<std::string, std::size_t> itsLayerCounts;

  // Set by the update thread, read by the requests
  void updateCapabilitiesModificationTime(const Fmi::DateTime& theTime);
  mutable std::mutex itsCapabilitiesModificationMutex;
  Fmi::DateTime itsCapabilitiesModificationTime = Fmi::date_time::from_time_t(0);

};  // class Config

}  // namespace WMS
}  // namespace Plugin
}  // namespace SmartMet

// ======================================================================
