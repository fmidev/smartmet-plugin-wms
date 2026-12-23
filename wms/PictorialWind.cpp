#include "PictorialWind.h"
#include <fmt/format.h>
#include <macgyver/Exception.h>
#include <algorithm>
#include <array>
#include <cmath>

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
const double pi = 3.14159265358979323846;

const std::size_t max_classes = 4;
const double min_land_scale = 0.5;

// The first line of a mark is length0 + length_step * lines pixels long
const double length0 = 16.5;
const double length_step = 3.5;
// The lines of a mark lie this far apart
const double gap = 3.2;
// Every line ends in a curl of this radius: one turn that shrinks to half
const double curl_radius = 3.0;
const double curl_shrink = 0.5;
const int curl_points = 10;
// Room between the curls of neighbouring lines
const double curl_clearance = 1.0;
// Every line starts this many pixels later than the previous one
const int start_step = 1;
// The straight part of the shortest line
const double shortest = 5;
// The shared sway of the lines: its size in units of the length, and its waves
const double sway_size = 0.05;
const double sway_waves = 0.8;
// The thin stroke on the back of the first line covers this part of it
const double stroke_start = 0.22;
const double stroke_end = 0.66;
// The lines are drawn through every third point of the path of the wind
const std::size_t thinning = 3;

// The salt of the random numbers of the wind
const int wind_salt = 2;

// A mark smaller than this is not drawn
const double min_scale = 0.5;

// The path of the wind through a place: points one pixel apart
struct Trace
{
  std::vector<Point> points;
  std::size_t lead = 0;  // the points before the first line, for the dash
};

void walk(const NodeGrid& theGrid,
          const Place& thePlace,
          int theSign,
          int theSteps,
          std::vector<Point>& thePoints)
{
  double x = thePlace.x;
  double y = thePlace.y;
  for (int i = 0; i < theSteps; i++)
  {
    const auto d = theGrid.direction(x, y);
    if (!d)
      break;
    // The direction half a step ahead carries the step: a second order scheme
    auto d2 = theGrid.direction(x + theSign * 0.5 * d->x, y + theSign * 0.5 * d->y);
    if (!d2)
      d2 = d;
    x += theSign * d2->x;
    y += theSign * d2->y;
    thePoints.push_back({x, y});
  }
}

Trace trace(const NodeGrid& theGrid, const Place& thePlace, double theLength, double theExtra)
{
  const int half = static_cast<int>(theLength / 2);
  std::vector<Point> up;
  std::vector<Point> down;
  walk(theGrid, thePlace, -1, static_cast<int>(theLength / 2 + theExtra), up);
  walk(theGrid, thePlace, 1, half, down);

  Trace ret;
  ret.lead = (up.size() > static_cast<std::size_t>(half) ? up.size() - half : 0);
  ret.points.assign(up.rbegin(), up.rend());
  ret.points.push_back({thePlace.x, thePlace.y});
  ret.points.insert(ret.points.end(), down.begin(), down.end());
  return ret;
}

// The points moved sideways: to the right of the direction of the line on the screen
std::vector<Point> displace(const std::vector<Point>& thePoints,
                            const std::vector<double>& theDistances)
{
  std::vector<Point> ret;
  const auto n = thePoints.size();
  ret.reserve(n);
  for (std::size_t i = 0; i < n; i++)
  {
    const auto& a = thePoints[i == 0 ? 0 : i - 1];
    const auto& b = thePoints[std::min(i + 1, n - 1)];
    const double tx = b.x - a.x;
    const double ty = b.y - a.y;
    const double length = std::hypot(tx, ty);
    if (length > 0)
      ret.push_back({thePoints[i].x - ty / length * theDistances[i],
                     thePoints[i].y + tx / length * theDistances[i]});
    else
      ret.push_back(thePoints[i]);
  }
  return ret;
}

std::vector<Point> displace(const std::vector<Point>& thePoints, double theDistance)
{
  return displace(thePoints, std::vector<double>(thePoints.size(), theDistance));
}

// Every third point of a part of a line, and always its last point
std::vector<Point> thin(const std::vector<Point>& thePoints,
                        std::size_t theFirst,
                        std::size_t theLast)
{
  std::vector<Point> ret;
  for (std::size_t i = theFirst; i <= theLast; i += thinning)
    ret.push_back(thePoints[i]);
  if ((theLast - theFirst) % thinning != 0)
    ret.push_back(thePoints[theLast]);
  return ret;
}

