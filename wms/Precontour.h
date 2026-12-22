// ======================================================================
/*!
 * \brief Helpers for using precontoured geometries in requests
 *
 * See docs/precontouring.md.
 */
// ======================================================================

#pragma once

#include "ContourUsage.h"
#include "PrecontourStore.h"
#include <engines/querydata/Q.h>
#include <gis/Box.h>
#include <gis/Types.h>
#include <macgyver/DateTime.h>
#include <optional>
#include <vector>

namespace Fmi
{
class SpatialReference;
}

namespace SmartMet
{
namespace Engine
{
namespace Contour
{
struct Options;
}
}  // namespace Engine

namespace Plugin
{
namespace Dali
{
namespace Precontour
{
// True if the contour engine would shift global data across the antimeridian for the
// bounding box of the options. Conservative: the data extent is not checked.
bool needsGlobeShift(const Fmi::SpatialReference& theCRS,
                     const Engine::Contour::Options& theOptions);

// The options used for precontouring a recipe: those of the request without the
// bounding box and subdivision. The time is set per time step.
Engine::Contour::Options precontourOptions(const Engine::Contour::Options& theOptions);

// The store key of full grid contours, the only one: precontouring, the jobs queued by
// requests and the lookups of requests must all use it, or they would not find each
// other's contours. The recipe hash covers the contouring options normalized by
// ContourRecipe::optionsHash(), that is without the time, the bounding box, subdivision
// and threads, so a request and a precontouring job of the same field get the same key.
// The data hash identifies the values: the model hash of querydata for the time, the
// values hash of grid data (GridNative::Values::hash).
std::size_t fullGridKey(const ContourRecipe& theRecipe,
                        std::size_t theDataHash,
                        const Fmi::DateTime& theTime);

// The queue key of a grid job: the store key depends on the values, which the
// precontouring threads fetch only when running the job. Precontouring and requests
// identify grid jobs by the recipe, the generation and the time instead.
std::size_t gridJobKey(const ContourRecipe& theRecipe,
                       std::size_t theModelHash,
                       const Fmi::DateTime& theTime);

// The store key of the recipe for the given querydata and time, empty if the data
// does not have the time
std::optional<std::size_t> storeKey(const ContourRecipe& theRecipe,
                                    const Engine::Querydata::Q& theQ,
                                    const Fmi::DateTime& theTime);

// True if a request may use full grid contours of the recipe: the recipe is eligible,
// subdivision is not active at this zoom level and the data need not be shifted across
// the antimeridian
bool usable(const ContourRecipe& theRecipe,
            const Fmi::SpatialReference& theCRS,
            const Engine::Contour::Options& theOptions);

// Look up precontoured geometries for a request. Returns an empty pointer if the
// recipe is not eligible, the options need box dependent processing, or nothing
// has been stored.
PrecontourStore::StoredPtr find(PrecontourStore* theStore,
                                const ContourRecipe& theRecipe,
                                const Engine::Querydata::Q& theQ,
                                const Fmi::DateTime& theTime,
                                const Fmi::SpatialReference& theCRS,
                                const Engine::Contour::Options& theOptions);

// The same for grid data: the model identifies the generation for removing the contours,
// the data hash the values
PrecontourStore::StoredPtr find(PrecontourStore* theStore,
                                const ContourRecipe& theRecipe,
                                std::size_t theModelHash,
                                std::size_t theDataHash,
                                const Fmi::DateTime& theTime,
                                const Fmi::SpatialReference& theCRS,
                                const Engine::Contour::Options& theOptions);

// Clip stored isobands with the box into new geometries. Empty results are kept as
// null pointers so that the indices still match the isobands. Polygons and holes whose
// envelope is outside the box are skipped without looking at their points.
std::vector<OGRGeometryPtr> clipIsobands(const PrecontourStore::Stored& theStored,
                                         const Fmi::Box& theBox);

// The stored isolines with only the linestrings whose envelope meets the box. The
// caller still clips them with the box.
std::vector<OGRGeometryPtr> selectIsolines(const PrecontourStore::Stored& theStored,
                                           const Fmi::Box& theBox);

}  // namespace Precontour
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
