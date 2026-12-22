#include "Precontour.h"
#include "PrecontourDiskStore.h"
#include <engines/contour/Options.h>
#include <gis/EPSGInfo.h>
#include <gis/OGR.h>
#include <gis/SpatialReference.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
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
 * \brief The store key of full grid contours
 */
// ----------------------------------------------------------------------

std::size_t fullGridKey(const ContourRecipe& theRecipe,
                        std::size_t theDataHash,
                        const Fmi::DateTime& theTime)
{
  return PrecontourStore::key(theDataHash, theRecipe.hash(), theTime);
}

// ----------------------------------------------------------------------
/*!
 * \brief The queue key of a grid job
 */
// ----------------------------------------------------------------------

std::size_t gridJobKey(const ContourRecipe& theRecipe,
                       std::size_t theModelHash,
                       const Fmi::DateTime& theTime)
{
  auto key = theRecipe.hash();
  Fmi::hash_combine(key, theModelHash);
  Fmi::hash_combine(key, Fmi::hash_value(theTime));
  return key;
}

// ----------------------------------------------------------------------
/*!
 * \brief The store key for the querydata and time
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

  return fullGridKey(theRecipe, model_hash, theTime);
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
  return theStore != nullptr && Precontour::usable(theRecipe, theCRS, theOptions);
}
}  // namespace

bool usable(const ContourRecipe& theRecipe,
            const Fmi::SpatialReference& theCRS,
            const Engine::Contour::Options& theOptions)
{
  if (!theRecipe.ineligible.empty())
    return false;

  // Subdivision is active only at high zoom levels, where contouring on the fly is cheap
  if (theOptions.subdivide > 0)
    return false;

  return !needsGlobeShift(theCRS, theOptions);
}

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

    const auto key = fullGridKey(theRecipe, theDataHash, theTime);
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
// True if the envelope is outside the box. It is then on the far side of an edge of the
// box, and any path inside it can be replaced by a straight line between its ends without
// changing the parts of the geometry inside the box: the line stays on that side.
bool disjoint(const OGREnvelope& theEnv, const Fmi::Box& theBox)
{
  return (theEnv.MaxX < theBox.xmin() || theEnv.MinX > theBox.xmax() ||
          theEnv.MaxY < theBox.ymin() || theEnv.MinY > theBox.ymax());
}

double signed_area(const std::vector<OGRRawPoint>& thePoints)
{
  double area = 0;
  for (std::size_t i = 0; i + 1 < thePoints.size(); i++)
    area += thePoints[i].x * thePoints[i + 1].y - thePoints[i + 1].x * thePoints[i].y;
  return 0.5 * area;
}

// The points of a long path with its chunks beyond the box replaced by straight lines.
// Returns false if no chunk could be replaced.
bool shortcut(const OGRSimpleCurve& theCurve,
              const PrecontourStore::Path& thePath,
              const PrecontourStore::Index& theIndex,
              const Fmi::Box& theBox,
              std::vector<OGRRawPoint>& thePoints)
{
  if (thePath.chunk_count == 0)
    return false;

  const std::size_t n = theCurve.getNumPoints();
  const std::size_t chunk = PrecontourStore::ChunkSize;
  if (thePath.first_chunk + thePath.chunk_count > theIndex.chunks.size() ||
      thePath.chunk_count != (n + chunk - 1) / chunk)
    return false;

  bool changed = false;
  thePoints.clear();
  auto add = [&](std::size_t i)
  { thePoints.push_back(OGRRawPoint(theCurve.getX(int(i)), theCurve.getY(int(i)))); };

  for (std::size_t k = 0; k < thePath.chunk_count; k++)
  {
    const std::size_t start = k * chunk;
    const std::size_t end = std::min(n, start + chunk);
    if (end - start > 2 && disjoint(theIndex.chunks[thePath.first_chunk + k], theBox))
    {
      add(start);
      add(end - 1);
      changed = true;
    }
    else
      for (std::size_t i = start; i < end; i++)
        add(i);
  }
  return changed;
}

// A ring of the polygon to clip: shortened if possible. The orientation of the ring
// decides which side of it is inside the polygon, so a shortened ring is used only if
// its orientation is still that of the original.
OGRLinearRing* clip_ring(const OGRLinearRing& theRing,
                         const PrecontourStore::Path& thePath,
                         const PrecontourStore::Index& theIndex,
                         const Fmi::Box& theBox,
                         std::vector<OGRRawPoint>& thePoints)
{
  if (thePath.area != 0 && shortcut(theRing, thePath, theIndex, theBox, thePoints) &&
      thePoints.size() >= 4)
  {
    const double area = signed_area(thePoints);
    if ((area > 0) == (thePath.area > 0) && area != 0)
    {
      auto* ring = new OGRLinearRing;
      ring->setPoints(static_cast<int>(thePoints.size()), thePoints.data());
      return ring;
    }
  }
  return theRing.clone();
}

// The polygons meeting the box without their holes outside it, and with the long rings
// shortened outside the box. A polygon whose exterior is outside the box cannot surround
// it either, and a hole outside the box does not change what is inside it.
OGRGeometryPtr select_polygons(const OGRGeometry& theGeom,
                               const PrecontourStore::Index& theIndex,
                               const Fmi::Box& theBox)
{
  auto ret = std::make_shared<OGRMultiPolygon>();
  const auto& paths = theIndex.paths;
  std::size_t path = 0;
  std::vector<OGRRawPoint> points;

  auto add = [&](const OGRPolygon& poly)
  {
    const auto nholes = static_cast<std::size_t>(poly.getNumInteriorRings());
    if (poly.getExteriorRing() == nullptr)
      return;
    if (path + nholes >= paths.size() || disjoint(paths[path].envelope, theBox))
    {
      path += 1 + nholes;
      return;
    }

    auto* newpoly = new OGRPolygon;
    newpoly->addRingDirectly(
        clip_ring(*poly.getExteriorRing(), paths[path], theIndex, theBox, points));
    for (std::size_t i = 0; i < nholes; i++)
    {
      const auto& hole = paths[path + 1 + i];
      if (!disjoint(hole.envelope, theBox))
        newpoly->addRingDirectly(
            clip_ring(*poly.getInteriorRing(int(i)), hole, theIndex, theBox, points));
    }
    path += 1 + nholes;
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

// The linestrings meeting the box, with the long ones shortened outside the box
OGRGeometryPtr select_lines(const OGRGeometry& theGeom,
                            const PrecontourStore::Index& theIndex,
                            const Fmi::Box& theBox)
{
  auto ret = std::make_shared<OGRMultiLineString>();
  std::vector<OGRRawPoint> points;
  std::size_t path = 0;

  auto add = [&](const OGRLineString& line)
  {
    if (path < theIndex.paths.size() && !disjoint(theIndex.paths[path].envelope, theBox))
    {
      if (shortcut(line, theIndex.paths[path], theIndex, theBox, points))
      {
        auto* newline = new OGRLineString;
        newline->setPoints(static_cast<int>(points.size()), points.data());
        ret->addGeometryDirectly(newline);
      }
      else
        ret->addGeometry(&line);
    }
    ++path;
  };

  if (wkbFlatten(theGeom.getGeometryType()) == wkbLineString)
    add(*theGeom.toLineString());
  else
    for (const auto* line : *theGeom.toMultiLineString())
      add(*line);

  ret->assignSpatialReference(theGeom.getSpatialReference());
  return ret;
}

// The parts of a stored geometry needed for clipping it with the box, or the geometry
// itself if its paths are not known
OGRGeometryPtr select_paths(const PrecontourStore::Stored& theStored,
                            std::size_t theIndex,
                            const Fmi::Box& theBox)
{
  const auto& geom = theStored.geometries[theIndex];
  if (!geom || theIndex >= theStored.index.size())
    return geom;

  switch (wkbFlatten(geom->getGeometryType()))
  {
    case wkbPolygon:
    case wkbMultiPolygon:
      return select_polygons(*geom, theStored.index[theIndex], theBox);
    case wkbLineString:
    case wkbMultiLineString:
      return select_lines(*geom, theStored.index[theIndex], theBox);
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
