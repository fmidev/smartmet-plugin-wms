#include "AroundGlobe.h"
#include <gis/Box.h>
#include <gis/CoordinateTransformation.h>
#include <gis/EPSGInfo.h>
#include <gis/GeometryBuilder.h>
#include <gis/OGR.h>
#include <gis/SpatialReference.h>
#include <macgyver/Exception.h>
#include <macgyver/Cache.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <ogr_geometry.h>
#include <optional>
#include <utility>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{
// The globe of the coordinates: the western edge and the width
struct Globe
{
  double west;
  double width;
};

// ----------------------------------------------------------------------
/*!
 * \brief Is a trip around the globe a shift of the x-coordinate by the width of the CRS?
 *
 * It is in geographic coordinates and in the cylindrical projections such as WebMercator:
 * the meridians are vertical lines where the bounds of the system say they are, and the
 * parallels are horizontal lines. The area of use of a polar system such as EPSG:3413 covers
 * all the longitudes too. The contour engine tests the same.
 */
// ----------------------------------------------------------------------

bool is_cylindrical(const Fmi::SpatialReference& theCRS, const Fmi::EPSGInfo::EPSG& theInfo)
{
  const auto& bbox = theInfo.bbox;
  const auto& bounds = theInfo.bounds;

  const double width = bounds.east - bounds.west;

  // Three meridians and three parallels of the area of use. The edge parallels are not used
  // since a pole may be a singular point.

  const double height = bbox.north - bbox.south;
  const std::array<double, 3> lon{bbox.west, (bbox.west + bbox.east) / 2, bbox.east};
  const std::array<double, 3> lat{
      bbox.south + height / 4, bbox.south + height / 2, bbox.north - height / 4};

  std::vector<double> x;
  std::vector<double> y;
  for (const auto la : lat)
    for (const auto lo : lon)
    {
      x.push_back(lo);
      y.push_back(la);
    }

  Fmi::CoordinateTransformation transformation("WGS84", theCRS);
  transformation.transform(x, y);

  // The conditions are written so that NaN fails them

  const double tolerance = 1e-6 * width;
  const std::array<double, 3> meridian_x{bounds.west, (bounds.west + bounds.east) / 2, bounds.east};

  for (auto j = 0UL; j < lat.size(); j++)
    for (auto i = 0UL; i < lon.size(); i++)
    {
      const auto pos = j * lon.size() + i;
      if (!(std::abs(x[pos] - meridian_x[i]) <= tolerance))
        return false;
      if (!(std::abs(y[pos] - y[j * lon.size()]) <= tolerance))
        return false;
    }

  return true;
}

// The test needs a transformation, and is hence done once for each system
bool is_cylindrical(int theEPSG,
                    const Fmi::SpatialReference& theCRS,
                    const Fmi::EPSGInfo::EPSG& theInfo)
{
  static std::mutex mutex;
  static std::map<int, bool> known;

  {
    std::lock_guard<std::mutex> lock(mutex);
    auto pos = known.find(theEPSG);
    if (pos != known.end())
      return pos->second;
  }

  const bool result = is_cylindrical(theCRS, theInfo);

  std::lock_guard<std::mutex> lock(mutex);
  known[theEPSG] = result;
  return result;
}

// ----------------------------------------------------------------------
/*!
 * \brief The globe of a global cylindrical system if the map reaches beyond its bounds
 *
 * The tolerance is the same as in the contour engine, which turns global data only in
 * such maps.
 */
// ----------------------------------------------------------------------

std::optional<Globe> globe_beyond(const Fmi::SpatialReference& theCRS, const Fmi::Box& theMapBox)
{
  const auto epsg = theCRS.getEPSG();
  if (!epsg)
    return {};

  const auto info = Fmi::EPSGInfo::getInfo(*epsg);
  if (!info || info->bbox.west != -180 || info->bbox.east != 180)
    return {};

  const auto& bounds = info->bounds;
  const double width = bounds.east - bounds.west;
  if (!(width > 0))
    return {};

  const double tolerance = (theCRS.isGeographic() ? 0.05 : 5000.0);
  if (theMapBox.xmin() >= bounds.west - tolerance && theMapBox.xmax() <= bounds.east + tolerance)
    return {};

  if (!is_cylindrical(*epsg, theCRS, *info))
    return {};

  return Globe{bounds.west, width};
}

