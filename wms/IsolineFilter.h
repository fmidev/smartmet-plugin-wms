// ======================================================================
/*!
 * \brief Various filters for isolines/isobands to smoothen them etc
 */
// ======================================================================

#pragma once

#include "BezierFit.h"
#include <gis/GeometrySmoother.h>
#include <gis/Types.h>
#include <gis/VertexCounter.h>
#include <json/forwards.h>
#include <sys/types.h>
#include <cstddef>
#include <string>
#include <vector>

class OGRGeometry;
class OGRLineString;
class OGRLinearRing;

namespace Fmi
{
class Box;
}  // namespace Fmi

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{

class BezierCache;

class IsolineFilter
{
 public:
  void init(Json::Value& theJson);
  std::size_t hash_value() const;

  void bbox(const Fmi::Box& box);
  void apply(std::vector<OGRGeometryPtr>& geoms, bool preserve_topology);

  // Bezier fitting support
  bool bezierEnabled() const { return m_bezierAccuracy > 0; }

  // Fitting and smoothing depend on the vertices of whole rings and lines, which differ
  // near the edges between contours of the tile and full grid contours clipped to it.
  // Such layers do not use full grid contours.
  bool needsTileGeometry() const
  {
    return bezierEnabled() || m_type != Fmi::GeometrySmoother::Type::None;
  }

  // Export geometry to SVG with Bezier curves.
  // Must be called after apply() which populates the vertex counter.
  // The box transforms from projection to pixel coordinates.
  // The cache shares fitted cubics between adjacent isobands (and any
  // isolines that overlay them) so shared edges are bit-identical and
  // gap-free. Pass nullptr to fit without caching.
  std::string toBezierSvg(const OGRGeometry& geom,
                          const Fmi::Box& box,
                          double precision,
                          BezierCache* cache = nullptr) const;

 private:
  void initBezier(Json::Value& theJson);
  void initValidate(Json::Value& theJson);
  void applyWithBackoff(std::vector<OGRGeometryPtr>& geoms, bool preserve_topology);

  Fmi::GeometrySmoother smoother;

  // Adaptive validity backoff settings (enabled by default; set "validate":false
  // to turn off). When enabled, after smoothing we test geometry validity and,
  // if any isoband self-intersects (which makes it invalid for clipping),
  // re-smooth the whole set at a halved radius until every geometry is valid.
  // Re-smoothing the whole set keeps the shared edges between adjacent isobands
  // coherent (gap-free), unlike a per-band repair such as MakeValid. Falls back
  // to the unsmoothed (and thus simple) input if no valid radius is found within
  // the budget. Only active when a smoothing filter is configured, so no
  // validity check is done on unsmoothed geometry.
  bool m_validate = true;
  int m_validateTries = 4;       // max halvings before giving up
  bool m_validateBisect = true;  // one step back towards a larger valid radius
  bool m_validateDebug = false;  // log when a backoff fires

  // Smoother parameters retained so the adaptive path can drive a private trial
  // smoother at varying radius without disturbing `smoother`. The metric radius
  // is filled in by bbox() (the configured radius is in pixels).
  Fmi::GeometrySmoother::Type m_type = Fmi::GeometrySmoother::Type::None;
  double m_radiusPixels = 0;
  double m_radiusMetric = 0;
  uint m_iterations = 1;

  // Taubin lambda|mu parameters (only used when type == taubin).
  double m_lambda = 0.5;
  double m_mu = -0.53;

  // Bezier fitting settings
  double m_bezierAccuracy = 0;  // 0 = disabled; accuracy in pixels
  int m_bezierMaxDepth = 10;

  // Vertex counter populated during apply() when bezier is enabled.
  // Always populated so that shared edges are detected unconditionally.
  Fmi::VertexCounter m_vertexCounter;

  // Fit a polyline to cubics, optionally reusing a cached result for the
  // same canonical-direction polyline. The returned cubics are in the
  // direction of the input points (cache reverses internally if needed).
  // When closed=true the polyline must include its closing duplicate
  // (v_0 at both ends) and the fit is C1-continuous across the closure.
  std::vector<Fmi::BezierFit::CubicBez> fitWithCache(
      const std::vector<Fmi::BezierFit::Point>& points,
      BezierCache* cache,
      bool closed = false) const;

  // Internal helpers for Bezier SVG export
  void writeBezierLineStringSvg(std::string& out,
                                const OGRLineString* geom,
                                const Fmi::Box& box,
                                double rfactor,
                                int decimals,
                                BezierCache* cache) const;

  void writeBezierLinearRingSvg(std::string& out,
                                const OGRLinearRing* geom,
                                const Fmi::Box& box,
                                double rfactor,
                                int decimals,
                                BezierCache* cache) const;

  void writeBezierSvg(std::string& out,
                      const OGRGeometry* geom,
                      const Fmi::Box& box,
                      double rfactor,
                      int decimals,
                      BezierCache* cache) const;
};

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
