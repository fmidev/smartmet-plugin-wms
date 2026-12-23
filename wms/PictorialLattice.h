// ======================================================================
/*!
 * \brief The lattice of the pictorial drawings and the node grid of their data
 *
 * Everything is counted in world pixels: the pixel grid of the image
 * continued to the origin of the coordinate system. The cells of the
 * lattice and the nodes where the data is read are fixed to that grid, so
 * that every image which shows a cell draws the same thing in it.
 */
// ======================================================================

#pragma once

#include "PictorialPaths.h"
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Pictorial
{
// The data is read at world pixels that are multiples of this
constexpr int nodeStep = 8;

// A drawing stays this far inside its cell
constexpr double cellMargin = 4;

constexpr double noLimit = std::numeric_limits<double>::infinity();

// Larger values cannot be data: some data formats mark their gaps with such numbers. The limit
// also keeps the comparisons in thousandths within whole numbers.
constexpr double maxValue = 1e12;

// Values are compared as thousandths, so that noise in the last bits cannot change a choice
long long thousandths(double theValue);

// The world pixel where an image begins, when its edge is that many pixels from the origin of
// the coordinate system
long worldPixel(double thePixels);

struct Cell
{
  long i = 0;
  long j = 0;
};

// ----------------------------------------------------------------------
/*!
 * \brief Square cells of which a repeating pattern selects those in use
 *
 * Cell (i, j) covers the world pixels [i * spacing, (i + 1) * spacing) in x
 * and likewise in y. The cell is in use if character (i mod width) of row
 * (j mod height) of the pattern is not a dot.
 */
// ----------------------------------------------------------------------

struct Lattice
{
  int spacing = 112;
  std::vector<std::string> pattern{"x"};
  // How far a drawing may be moved in its cell, as a part of the spacing: see offset()
  double jitter = 0;

  // Throws if the settings cannot be used
  void validate() const;

  bool used(long theI, long theJ) const;

  // How far the drawing of a cell is moved from where it stands, when its bounding box is the
  // one given. Every cell has an offset of its own, so that the drawings do not stand in rows
  // where every cell has one. The offset keeps the drawing in its cell by the margin and is at
  // most jitter * spacing pixels sideways and vertically; all such offsets are as likely.
  Point offset(
      const Cell& theCell, double theXmin, double theYmin, double theXmax, double theYmax) const;

  // The cells in use that touch the world pixels [x1, x2) x [y1, y2), row by row
  std::vector<Cell> cells(long theX1, long theY1, long theX2, long theY2) const;
};

// The node chosen for the drawing of a cell
struct Place
{
  double x = 0;
  double y = 0;
  double value = 0;
};

// ----------------------------------------------------------------------
/*!
 * \brief The data at the nodes: a value, a direction and a land flag
 *
 * The direction is a unit vector on the screen (y grows downwards): where
 * the waves travel or the wind blows. A value that is not a number means
 * no data.
 */
// ----------------------------------------------------------------------

class NodeGrid
{
 public:
  // The nodes cover the world pixels [x1, x2] x [y1, y2] widened by the reach on every side
  NodeGrid(long theX1, long theY1, long theX2, long theY2, int theReach);

  // The nodes of the cells, widened by the reach of their drawings
  static NodeGrid covering(const Lattice& theLattice,
                           const std::vector<Cell>& theCells,
                           int theReach);

  // The nodes whose data the drawings of the cells may ask for, one flag per node row by row
  std::vector<char> wanted(const Lattice& theLattice,
                           const std::vector<Cell>& theCells,
                           int theReach) const;

  int width() const { return itsWidth; }
  int height() const { return itsHeight; }
  long x(int theIx) const { return itsX0 + static_cast<long>(theIx) * nodeStep; }
  long y(int theIy) const { return itsY0 + static_cast<long>(theIy) * nodeStep; }

  void set(int theIx, int theIy, double theValue, double theDx, double theDy);
  void setLand(int theIx, int theIy, bool theLand);

  // Bilinear value. Nothing outside the nodes and next to a node without data.
  std::optional<double> value(double theX, double theY) const;

  // Interpolated direction as a unit vector
  std::optional<Point> direction(double theX, double theY) const;

  // The direction at the node of a place: the node's own, whatever its neighbours know
  std::optional<Point> direction(const Place& thePlace) const;

  // The node with the highest value among the nodes in the middle half of the cell whose
  // value is at least the limit, or at least the land limit on land. The first one in row
  // order if several are as high.
  std::optional<Place> place(const Lattice& theLattice,
                             const Cell& theCell,
                             double theLimit,
                             double theLandLimit = noLimit) const;

 private:
  std::size_t index(int theIx, int theIy) const
  {
    return static_cast<std::size_t>(theIy) * itsWidth + theIx;
  }
  bool inside(int theIx, int theIy) const
  {
    return theIx >= 0 && theIy >= 0 && theIx < itsWidth && theIy < itsHeight;
  }

  long itsX0 = 0;
  long itsY0 = 0;
  int itsWidth = 0;
  int itsHeight = 0;
  std::vector<double> itsValues;
  std::vector<double> itsDx;
  std::vector<double> itsDy;
  std::vector<char> itsLand;
};

}  // namespace Pictorial
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