// Add the polygons, lines and points of a geometry to a builder
void collect(Fmi::GeometryBuilder& theBuilder, const OGRGeometry& theGeom)
{
  switch (wkbFlatten(theGeom.getGeometryType()))
  {
    case wkbPolygon:
      theBuilder.add(dynamic_cast<OGRPolygon*>(theGeom.clone()));
      break;
    case wkbLineString:
      theBuilder.add(dynamic_cast<OGRLineString*>(theGeom.clone()));
      break;
    case wkbPoint:
      theBuilder.add(dynamic_cast<OGRPoint*>(theGeom.clone()));
      break;
    case wkbMultiPolygon:
    case wkbMultiLineString:
    case wkbMultiPoint:
    case wkbGeometryCollection:
    {
      const auto* collection = dynamic_cast<const OGRGeometryCollection*>(&theGeom);
      for (int i = 0, n = collection->getNumGeometries(); i < n; i++)
        collect(theBuilder, *collection->getGeometryRef(i));
      break;
    }
    default:
      throw Fmi::Exception(BCP, "Unsupported geometry type in a map shape")
          .addParameter("Type", theGeom.getGeometryName());
  }
}

// The seam near an x-coordinate, if any
std::optional<double> near_seam(double theX,
                                const std::vector<double>& theSeams,
                                double theTolerance)
{
  for (const auto seam : theSeams)
    if (std::abs(theX - seam) <= theTolerance)
      return seam;
  return {};
}

// Snap the edges of a shape cut at the antimeridian exactly to the seams of the copies of the
// globe, where the parts of the shape meet. The coordinates of the parts differ a little: the
// edges of the globe moved by a width of the globe differ in the last bits, and for example
// Natural Earth cuts the shapes at 179.999999 degrees, 0.1 meters from the antimeridian. A cut
// is a vertical line of points with the same x-coordinate, other points near the seams are not
// moved since that could fold the outline.

void snap(OGRSimpleCurve& theCurve, const std::vector<double>& theSeams, double theTolerance)
{
  const int n = theCurve.getNumPoints();
  if (n < 2)
    return;

  const bool closed = (theCurve.getX(0) == theCurve.getX(n - 1) &&
                       theCurve.getY(0) == theCurve.getY(n - 1) && n > 3);

  std::vector<std::pair<int, double>> moves;
  for (int i = 0; i < n; i++)
  {
    const double x = theCurve.getX(i);
    const auto seam = near_seam(x, theSeams, theTolerance);
    if (!seam || x == *seam)
      continue;

    int prev = i - 1;
    int next = i + 1;
    if (closed && i == 0)
      prev = n - 2;
    if (closed && i == n - 1)
      next = 1;

    if ((prev >= 0 && theCurve.getX(prev) == x) || (next < n && theCurve.getX(next) == x))
      moves.emplace_back(i, *seam);
  }

  for (const auto& move : moves)
    theCurve.setPoint(move.first, move.second, theCurve.getY(move.first));
}

void snap(OGRGeometry& theGeom, const std::vector<double>& theSeams, double theTolerance)
{
  switch (wkbFlatten(theGeom.getGeometryType()))
  {
    case wkbLineString:
    case wkbLinearRing:
      snap(dynamic_cast<OGRSimpleCurve&>(theGeom), theSeams, theTolerance);
      break;
    case wkbPolygon:
    {
      auto& polygon = dynamic_cast<OGRPolygon&>(theGeom);
      for (auto* ring : polygon)
        snap(*ring, theSeams, theTolerance);
      break;
    }
    case wkbMultiPolygon:
    case wkbMultiLineString:
    case wkbMultiPoint:
    case wkbGeometryCollection:
    {
      auto& collection = dynamic_cast<OGRGeometryCollection&>(theGeom);
      for (int i = 0, n = collection.getNumGeometries(); i < n; i++)
        snap(*collection.getGeometryRef(i), theSeams, theTolerance);
      break;
    }
    default:
      break;
  }
}

// Does a polygon have a point at a seam?
bool at_seam(const OGRPolygon& thePolygon, const std::vector<double>& theSeams)
{
  for (const auto* ring : thePolygon)
    for (int i = 0, n = ring->getNumPoints(); i < n; i++)
      if (std::find(theSeams.begin(), theSeams.end(), ring->getX(i)) != theSeams.end())
        return true;
  return false;
}

