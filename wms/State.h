// ======================================================================
/*!
 * \brief State variables for the current request
 *
 * For example we cache requested producers so that the data will
 * remain the same for each layer in the product. The cache cannot
 * be in the plugin since then it would be shared by all requests.
 * Instead, we pass the state object along to all components that
 * generate actual content.
 *
 * Since the State object is always passed along, we also store
 * in it all engines that may be needed by the layers. This way
 * we do not have to decide on whether to call the plugin or
 * the state object to get access to "global stuff".
 */
// ======================================================================

#pragma once

#include "BezierCache.h"
#include "GridNative.h"
#include <engines/querydata/Producer.h>
#include <engines/querydata/Q.h>
#include <grid-files/common/Typedefs.h>
#include <json/forwards.h>
#include <macgyver/DateTime.h>
#include <spine/HTTP.h>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace SmartMet::Engine::Geonames
{
class Engine;
}  // namespace SmartMet::Engine::Geonames
namespace SmartMet::Plugin::Dali::Gridding
{
class Gridder;
}  // namespace SmartMet::Plugin::Dali::Gridding
namespace SmartMet::Plugin::Dali
{
class Attributes;
}  // namespace SmartMet::Plugin::Dali

namespace CTPP
{
class CDT;
}

namespace SmartMet
{
namespace Engine
{
namespace Querydata
{
class Engine;
}
namespace Grid
{
class Engine;
}
namespace Contour
{
class Engine;
}
namespace Gis
{
class Engine;
}
#ifndef WITHOUT_OBSERVATION
namespace Observation
{
class Engine;
}
#endif
#ifndef WITHOUT_AVI
namespace Avi
{
class Engine;
}
#endif
#ifndef WITHOUT_OSM
namespace OSM
{
class Engine;
}
#endif
namespace Satellite
{
class Engine;
}
}  // namespace Engine

namespace Plugin
{
namespace Dali
{
class Config;
class Plugin;
namespace Press
{
struct Settings;
class CustomerSettings;
struct LoadedNames;
struct ThinMemory;
}  // namespace Press

class State
{
 public:
  State() = delete;

  // Set the state of the plugin
  State(Plugin& thePlugin, const Spine::HTTP::Request& theRequest);

  // Get the engines
  const Engine::Grid::Engine* getGridEngine() const;
  const Engine::Querydata::Engine& getQEngine() const;
  const Engine::Contour::Engine& getContourEngine() const;
  const Engine::Gis::Engine& getGisEngine() const;
  const Engine::Geonames::Engine& getGeoEngine() const;
#ifndef WITHOUT_OSM
  Engine::OSM::Engine* getOSMEngine() const;  // nullptr if engine not loaded
#endif
  // nullptr if engine not loaded
  const Engine::Satellite::Engine* getSatelliteEngine() const;
  // nullptr if engine not loaded
  const Gridding::Gridder* getGridder() const;
  // Whether the producer is gridded observations of the gridding settings
  bool isObsGrid(const std::string& theProducer) const;
#ifndef WITHOUT_OBSERVATION
  Engine::Observation::Engine& getObsEngine() const;

  // Flash data fingerprint for a time window and lon/lat box, memoized for the request
  std::optional<std::uint64_t> getFlashGeneration(
      const Fmi::TimePeriod& thePeriod, const std::map<std::string, double>& theBBox) const;

  // Fingerprint of the observations of the producer in the time window for the product hash,
  // memoized for the request: 0 for a closed window, nullopt if the window is open and no
  // fingerprint is available (the layer must not be cached then)
  std::optional<std::size_t> getObservationFingerprint(const std::string& theProducer,
                                                       const Fmi::TimePeriod& thePeriod) const;
#endif

  // True if late observations or aviation messages may still arrive for the time window. Also
  // shortens the expiration time of the response then.
  bool isOpenObservationWindow(const Fmi::TimePeriod& thePeriod) const;
#ifndef WITHOUT_AVI
  Engine::Avi::Engine& getAviEngine() const;
#endif

  // Give access to configuration variables
  const Config& getConfig() const;

  const Spine::HTTP::Request& getRequest() const { return itsRequest; }
  Plugin& getPlugin() { return itsPlugin; }
  const Plugin& getPlugin() const { return itsPlugin; }

  const std::string& getName() const { return itsName; }
  void setName(const std::string& theName) { itsName = theName; }

