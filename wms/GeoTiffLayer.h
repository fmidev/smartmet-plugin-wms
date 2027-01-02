// ======================================================================
/*!
 * \brief GeoTiff output layer
 *
 * Produces raw GeoTiff output by fetching grid data directly from the
 * grid engine and writing it via GDAL. The normal template/SVG/Cairo
 * rendering pipeline is bypassed entirely.
 *
 * Uses the same parameter/producer/level/projection JSON structure as
 * the raster layer — just replace layer_type "raster" with "geotiff".
 * Only grid-engine data sources are supported (not point observations).
 */
// ======================================================================

#pragma once

#include "RasterLayer.h"

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{

class GeoTiffLayer : public RasterLayer
{
 public:
  // generate() is intentionally a no-op: geotiff products bypass the template pipeline
  void generate(Fmi::CDT& theGlobals, Fmi::CDT& theLayersCdt, State& theState) override;

  // generateGeoTiff() is inherited from RasterLayer
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
