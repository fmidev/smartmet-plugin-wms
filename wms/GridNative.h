// ======================================================================
/*!
 * \brief Native grid values and coordinates for contouring grid data
 *
 * When precontouring is enabled for a grid producer, its isoband and
 * isoline layers contour the native grid with the contour engine as
 * querydata layers do, instead of letting the query server contour data
 * resampled to the requested image. The query server still selects the
 * data, maps the parameter, applies functions and interpolates in time.
 * See docs/precontouring.md.
 */
// ======================================================================

#pragma once

#include "ParameterInfo.h"
#include <gis/CoordinateMatrix.h>
#include <macgyver/DateTime.h>
#include <newbase/NFmiDataMatrix.h>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>

namespace Fmi
{
class SpatialReference;
}  // namespace Fmi

namespace SmartMet
{
namespace Engine
{
namespace Grid
{
class Engine;
}  // namespace Grid
}  // namespace Engine

namespace Plugin
{
namespace Dali
{
namespace GridNative
{
// What to fetch: everything the query server needs to select the values
struct Spec
{
  std::string producer;  // grid producer name
  std::string parameter;
  std::optional<double> multiplier;
  std::optional<double> offset;
  ParameterInfo paraminfo;  // geometry, level and forecast selections

  std::size_t hash() const;
};

using SpecPtr = std::shared_ptr<const Spec>;

// The values of the native grid as the query server returns them. Contouring needs
// them as a matrix, see matrix(), which a lookup of precontoured contours does not.
struct Values
{
  std::shared_ptr<const std::vector<float>> data;  // rows of nx values, empty after lookup()
  std::size_t nx = 0;
  std::size_t ny = 0;
  int geometry = 0;  // grid geometry id
  bool global = false;
  bool flipped = false;   // rows were reversed to order them from south to north
  std::size_t hash = 0;   // identifies the values
  std::size_t model = 0;  // identifies the generation, see modelHash()
  std::optional<Fmi::DateTime> origintime;
};

// The identity of a grid generation, used to remove its precontoured contours
std::size_t modelHash(unsigned int theProducerId, unsigned int theGenerationId);

// Fetch the native values of the latest data at the given time. Returns nothing if there
// is no data.
std::optional<Values> fetch(const Engine::Grid::Engine& theGridEngine,
                            const Spec& theSpec,
                            const Fmi::DateTime& theTime);

// As fetch, but if the values are known to equal those of an earlier fetch, the values
// themselves (data) are left out: only their hash and properties are returned. Use fetch
// to get the values when needed.
std::optional<Values> lookup(const Engine::Grid::Engine& theGridEngine,
                             const Spec& theSpec,
                             const Fmi::DateTime& theTime);

// The coordinates of the values projected to the spatial reference, cached
// The values as a matrix for the contour engine: rows from south to north, missing values
// as NaN, and for a global grid an extra column repeating the first one.
std::shared_ptr<NFmiDataMatrix<float>> matrix(const Values& theValues);

std::shared_ptr<Fmi::CoordinateMatrix> coordinates(const Values& theValues,
                                                   const Fmi::SpatialReference& theCRS);

}  // namespace GridNative
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