  // Customer
  const std::string& getCustomer() const { return itsCustomer; }
  void setCustomer(const std::string& theCustomer) { itsCustomer = theCustomer; }
  // Format
  const std::string& getType() const { return itsType; }
  void setType(const std::string& theType) { itsType = theType; }
  // Get Q to be used in the current product
  Engine::Querydata::Q getModel(const Engine::Querydata::Producer& theProducer) const;

  // The native grid values for native grid contouring, fetched once per request so that
  // the layers of a product use the same data. Empty if not available. See GridNative.h.
  // The values themselves (data) may be left out if their hash is known, see
  // GridNative::lookup. getGridValuesWithData always includes them.
  std::optional<GridNative::Values> getGridValues(const GridNative::Spec& theSpec,
                                                  const Fmi::DateTime& theTime) const;
  std::optional<GridNative::Values> getGridValuesWithData(const GridNative::Spec& theSpec,
                                                          const Fmi::DateTime& theTime) const;
  Engine::Querydata::Q getModel(const Engine::Querydata::Producer& theProducer,
                                const Fmi::DateTime& theOriginTime) const;

  // If no origintime is set, try extracting a minimal part of multifiles for example to keep the
  // data has for old radar files the same even if newer ones have overridden the hash value for
  // the full multifile.
  Engine::Querydata::Q getModel(const Engine::Querydata::Producer& theProducer,
                                const Fmi::TimePeriod& theTimePeriod) const;

  // Require given ID to be free, and mark it used if it is free
  void requireId(const std::string& theID) const;

  // If given ID has not been used, mark it used now
  bool addId(const std::string& theID) const;

  // Throw if the ID contains characters which could break out of an SVG/XML
  // attribute. IDs (qids and the IRIs derived from them) can be overridden from
  // the query string and are emitted unescaped into id="..." attributes.
  static void validateId(const std::string& theID);

  // Create unique ID for the given prefix
  std::string makeQid(const std::string& thePrefix) const;

  // Fetch CSS contents
  std::string getStyle(const std::string& theCSS) const;
  std::size_t getStyleHash(const std::string& theCSS) const;
  std::map<std::string, std::string> getStyle(const std::string& theCSS,
                                              const std::string& theSelector) const;

  // Fetch symbol contents
  bool setSymbol(const std::string& theName, const std::string& theValue) const;
  std::string getSymbol(const std::string& theName) const;
  std::size_t getSymbolHash(const std::string& theName) const;

  // Fetch pattern contents
  bool setPattern(const std::string& theName, const std::string& theValue) const;
  std::string getPattern(const std::string& theName) const;
  std::size_t getPatternHash(const std::string& theName) const;

  // Fetch marker contents
  bool setMarker(const std::string& theName, const std::string& theValue) const;
  std::string getMarker(const std::string& theName) const;
  std::size_t getMarkerHash(const std::string& theName) const;

  // Fetch gradient contents
  bool setGradient(const std::string& theName, const std::string& theValue) const;
  std::string getGradient(const std::string& theName) const;
  std::size_t getGradientHash(const std::string& theName) const;

  // Fetch colormap contents
  bool setColorMap(const std::string& theName, const std::string& theValue) const;
  std::string getColorMap(const std::string& theName) const;
  std::size_t getColorMapHash(const std::string& theName) const;

  // Fetch filter contents
  bool setFilter(const std::string& theName, const std::string& theValue) const;
  std::string getFilter(const std::string& theName) const;
  std::size_t getFilterHash(const std::string& theName) const;

  // Get precision
  double getPrecision(const std::string& theName) const;

  // Add attributes
  void addAttributes(CTPP::CDT& theGlobals, const Attributes& theAttributes) const;

  void addAttributes(CTPP::CDT& theGlobals,
                     CTPP::CDT& theLocals,
                     const Attributes& theAttributes) const;

  // Add presentation attributes

  void addPresentationAttributes(CTPP::CDT& theLayer,
                                 const std::optional<std::string>& theCSS,
                                 const Attributes& theAttributes) const;

  void addPresentationAttributes(CTPP::CDT& theLayer,
                                 const std::optional<std::string>& theCSS,
                                 const Attributes& theLayerAttributes,
                                 const Attributes& theObjectAttributes) const;

  // Generation stage

  void inDefs(bool flag) { itsInDefs = flag; }
  bool inDefs() const { return itsInDefs; }

