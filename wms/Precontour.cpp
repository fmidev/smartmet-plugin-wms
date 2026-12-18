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
PrecontourStore::StoredPtr find_key(PrecontourStore* theStore,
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
  for (const auto& geom : loaded->geometries)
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

PrecontourStore::StoredPtr find(PrecontourStore* theStore,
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

PrecontourStore::StoredPtr find(PrecontourStore* theStore,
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

namespace
{
bool disjoint(const OGREnvelope& theEnv, const Fmi::Box& theBox)
{
  return (theEnv.MaxX < theBox.xmin() || theEnv.MinX > theBox.xmax() ||
          theEnv.MaxY < theBox.ymin() || theEnv.MinY > theBox.ymax());
}

// The polygons meeting the box without their holes outside it. A polygon whose exterior
// is outside the box cannot surround it either, and a hole outside the box does not
// change what is inside it.
OGRGeometryPtr select_polygons(const OGRGeometry& theGeom,
                               const std::vector<OGREnvelope>& thePaths,
                               const Fmi::Box& theBox)
{
  auto ret = std::make_shared<OGRMultiPolygon>();
  std::size_t path = 0;

  auto add = [&](const OGRPolygon& poly)
  {
    const auto nholes = static_cast<std::size_t>(poly.getNumInteriorRings());
    if (poly.getExteriorRing() == nullptr)
      return;
    if (path + nholes >= thePaths.size() || disjoint(thePaths[path], theBox))
    {
      path += 1 + nholes;
      return;
    }

    std::vector<int> holes;
    for (std::size_t i = 0; i < nholes; i++)
      if (!disjoint(thePaths[path + 1 + i], theBox))
        holes.push_back(static_cast<int>(i));
    path += 1 + nholes;

    if (holes.size() == nholes)
    {
      ret->addGeometry(&poly);
      return;
    }

    auto* newpoly = new OGRPolygon;
    newpoly->addRing(poly.getExteriorRing());
    for (auto i : holes)
      newpoly->addRing(poly.getInteriorRing(i));
    ret->addGeometryDirectly(newpoly);
  };

  if (wkbFlatten(theGeom.getGeometryType()) == wkbPolygon)
    add(*theGeom.toPolygon());
  else
    for (const auto* poly : *theGeom.toMultiPolygon())
      add(*poly);

  ret->assignSpatialReference(theGeom.getSpatialReference());
  return ret;
}

// The linestrings meeting the box
OGRGeometryPtr select_lines(const OGRGeometry& theGeom,
                            const std::vector<OGREnvelope>& thePaths,
                            const Fmi::Box& theBox)
{
  auto ret = std::make_shared<OGRMultiLineString>();
  if (wkbFlatten(theGeom.getGeometryType()) == wkbLineString)
  {
    if (!thePaths.empty() && !disjoint(thePaths[0], theBox))
      ret->addGeometry(&theGeom);
  }
  else
  {
    std::size_t path = 0;
    for (const auto* line : *theGeom.toMultiLineString())
    {
      if (path < thePaths.size() && !disjoint(thePaths[path], theBox))
        ret->addGeometry(line);
      ++path;
    }
  }
  ret->assignSpatialReference(theGeom.getSpatialReference());
  return ret;
}

// The parts of a stored geometry meeting the box, or the geometry itself if its paths
// are not known
OGRGeometryPtr select_paths(const PrecontourStore::Stored& theStored,
                            std::size_t theIndex,
                            const Fmi::Box& theBox)
{
  const auto& geom = theStored.geometries[theIndex];
  if (!geom || theIndex >= theStored.paths.size())
    return geom;

  switch (wkbFlatten(geom->getGeometryType()))
  {
    case wkbPolygon:
    case wkbMultiPolygon:
      return select_polygons(*geom, theStored.paths[theIndex], theBox);
    case wkbLineString:
    case wkbMultiLineString:
      return select_lines(*geom, theStored.paths[theIndex], theBox);
    default:
      return geom;
  }
}
}  // namespace

std::vector<OGRGeometryPtr> clipIsobands(const PrecontourStore::Stored& theStored,
                                         const Fmi::Box& theBox)
{
  try
  {
    std::vector<OGRGeometryPtr> ret;
    ret.reserve(theStored.geometries.size());
    for (std::size_t i = 0; i < theStored.geometries.size(); i++)
    {
      auto geom = select_paths(theStored, i, theBox);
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

std::vector<OGRGeometryPtr> selectIsolines(const PrecontourStore::Stored& theStored,
                                           const Fmi::Box& theBox)
{
  try
  {
    std::vector<OGRGeometryPtr> ret;
    ret.reserve(theStored.geometries.size());
    for (std::size_t i = 0; i < theStored.geometries.size(); i++)
      ret.push_back(select_paths(theStored, i, theBox));
    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to select precontoured isolines");
  }
}

}  // namespace Precontour
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
