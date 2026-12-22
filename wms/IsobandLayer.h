// ======================================================================
/*!
 * \brief Isoband layer
 */
// ======================================================================

#pragma once

#include "ComputedFields.h"
#include "Heatmap.h"
#include "Intersections.h"
#include "Isoband.h"
#include "IsolineFilter.h"
#include "Layer.h"
#include "Map.h"
#include "ParameterInfo.h"
#include "Sampling.h"
#include "Smoother.h"
#include <engines/contour/Options.h>
#include <engines/querydata/Q.h>
#include <gis/SpatialReference.h>
#include <gis/Types.h>
#include <macgyver/DateTime.h>
#include <timeseries/TimeSeries.h>
#include <timeseries/TimeSeriesInclude.h>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class NFmiArea;
class NFmiGrid;
class OGRGeometry;
namespace Fmi
{
class Box;
}  // namespace Fmi
namespace SmartMet::Engine::Gis
{
class Engine;
}  // namespace SmartMet::Engine::Gis
namespace SmartMet::Spine
{
class Parameter;
}  // namespace SmartMet::Spine

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
class State;

class IsobandLayer : public Layer
{
 public:
  void init(Json::Value& theJson,
            const State& theState,
            const Config& theConfig,
            const Properties& theProperties) override;

  void generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState) override;
  void getFeatureInfo(CTPP::CDT& theInfo, const State& theState) override;
  std::string generateGeoTiff(State& theState) override;
  std::string generateDataTile(State& theState) override;
  void addMVTLayer(class MVTTileBuilder& builder, State& theState) override;

  std::size_t hash_value(const State& theState) const override;

  void addGridParameterInfo(ParameterInfos& infos, const State& theState) const override;

  std::vector<Isoband> isobands;
  std::string interpolation{"linear"};
  Smoother smoother;

  int extrapolation = 0;

  double precision = 1.0;

  std::optional<double> minarea;
  std::string areaunit = "km^2";  // km^2|px^2

  std::optional<Map> outside;
  std::optional<Map> inside;

  Sampling sampling;
  Intersections intersections;
  IsolineFilter filter;

  Heatmap heatmap;

  // If set, the layer's "parameter" is the TFP metaparameter name
  // ("TFP"); the underlying scalar is fetched from tfp->field and the
  // TFP field is computed on the fly before contouring.
  std::optional<ComputedFields::TfpOptions> tfp;

  // "sum": the field is the sum of the data time steps in (valid time - interval_start, valid
  // time] (querydata only), e.g. a 72 hour precipitation sum of Precipitation1h
  std::optional<std::string> time_aggregate;

  bool closed_range = true;
  bool strict = false;
  bool validate = false;
  bool desliver = false;

  // Bilinear cell subdivision count (0..10). When >0, inserts up to N-1 interior
  // samples on the bilinear level curve between consecutive edge intersections,
  // smoothing diamond-like artifacts caused by lone high pixels. See
  // subdivide_min_cell_pixels for the automatic sub-pixel gate.
  int subdivide = 0;

  // Minimum cell size in output pixels below which the subdivide setting is
  // silently forced to 0 for this render. Avoids wasted work when the grid is
  // sampled to sub-pixel density and the interior samples would not be visible.
  // Set to 0 to disable the gate entirely.
  double subdivide_min_cell_pixels = 2.0;

 private:
  virtual void generate_gridEngine(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState);

  // Contour grid data on its native grid, returns false if the data is not available so
  bool generate_gridNative(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState);
  virtual void generate_qEngine(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState);

  void selectLevel(const Engine::Querydata::Q& q) const;
  ContourRecipe makeRecipe(const State& theState,
                           const Engine::Contour::Options& theOptions,
                           const Fmi::SpatialReference& theCRS,
                           bool theSampled,
                           bool theTfp) const;
  ValuesPtr sumValues(const Engine::Querydata::Q& theQ,
                      const Engine::Querydata::Engine& theEngine,
                      const Spine::Parameter& theParam,
                      std::size_t theValuesHash,
                      const Fmi::DateTime& theValidTime) const;
  Engine::Querydata::Q sampleData(Engine::Querydata::Q q,
                                  const Spine::Parameter& param,
                                  const Fmi::DateTime& valid_time,
                                  const Fmi::SpatialReference& crs,
                                  const Fmi::Box& box,
                                  const std::optional<double>& sampleresolution,
                                  const State& theState);
  Engine::Contour::Options contourOptions(const Spine::Parameter& param,
                                          const Fmi::DateTime& valid_time,
                                          const Fmi::Box& box) const;
  void getMapShapes(const Engine::Gis::Engine& gis,
                    const Fmi::SpatialReference& crs,
                    const Fmi::Box& box,
                    const Fmi::Box& clipbox,
                    OGRGeometryPtr& inshape,
                    OGRGeometryPtr& outshape) const;
  OGRGeometryPtr clipIsoband(const OGRGeometry& geom,
                             const Fmi::Box& clipbox,
                             const OGRGeometryPtr& inshape,
                             const OGRGeometryPtr& outshape) const;
  void addIsoband(CTPP::CDT& theGlobals,
                  CTPP::CDT& object_cdt,
                  CTPP::CDT& group_cdt,
                  State& theState,
                  const OGRGeometry& geom,
                  const Isoband& isoband,
                  const Fmi::DateTime& valid_time,
                  const Fmi::SpatialReference& crs,
                  const Fmi::Box& box);

  void addHeatmapPoints(heatmap_t* hm,
                        const heatmap_stamp_t* hms,
                        const TS::TimeSeriesVector& values,
                        std::size_t nrows,
                        const Fmi::SpatialReference& crs,
                        const NFmiArea& area,
                        const Fmi::Box& box,
                        NFmiGrid& grid) const;
  std::shared_ptr<Engine::Querydata::QImpl> buildHeatmap(const Spine::Parameter& theParameter,
                                                         const Fmi::DateTime& theTime,
                                                         const State& theState);

};  // class IsobandLayer

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