  // Timer for performance measurements
  void useTimer(bool flag) { itUsesTimer = flag; }
  bool useTimer() const { return itUsesTimer; }

  // Count the octaves of a noise filter, returns the total for the product so far
  double addNoiseOctaves(double theCount) const { return itsNoiseOctaves += theCount; }

  // Establish WMS / regular mode
  void useWms(bool flag) { itUsesWms = flag; }
  bool useWms() const { return itUsesWms; }

  // Editor previews: mark layer output with data-qid attributes (Dali requests only)
  bool qidAttributes() const;

  // Page-wide press options of the product being generated; nullptr without a 'press' block
  const Press::Settings* pressSettings() const { return itsPressSettings; }
  void setPressSettings(const Press::Settings* theSettings) { itsPressSettings = theSettings; }

  // Press product day shift in days, Dali request parameter dayshift (default 0)
  int dayShift() const;

  // Press run time, Dali request parameter runtime (ISO time) or the wall clock at first use
  Fmi::DateTime runTime() const;

  // Press customer settings loaded for this request (see press/LayerCondition.cpp)
  const std::shared_ptr<const Press::CustomerSettings>& customerSettings() const
  {
    return itsCustomerSettings;
  }
  void customerSettings(std::shared_ptr<const Press::CustomerSettings> theSettings) const
  {
    itsCustomerSettings = std::move(theSettings);
  }

  // Press name overrides loaded from the press.names file for this request (press/Names.cpp)
  const std::shared_ptr<const Press::LoadedNames>& pressNames() const { return itsPressNames; }
  void pressNames(std::shared_ptr<const Press::LoadedNames> theNames) const
  {
    itsPressNames = std::move(theNames);
  }

  // Press product context of the relative times resolved at init (the repeat layer):
  // {"product": {time, tz, producer}, "press_tz": "<zone>"}, set by Press::resolveViewTimes;
  // null for products without a press block
  const std::shared_ptr<const Json::Value>& pressTimeContext() const { return itsPressTimeContext; }
  void pressTimeContext(std::shared_ptr<const Json::Value> theContext) const
  {
    itsPressTimeContext = std::move(theContext);
  }

  // Press pointgrid thinning shared by the layers of one thin.group in this product rendering
  Press::ThinMemory& thinGroup(const std::string& theGroup) const;

  // The sum of the x, y translations of the enclosing group layers (page coordinates of a layer
  // pixel); pushed and popped by GroupLayer
  void pushTranslation(double theX, double theY);
  void popTranslation();
  std::pair<double, double> translation() const;

  // Generate an unique ID when one cannot be generated from a qid
  std::string generateUniqueId() const;

  // Get expiration time
  const std::optional<Fmi::DateTime>& getExpirationTime() const;
  void updateExpirationTime(const Fmi::DateTime& theTime) const;

  // Get modification time
  const std::optional<Fmi::DateTime>& getModificationTime() const;
  void updateModificationTime(const Fmi::DateTime& theTime) const;

  // Merge the expiration and modification times of another State
  void mergeCacheTimes(const State& theOther) const;

  // Test if producer is for observations
  bool isObservation(const std::optional<std::string>& theProducer) const;
  bool isObservation(const std::string& theProducer) const;

  // Hash value of the model getModel() would return, without constructing a Q.
  // Used while calculating the ETag hash value of a product.
  std::size_t getModelHashValue(const Engine::Querydata::Producer& theProducer) const;
  std::size_t getModelHashValue(const Engine::Querydata::Producer& theProducer,
                                const Fmi::DateTime& theOriginTime) const;
  std::size_t getModelHashValue(const Engine::Querydata::Producer& theProducer,
                                const Fmi::TimePeriod& theTimePeriod) const;

  // Set tile z/x/y when serving an OGC Tiles or WMTS request (for PMTiles passthrough)
  void setTileCoords(uint8_t z, uint32_t x, uint32_t y)
  {
    itsTileZ = z;
    itsTileX = x;
    itsTileY = y;
  }
  bool hasTileCoords() const { return itsTileZ.has_value(); }
  uint8_t getTileZ() const { return *itsTileZ; }
  uint32_t getTileX() const { return *itsTileX; }
  uint32_t getTileY() const { return *itsTileY; }

