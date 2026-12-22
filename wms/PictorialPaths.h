// ======================================================================
/*!
 * \brief Paths, drawings and random numbers of the pictorial layer
 *
 * The drawings of the pictorial layer are made in world pixels: the pixel
 * grid of the image continued to the origin of the coordinate system. A
 * drawing is therefore the same in every image that shows it, and Ink
 * prints it so that map tiles agree to the last digit.
 */
// ======================================================================

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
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
struct Point
{
  double x = 0;
  double y = 0;
};

// ----------------------------------------------------------------------
/*!
 * \brief Random numbers that are the same on every platform
 *
 * The numbers depend only on the cell of the drawing and on a salt for
 * the kind of the drawing.
 */
// ----------------------------------------------------------------------

class Random
{
 public:
  Random(long theI, long theJ, int theSalt);

  double uniform();                           // [0, 1)
  double uniform(double theLo, double theHi); // [lo, hi)

 private:
  std::uint64_t itsState;
};

// The three kinds of ink: outlines, thinner details and filled shade
enum class Pen : std::uint8_t
{
  Outline,
  Detail,
  Shade
};

// ----------------------------------------------------------------------
/*!
 * \brief One drawing as path commands in world pixels
 */
// ----------------------------------------------------------------------

class Drawing
{
 public:
  struct Command
  {
    char op = 'M';  // M, L, C or Z
    Point p1;       // the end point of M and L, the first control point of C
    Point p2;
    Point p3;       // the end point of C
  };

  void move(Pen thePen, const Point& thePoint);
  void line(Pen thePen, const Point& thePoint);
  void curve(Pen thePen, const Point& theControl1, const Point& theControl2, const Point& thePoint);
  void close(Pen thePen);

  // A new subpath through the points with straight lines
  void polyline(Pen thePen, const std::vector<Point>& thePoints);
  // A new subpath through the points as a smooth curve (Catmull-Rom)
  void smooth(Pen thePen, const std::vector<Point>& thePoints);

  void translate(double theDx, double theDy);

  bool empty() const;
  std::size_t subpaths(Pen thePen) const;
  const std::vector<Command>& commands(Pen thePen) const;

  // The box of all points, control points included
  double xmin() const;
  double xmax() const;
  double ymin() const;
  double ymax() const;

  // False if any coordinate is not a number
  bool finite() const;

 private:
  std::array<std::vector<Command>, 3> itsCommands;
};

// ----------------------------------------------------------------------
/*!
 * \brief The ink of a whole layer: one path for each pen
 */
// ----------------------------------------------------------------------

class Ink
{
 public:
  // The world pixel of the top left corner of the image
  Ink(long theX, long theY);

  void add(const Drawing& theDrawing);
  bool empty() const;

  // The SVG elements, to be placed in a group that sets the stroke and the fill
  std::string svg() const;

 private:
  long itsX;
  long itsY;
  std::array<std::string, 3> itsPaths;
  std::array<char, 3> itsLast{{0, 0, 0}};
};

// A point of a cubic Bezier curve
Point cubicPoint(const Point& theP0,
                 const Point& theC1,
                 const Point& theC2,
                 const Point& theP3,
                 double theT);

// The part of a cubic Bezier curve between two parameter values as a curve of its own
std::array<Point, 4> subCubic(const Point& theP0,
                              const Point& theC1,
                              const Point& theC2,
                              const Point& theP3,
                              double theT0,
                              double theT1);

}  // namespace Pictorial
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
