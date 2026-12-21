// ======================================================================
/*!
 * \brief Map shapes in maps which reach beyond the antimeridian
 *
 * A map of a global cylindrical system, such as WebMercator or geographic
 * coordinates, may reach beyond the antimeridian, for example a Pacific view
 * from 0 to 360 degrees. The globe is shown again there: the contour engine
 * turns global data around the globe, and the shapes of the map must be
 * moved the same way by whole widths of the globe.
 */
// ======================================================================

#pragma once

#include <gis/Types.h>

namespace Fmi
{
class Box;
class SpatialReference;
}  // namespace Fmi

namespace SmartMet::Engine::Gis
{
class Engine;
}

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
// Normalize and clip a shared map without modifying the GIS cache.
OGRGeometryPtr clip_map(const Engine::Gis::Engine& gis,
                        const OGRGeometryPtr& shape,
                        const Fmi::SpatialReference& crs,
                        const Fmi::Box& mapBox,
                        const Fmi::Box& clipBox,
                        bool lines);

// Clip a shape to the clipping box of a map. If the map reaches beyond the antimeridian, the
// parts of the shape are moved into the box by whole widths of the globe and joined where they
// meet, otherwise the shape is just clipped. Polygons become their boundaries if lines are
// requested.
OGRGeometryPtr clip_around_globe(const OGRGeometry& theShape,
                                 const Fmi::SpatialReference& theCRS,
                                 const Fmi::Box& theMapBox,
                                 const Fmi::Box& theClipBox,
                                 bool theLines);

// The shape and its copies one or more widths of the globe away covering a map which reaches
// beyond the antimeridian, without clipping. The shape itself otherwise.
OGRGeometryPtr copy_around_globe(const OGRGeometryPtr& theShape,
                                 const Fmi::SpatialReference& theCRS,
                                 const Fmi::Box& theMapBox);

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