  // Per-request cache of bezier-fitted polyline cubics. Adjacent isobands
  // share rings (one's exterior is the next one's hole reversed); without
  // a shared cache they each fit the shared edge independently and tiny
  // floating-point differences leave visible gaps. Isolines drawn over
  // isobands also use the same cache when their geometry coincides with
  // an isoband edge.
  BezierCache& getBezierCache() const { return itsBezierCache; }

  mutable uint arcCounter = 0;
  mutable uint insertCounter = 0;
  mutable std::map<std::size_t, uint> arcHashMap;
  mutable bool animation_enabled = false;
  mutable int animation_timestep = 0;
  mutable int animation_loopstep = 0;
  mutable int animation_timesteps = 0;
  mutable int animation_loopsteps = 1;  // painters divide by this

  // Animated WebP output: layers supporting time animation (flash symbols)
  // bucket their elements by observation time into this many frames over the
  // layer time interval (Product webp 'frames' setting)
  mutable std::optional<int> time_animation_frames;

 private:
  Plugin& itsPlugin;
  const Press::Settings* itsPressSettings = nullptr;
  mutable std::map<Engine::Querydata::Producer, Engine::Querydata::Q> itsQCache;

  // Native grid values of this request by the hash of the spec and the time
  mutable std::map<std::size_t, std::optional<GridNative::Values>> itsGridValues;

  // Model hash values of this request, keyed exactly as itsQCache
  mutable std::map<Engine::Querydata::Producer, std::size_t> itsModelHashCache;
  mutable std::map<std::size_t, std::optional<std::uint64_t>> itsFlashGenerations;
  mutable std::map<std::size_t, std::optional<std::size_t>> itsObservationFingerprints;
  mutable BezierCache itsBezierCache;

  // Names which have already been used for styling
  mutable std::map<std::string, std::string> itsUsedStyles;

  // Names which have already been used as unique IDs in the SVG
  mutable std::set<std::string> itsUsedIds;

  // Symbols we already know of
  mutable std::map<std::string, std::string> itsSymbols;
  // Filters we already know of
  mutable std::map<std::string, std::string> itsFilters;
  // Markers we already know of
  mutable std::map<std::string, std::string> itsMarkers;
  // Patterns we already know of
  mutable std::map<std::string, std::string> itsPatterns;
  // Gradients we already know of
  mutable std::map<std::string, std::string> itsGradients;
  // Colormaps we already know of
  mutable std::map<std::string, std::string> itsColorMaps;

  // Unique Qids created by us
  mutable std::map<std::string, std::size_t> itsQids;

  // Next ID to be used
  mutable std::size_t itsNextId = 0;

  // Total number of noise octaves in the product
  mutable double itsNoiseOctaves = 0;

  // Estimated expiration time
  mutable std::optional<Fmi::DateTime> itsExpirationTime;

  // Last modification time
  mutable std::optional<Fmi::DateTime> itsModificationTime;

  // Are we in the Defs section?
  bool itsInDefs = false;
  mutable std::optional<bool> itsQidAttributes;     // qidattributes, parsed on first use
  mutable std::optional<int> itsDayShift;           // dayshift, parsed on first use
  mutable std::optional<Fmi::DateTime> itsRunTime;  // runtime or wall clock, on first use
  mutable std::shared_ptr<const Press::CustomerSettings> itsCustomerSettings;
  mutable std::shared_ptr<const Press::LoadedNames> itsPressNames;
  mutable std::shared_ptr<const Json::Value> itsPressTimeContext;
  mutable std::map<std::string, std::shared_ptr<Press::ThinMemory>> itsThinGroups;
  std::vector<std::pair<double, double>> itsTranslations;

  // Should we time execution?
  bool itUsesTimer = false;

  // Are we in WMS mode?
  bool itUsesWms = false;

  // Generic name for the requested product is either customer/product of WMS LAYERS value
  std::string itsName;

  // The customer
  std::string itsCustomer;

  // The image format
  std::string itsType;

  // Precision
  std::optional<double> precision;

  // The request itself
  const Spine::HTTP::Request itsRequest;

  // Tile z/x/y coordinates (set only during OGC Tiles / WMTS tile requests)
  std::optional<uint8_t> itsTileZ;
  std::optional<uint32_t> itsTileX;
  std::optional<uint32_t> itsTileY;

 private:
  // The observation time to grid for a request: the latest available time in the period, or
  // the latest time if no period is given
  Fmi::DateTime obsGridTime(const std::string& theProducer,
                            const std::optional<Fmi::TimePeriod>& thePeriod) const;
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
