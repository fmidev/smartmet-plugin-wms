#pragma once

#include "ComputedFields.h"
#include "Intersections.h"
#include "Isoline.h"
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
#include <grid-files/grid/Typedefs.h>
#include <macgyver/DateTime.h>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

class OGRGeometry;
namespace CTPP
{
class CDT;
}  // namespace CTPP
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

class IsolineLayer : public Layer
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

  std::vector<Isoline> isolines;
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

  // If set, the layer's "parameter" is expected to be the TFP metaparameter
  // name ("TFP"); the underlying scalar is fetched from tfp->field and the
  // TFP field is computed on the fly before contouring.
  std::optional<ComputedFields::TfpOptions> tfp;

  bool strict = false;
  bool validate = false;
  bool desliver = false;

  // Bilinear cell subdivision count (0..10); see IsobandLayer for details.
  int subdivide = 0;

  // See IsobandLayer::subdivide_min_cell_pixels.
  double subdivide_min_cell_pixels = 2.0;

 protected:
  std::vector<OGRGeometryPtr> getIsolines(const std::vector<double>& isovalues,
                                          const State& theState);
  Engine::Querydata::Q q;  // Make used data available to derived IsolabelLayer
  T::FileId fileId = 0;
  T::MessageIndex messageIndex = 0;

 private:
  void selectLevel() const;
  void getMapShapes(const Engine::Gis::Engine& gis,
                    const Fmi::SpatialReference& crs,
                    const Fmi::Box& box,
                    const Fmi::Box& clipbox,
                    OGRGeometryPtr& inshape,
                    OGRGeometryPtr& outshape) const;
  Engine::Contour::Options contourOptions(const Spine::Parameter& param,
                                          const Fmi::DateTime& valid_time,
                                          const std::vector<double>& isovalues,
                                          const Fmi::Box& box) const;
  void addIsoline(CTPP::CDT& theGlobals,
                  CTPP::CDT& object_cdt,
                  CTPP::CDT& group_cdt,
                  State& theState,
                  const OGRGeometry& geom,
                  const Isoline& isoline,
                  const Fmi::SpatialReference& crs,
                  const Fmi::Box& box,
                  bool topojson);

  std::optional<std::vector<OGRGeometryPtr>> getIsolinesGridNative(
      const std::vector<double>& isovalues, const State& theState);

  std::vector<OGRGeometryPtr> getIsolinesGrid(const std::vector<double>& isovalues,
                                              const State& theState);
  std::vector<OGRGeometryPtr> getIsolinesQuerydata(const std::vector<double>& isovalues,
                                                   const State& theState);

};  // class IsolineLayer

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