// Continue a line into a spiral that turns to one side
void curl(std::vector<Point>& thePoints, double theRadius, int theSide)
{
  const auto n = thePoints.size();
  if (n < 2)
    return;
  const auto& p0 = thePoints[n - 2];
  const auto p1 = thePoints[n - 1];
  double tx = p1.x - p0.x;
  double ty = p1.y - p0.y;
  const double length = std::hypot(tx, ty);
  if (!(length > 0))
    return;
  tx /= length;
  ty /= length;
  // The centre of the spiral lies beside the end of the line
  const double cx = p1.x - ty * theSide * theRadius;
  const double cy = p1.y + tx * theSide * theRadius;
  const double start = std::atan2(p1.y - cy, p1.x - cx);
  for (int i = 1; i <= curl_points; i++)
  {
    const double f = static_cast<double>(i) / curl_points;
    const double angle = start + theSide * 2 * pi * f;
    const double radius = theRadius * (1 - curl_shrink * f);
    thePoints.push_back({cx + radius * std::cos(angle), cy + radius * std::sin(angle)});
  }
}

}  // namespace

// ----------------------------------------------------------------------
// Settings and classes
// ----------------------------------------------------------------------

void WindSettings::validate() const
{
  if (classes.empty() || classes.size() > max_classes)
    throw Fmi::Exception(
        BCP,
        fmt::format("The wind classes of a pictorial layer must be 1 to {} limits", max_classes));
  for (std::size_t i = 0; i < classes.size(); i++)
  {
    if (!std::isfinite(classes[i]) || (i > 0 && classes[i] <= classes[i - 1]))
      throw Fmi::Exception(BCP, "The class limits of a pictorial layer must be ascending numbers");
    if (std::abs(classes[i]) > maxValue)
      throw Fmi::Exception(
          BCP,
          fmt::format("The class limits of a pictorial layer must be at most {:g} in size",
                      maxValue));
  }
  if (!land)
    return;
  if (!(landLimit > 0 && landLimit < classes.front()))
    throw Fmi::Exception(
        BCP,
        "The land limit of a pictorial layer must be positive and below the first class limit");
  if (!(landScale >= min_land_scale && landScale <= 1))
    throw Fmi::Exception(
        BCP, fmt::format("The land scale of a pictorial layer must be {} to 1", min_land_scale));
}

int windLines(double theSpeed, const WindSettings& theSettings)
{
  if (!std::isfinite(theSpeed) || std::abs(theSpeed) > maxValue)
    return 0;
  // In thousandths, as the place of a cell is chosen
  const auto speed = thousandths(theSpeed);
  int count = 0;
  for (const auto limit : theSettings.classes)
    if (speed >= thousandths(limit))
      ++count;
  return count;
}

// ----------------------------------------------------------------------
// One mark
// ----------------------------------------------------------------------

std::optional<Drawing> windMark(const NodeGrid& theGrid,
                                const Place& thePlace,
                                const WindMark& theMark,
                                Random& theRandom)
{
  const int lines = std::max(1, std::min(static_cast<int>(max_classes), theMark.lines));
  const double scale = theMark.scale;
  const double radius = scale * curl_radius;
  // Every line ends this many pixels before the previous one, so that the curls do not meet
  const int head = static_cast<int>(std::lround(2 * radius + curl_clearance));
  // The lines are never so short that a class would lose a line
  const double length = std::max((lines - 1) * (head + start_step) + scale * shortest,
                                 scale * theMark.shorten * (length0 + length_step * lines));
  // The dash behind the first line, in points of the path
  const std::size_t dash_start = std::max(2L, std::lround(5 * scale));
  const std::size_t dash_end = std::max(1L, std::lround(2 * scale));
  const double extra = (theMark.dash ? dash_start + 1.0 : 0.0);

  const auto path = trace(theGrid, thePlace, length, extra);
  const auto lead = path.lead;
  const auto n = path.points.size() - lead;
  if (n < length - 2 || n < 3)
    return {};  // the wind is not known all along the mark

  // A slow sway on top of the path of the wind, shared by the lines
  const double phase = theRandom.uniform(0, 2 * pi);
  std::vector<double> sway(path.points.size());
  for (std::size_t k = 0; k < sway.size(); k++)
    sway[k] = sway_size * length *
              std::sin(phase + 2 * pi * sway_waves * (static_cast<double>(k) - lead) / (n - 1));
  const auto centre = displace(path.points, sway);
  const int side = (theRandom.uniform() < 0.5 ? 1 : -1);

  Drawing drawing;
  for (int k = 0; k < lines; k++)
  {
    const std::size_t first = lead + k * start_step;
    const std::size_t shorter = static_cast<std::size_t>(k) * head;
    if (first + shorter + 2 > lead + n)
      break;
    const std::size_t last = lead + n - 1 - shorter;
    auto line = thin(k == 0 ? centre : displace(centre, side * k * scale * gap), first, last);
    curl(line, radius * (1 - 0.04 * k), side);
    drawing.smooth(Pen::Outline, line);
  }

  if (theMark.stroke)
  {
    const auto back = displace(centre, -side * scale * gap);
    const auto first = lead + static_cast<std::size_t>(stroke_start * n);
    const auto last = lead + static_cast<std::size_t>(stroke_end * n);
    drawing.smooth(Pen::Detail, thin(back, first, last));
  }

  if (theMark.dash && lead >= dash_start)
    drawing.polyline(Pen::Detail, {centre[lead - dash_start], centre[lead - dash_end]});

  return drawing;
}

