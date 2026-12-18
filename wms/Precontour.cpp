#include "Precontour.h"
#include "PrecontourDiskStore.h"
#include <engines/contour/Options.h>
#include <gis/EPSGInfo.h>
#include <gis/OGR.h>
#include <gis/SpatialReference.h>
#include <macgyver/Exception.h>
#include <ogr_geometry.h>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Precontour
{
// ----------------------------------------------------------------------
/*!
 * \brief Test whether the contour engine would shift the data across the antimeridian
 *
 * Mirrors get_globe_shift() of the contour engine without the final test on the
 * extent of the data, hence it may return true when no shift would actually happen.
 * Such requests are simply contoured on the fly.
 */
// ----------------------------------------------------------------------

bool needsGlobeShift(const Fmi::SpatialReference& theCRS,
                     const Engine::Contour::Options& theOptions)
{
  if (!theOptions.bbox)
    return false;

  const auto epsg = theCRS.getEPSG();
  if (!epsg)
    return false;

  const auto info = Fmi::EPSGInfo::getInfo(*epsg);
  if (!info)
    return false;

  if (info->bbox.west != -180 || info->bbox.east != 180)
    return false;

  const double tolerance = (theCRS.isGeographic() ? 0.05 : 5000.0);
  const auto& bounds = info->bounds;
  const auto& bbox = *theOptions.bbox;

  return (bbox.west < bounds.west - tolerance || bbox.east > bounds.east + tolerance);
}

// ----------------------------------------------------------------------
/*!
 * \brief The options for precontouring a recipe
 */
// ----------------------------------------------------------------------

Engine::Contour::Options precontourOptions(const Engine::Contour::Options& theOptions)
{
  auto options = theOptions;
  options.bbox.reset();
  options.subdivide = 0;
  options.time = Fmi::DateTime();
  return options;
}

// ----------------------------------------------------------------------
/*!
 * \brief The store key for the data and time
 */
// ----------------------------------------------------------------------

std::optional<std::size_t> storeKey(const ContourRecipe& theRecipe,
                                    const Engine::Querydata::Q& theQ,
                                    const Fmi::DateTime& theTime)
{
  if (!theQ)
    return {};

  const auto model_hash = theQ->modelHashValue(theTime);
  if (model_hash == 0)
    return {};

  return PrecontourStore::key(model_hash, theRecipe.hash(), theTime);
}

// ----------------------------------------------------------------------
/*!
 * \brief Look up precontoured geometries for a request
 */
// ----------------------------------------------------------------------

namespace
{
PrecontourStore::GeometriesPtr find_key(PrecontourStore* theStore,
                                        std::size_t theModelHash,
                                        std::size_t theKey,
                                        const Fmi::SpatialReference& theCRS)
{
  auto geoms = theStore->find(theKey);
  if (geoms)
    return geoms;

  // Load from the disk store into the memory store. Files carry no spatial reference.
  auto* disk = theStore->disk();
  if (disk == nullptr)
    return {};
  auto loaded = disk->find(theModelHash, theKey);
  if (!loaded)
    return {};
  for (const auto& geom : *loaded)
    if (geom)
      geom->assignSpatialReference(theCRS.get());
  theStore->insert(theKey, theModelHash, loaded);
  return loaded;
}

// True if the request may use precontoured geometries
bool usable(PrecontourStore* theStore,
            const ContourRecipe& theRecipe,
            const Fmi::SpatialReference& theCRS,
            const Engine::Contour::Options& theOptions)
{
  if (theStore == nullptr || !theRecipe.ineligible.empty())
    return false;

  // Subdivision is active only at high zoom levels, where contouring on the fly is cheap
  if (theOptions.subdivide > 0)
    return false;

  return !needsGlobeShift(theCRS, theOptions);
}
}  // namespace

PrecontourStore::GeometriesPtr find(PrecontourStore* theStore,
                                    const ContourRecipe& theRecipe,
                                    const Engine::Querydata::Q& theQ,
                                    const Fmi::DateTime& theTime,
                                    const Fmi::SpatialReference& theCRS,
                                    const Engine::Contour::Options& theOptions)
{
  try
  {
    if (theRecipe.source != "querydata" || !usable(theStore, theRecipe, theCRS, theOptions))
      return {};

    const auto key = storeKey(theRecipe, theQ, theTime);
    if (!key)
      return {};

    return find_key(theStore, theQ->modelHashValue(theTime), *key, theCRS);
  }
  catch (...)
  {
    // The store is only an optimization
    Fmi::Exception(BCP, "Precontoured geometry lookup failed", nullptr).printError();
    return {};
  }
}

PrecontourStore::GeometriesPtr find(PrecontourStore* theStore,
                                    const ContourRecipe& theRecipe,
                                    std::size_t theModelHash,
                                    std::size_t theDataHash,
                                    const Fmi::DateTime& theTime,
                                    const Fmi::SpatialReference& theCRS,
                                    const Engine::Contour::Options& theOptions)
{
  try
  {
    if (theRecipe.source != "grid" || !usable(theStore, theRecipe, theCRS, theOptions))
      return {};

    const auto key = PrecontourStore::key(theDataHash, theRecipe.hash(), theTime);
    return find_key(theStore, theModelHash, key, theCRS);
  }
  catch (...)
  {
    Fmi::Exception(BCP, "Precontoured geometry lookup failed", nullptr).printError();
    return {};
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Clip stored isobands into new geometries
 */
// ----------------------------------------------------------------------

std::vector<OGRGeometryPtr> clipIsobands(const PrecontourStore::Geometries& theGeometries,
                                         const Fmi::Box& theBox)
{
  try
  {
    std::vector<OGRGeometryPtr> ret;
    ret.reserve(theGeometries.size());
    for (const auto& geom : theGeometries)
    {
      if (!geom || geom->IsEmpty() != 0)
        ret.emplace_back();
      else
        ret.emplace_back(Fmi::OGR::polyclip(*geom, theBox));
    }
    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to clip precontoured isobands");
  }
}

}  // namespace Precontour
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