// Join the polygons which meet at the seams. A failed union keeps them as they are.
std::unique_ptr<OGRGeometry> join_at_seams(std::unique_ptr<OGRGeometry> theParts,
                                           const std::vector<double>& theSeams)
{
  if (wkbFlatten(theParts->getGeometryType()) != wkbMultiPolygon)
    return theParts;

  const auto& parts = dynamic_cast<const OGRMultiPolygon&>(*theParts);

  OGRMultiPolygon meeting;
  Fmi::GeometryBuilder builder;
  for (const auto* polygon : parts)
  {
    if (at_seam(*polygon, theSeams))
      meeting.addGeometry(polygon);
    else
      builder.add(dynamic_cast<OGRPolygon*>(polygon->clone()));
  }

  if (meeting.getNumGeometries() < 2)
    return theParts;

  std::unique_ptr<OGRGeometry> joined(meeting.UnionCascaded());
  if (!joined)
    return theParts;

  Fmi::OGR::normalizeWindingOrder(joined.get());
  collect(builder, *joined);
  return std::unique_ptr<OGRGeometry>(builder.build());
}

OGRGeometryPtr clip(const OGRGeometry& theGeom, const Fmi::Box& theBox, bool theLines)
{
  return OGRGeometryPtr(theLines ? Fmi::OGR::lineclip(theGeom, theBox)
                                 : Fmi::OGR::polyclip(theGeom, theBox));
}

// The GIS cache publishes immutable projected maps. Store only envelopes,
// in traversal order. A weak owner check prevents reuse after eviction even
// if a replacement map is allocated at the same address.
struct MapBounds
{
  std::weak_ptr<OGRGeometry> source;
  std::vector<OGREnvelope> envelopes;
};

// The box clipper visits collection members in order and puts their results
// into one builder. Keep that order, including holes with their owning polygon.
void collect_candidates(const OGRGeometry& shape,
                        const Fmi::Box& box,
                        OGRGeometryCollection& out,
                        const MapBounds* known,
                        MapBounds& pending,
                        std::size_t& index)
{
  const auto type = wkbFlatten(shape.getGeometryType());
  if (type == wkbGeometryCollection || type == wkbMultiPolygon || type == wkbMultiLineString)
  {
    const auto& parts = dynamic_cast<const OGRGeometryCollection&>(shape);
    for (int i = 0; i < parts.getNumGeometries(); ++i)
      collect_candidates(*parts.getGeometryRef(i), box, out, known, pending, index);
    return;
  }

  if (type == wkbPolygon || type == wkbLineString)
  {
    OGREnvelope bounds;
    if (known && index < known->envelopes.size())
      bounds = known->envelopes[index];
    else
    {
      shape.getEnvelope(&bounds);
      // Cap retained envelope payload at 512 KiB per map.
      if (!known && index < 16384)
        pending.envelopes.push_back(bounds);
    }
    ++index;
    if (bounds.MaxX < box.xmin() || bounds.MinX > box.xmax() ||
        bounds.MaxY < box.ymin() || bounds.MinY > box.ymax())
      return;
  }
  if (out.addGeometry(&shape) != OGRERR_NONE)
    throw Fmi::Exception(BCP, "Could not copy a map feature");
}

}  // namespace

OGRGeometryPtr clip_map(const OGRGeometryPtr& shape,
                        const Fmi::SpatialReference& crs,
                        const Fmi::Box& mapBox,
                        const Fmi::Box& clipBox,
                        bool lines)
{
  // Outside the canonical world a distant polygon may wrap into the tile.
  if (!globe_beyond(crs, mapBox) && dynamic_cast<const OGRGeometryCollection*>(shape.get()))
  {
    OGRGeometryCollection candidates;
    static Fmi::Cache::Cache<const OGRGeometry*, std::shared_ptr<const MapBounds>> cache(16);
    auto hit = cache.find(shape.get());
    const auto* known = hit && (*hit)->source.lock() == shape ? hit->get() : nullptr;
    MapBounds pending;
    std::size_t index = 0;
    collect_candidates(*shape, clipBox, candidates, known, pending, index);
    if (!known && !pending.envelopes.empty())
    {
      pending.source = shape;
      cache.upsert(shape.get(), std::make_shared<const MapBounds>(std::move(pending)));
    }
    candidates.assignSpatialReference(shape->getSpatialReference());
    Fmi::OGR::normalizeWindingOrder(&candidates);
    return clip(candidates, clipBox, lines);
  }

  std::unique_ptr<OGRGeometry> copy(shape->clone());
  Fmi::OGR::normalizeWindingOrder(copy.get());
  return clip_around_globe(*copy, crs, mapBox, clipBox, lines);
}


