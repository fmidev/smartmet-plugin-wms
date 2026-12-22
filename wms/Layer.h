// ======================================================================
/*!
 * \brief An individual layer in a view
 *
 * Characteristics:
 *
 *  - unique projection with specific bounding box forced by view
 *  - may override layer/global producer and time
 */
// ======================================================================

#pragma once

#include "AnimationEffects.h"
#include "Attributes.h"
#include "ContourUsage.h"
#include "GridNative.h"
#include "Layers.h"
#include "ParameterInfo.h"
#include "PrecontourStore.h"
#include "Properties.h"
#include "press/Condition.h"
#include <engines/querydata/Q.h>
#include <json/forwards.h>
#include <chrono>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>

namespace SmartMet::Plugin::Dali
{
class Projection;
struct Warnings;
}  // namespace SmartMet::Plugin::Dali

namespace SmartMet::Engine::Contour
{
struct Options;
}  // namespace SmartMet::Engine::Contour

namespace CTPP
{
class CDT;
}

namespace Fmi
{
class Box;
class SpatialReference;
}  // namespace Fmi

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class Config;
class Positions;
class State;

class Layer : public Properties
{
 public:
  Layer() = default;
  Layer(const Layer& other) = delete;
  Layer(Layer&& other) = delete;
  Layer& operator=(const Layer& other) = delete;
  Layer& operator=(Layer&& other) = delete;

  using Properties::init;
  virtual void init(Json::Value& theJson,
                    const State& theState,
                    const Config& theConfig,
                    const Properties& theProperties);

  virtual void check_warnings(Warnings& warnings) const;