// ----------------------------------------------------------------------
// The marks of the cells
// ----------------------------------------------------------------------

namespace
{
// A mark inside its cell, and how far it was moved from its spot to get there
struct FittedMark
{
  Drawing drawing;
  double dx = 0;
  double dy = 0;
};

// The mark of a cell through a spot along the wind, fitted into the cell. Nothing if the wind
// is not known all along the mark or the mark cannot be made small enough.
std::optional<FittedMark> fit_mark(const NodeGrid& theGrid,
                                   const Lattice& theLattice,
                                   const Cell& theCell,
                                   const Place& theSpot,
                                   WindMark theMark)
{
  // The drawing must stay inside its cell
  const double left = static_cast<double>(theCell.i) * theLattice.spacing + cellMargin;
  const double top = static_cast<double>(theCell.j) * theLattice.spacing + cellMargin;
  const double size = theLattice.spacing - 2 * cellMargin;

  // A mark too large for its cell gets shorter lines, then loses its dash, then is drawn
  // smaller as a whole
  struct Attempt
  {
    double shorten;
    bool dash;
    double scale;
  };
  const std::array<Attempt, 8> attempts{{{1.0, true, 1.0},
                                         {0.88, true, 1.0},
                                         {0.76, true, 1.0},
                                         {0.76, false, 1.0},
                                         {0.76, false, 0.85},
                                         {0.76, false, 0.72},
                                         {0.76, false, 0.6},
                                         {0.76, false, 0.5}}};
  const double full = theMark.scale;
  for (const auto& attempt : attempts)
  {
    theMark.shorten = attempt.shorten;
    theMark.dash = attempt.dash;
    theMark.scale = full * attempt.scale;
    if (theMark.scale < min_scale)
      break;
    Random random(theCell.i, theCell.j, wind_salt);
    auto drawing = windMark(theGrid, theSpot, theMark, random);
    if (!drawing)
      return {};
    const double xmin = drawing->xmin();
    const double xmax = drawing->xmax();
    const double ymin = drawing->ymin();
    const double ymax = drawing->ymax();
    if (xmax - xmin > size || ymax - ymin > size)
      continue;
    // Moved as a whole until it is inside the cell
    const double dx = std::max(left - xmin, 0.0) + std::min(left + size - xmax, 0.0);
    const double dy = std::max(top - ymin, 0.0) + std::min(top + size - ymax, 0.0);
    drawing->translate(dx, dy);
    return FittedMark{*drawing, dx, dy};
  }
  return {};
}

}  // namespace

std::optional<Drawing> windDrawing(const NodeGrid& theGrid,
                                   const Lattice& theLattice,
                                   const Cell& theCell,
                                   const WindSettings& theSettings)
{
  if (theSettings.classes.empty())
    return {};
  const auto place = theGrid.place(theLattice,
                                   theCell,
                                   theSettings.classes.front(),
                                   theSettings.land ? theSettings.landLimit : noLimit);
  if (!place)
    return {};

  // Below the first limit the place is on land: the one line mark, smaller and plainer
  WindMark mark;
  mark.lines = windLines(place->value, theSettings);
  if (mark.lines == 0)
  {
    mark.lines = 1;
    mark.scale = theSettings.landScale;
    mark.stroke = false;
  }

  const auto fitted = fit_mark(theGrid, theLattice, theCell, *place, mark);
  if (!fitted)
    return {};

  // Every cell moves its mark by an offset of its own in the room which the mark has in the
  // cell, so that the marks of a wide gale do not stand in rows. The moved mark follows the wind
  // where it now stands. If the wind is not known all along it there, the mark stays where it
  // would stand without the offset.
  const auto& drawing = fitted->drawing;
  const auto offset =
      theLattice.offset(theCell, drawing.xmin(), drawing.ymin(), drawing.xmax(), drawing.ymax());
  if (offset.x == 0 && offset.y == 0)
    return drawing;
  const Place spot{
      place->x + fitted->dx + offset.x, place->y + fitted->dy + offset.y, place->value};
  const auto moved = fit_mark(theGrid, theLattice, theCell, spot, mark);
  if (moved)
    return moved->drawing;
  return drawing;
}

void drawWind(Ink& theInk,
              const NodeGrid& theGrid,
              const Lattice& theLattice,
              const std::vector<Cell>& theCells,
              const WindSettings& theSettings)
{
  for (const auto& cell : theCells)
  {
    const auto drawing = windDrawing(theGrid, theLattice, cell, theSettings);
    if (drawing)
      theInk.add(*drawing);
  }
}

}  // namespace Pictorial
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