// ----------------------------------------------------------------------
/*!
 * \brief Clip a shape to the clipping box of a map reaching beyond the antimeridian
 */
// ----------------------------------------------------------------------

OGRGeometryPtr clip_around_globe(const OGRGeometry& theShape,
                                 const Fmi::SpatialReference& theCRS,
                                 const Fmi::Box& theMapBox,
                                 const Fmi::Box& theClipBox,
                                 bool theLines)
{
  try
  {
    const auto globe = globe_beyond(theCRS, theMapBox);
    if (!globe)
      return clip(theShape, theClipBox, theLines);

    // The parts are clipped to a slightly larger box, so that the edges cut by it are outside
    // the clipping box. Polygons stay polygons even when drawn as lines, so that the cut at
    // the antimeridian of the shape can be joined away before the final clip makes the lines.

    const double mx = 0.01 * (theClipBox.xmax() - theClipBox.xmin());
    const double my = 0.01 * (theClipBox.ymax() - theClipBox.ymin());
    const double x1 = theClipBox.xmin() - mx;
    const double y1 = theClipBox.ymin() - my;
    const double x2 = theClipBox.xmax() + mx;
    const double y2 = theClipBox.ymax() + my;

    const auto k1 = static_cast<long>(std::floor((x1 - globe->west) / globe->width));
    const auto k2 = static_cast<long>(std::floor((x2 - globe->west) / globe->width));

    std::vector<double> seams;
    for (auto k = k1; k <= k2 + 1; k++)
      seams.push_back(globe->west + static_cast<double>(k) * globe->width);
    const double tolerance = 1e-7 * globe->width;

    Fmi::GeometryBuilder builder;
    for (auto k = k1; k <= k2; k++)
    {
      const double dx = static_cast<double>(k) * globe->width;
      std::unique_ptr<OGRGeometry> part(
          Fmi::OGR::polyclip(theShape, Fmi::Box(x1 - dx, y1, x2 - dx, y2)));
      if (!part || part->IsEmpty())
        continue;
      if (k != 0)
        Fmi::OGR::translate(*part, dx, 0);
      snap(*part, seams, tolerance);
      collect(builder, *part);
    }

    // The parts of a polygon cut in two at the antimeridian of the shape meet again beyond it,
    // and are joined so that the cut is neither drawn nor an invalid overlap of the parts

    auto parts = join_at_seams(std::unique_ptr<OGRGeometry>(builder.build()), seams);

    return clip(*parts, theClipBox, theLines);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The shape and its copies covering a map reaching beyond the antimeridian
 *
 * The copies cover half a globe around the map too for the margins of the layers. The copies
 * may meet at the antimeridian of the shape, which does not matter in testing whether a point
 * is inside them.
 */
// ----------------------------------------------------------------------

OGRGeometryPtr copy_around_globe(const OGRGeometryPtr& theShape,
                                 const Fmi::SpatialReference& theCRS,
                                 const Fmi::Box& theMapBox)
{
  try
  {
    if (!theShape)
      return theShape;

    const auto globe = globe_beyond(theCRS, theMapBox);
    if (!globe)
      return theShape;

    const double half = globe->width / 2;
    const auto k1 =
        static_cast<long>(std::floor((theMapBox.xmin() - half - globe->west) / globe->width));
    const auto k2 =
        static_cast<long>(std::floor((theMapBox.xmax() + half - globe->west) / globe->width));

    Fmi::GeometryBuilder builder;
    for (auto k = k1; k <= k2; k++)
    {
      std::unique_ptr<OGRGeometry> copy(theShape->clone());
      if (k != 0)
        Fmi::OGR::translate(*copy, static_cast<double>(k) * globe->width, 0);
      collect(builder, *copy);
    }
    return OGRGeometryPtr(builder.build());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
