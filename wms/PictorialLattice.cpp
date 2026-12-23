#include "PictorialLattice.h"
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <algorithm>
#include <cmath>
#include <limits>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Pictorial
{
namespace
{
const int min_spacing = 24;
const int max_spacing = 1024;
const std::size_t max_pattern = 64;

// A drawing is moved at most a quarter of the spacing, so that it stays near the place where
// the data gave it its size. The limit is not what keeps the drawing in its cell: offset()
// does that for any limit by choosing the move in the room of the drawing.
const double max_jitter = 0.25;

// The salt of the random numbers of the offsets
const int offset_salt = 3;

// Division and remainder that round towards minus infinity
long floor_div(long theValue, long theDivisor)
{
  long ret = theValue / theDivisor;
  if (theValue % theDivisor != 0 && theValue < 0)
    --ret;
  return ret;
}

long ceil_div(long theValue, long theDivisor)
{
  return -floor_div(-theValue, theDivisor);
}

std::size_t modulo(long theValue, std::size_t theDivisor)
{
  const auto divisor = static_cast<long>(theDivisor);
  return static_cast<std::size_t>(theValue - floor_div(theValue, divisor) * divisor);
}

// The part of a range chosen by a number from 0 to 1, or zero if there is no range
double within(double theLo, double theHi, double thePart)
{
  if (!(theLo <= theHi))
    return 0;
  return theLo + (theHi - theLo) * thePart;
}

}  // namespace

long long thousandths(double theValue)
{
  return std::llround(theValue * 1000);
}

long worldPixel(double thePixels)
{
  // Half a pixel is rounded upwards on both sides of the origin, so that images whose edges
  // are whole pixels apart also begin whole pixels apart. The small number is for edges which
  // are half a pixel only up to the accuracy of the divisions that gave them.
  return static_cast<long>(std::floor(thePixels + 0.5 + 1e-6));
}

// ----------------------------------------------------------------------
// Lattice
// ----------------------------------------------------------------------

void Lattice::validate() const
{
  if (spacing < min_spacing || spacing > max_spacing)
    throw Fmi::Exception(
        BCP,
        fmt::format("The spacing of a pictorial layer must be {} to {} pixels, not {}",
                    min_spacing,
                    max_spacing,
                    spacing));

  if (pattern.empty() || pattern.size() > max_pattern)
    throw Fmi::Exception(
        BCP, fmt::format("The pattern of a pictorial layer must have 1 to {} rows", max_pattern));

  bool any = false;
  for (const auto& row : pattern)
  {
    if (row.empty() || row.size() > max_pattern)
      throw Fmi::Exception(
          BCP,
          fmt::format("The rows of the pattern of a pictorial layer must have 1 to {} characters",
                      max_pattern));
    if (row.size() != pattern.front().size())
      throw Fmi::Exception(BCP,
                           "The rows of the pattern of a pictorial layer must be equally long");
    if (row.find_first_not_of('.') != std::string::npos)
      any = true;
  }
  if (!any)
    throw Fmi::Exception(BCP, "The pattern of a pictorial layer leaves no cell in use");

  if (!(jitter >= 0 && jitter <= max_jitter))
    throw Fmi::Exception(
        BCP, fmt::format("The jitter of a pictorial layer must be 0 to {}", max_jitter));
}

bool Lattice::used(long theI, long theJ) const
{
  const auto& row = pattern[modulo(theJ, pattern.size())];
  return row[modulo(theI, row.size())] != '.';
}

Point Lattice::offset(
    const Cell& theCell, double theXmin, double theYmin, double theXmax, double theYmax) const
{
  if (!(jitter > 0))
    return {0, 0};

  // The room of the drawing in its cell
  const double left = static_cast<double>(theCell.i) * spacing + cellMargin;
  const double top = static_cast<double>(theCell.j) * spacing + cellMargin;
  const double size = spacing - 2 * cellMargin;
  const double limit = jitter * spacing;

  // A spot of the room chosen by the numbers of the cell. The drawing is not moved by a random
  // distance from where it stands and then stopped at the edge of the cell: a drawing which
  // already stands against an edge would stay there in half of the cells.
  Random random(theCell.i, theCell.j, offset_salt);
  const double sideways = random.uniform();
  const double vertically = random.uniform();
  return {
      within(std::max(left - theXmin, -limit), std::min(left + size - theXmax, limit), sideways),
      within(std::max(top - theYmin, -limit), std::min(top + size - theYmax, limit), vertically)};
}

std::vector<Cell> Lattice::cells(long theX1, long theY1, long theX2, long theY2) const
{
  std::vector<Cell> ret;
  if (theX2 <= theX1 || theY2 <= theY1)
    return ret;
  const long i1 = floor_div(theX1, spacing);
  const long i2 = floor_div(theX2 - 1, spacing);
  const long j1 = floor_div(theY1, spacing);
  const long j2 = floor_div(theY2 - 1, spacing);
  for (long j = j1; j <= j2; j++)
    for (long i = i1; i <= i2; i++)
      if (used(i, j))
        ret.push_back({i, j});
  return ret;
}

// ----------------------------------------------------------------------
// NodeGrid
// ----------------------------------------------------------------------

NodeGrid::NodeGrid(long theX1, long theY1, long theX2, long theY2, int theReach)
    : itsX0(floor_div(theX1 - theReach, nodeStep) * nodeStep),
      itsY0(floor_div(theY1 - theReach, nodeStep) * nodeStep)
{
  const long x2 = ceil_div(std::max(theX1, theX2) + theReach, nodeStep) * nodeStep;
  const long y2 = ceil_div(std::max(theY1, theY2) + theReach, nodeStep) * nodeStep;
  itsWidth = static_cast<int>((x2 - itsX0) / nodeStep) + 1;
  itsHeight = static_cast<int>((y2 - itsY0) / nodeStep) + 1;
  const auto size = static_cast<std::size_t>(itsWidth) * itsHeight;
  itsValues.assign(size, std::numeric_limits<double>::quiet_NaN());
  itsDx.assign(size, 0);
  itsDy.assign(size, 0);
  itsLand.assign(size, 0);
}

NodeGrid NodeGrid::covering(const Lattice& theLattice,
                            const std::vector<Cell>& theCells,
                            int theReach)
{
  if (theCells.empty())
    return {0, 0, 0, 0, theReach};
  long imin = theCells.front().i;
  long imax = imin;
  long jmin = theCells.front().j;
  long jmax = jmin;
  for (const auto& cell : theCells)
  {
    imin = std::min(imin, cell.i);
    imax = std::max(imax, cell.i);
    jmin = std::min(jmin, cell.j);
    jmax = std::max(jmax, cell.j);
  }
  const long spacing = theLattice.spacing;
  return {imin * spacing, jmin * spacing, (imax + 1) * spacing, (jmax + 1) * spacing, theReach};
}

std::vector<char> NodeGrid::wanted(const Lattice& theLattice,
                                   const std::vector<Cell>& theCells,
                                   int theReach) const
{
  std::vector<char> ret(static_cast<std::size_t>(itsWidth) * itsHeight, 0);
  const long spacing = theLattice.spacing;
  for (const auto& cell : theCells)
  {
    const long x1 = cell.i * spacing - theReach - itsX0;
    const long x2 = (cell.i + 1) * spacing + theReach - itsX0;
    const long y1 = cell.j * spacing - theReach - itsY0;
    const long y2 = (cell.j + 1) * spacing + theReach - itsY0;
    // A value between two nodes needs both of them, so the range is rounded outwards
    const long ix1 = std::max(0L, floor_div(x1, nodeStep));
    const long ix2 = std::min<long>(ceil_div(x2, nodeStep), itsWidth - 1);
    const long iy1 = std::max(0L, floor_div(y1, nodeStep));
    const long iy2 = std::min<long>(ceil_div(y2, nodeStep), itsHeight - 1);
    for (long iy = iy1; iy <= iy2; iy++)
      for (long ix = ix1; ix <= ix2; ix++)
        ret[index(static_cast<int>(ix), static_cast<int>(iy))] = 1;
  }
  return ret;
}

void NodeGrid::set(int theIx, int theIy, double theValue, double theDx, double theDy)
{
  if (!inside(theIx, theIy))
    return;
  const auto pos = index(theIx, theIy);
  // Numbers that cannot be data are no data
  const bool known = std::isfinite(theValue) && std::abs(theValue) <= maxValue;
  const bool directed = known && std::isfinite(theDx) && std::isfinite(theDy);
  itsValues[pos] = (known ? theValue : std::numeric_limits<double>::quiet_NaN());
  itsDx[pos] = (directed ? theDx : 0);
  itsDy[pos] = (directed ? theDy : 0);
}

void NodeGrid::setLand(int theIx, int theIy, bool theLand)
{
  if (inside(theIx, theIy))
    itsLand[index(theIx, theIy)] = (theLand ? 1 : 0);
}

std::optional<double> NodeGrid::value(double theX, double theY) const
{
  const double fx = (theX - itsX0) / nodeStep;
  const double fy = (theY - itsY0) / nodeStep;
  // Written so that a coordinate that is not a number fails too
  if (itsWidth < 2 || itsHeight < 2 ||
      !(fx >= 0 && fy >= 0 && fx <= itsWidth - 1 && fy <= itsHeight - 1))
    return {};
  const int ix = std::min(static_cast<int>(fx), itsWidth - 2);
  const int iy = std::min(static_cast<int>(fy), itsHeight - 2);
  const double v00 = itsValues[index(ix, iy)];
  const double v10 = itsValues[index(ix + 1, iy)];
  const double v01 = itsValues[index(ix, iy + 1)];
  const double v11 = itsValues[index(ix + 1, iy + 1)];
  if (std::isnan(v00) || std::isnan(v10) || std::isnan(v01) || std::isnan(v11))
    return {};
  const double u = fx - ix;
  const double v = fy - iy;
  return (v00 * (1 - u) + v10 * u) * (1 - v) + (v01 * (1 - u) + v11 * u) * v;
}

std::optional<Point> NodeGrid::direction(double theX, double theY) const
{
  if (!value(theX, theY))
    return {};
  const double fx = (theX - itsX0) / nodeStep;
  const double fy = (theY - itsY0) / nodeStep;
  const int ix = std::min(static_cast<int>(fx), itsWidth - 2);
  const int iy = std::min(static_cast<int>(fy), itsHeight - 2);
  const double u = fx - ix;
  const double v = fy - iy;
  const auto p00 = index(ix, iy);
  const auto p10 = index(ix + 1, iy);
  const auto p01 = index(ix, iy + 1);
  const auto p11 = index(ix + 1, iy + 1);
  const double dx = (itsDx[p00] * (1 - u) + itsDx[p10] * u) * (1 - v) +
                    (itsDx[p01] * (1 - u) + itsDx[p11] * u) * v;
  const double dy = (itsDy[p00] * (1 - u) + itsDy[p10] * u) * (1 - v) +
                    (itsDy[p01] * (1 - u) + itsDy[p11] * u) * v;
  const double length = std::hypot(dx, dy);
  if (!(length > 1e-9))
    return {};
  return Point{dx / length, dy / length};
}

std::optional<Point> NodeGrid::direction(const Place& thePlace) const
{
  const auto ix = static_cast<int>(std::lround((thePlace.x - itsX0) / nodeStep));
  const auto iy = static_cast<int>(std::lround((thePlace.y - itsY0) / nodeStep));
  if (!inside(ix, iy))
    return {};
  const auto pos = index(ix, iy);
  if (std::isnan(itsValues[pos]))
    return {};
  const double length = std::hypot(itsDx[pos], itsDy[pos]);
  if (!(length > 1e-9))
    return {};
  return Point{itsDx[pos] / length, itsDy[pos] / length};
}

std::optional<Place> NodeGrid::place(const Lattice& theLattice,
                                     const Cell& theCell,
                                     double theLimit,
                                     double theLandLimit) const
{
  // The nodes of the middle half of the cell
  const double quarter = theLattice.spacing / 4.0;
  const double left = static_cast<double>(theCell.i) * theLattice.spacing;
  const double top = static_cast<double>(theCell.j) * theLattice.spacing;
  const long x1 = static_cast<long>(std::ceil((left + quarter) / nodeStep)) * nodeStep;
  const long x2 = static_cast<long>(std::floor((left + 3 * quarter) / nodeStep)) * nodeStep;
  const long y1 = static_cast<long>(std::ceil((top + quarter) / nodeStep)) * nodeStep;
  const long y2 = static_cast<long>(std::floor((top + 3 * quarter) / nodeStep)) * nodeStep;

  const long long limit = (std::isfinite(theLimit) ? thousandths(theLimit) : 0);
  const bool has_limit = std::isfinite(theLimit);
  const long long land_limit = (std::isfinite(theLandLimit) ? thousandths(theLandLimit) : 0);
  const bool has_land_limit = std::isfinite(theLandLimit);

  std::optional<Place> ret;
  long long best = 0;
  for (long ny = y1; ny <= y2; ny += nodeStep)
    for (long nx = x1; nx <= x2; nx += nodeStep)
    {
      const auto ix = static_cast<int>((nx - itsX0) / nodeStep);
      const auto iy = static_cast<int>((ny - itsY0) / nodeStep);
      if (nx < itsX0 || ny < itsY0 || !inside(ix, iy))
        continue;
      const auto pos = index(ix, iy);
      if (std::isnan(itsValues[pos]))
        continue;
      const auto value = thousandths(itsValues[pos]);
      const bool enough = (has_limit && value >= limit) ||
                          (has_land_limit && itsLand[pos] != 0 && value >= land_limit);
      if (!enough)
        continue;
      if (!ret || value > best)
      {
        best = value;
        ret = Place{static_cast<double>(nx), static_cast<double>(ny), value / 1000.0};
      }
    }
  return ret;
}

}  // namespace Pictorial
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
