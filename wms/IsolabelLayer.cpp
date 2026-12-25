//======================================================================

#include "IsolabelLayer.h"
#include "Hash.h"
#include "Isoband.h"
#include "Isoline.h"
#include "IsolineFilter.h"
#include "JsonTools.h"
#include "ParameterInfo.h"
#include "Projection.h"
#include "State.h"
#include <boost/algorithm/string/join.hpp>
#include <boost/timer/timer.hpp>
#include <ctpp2/CDT.hpp>
#include <engines/grid/Engine.h>
#include <engines/querydata/ParameterOptions.h>
#include <engines/querydata/Q.h>
#include <fmt/format.h>
#include <gis/Box.h>
#include <gis/CoordinateTransformation.h>
#include <gis/OGR.h>
#include <gis/SpatialReference.h>
#include <grid-content/dataServer/definition/ServiceInterface.h>
#include <grid-files/common/Coordinate.h>
#include <grid-files/common/Typedefs.h>
#include <grid-files/grid/GridValue.h>
#include <grid-files/grid/GridValueList.h>
#include <grid-files/grid/Typedefs.h>
#include <json/value.h>
#include <macgyver/Cancellation.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/LocalDateTime.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeFormatter.h>
#include <newbase/NFmiArea.h>
#include <newbase/NFmiPoint.h>
#include <spine/Location.h>
#include <timeseries/ParameterFactory.h>
#include <timeseries/TimeSeries.h>
#include <timeseries/TimeSeriesInclude.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <locale>
#include <map>
#include <memory>
#include <ogr_geometry.h>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