  virtual void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) = 0;
  virtual void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) = 0;

  // Generate GeoTiff output by querying the grid engine for raw float data.
  // Returns empty string if the layer does not support GeoTiff output.
  virtual std::string generateGeoTiff(State& theState);

  // Generate datatile output: PNG with RGBA-encoded float data for
  // client-side weather animations.  Returns empty string if not supported.
  virtual std::string generateDataTile(State& theState);

  // Add this layer's features to a Mapbox Vector Tile being assembled.
  // The default implementation is a no-op (layer contributes nothing).
  virtual void addMVTLayer(class MVTTileBuilder& builder, State& theState);

  // For layers backed by a pre-encoded tile file (e.g. PMTiles), return the raw
  // MVT protobuf bytes for the current tile without going through MVTTileBuilder.
  // Returns std::nullopt if this layer does not support direct byte passthrough.
  // Called by Product::generateMVT() before the builder path as an optimisation.
  virtual std::optional<std::string> getRawMVTBytes(const State& theState) const;

  // Base provides a reasonable default
  virtual std::size_t hash_value(const State& theState) const;

  virtual void addGridParameterInfo(ParameterInfos& infos, const State& theState) const;

  // Does the layer satisfy resolution etc constraints?
  bool validLayer(const State& theState) const;

  bool isAnimationStepVisible(const State& theState) const;

  void setProjection(const Projection& proj);

  // Get the model data
  Engine::Querydata::Q getModel(const State& theState) const;

  // Hash value of the model getModel() would return, without constructing a Q.
  // Empty if the producer is not served by the querydata engine, in which case
  // getModel() returns an empty Q.
  std::optional<std::size_t> getModelHashValue(const State& theState) const;

  // As above, but returns the hash value of an empty Q instead of an empty
  // optional, so that the result matches hash_value(getModel(theState)) for
  // every producer.
  std::size_t getModelHashValueOrEmpty(const State& theState) const;

  // For grid-backed layers with an explicit origintime, verify the requested
  // origintime is one of the producer's advertised analysis times. Throws a
  // WMS_INVALID_DIMENSION_VALUE exception if not. No-op when origintime is
  // not set, when the layer is not grid-backed, or when the producer has no
  // advertised generations yet (the static-layer escape hatch). Called before
  // the grid queries, which would return no data for an unknown origintime
  // while querydata layers fail as the querydata engine does not find it.
  void validateGridOrigintime(const State& theState) const;

  // Generate clipPath to the output if needed
  void addClipRect(CTPP::CDT& theCdt,
                   CTPP::CDT& theGlobals,
                   const Fmi::Box& theBox,
                   const State& theState);

  // Generate bounding box for clipping paths and testing point insidedness
  Fmi::Box getClipBox(const Fmi::Box& theBox) const;

  // Generate bounding box for fetching observations
  std::map<std::string, double> getClipBoundingBox(const Fmi::Box& theBox,
                                                   const Fmi::SpatialReference& theCRS) const;

  // Layer specific settings
  std::string qid;

  // Resolution range
  std::optional<double> minresolution;
  std::optional<double> maxresolution;

  // Setting the layer visible / invisible. This is useful when
  // testing layers. I.e. you might have several layers in the same
  // file and you just turn them on/off with this attribute.
  bool visible = true;

  // Press condition: the layer generates nothing when it does not hold
  std::optional<Press::Condition> condition;

  // Contour grid data in its native grid: true requires the original values and fails
  // if they cannot be used, false uses values interpolated for the request. Unset means
  // precontour.native_grid, falling back to interpolation if needed.
  std::optional<bool> native_grid;

  // Controlling animation on the layer level
  bool animation_enabled = true;
  std::string animation_effect;
  AnimationEffects animation_effects;

  // Allowed and disallowed formats
  std::set<std::string> enable;
  std::set<std::string> disable;

  // Unit conversion if applicable to the layer data
  std::string unit_conversion;
  std::optional<double> multiplier;
  std::optional<double> offset;

  // Max distance to nearest station if applicable to the layer data
  double maxdistance_km = 5;

  // External style sheet
  std::optional<std::string> css;

  // Optional legend URL layer used to look up text labels in GetFeatureInfo responses
  std::optional<std::string> legend_url_layer;

  // SVG attributes (id, class, style, transform, filter...)
  Attributes attributes;

  // Inner layers
  Layers layers;

  std::optional<std::string> type;

  static bool isFlashOrMobileProducer(const std::string& producer);

 protected:
  void getFeatureValue(CTPP::CDT& theInfo, const State& theState);

  // The precontouring recipe of a querydata contouring. The extra hash covers
  // processing of the layer not described by the contour options, and the
  // ineligible reason is empty if the layer itself does not prevent precontouring.
  ContourRecipe contourRecipe(const State& theState,
                              const std::string& theType,
                              const Engine::Contour::Options& theOptions,
                              std::size_t theExtraHash,
                              std::string theIneligible,
                              const Fmi::SpatialReference& theCRS) const;

  // Precontoured geometries for the recipe, or an empty pointer if there are none
  // or the request cannot use them. Never throws.
  PrecontourStore::StoredPtr findPrecontoured(const State& theState,
                                              const ContourRecipe& theRecipe,
                                              const Engine::Querydata::Q& theQ,
                                              const Fmi::DateTime& theValidTime,
                                              const Fmi::SpatialReference& theCRS,
                                              const Engine::Contour::Options& theOptions) const;

  // Record a request of the recipe in the usage statistics. The cost is the
  // contouring time in milliseconds, or empty if precontoured geometries were
  // used. Never throws.
  void recordContourUsage(const State& theState,
                          const ContourRecipe& theRecipe,
                          const Engine::Querydata::Q& theQ,
                          const Fmi::DateTime& theValidTime,
                          std::optional<double> theCost) const;

  // The same with the origin time of grid data
  void recordContourUsage(const State& theState,
                          const ContourRecipe& theRecipe,
                          const std::optional<Fmi::DateTime>& theOriginTime,
                          const Fmi::DateTime& theValidTime,
                          std::optional<double> theCost) const;

  // True if grid data is contoured on its native grid by the contour engine, which is
  // the default for all grid producers (precontour.native_grid). See GridNative.h.
  // The obstacle is a reason of the caller why the native grid cannot be used. Throws if
  // the layer requires the native grid (native_grid = true) and it cannot be used.
  bool useNativeGrid(const State& theState, const std::string& theObstacle = "") const;

  // Called when the native grid values turned out to be unavailable: throws if the layer
  // requires them
  void nativeGridUnavailable() const;

  // What the query server must fetch for native grid contouring
  GridNative::SpecPtr gridSpec(const State& theState) const;

  // Precontoured geometries for native grid values
  PrecontourStore::StoredPtr findPrecontoured(const State& theState,
                                              const ContourRecipe& theRecipe,
                                              const GridNative::Values& theValues,
                                              const Fmi::DateTime& theValidTime,
                                              const Fmi::SpatialReference& theCRS,
                                              const Engine::Contour::Options& theOptions) const;

  // Queue the full grid contours of the recipe for later requests when the request found
  // nothing stored, if request triggered contouring is enabled for the producer and the
  // request could use them. Never blocks and never throws, see docs/precontouring.md.
  void queueFullGrid(const State& theState,
                     const ContourRecipe& theRecipe,
                     const Engine::Querydata::Q& theQ,
                     const Fmi::DateTime& theValidTime,
                     const Fmi::SpatialReference& theCRS,
                     const Engine::Contour::Options& theOptions) const;

  void queueFullGrid(const State& theState,
                     const ContourRecipe& theRecipe,
                     const GridNative::Values& theValues,
                     const Fmi::DateTime& theValidTime,
                     const Fmi::SpatialReference& theCRS,
                     const Engine::Contour::Options& theOptions) const;

  // Milliseconds since the given time
  static double elapsedMilliseconds(std::chrono::steady_clock::time_point theStart);

  // Add the CSS file of the layer, if any, to the globals
  void addCss(CTPP::CDT& theGlobals, const State& theState) const;

  // Convert a pixel coordinate in theInfo["x"]/["y"] to WGS84 lon/lat.
  // Returns nullopt if the transformation fails.
  std::optional<std::pair<double, double>> pixel_to_lonlat(const CTPP::CDT& theInfo,
                                                           const Fmi::Box& box,
                                                           const Fmi::SpatialReference& crs) const;

  // GetFeatureInfo features are written into the JSON output as they are, so string values
  // must be stored as quoted and escaped JSON strings.
  static std::string json_string(const std::string& theValue);

  // Fill station metadata (Fmisid, URL, StationName) into theInfo["features"].
  void enrich_with_station_info(CTPP::CDT& theInfo, const State& theState, int fmisid) const;

  // Build a single-station Positions object for a given coordinate.
  static Positions make_single_station_positions(double lon, double lat);

 private:
  bool validResolution() const;
  bool validType(const std::string& theType) const;

  // Look up text label for a numeric value using the associated legend_url_layer.
  // Returns empty string if no conversion is found or legend cannot be read.
  std::string getLegendLabelText(double theValue, const State& theState) const;

  void getObservationValue(CTPP::CDT& theInfo, const State& theState);
  void getQuerydataValue(CTPP::CDT& theInfo, const State& theState);
  void getGridValue(CTPP::CDT& theInfo, const State& theState);

};  // class Layer

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