// #define MYDEBUG 1
// #define MYDEBUG_DETAILS 1

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace
{

// Label status
enum class Status
{
  Undecided,
  Accepted,
  Rejected
};

// ----------------------------------------------------------------------

std::vector<std::size_t> find_max_positions(const std::vector<double>& values,
                                            bool is_closed,
                                            int stencil_size)
{
  std::vector<std::size_t> positions;

  const auto n = values.size();

  // Find positions which look like local minima over +-5 stencil_size points

  const int startpos = (is_closed ? 0 : stencil_size);
  const int endpos = (is_closed ? n - 1 : n - 1 - stencil_size);

  // Note that i%n would not work as intended below for negative i, hence +n
  for (int pos = startpos; pos <= endpos; ++pos)
  {
    bool ok = true;
    for (int i = 1; ok && i <= stencil_size; ++i)
    {
      const auto prev = (pos - i + n) % n;
      const auto next = (pos + i + n) % n;
      ok = (values[pos] < values[prev] && values[pos] < values[next]);
    }
    if (ok)
      positions.push_back(pos);
  }

  return positions;
}

// ----------------------------------------------------------------------

double curvature(const OGRLineString* geom, int pos, int stencil_size)
{
  const auto n = geom->getNumPoints();

  const auto minpos = (pos < stencil_size ? 0 : pos - stencil_size);
  const auto maxpos = (pos > n - stencil_size - 1 ? n - 1 : pos + stencil_size);

  // Cannot estimate unless we have at least a triangle
  if (maxpos - minpos < 3)
    return 999;

  double last_angle = 0;
  double sum = 0;

  for (int i = minpos; i <= maxpos - 1; ++i)
  {
    double angle =
        180 / M_PI * atan2(geom->getY(i + 1) - geom->getY(i), geom->getX(i + 1) - geom->getX(i));

    if (i > minpos)
    {
      // Add turn angle along the shortest route
      auto diff = angle - last_angle;
      if (diff < -180)
        diff += 360;
      else if (diff > 180)
        diff -= 360;
      sum += std::abs(diff);
    }

    last_angle = angle;
  }

  return sum;
}

void find_candidates(Candidates& candidates,
                     double isovalue,
                     int id,
                     double sine,
                     double cosine,
                     int stencil_size,
                     const OGRLineString* geom,
                     double min_isoline_length)
{
  if (geom == nullptr || geom->IsEmpty() != 0 || geom->get_Length() < min_isoline_length)
    return;

  // Gather rotated coordinates
  const auto n = geom->getNumPoints();
  std::vector<double> ycoords;
  ycoords.reserve(n);
  for (int i = 0; i < n; ++i)
    ycoords.push_back(sine * geom->getX(i) + cosine * geom->getY(i));

  const bool is_closed = (geom->getX(0) == geom->getX(n - 1) && geom->getY(0) == geom->getY(n - 1));

  auto positions = find_max_positions(ycoords, is_closed, stencil_size);

  for (const auto pos : positions)
  {
    double x2 = geom->getX(pos);
    double y2 = geom->getY(pos);

    const std::size_t prev = (pos + n - 1) % n;
    const std::size_t next = (pos + 1) % n;

    double x1 = geom->getX(prev);
    double y1 = geom->getY(prev);

    double x3 = geom->getX(next);
    double y3 = geom->getY(next);

    auto angle = 0.5 * (atan2(y3 - y2, x3 - x2) + atan2(y2 - y1, x2 - x1));
    angle *= 180 / M_PI;

    auto curv = curvature(geom, pos, stencil_size);

    candidates.emplace_back(isovalue, x2, y2, angle, curv, id, 0);
  }
}

void find_candidates(Candidates& candidates,
                     double isovalue,
                     int id,
                     double sine,
                     double cosine,
                     int stencil_size,
                     const OGRLinearRing* geom,
                     double min_isoline_length)
{
  if (geom == nullptr || geom->IsEmpty() != 0 || geom->get_Length() < min_isoline_length)
    return;

  // Gather rotated coordinates
  const auto n = geom->getNumPoints();
  std::vector<double> ycoords;
  ycoords.reserve(n);
  for (int i = 0; i < n; ++i)
    ycoords.push_back(sine * geom->getX(i) + cosine * geom->getY(i));

  const auto is_closed = true;

  auto positions = find_max_positions(ycoords, is_closed, stencil_size);

  for (const auto pos : positions)
  {
    double x2 = geom->getX(pos);
    double y2 = geom->getY(pos);

    const std::size_t prev = (pos + n - 1) % n;
    const std::size_t next = (pos + 1) % n;

    double x1 = geom->getX(prev);
    double y1 = geom->getY(prev);

    double x3 = geom->getX(next);
    double y3 = geom->getY(next);

    auto angle = 0.5 * (atan2(y3 - y2, x3 - x2) + atan2(y2 - y1, x2 - x1));
    angle *= 180 / M_PI;

    auto curv = curvature(geom, pos, stencil_size);

    candidates.emplace_back(isovalue, x2, y2, angle, curv, id, 0);
  }
}

void find_candidates(Candidates& candidates,
                     double isovalue,
                     int id,
                     double sine,
                     double cosine,
                     int stencil_size,
                     const OGRPolygon* geom,
                     double min_isoline_length)
{
  if (geom == nullptr || geom->IsEmpty() != 0)
    return;
  find_candidates(candidates,
                  isovalue,
                  id,
                  sine,
                  cosine,
                  stencil_size,
                  geom->getExteriorRing(),
                  min_isoline_length);
}

void find_candidates(Candidates& candidates,
                     double isovalue,
                     int& id,
                     double sine,
                     double cosine,
                     int stencil_size,
                     const OGRMultiLineString* geom,
                     double min_isoline_length)
{
  if (geom == nullptr || geom->IsEmpty() != 0)
    return;
  for (int i = 0, n = geom->getNumGeometries(); i < n; ++i)
    find_candidates(candidates,
                    isovalue,
                    ++id,
                    sine,
                    cosine,
                    stencil_size,
                    geom->getGeometryRef(i),
                    min_isoline_length);
}

void find_candidates(Candidates& candidates,
                     double isovalue,
                     int& id,
                     double sine,
                     double cosine,
                     int stencil_size,
                     const OGRMultiPolygon* geom,
                     double min_isoline_length)
{
  if (geom == nullptr || geom->IsEmpty() != 0)
    return;
  for (int i = 0, n = geom->getNumGeometries(); i < n; ++i)
    find_candidates(candidates,
                    isovalue,
                    ++id,
                    sine,
                    cosine,
                    stencil_size,
                    geom->getGeometryRef(i),
                    min_isoline_length);
}

void find_candidates(Candidates& candidates,
                     double isovalue,
                     int& id,
                     double sine,
                     double cosine,
                     int stencil_size,
                     const OGRGeometry* geom,
                     double min_isoline_length);

void find_candidates(Candidates& candidates,
                     double isovalue,
                     int& id,
                     double sine,
                     double cosine,
                     int stencil_size,
                     const OGRGeometryCollection* geom,
                     double min_isoline_length)
{
  if (geom == nullptr || geom->IsEmpty() != 0)
    return;
  for (int i = 0, n = geom->getNumGeometries(); i < n; ++i)
    find_candidates(candidates,
                    isovalue,
                    ++id,
                    sine,
                    cosine,
                    stencil_size,
                    geom->getGeometryRef(i),
                    min_isoline_length);
}

void find_candidates(Candidates& candidates,
                     double isovalue,
                     int& id,
                     double sine,
                     double cosine,
                     int stencil_size,
                     const OGRGeometry* geom,
                     double min_isoline_length)
{
  if (geom == nullptr || geom->IsEmpty() != 0)
    return;

  // Helper to shorten code
  auto dispatch = [&](auto const* g)
  {
    find_candidates(candidates, isovalue, ++id, sine, cosine, stencil_size, g, min_isoline_length);
  };

  switch (geom->getGeometryType())
  {
    case wkbLineString:
      dispatch(dynamic_cast<const OGRLineString*>(geom));
      break;
    case wkbLinearRing:
      dispatch(dynamic_cast<const OGRLinearRing*>(geom));
      break;
    case wkbPolygon:
      dispatch(dynamic_cast<const OGRPolygon*>(geom));
      break;
    case wkbMultiLineString:
      dispatch(dynamic_cast<const OGRMultiLineString*>(geom));
      break;
    case wkbMultiPolygon:
      dispatch(dynamic_cast<const OGRMultiPolygon*>(geom));
      break;
    case wkbGeometryCollection:
      dispatch(dynamic_cast<const OGRGeometryCollection*>(geom));
      break;
    default:
      break;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Distance of candidate to image edge
 *
 * We assume the candidate is inside the image so that we do not bother
 * calculating true distances to the corners even though they might be
 * the closest points.
 */
// ----------------------------------------------------------------------

double distance(const Candidate& candidate, const Fmi::Box& box)
{
  const auto dleft = std::abs(candidate.x);
  const auto dright = std::abs(candidate.x - box.width());
  const auto dtop = std::abs(candidate.y);
  const auto dbottom = std::abs(candidate.y - box.height());

  const auto dx = std::min(dleft, dright);
  const auto dy = std::min(dtop, dbottom);

  return std::min(dx, dy);
}

// ----------------------------------------------------------------------
/*!
 * \brief Remove bad candidates
 */
// ----------------------------------------------------------------------

Candidates remove_bad_candidates(const Candidates& candidates,
                                 const Fmi::Box& box,
                                 double max_angle,
                                 double min_distance_edge,
                                 double max_distance_edge,
                                 double max_curvature)
{
  Candidates candis;

  // Discard too angled labels and labels too close or far from the edges
  for (const auto& cand : candidates)
  {
    // Angle condition
    bool ok = (cand.angle >= -max_angle and cand.angle <= max_angle);
    // Edge conditions
    if (ok)
    {
      const auto dist = distance(cand, box);
      ok = (dist >= min_distance_edge && dist <= max_distance_edge);
    }
    if (ok)
      ok = (cand.curvature < max_curvature);

    if (ok)
      candis.push_back(cand);
  }
  return candis;
}

// Candidates further apart than this never interact: such pairs are neither
// ordering edges nor too close to each other.
const double max_edge_length = 250;

// Ordering edge between two candidates. Shortest weighted edges are processed first.
struct Edge
{
  double key = 0;  // length multiplied by the weights of the candidates
  std::uint32_t first = 0;
  std::uint32_t second = 0;

  Edge(double k, std::uint32_t f, std::uint32_t s) : key(k), first(f), second(s) {}

  // Total order so that the result does not depend on the sorting algorithm
  bool operator<(const Edge& other) const
  {
    if (key != other.key)
      return key < other.key;
    if (first != other.first)
      return first < other.first;
    return second < other.second;
  }
};

using Edges = std::vector<Edge>;
using Statuses = std::vector<Status>;  // Status of each candidate

// The algorithm here places minimum length limits for edges. For each candidate we list
// the candidates it cannot coexist with. If the candidate is selected, the ones in the
// list will be rejected.
using BadPairList = std::vector<std::uint32_t>;
using BadPairs = std::vector<BadPairList>;

// ----------------------------------------------------------------------
/*!
 * \brief Label box data which depends on one candidate only
 *
 * Calculated once per candidate instead of once per candidate pair.
 */
// ----------------------------------------------------------------------

struct LabelBox
{
  double ax = 0;  // unit vector along the text, the other box axis is (ay, -ax)
  double ay = 0;
  double lo1 = 0;  // range of own corners projected to axis (ax, ay)
  double hi1 = 0;
  double lo2 = 0;  // range of own corners projected to axis (ay, -ax)
  double hi2 = 0;
  double radius = 0;  // maximum distance from candidate location to a corner
};

using LabelBoxes = std::vector<LabelBox>;

// Range of corners projected to the given axis
std::pair<double, double> project(const Corners& corners, double ax, double ay)
{
  double lo = std::numeric_limits<double>::infinity();
  double hi = -lo;
  for (const auto& p : corners)
  {
    const double v = ax * p.x + ay * p.y;
    lo = std::min(lo, v);
    hi = std::max(hi, v);
  }
  return {lo, hi};
}

LabelBoxes create_label_boxes(const Candidates& candidates)
{
  const double rads = M_PI / 180;

  LabelBoxes boxes;
  boxes.reserve(candidates.size());

  for (const auto& c : candidates)
  {
    LabelBox box;
    box.ax = std::cos(c.angle * rads);
    box.ay = std::sin(c.angle * rads);
    std::tie(box.lo1, box.hi1) = project(c.corners, box.ax, box.ay);
    std::tie(box.lo2, box.hi2) = project(c.corners, box.ay, -box.ax);
    for (const auto& p : c.corners)
      box.radius = std::max(box.radius, std::hypot(p.x - c.x, p.y - c.y));
    boxes.push_back(box);
  }
  return boxes;
}

// Does one of the axes of box 1 separate it from the corners of candidate 2?
bool separates(const LabelBox& box1, const Candidate& c2)
{
  const auto [lo1, hi1] = project(c2.corners, box1.ax, box1.ay);
  if (box1.lo1 > hi1 || lo1 > box1.hi1)
    return true;
  const auto [lo2, hi2] = project(c2.corners, box1.ay, -box1.ax);
  return (box1.lo2 > hi2 || lo2 > box1.hi2);
}

// ----------------------------------------------------------------------
/*!
 * \brief Distance between two oriented label boxes.
 *
 * Hybrid metric: the separating-axis theorem on the four edge-normal
 * axes (two per box) decides whether the rotated rectangles overlap.
 * Overlap returns 0 — this catches perpendicular crossings that pure
 * corner-to-corner distance silently passed. For non-overlapping
 * pairs we keep the corner-to-corner minimum used historically: it
 * is an upper bound on the true Euclidean distance and matches the
 * tunings in min_distance_* thresholds, so spread-out placements
 * (e.g. ladder-aligned labels in concentric pressure rings) are
 * preserved.
 */
// ----------------------------------------------------------------------

double distance(const Candidate& c1,
                const LabelBox& box1,
                const Candidate& c2,
                const LabelBox& box2)
{
  if (!separates(box1, c2) && !separates(box2, c1))
    return 0.0;  // No separating axis exists — boxes overlap.

  // Found a separating axis — boxes do not overlap. Return the
  // historical corner-to-corner minimum so the existing
  // min_distance_* tunings keep their meaning. The minimum is searched
  // using squared distances to avoid 17 std::hypot calls for each pair.

  double best_dx = c1.x - c2.x;
  double best_dy = c1.y - c2.y;
  double best = best_dx * best_dx + best_dy * best_dy;

  for (const auto& p1 : c1.corners)
    for (const auto& p2 : c2.corners)
    {
      const double dx = p1.x - p2.x;
      const double dy = p1.y - p2.y;
      const double d2 = dx * dx + dy * dy;
      if (d2 < best)
      {
        best = d2;
        best_dx = dx;
        best_dy = dy;
      }
    }
  return std::hypot(best_dx, best_dy);
}

// ----------------------------------------------------------------------
/*!
 * \brief Uniform grid for finding candidates close to each other
 *
 * The cell size is chosen so that all candidates which may be closer than
 * max_edge_length to each other are either in the same cell or in adjacent cells.
 */
// ----------------------------------------------------------------------

using Cell = std::pair<std::int64_t, std::int64_t>;
using Grid = std::map<Cell, std::vector<std::uint32_t>>;

Grid create_grid(const Candidates& candidates, double cellsize)
{
  // Non-finite coordinates are not expected, but if any, placing them into one cell is safe
  auto index = [cellsize](double value)
  {
    const double pos = std::floor(value / cellsize);
    if (!(std::abs(pos) < 1e15))
      return std::int64_t{0};
    return static_cast<std::int64_t>(pos);
  };

  Grid grid;
  for (std::size_t i = 0; i < candidates.size(); i++)
    grid[{index(candidates[i].x), index(candidates[i].y)}].push_back(i);
  return grid;
}

// ----------------------------------------------------------------------
/*!
 * \brief Create candidate edges which satisfy distance conditions
 *
 * Too short edges are marked into bad_pairs instead.
 */
// ----------------------------------------------------------------------

Edges create_possible_edges(const Candidates& candidates,
                            BadPairs& bad_pairs,
                            double min_distance_self,
                            double min_distance_same,
                            double min_distance_other)
{
  const auto boxes = create_label_boxes(candidates);

  double max_radius = 0;
  for (const auto& box : boxes)
    max_radius = std::max(max_radius, box.radius);

  // The label distance is at least the distance between the candidate locations minus
  // the radiuses of the label boxes. One extra pixel protects against rounding errors.

  const double margin = max_edge_length + 1;
  const double cellsize = margin + 2 * max_radius;

  const auto grid = create_grid(candidates, cellsize);

  Edges edges;

  auto process_pair = [&](std::uint32_t a, std::uint32_t b)
  {
    const auto i = std::min(a, b);
    const auto j = std::max(a, b);
    const auto& c1 = candidates[i];
    const auto& c2 = candidates[j];

    // Quick exit if the labels are certainly too far from each other
    const double limit = margin + boxes[i].radius + boxes[j].radius;
    const double dx = c1.x - c2.x;
    const double dy = c1.y - c2.y;
    if (dx * dx + dy * dy > limit * limit)
      return;

    const auto length = distance(c1, boxes[i], c2, boxes[j]);

    // We ignore edges which do not place labels very close and hence bring nothing to the
    // appearance
    if (length >= max_edge_length)
      return;

    bool allowed = false;
    if (c1.id == c2.id)
      allowed = (length >= min_distance_self);  // same isoline segment
    else if (c1.isovalue == c2.isovalue)
      allowed = (length >= min_distance_same);  // same isoline value, another segment
    else
      allowed = (length >= min_distance_other);  // different isovalue or isoline segment

    if (allowed)
      edges.emplace_back(length * (c1.weight * c2.weight), i, j);
    else
    {
      bad_pairs[i].push_back(j);
      bad_pairs[j].push_back(i);
    }
  };

  // Each pair of adjacent cells is processed once by using only half of the neighbours
  const std::array<Cell, 4> neighbours{{{1, 0}, {-1, 1}, {0, 1}, {1, 1}}};

  for (const auto& [cell, members] : grid)
  {
    Fmi::check_cancelled();

    for (std::size_t k1 = 0; k1 < members.size(); k1++)
      for (std::size_t k2 = k1 + 1; k2 < members.size(); k2++)
        process_pair(members[k1], members[k2]);

    for (const auto& [dx, dy] : neighbours)
    {
      const auto pos = grid.find({cell.first + dx, cell.second + dy});
      if (pos == grid.end())
        continue;
      Fmi::check_cancelled();
      for (auto a : members)
        for (auto b : pos->second)
          process_pair(a, b);
    }
  }
  return edges;
}

// ----------------------------------------------------------------------
/*!
 * \brief A label was chosen, mark all others too close to it as rejected
 */
// ----------------------------------------------------------------------

void accept_candidate(Statuses& status, const BadPairs& bad_pairs, std::size_t i)
{
  status[i] = Status::Accepted;
  for (auto j : bad_pairs[i])
    status[j] = Status::Rejected;
}

// ----------------------------------------------------------------------
/*!
 * \brief Process the edges in ascending order accepting candidates
 *
 * An edge between two candidates neither of which has been rejected accepts the candidates
 * which are still undecided, and the candidates too close to the accepted ones are rejected.
 * Hence the labels spread from the already accepted ones along the shortest weighted edges.
 * No Kruskal style test for the edge joining two separate trees is needed, since the edges
 * between two accepted candidates are ignored.
 *
 * Most edges become useless long before their turn would come. Hence the edges are not sorted
 * all at once. Instead we repeatedly drop the useless edges, and then extract and sort only
 * the shortest remaining ones. The order in which the useful edges are processed is exactly
 * the same as if all edges had been sorted first.
 */
// ----------------------------------------------------------------------

void process_edges(Edges& edges, Statuses& status, const BadPairs& bad_pairs)
{
  // Once useless, always useless: accepted and rejected candidates never change status
  auto useless = [&status](const Edge& edge)
  {
    const auto status1 = status[edge.first];
    const auto status2 = status[edge.second];
    if (status1 == Status::Rejected || status2 == Status::Rejected)
      return true;
    return (status1 == Status::Accepted && status2 == Status::Accepted);
  };

  std::size_t chunk = std::max<std::size_t>(1024, 2 * status.size());

  auto begin = edges.begin();
  auto end = edges.end();

  while (begin != end)
  {
    Fmi::check_cancelled();

    auto mid = end;
    if (static_cast<std::size_t>(end - begin) > chunk)
    {
      mid = begin + chunk;
      std::nth_element(begin, mid, end);
    }
    std::sort(begin, mid);

    for (auto it = begin; it != mid; ++it)
      if (!useless(*it))
      {
        // The candidates are not too close to each other since there is an edge between them
        if (status[it->first] == Status::Undecided)
          accept_candidate(status, bad_pairs, it->first);
        if (status[it->second] == Status::Undecided)
          accept_candidate(status, bad_pairs, it->second);
      }

    begin = mid;
    end = std::remove_if(begin, end, useless);
    chunk *= 2;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Accept the candidates the edges could not decide
 *
 * A candidate remains undecided if it has no edges at all, for example when it is the only
 * candidate or far from all the others, or if all its edges lead to rejected candidates.
 * Such candidates are not too close to any accepted label, but they may be too close to
 * each other. We prefer the same isovalues as the edge weights do, and then the
 * straightest isoline sections.
 */
// ----------------------------------------------------------------------

void accept_remaining_candidates(const Candidates& candidates,
                                 Statuses& status,
                                 const BadPairs& bad_pairs)
{
  std::vector<std::uint32_t> remaining;
  for (std::size_t i = 0; i < status.size(); i++)
    if (status[i] == Status::Undecided)
      remaining.push_back(i);

  std::stable_sort(remaining.begin(),
                   remaining.end(),
                   [&candidates](std::uint32_t i, std::uint32_t j)
                   {
                     const auto& c1 = candidates[i];
                     const auto& c2 = candidates[j];
                     if (c1.weight != c2.weight)
                       return c1.weight < c2.weight;
                     return std::abs(c1.curvature) < std::abs(c2.curvature);
                   });

  for (auto i : remaining)
    if (status[i] == Status::Undecided)
      accept_candidate(status, bad_pairs, i);
}

// ----------------------------------------------------------------------
/*!
 * \brief Assign weights for candidates
 *
 * Normally we would order the edges between the candidates using lengths only.
 * However, we wish to prefer multiples of 10 over multiples over 5
 * over multiples of 2 and then the rest.
 *
 * Say for example we have possible edges 10 -- 5 ---- 10.
 * The distances are 2 and for, and 2+4=6 from 10 to 10. We wish to make
 * sure that both 10s are selected first, and hence we scale the distances
 * 2 and 4 by some factor. Using a factor 3 we'd get 6 and 12, which in this
 * case might or might not be a good value. Experiments are needed.
 */
// ----------------------------------------------------------------------

void assign_weights(Candidates& candidates)
{
  for (auto& c : candidates)
  {
    const auto isovalue = c.isovalue;
    if (fmod(isovalue, 10) == 0)
      c.weight = 1;
    else if (fmod(isovalue, 5) == 0)
      c.weight = 4;
    else if (fmod(isovalue, 2) == 0)
      c.weight = 16;
    else
      c.weight = 64;
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Calculate estimated label corner coordinates
 *
 * Width is sized per candidate from the rendered text length so wide
 * formatted labels (e.g. "1015.0 hPa") don't share a 4-character box
 * with bare numerics. Glyph metrics are an approximation: 8 px per
 * character and 10 px tall at the default font-size of 10. Set
 * char_width/font_height larger than the actual rendered glyphs to
 * absorb font-metric variation across systems.
 */
// ......................................................................

void assign_label_coordinates(Candidates& candidates, const Label& label, const State& theState)
{
  const double font_height = 10.0;
  const double char_width = 8.0;
  const double h = font_height / 2.0;
  const double rads = M_PI / 180;

  for (auto& c : candidates)
  {
    const auto txt = label.print(c.isovalue, theState);
    const double n_chars = txt.empty() ? 1.0 : static_cast<double>(txt.length());
    const double w = n_chars * char_width / 2.0;

    const auto x = c.x;
    const auto y = c.y;
    const auto a = c.angle * rads;
    const auto cosa = cos(a);
    const auto sina = sin(a);
    c.corners[0].x = x - w * cosa - h * sina;
    c.corners[0].y = y - w * sina + h * cosa;
    c.corners[1].x = x + w * cosa - h * sina;
    c.corners[1].y = y + w * sina + h * cosa;
    c.corners[2].x = x - w * cosa + h * sina;
    c.corners[2].y = y - w * sina - h * cosa;
    c.corners[3].x = x + w * cosa + h * sina;
    c.corners[3].y = y + w * sina - h * cosa;
  }
}

// Append the isovalues defined by start, stop and step settings
void append_isovalue_range(Json::Value& json, std::vector<double>& isovalues)
{
  std::optional<double> start;
  std::optional<double> stop;
  double step = 1.0;
  JsonTools::remove_double(start, json, "start");
  JsonTools::remove_double(stop, json, "stop");
  JsonTools::remove_double(step, json, "step");

  if (!start || !stop)
    throw Fmi::Exception(BCP, "Isolabel-layer isovalues start or stop setting missing");

  if (!json.empty())
  {
    auto names = json.getMemberNames();
    auto namelist = boost::algorithm::join(names, ",");
    throw Fmi::Exception(
        BCP, "Unknown member variables in Isolabel layer isovalues setting: " + namelist);
  }

  double iso1 = *start;
  double iso2 = *stop;

  if (iso2 < iso1)
    throw Fmi::Exception(
        BCP, "Isolabel-layer isovalues stop value must be greater than the start value");
  if (step < 0)
    throw Fmi::Exception(BCP, "Isolabel-layer step value must be greater than zero");
  if ((iso2 - iso1) / step > 1000)
    throw Fmi::Exception(BCP, "Isolabel-layer generates to many isovalues (> 1000)");

  // The end condition is used to make sure we do not get both 999.99999 and 1000.000 due to
  // numerical inaccuracies.
  // The number of values is limited also here, since adding a small step to a large value may
  // not change it.
  double value = iso1;
  for (int i = 0; i <= 1000 && value < iso2 - step / 2; i++)
  {
    isovalues.push_back(value);
    value += step;
  }
  isovalues.push_back(iso2);
}

}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void IsolabelLayer::init(Json::Value& theJson,
                         const State& theState,
                         const Config& theConfig,
                         const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Isolabel-layer JSON is not a JSON object");

    IsolineLayer::init(theJson, theState, theConfig, theProperties);

    auto json = JsonTools::remove(theJson, "label");
    label.init(json, theConfig);

    JsonTools::remove_bool(upright, theJson, "upright");
    JsonTools::remove_double(max_angle, theJson, "max_angle");
    JsonTools::remove_double(min_isoline_length, theJson, "min_isoline_length");
    JsonTools::remove_double(min_distance_edge, theJson, "min_distance_edge");
    JsonTools::remove_double(max_distance_edge, theJson, "max_distance_edge");
    JsonTools::remove_double(min_distance_other, theJson, "min_distance_other");
    JsonTools::remove_double(min_distance_same, theJson, "min_distance_same");
    JsonTools::remove_double(min_distance_self, theJson, "min_distance_self");
    JsonTools::remove_double(max_curvature, theJson, "max_curvature");
    JsonTools::remove_int(stencil_size, theJson, "stencil_size");

    json = JsonTools::remove(theJson, "angles");
    if (!json.isNull())
      JsonTools::extract_vector("angles", angles, json);

    json = JsonTools::remove(theJson, "textattributes");
    textattributes.init(json, theConfig);

    // Note that from now on we generate all possible isoline values and keep the unique ones only
    // at the end. A std::set would have been an alternative solution.

    json = JsonTools::remove(theJson, "isobands");
    if (!json.isNull())
    {
      std::vector<Isoband> isobands;
      JsonTools::extract_array("isobands", isobands, json, theConfig);
      for (const auto& isoband : isobands)
      {
        if (isoband.lolimit)
          isovalues.push_back(*isoband.lolimit);
        if (isoband.hilimit)
          isovalues.push_back(*isoband.hilimit);
      }
    }

    json = JsonTools::remove(theJson, "isovalues");
    if (!json.isNull())
    {
      if (json.isArray())
      {
        // [ a, b, c, d, ... ]
        for (const auto& j : json)
          isovalues.push_back(j.asDouble());
      }
      else if (json.isObject())
      {
        // { start, stop, step=1 }
        append_isovalue_range(json, isovalues);
      }
      else
        throw Fmi::Exception(
            BCP, "Isolabel-layer isovalues setting must be an object or a vector of numbers");
    }

    // Add isovalues from the parent IsolineLayer class

    for (const auto& isoline : isolines)
      isovalues.push_back(isoline.value);

    // Make sure there are only unique isovalues since there are multiple ways to define them.
    // In particular using "isobands" will almost certainly produce duplicates

    std::sort(isovalues.begin(), isovalues.end());
    isovalues.erase(std::unique(isovalues.begin(), isovalues.end()), isovalues.end());
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void IsolabelLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    // Rendering is driven by isovalues (which may be populated from the
    // layer's own "isovalues" / "isobands" settings or from the parent
    // IsolineLayer's "isolines" array). The parent's isolines vector
    // only carries per-isoline metadata for styling and may legitimately
    // be empty when the user sets isovalues directly.
    if (isovalues.empty())
      return;

    std::unique_ptr<boost::timer::auto_cpu_timer> timer;
    if (theState.useTimer())
    {
      std::string report = "IsolabelLayer::generate finished in %t sec CPU, %w sec real\n";
      timer = std::make_unique<boost::timer::auto_cpu_timer>(2, report);
    }

    auto geoms = IsolineLayer::getIsolines(isovalues, theState);

    // Output image CRS and BBOX
    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();

    // Convert filter pixel distance to metric distance for smoothing
    filter.bbox(box);

    // Smoothen the isolines
    filter.apply(geoms, false);

    // Project the geometries to pixel coordinates
    for (auto& geomptr : geoms)
    {
      Fmi::check_cancelled();
      if (geomptr && geomptr->IsEmpty() == 0)
        Fmi::OGR::transform(*geomptr, box);
    }

    // Generate candidate locations from the isolines

    auto candidates = find_candidates(geoms);

    // Select the actual label locations from the candidates

    candidates = select_best_candidates(candidates, box, theState);

    // Fix the label orientations so numbers indicate in which direction the values increase.
    // In practise we just rotate the numbers 180 degrees if they seem to point to the wrong
    // direction, and then also apply "upright" condition if so requested.

    if (label.orientation == "auto")
      fix_orientation(candidates, box, theState, crs);

    // Update the globals

    if (css)
    {
      std::string name = theState.getCustomer() + "/" + *css;
      theGlobals["css"][name] = theState.getStyle(*css);
    }

    // Clip if necessary

    addClipRect(theLayersCdt, theGlobals, box, theState);

    // Generate isolabels as use tags statements inside <g>..</g>, but we add the </g> only after
    // the labels

    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";

    // Add attributes to the group, not to the labels
    theState.addAttributes(theGlobals, group_cdt, attributes);

    theLayersCdt.PushBack(group_cdt);

    for (const auto& point : candidates)
    {
      const auto txt = label.print(point.isovalue, theState);

      if (txt.empty())
        continue;

      // Generate a text tag for each point

      if (std::isnan(point.angle))
        continue;

      CTPP::CDT text_cdt(CTPP::CDT::HASH_VAL);
      text_cdt["start"] = "<text";
      text_cdt["end"] = "</text>";
      text_cdt["cdata"] = Fmi::safexmlescape(txt);

      theState.addAttributes(theGlobals, text_cdt, textattributes);

      // Assign isoline styles for the point. The isolines vector
      // carries per-isoline metadata only when the user supplied an
      // "isolines" array; when the layer was driven purely by
      // "isovalues" / "isobands" it is empty and there are no per-
      // isoline attributes to apply.
      for (const Isoline& isoline : isolines)
      {
        if (isoline.value == point.isovalue)
        {
          theState.addPresentationAttributes(text_cdt, css, attributes, isoline.attributes);
          theState.addAttributes(theGlobals, text_cdt, isoline.attributes);
          break;
        }
      }

      if (label.orientation == "auto")
      {
        const auto radians = point.angle * M_PI / 180;
        const auto srad = sin(radians);
        const auto crad = cos(radians);
        auto transform = fmt::format("translate({} {}) rotate({})",
                                     std::round(point.x + label.dx * crad + label.dy * srad),
                                     std::round(point.y + label.dx * srad - label.dy * crad),
                                     std::round(point.angle));
        text_cdt["attributes"]["transform"] = transform;
      }
      else
      {
        auto transform = fmt::format(
            "translate({} {})", std::round(point.x + label.dx), std::round(point.y - label.dy));
        text_cdt["attributes"]["transform"] = transform;
      }

      theLayersCdt.PushBack(text_cdt);
    }

    // Close the grouping
    theLayersCdt[theLayersCdt.Size() - 1]["end"].Concat("\n  </g>");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Given geometries select candidate locations for labels
 *
 * For all selected angles, rotate the isoline by the angle, and find
 * locations of local min/max in the Y-coordinate.
 *
 * The angles are in order of preference, hence we select candidates
 * for the first angle first.
 */
// ----------------------------------------------------------------------

Candidates IsolabelLayer::find_candidates(const std::vector<OGRGeometryPtr>& geoms) const
{
  Candidates candidates;

  int id = 0;
  for (std::size_t i = 0; i < geoms.size(); i++)
  {
    Fmi::check_cancelled();
    const OGRGeometryPtr& geom = geoms[i];
    if (geom && geom->IsEmpty() == 0)
    {
      const auto old_id = id;
      for (auto angle : angles)
      {
        id = old_id;  // use same id for different angles
        const auto radians = angle * M_PI / 180;
        const auto cosine = cos(radians);
        const auto sine = sin(radians);

        Dali::find_candidates(candidates,
                              isovalues[i],
                              id,
                              sine,
                              cosine,
                              stencil_size,
                              geom.get(),
                              min_isoline_length);
      }
    }
  }

  // Multi-angle rotations of the same isoline often pick out the same
  // local extremum more than once (e.g. a topmost point appears in
  // both the 0° and ±45° scans). The same polyline vertex feeds each
  // scan, so duplicates are bit-for-bit identical in (id, x, y).
  // Drop them so the downstream MST does not spend cycles on
  // self-pairs.
  std::sort(candidates.begin(),
            candidates.end(),
            [](const Candidate& a, const Candidate& b)
            { return std::tie(a.id, a.x, a.y) < std::tie(b.id, b.x, b.y); });
  candidates.erase(std::unique(candidates.begin(),
                               candidates.end(),
                               [](const Candidate& a, const Candidate& b)
                               { return a.id == b.id && a.x == b.x && a.y == b.y; }),
                   candidates.end());

  return candidates;
}

namespace
{
// Turn the label to point towards the higher values and then upright if so requested
void orient_label(double& angle, double value, double isovalue, bool upright)
{
  if (value < isovalue)
  {
    angle = angle + 180;
    if (angle > 360)
      angle -= 360;
  }

  // Force labels upright if so requested
  if (upright && (angle < -90 || angle > 90))
  {
    angle += 180;
    if (angle > 360)
      angle -= 360;
  }
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * Fix label orientations by peeking at querydata values.
 *
 * GeoJSON's right-hand rule defines a winding convention for
 * polygons (isobands), but no equivalent constraint for linestrings.
 * Trax chains its marching-squares output into isolines whose
 * traversal direction is therefore not guaranteed to keep higher
 * values on a known side, so we have to ask the data for each
 * candidate which way the gradient points.
 */
// ----------------------------------------------------------------------

void IsolabelLayer::fix_orientation(Candidates& candidates,
                                    const Fmi::Box& box,
                                    const State& state,
                                    const Fmi::SpatialReference& crs) const
{
  if (paraminfo.source && *paraminfo.source == "grid")
  {
    fix_orientation_gridEngine(candidates, box, state, crs);
    return;
  }

  // The parameter being used
  auto param = TS::ParameterFactory::instance().parse(paraminfo.parameter);

  std::shared_ptr<Fmi::TimeFormatter> timeformatter(Fmi::TimeFormatter::create("iso"));
  Fmi::LocalDateTime localdatetime(getValidTime(), Fmi::TimeZonePtr::utc);
  const auto& mylocale = std::locale::classic();
  NFmiPoint dummy;

  // Querydata spatial reference
  Fmi::SpatialReference qcrs(q->SpatialReference());

  // From image world coordinates to querydata world coordinates

  Fmi::CoordinateTransformation transformation(crs, qcrs);

  // Check and fix orientations for each isovalue

  for (auto& cand : candidates)
  {
    const int length = 2;  // move in pixel units in the orientation marked for the label

    auto x = cand.x + length * sin(cand.angle * M_PI / 180);
    auto y = cand.y - length * cos(cand.angle * M_PI / 180);

    box.itransform(x, y);  // world xy coordinate in image crs

    if (!transformation.transform(x, y))
    {
      cand.angle = std::numeric_limits<double>::quiet_NaN();
      continue;
    }

    // Must convert to native geocentric coordinates since the API does not support WorldXY
    // interpolation
    NFmiPoint latlon = q->area().WorldXYToLatLon(NFmiPoint(x, y));

    // Q API SUCKS!!
    Spine::Location loc(latlon.X(), latlon.Y());
    Engine::Querydata::ParameterOptions options(
        param, "", loc, "", "", *timeformatter, "", "", mylocale, "", false, 0, dummy);

    auto result = q->value(options, localdatetime);

    double tmp = cand.isovalue;

    // The isovalues are in the converted units (multiplier, offset, unit_conversion), hence
    // the data value must be converted too before the two are compared
    if (const double* ptr = std::get_if<double>(&result))
      tmp = multiplier.value_or(1.0) * *ptr + offset.value_or(0.0);
    else if (const int* ptr = std::get_if<int>(&result))
      tmp = multiplier.value_or(1.0) * *ptr + offset.value_or(0.0);
    else
      cand.angle = std::numeric_limits<double>::quiet_NaN();

    orient_label(cand.angle, tmp, cand.isovalue, upright);
  }
}

void IsolabelLayer::fix_orientation_gridEngine(Candidates& candidates,
                                               const Fmi::Box& box,
                                               const State& state,
                                               const Fmi::SpatialReference& crs) const
{
  try
  {
    const auto* gridEngine = state.getGridEngine();
    if (!gridEngine || !gridEngine->isEnabled())
      throw Fmi::Exception(BCP, "The grid-engine is disabled!");

    auto dataServer = gridEngine->getDataServer_sptr();

    Fmi::CoordinateTransformation transformation(crs, "WGS84");

    std::vector<T::Coordinate> pointList;

    for (const auto& cand : candidates)
    {
      const int length = 2;  // move in pixel units in the orientation marked for the label

      auto x1 = cand.x;
      auto y1 = cand.y;

      auto x2 = cand.x + length * sin(cand.angle * M_PI / 180);
      auto y2 = cand.y - length * cos(cand.angle * M_PI / 180);

      // printf("%f,%f  %f,%f => ",x1,y1,x2,y2);

      box.itransform(x1, y1);
      box.itransform(x2, y2);

      transformation.transform(x1, y1);
      transformation.transform(x2, y2);

      // printf("%f,%f  %f,%f\n",x1,y1,x2,y2);

      pointList.emplace_back(x1, y1);
      pointList.emplace_back(x2, y2);
    }

    T::GridValueList valueList;
    uint modificationOperation = 0;
    double_vec modificationParameters;
    dataServer->getGridValueListByPointList(0,
                                            fileId,
                                            messageIndex,
                                            T::CoordinateTypeValue::LATLON_COORDINATES,
                                            pointList,
                                            T::AreaInterpolationMethod::Linear,
                                            modificationOperation,
                                            modificationParameters,
                                            valueList);

    if (valueList.getLength() == pointList.size())
    {
      uint i = 0;
      for (auto& cand : candidates)
      {
        T::GridValue* val1 = valueList.getGridValuePtrByIndex(i);
        T::GridValue* val2 = valueList.getGridValuePtrByIndex(i + 1);
        i = i + 2;

        if (val1 != nullptr && val2 != nullptr && val1->mValue > val2->mValue)
        {
          cand.angle = cand.angle + 180;
          if (cand.angle > 360)
            cand.angle -= 360;
        }

        // Force labels upright if so requested
        if (upright && (cand.angle < -90 || cand.angle > 90))
        {
          cand.angle += 180;
          if (cand.angle > 360)
            cand.angle -= 360;
        }
      }
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Given candidates for each isoline select the best combination of them
 */
// ----------------------------------------------------------------------

Candidates IsolabelLayer::select_best_candidates(const Candidates& candidates,
                                                 const Fmi::Box& box,
                                                 const State& theState) const
{
  Candidates cands = remove_bad_candidates(
      candidates, box, max_angle, min_distance_edge, max_distance_edge, max_curvature);

  if (cands.empty())
    return cands;

  assign_weights(cands);
  assign_label_coordinates(cands, label, theState);

  // We wish to prefer a 10-10 connection. By multiplying the distance between 5-10 edges
  // by 4, we can still get 5's selected between 10's, but if the distances between the 5-10
  // edges are similar, the 10's will be chosen first.
  //
  // 10 -- 5 --- 10   here distance between 10's is 2+3=5, 2/3 multiplied by 4 are 8/12.
  //    2     3                                                multiplied by 3 are 6/9
  //

  const auto n = cands.size();
  Statuses status(n, Status::Undecided);  // nothing decided yet

  BadPairs bad_pairs(n);  // no edge marked as too short yet

  // Create edges between all possible candidates, marking too short edges separately
  Edges edges = create_possible_edges(
      cands, bad_pairs, min_distance_self, min_distance_same, min_distance_other);

  // Shortest weighted edges are processed first
  process_edges(edges, status, bad_pairs);

  // And then the candidates which had no useful edges
  accept_remaining_candidates(cands, status, bad_pairs);

  // Return accepted candidates only
  Candidates ret;
  for (std::size_t i = 0; i < status.size(); i++)
    if (status[i] == Status::Accepted)
      ret.push_back(cands[i]);

  return ret;
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo
 */
// ----------------------------------------------------------------------

// void IsolabelLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
// {
// no info available, always associated with isolines which provide info
// }

// ----------------------------------------------------------------------
/*!
 * \brief Hash value for the layer
 */
// ----------------------------------------------------------------------

std::size_t IsolabelLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = IsolineLayer::hash_value(theState);
    Fmi::hash_combine(hash, Dali::hash_value(label, theState));
    for (const auto& angle : angles)
      Fmi::hash_combine(hash, Fmi::hash_value(angle));
    Fmi::hash_combine(hash, Fmi::hash_value(upright));
    Fmi::hash_combine(hash, Fmi::hash_value(max_angle));
    Fmi::hash_combine(hash, Fmi::hash_value(min_isoline_length));
    Fmi::hash_combine(hash, Fmi::hash_value(min_distance_other));
    Fmi::hash_combine(hash, Fmi::hash_value(min_distance_same));
    Fmi::hash_combine(hash, Fmi::hash_value(min_distance_self));
    Fmi::hash_combine(hash, Fmi::hash_value(min_distance_edge));
    Fmi::hash_combine(hash, Fmi::hash_value(max_distance_edge));
    Fmi::hash_combine(hash, Fmi::hash_value(max_curvature));
    Fmi::hash_combine(hash, Fmi::hash_value(stencil_size));
    Fmi::hash_combine(hash, Fmi::hash_value(isovalues));
    Fmi::hash_combine(hash, textattributes.hash_value(theState));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
