#include "PictorialWaves.h"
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

const std::size_t max_classes = 3;
const double max_skew = 45;
const double max_height = 200;

// The shape of a crest in units of its height
const double back = 1.2;   // length of the back slope
const double face = 0.72;  // length of the hollow face
const double flat = 0.12;  // flat water between two crests

// The heights of the crests of a train in units of the main crest
const std::array<double, 2> pattern2{{1.0, 0.66}};
const std::array<double, 3> pattern3{{0.64, 1.0, 0.7}};
const std::array<double, 4> pattern4{{0.5, 0.78, 1.0, 0.66}};

// Sizes from which a crest gets more detail, in pixels
const double streak_height = 11;
const double second_streak_height = 15.5;
const double spray_height = 13;

// The salt of the random numbers of the waves
const int wave_salt = 1;

// A train that would run ashore is tried at these distances from its place
const std::array<double, 9> shifts{{0, 10, -10, 20, -20, 30, -30, 40, -40}};

// A point in the coordinates of the train: u forwards along the water, v upwards
struct Local
{
  double u = 0;
  double v = 0;
};

// The train on the screen: mirrored if the waves travel left, and sheared by the slope
struct Frame
{
  int facing = 1;
  double base = 0;
  double slope = 0;

  Point operator()(const Local& thePoint) const
  {
    return {facing * thePoint.u, base - thePoint.v - slope * thePoint.u};
  }
  Point operator()(double theU, double theV) const { return (*this)(Local{theU, theV}); }
};

struct Curve
{
  Local p0;
  Local c1;
  Local c2;
  Local p3;
};

Local point_at(const Curve& theCurve, double theT)
{
  const auto p = cubicPoint({theCurve.p0.u, theCurve.p0.v},
                            {theCurve.c1.u, theCurve.c1.v},
                            {theCurve.c2.u, theCurve.c2.v},
                            {theCurve.p3.u, theCurve.p3.v},
                            theT);
  return {p.x, p.y};
}

std::vector<double> crest_heights(double theHeight, int theCrests, Random& theRandom)
{
  std::vector<double> ret;
  const double* pattern = pattern4.data();
  if (theCrests == 2)
    pattern = pattern2.data();
  else if (theCrests == 3)
    pattern = pattern3.data();
  for (int i = 0; i < theCrests; i++)
    ret.push_back(theHeight * pattern[i] * (1 + 0.07 * theRandom.uniform(-1, 1)));
  return ret;
}

// Streak lines along the back of a high crest
void add_streaks(Drawing& theDrawing, const Frame& theFrame, const Curve& theBack, double theHeight)
{
  struct Streak
  {
    double offset;
    double t0;
    double t1;
  };
  const std::array<Streak, 2> streaks{{{0.17, 0.42, 0.86}, {0.33, 0.5, 0.74}}};
  const std::size_t count = (theHeight < second_streak_height ? 1 : 2);
  for (std::size_t k = 0; k < count; k++)
  {
    const auto& streak = streaks[k];
    const auto part = subCubic({theBack.p0.u, theBack.p0.v},
                               {theBack.c1.u, theBack.c1.v},
                               {theBack.c2.u, theBack.c2.v},
                               {theBack.p3.u, theBack.p3.v},
                               streak.t0,
                               streak.t1);
    const double du = 0.55 * streak.offset * theHeight;
    const double dv = -streak.offset * theHeight;
    theDrawing.move(Pen::Detail, theFrame(part[0].x + du, part[0].y + dv));
    theDrawing.curve(Pen::Detail,
                     theFrame(part[1].x + du, part[1].y + dv),
                     theFrame(part[2].x + du, part[2].y + dv),
                     theFrame(part[3].x + du, part[3].y + dv));
  }
}

// Shade cuts from the face into the body of the wave, like the cuts of the mountain drawings
void add_shade(Drawing& theDrawing, const Frame& theFrame, const Curve& theFace, double theHeight)
{
  int count = 5;
  if (theHeight < 10)
    count = 3;
  else if (theHeight < 16)
    count = 4;
  for (int k = 0; k < count; k++)
  {
    const double t = 0.1 + 0.62 * k / (count - 1);
    const auto q = point_at(theFace, t);
    const double length = std::min(
        q.v / 0.84 * 0.92, 0.62 * theHeight * (0.55 + 0.45 * std::sin(pi * (0.2 + 0.8 * t))));
    if (length < 1.4)
      continue;
    const double du = -0.5;
    const double dv = -0.86;
    theDrawing.move(Pen::Shade, theFrame(q));
    theDrawing.line(Pen::Shade, theFrame(q.u + 0.56 * length * du, q.v + 0.56 * length * dv));
    theDrawing.line(Pen::Shade, theFrame(q.u + length * du, q.v + length * dv));
    theDrawing.line(Pen::Shade, theFrame(q.u + 0.56 * length * du + 1.3, q.v + 0.56 * length * dv));
    theDrawing.close(Pen::Shade);
  }
}

// Spray ahead of the highest crests: three dots
void add_spray(
    Drawing& theDrawing, const Frame& theFrame, double thePeak, double theHeight, Random& theRandom)
{
  for (int k = 0; k < 3; k++)
  {
    const double u = thePeak + (0.5 + 0.17 * k + 0.05 * theRandom.uniform(-1, 1)) * theHeight;
    const double v = (0.93 - 0.17 * k + 0.05 * theRandom.uniform(-1, 1)) * theHeight;
    const double radius = 0.75 - 0.12 * k;
    const auto centre = theFrame(u, v);
    // A dot is a filled octagon, since not all renderers draw lines of no length
    for (int corner = 0; corner < 8; corner++)
    {
      const double angle = pi / 4 * corner;
      const Point p{centre.x + radius * std::cos(angle), centre.y + radius * std::sin(angle)};
      if (corner == 0)
        theDrawing.move(Pen::Shade, p);
      else
        theDrawing.line(Pen::Shade, p);
    }
    theDrawing.close(Pen::Shade);
  }
}

// Water lines under the train, as the sea is hatched on engraved charts
void add_water_lines(Drawing& theDrawing,
                     const Frame& theFrame,
                     double theStart,
                     double theEnd,
                     double theHeight,
                     int theRows,
                     Random& theRandom)
{
  for (int row = 0; row < theRows; row++)
  {
    const double v = -(0.26 + 0.24 * row) * theHeight;
    double u = theStart + (0.9 * row + 0.5 * theRandom.uniform()) * theHeight;
    const double last = theEnd - (0.3 + 0.8 * row) * theHeight;
    while (u < last)
    {
      const double length = (0.55 + 0.5 * theRandom.uniform()) * theHeight;
      theDrawing.move(Pen::Detail, theFrame(u, v));
      theDrawing.line(Pen::Detail, theFrame(std::min(u + length, last), v));
      u += length + (0.45 + 0.4 * theRandom.uniform()) * theHeight;
    }
  }
}

// Is there wave data under the whole train? Only points of the drawing itself are asked, so
// that the answer depends on the data of the cell alone and is the same in every image.
bool afloat(const NodeGrid& theGrid, const WaveTrain& theTrain, double theHeight)
{
  const double top = theTrain.drawing.ymin();
  const int n = static_cast<int>((theTrain.xmax - theTrain.xmin) / 6) + 2;
  for (int k = 0; k < n; k++)
  {
    const double x = theTrain.xmin + (theTrain.xmax - theTrain.xmin) * k / (n - 1);
    const double y = theTrain.waterline(x);
    if (!theGrid.value(x, y) || !theGrid.value(x, std::max(top, y - 0.8 * theHeight)))
      return false;
  }
  return true;
}

}  // namespace

// ----------------------------------------------------------------------
// Settings and classes
// ----------------------------------------------------------------------

void WaveSettings::validate() const
{
  if (classes.empty() || classes.size() > max_classes)
    throw Fmi::Exception(
        BCP,
        fmt::format("The wave classes of a pictorial layer must be 1 to {} limits", max_classes));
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
  if (!(scale > 0) || !std::isfinite(scale))
    throw Fmi::Exception(BCP, "The scale of a pictorial layer must be positive");
  if (!(minheight > 0) || !(minheight <= maxheight) || !(maxheight <= max_height))
    throw Fmi::Exception(
        BCP,
        fmt::format("The crest heights of a pictorial layer must satisfy 0 < minheight <= "
                    "maxheight <= {}",
                    max_height));
  if (!(skew >= 0 && skew <= max_skew))
    throw Fmi::Exception(
        BCP, fmt::format("The skew of a pictorial layer must be 0 to {} degrees", max_skew));
}

int waveCrests(double theValue, const WaveSettings& theSettings)
{
  if (!std::isfinite(theValue) || std::abs(theValue) > maxValue)
    return 0;
  // In thousandths, as the place of a cell is chosen
  const auto value = thousandths(theValue);
  int count = 0;
  for (const auto limit : theSettings.classes)
    if (value >= thousandths(limit))
      ++count;
  return count == 0 ? 0 : count + 1;
}

double crestHeight(double theValue, const WaveSettings& theSettings)
{
  return std::max(theSettings.minheight,
                  std::min(theSettings.maxheight, theSettings.scale * theValue));
}

double waveSlope(const Point& theTravel, double theSkew)
{
  if (!(theSkew > 0) || (theTravel.x == 0 && theTravel.y == 0))
    return 0;
  // How steeply the waves travel up the screen, whether they go left or right
  const double climb = std::atan2(-theTravel.y, std::abs(theTravel.x)) * 180 / pi;
  const double limited = std::max(-theSkew, std::min(theSkew, climb));
  return std::tan(limited * pi / 180);
}

// ----------------------------------------------------------------------
// One train
// ----------------------------------------------------------------------

double WaveTrain::waterline(double theX) const
{
  return base - slope * facing * (theX - anchor.x);
}

void WaveTrain::translate(double theDx, double theDy)
{
  drawing.translate(theDx, theDy);
  anchor.x += theDx;
  anchor.y += theDy;
  xmin += theDx;
  xmax += theDx;
  base += theDy;
}

WaveTrain waveTrain(
    double theHeight, int theFacing, int theCrests, double theSlope, Random& theRandom)
{
  const int crests = std::max(2, std::min(4, theCrests));
  const auto heights = crest_heights(theHeight, crests, theRandom);

  // The places of the peaks along the train, the first one at zero
  std::vector<double> peaks{0.0};
  for (int i = 0; i + 1 < crests; i++)
    peaks.push_back(peaks.back() + (face + flat * theRandom.uniform(0.6, 1.6)) * heights[i] +
                    back * heights[i + 1]);
  const double lead = heights.front() * (back + 0.25);
  const double tail = heights.back() * (face + 0.35);
  const double width = lead + peaks.back() + tail;
  const double first = -width / 2 + lead;  // the first peak when the train is centred

  WaveTrain train;
  train.facing = (theFacing < 0 ? -1 : 1);
  train.slope = theSlope;
  train.base = 0.42 * theHeight;
  const Frame frame{train.facing, train.base, theSlope};
  auto& drawing = train.drawing;

  const double start = first - lead;
  double end = start;
  Curve hollow;  // the face of the previous crest

  for (int i = 0; i < crests; i++)
  {
    const double h = heights[i];
    const double p = first + peaks[i];
    const Local trough{p - back * h, 0};

    // Flat water from the start, or the hollow face of the previous crest running out
    if (i == 0)
      drawing.move(Pen::Outline, frame(start, 0));
    else
    {
      drawing.move(Pen::Outline, frame(hollow.p0));
      drawing.curve(Pen::Outline, frame(hollow.c1), frame(hollow.c2), frame(hollow.p3));
    }
    drawing.line(Pen::Outline, frame(trough));

    // The back of the crest up to its peak
    const Curve slope{trough, {trough.u + 0.72 * h, 0}, {p - 0.3 * h, 0.58 * h}, {p, h}};
    drawing.curve(Pen::Outline, frame(slope.c1), frame(slope.c2), frame(slope.p3));
    if (h >= streak_height)
      add_streaks(drawing, frame, slope, h);

    // The lip that tips forward
    drawing.curve(Pen::Outline,
                  frame(p + 0.18 * h, 1.07 * h),
                  frame(p + 0.46 * h, 1.02 * h),
                  frame(p + 0.41 * h, 0.7 * h));

    // The hollow face under the lip, running out to the next trough
    hollow = Curve{
        {p + 0.11 * h, 0.87 * h}, {p - 0.07 * h, 0.5 * h}, {p + 0.22 * h, 0}, {p + face * h, 0}};
    end = p + face * h;
    add_shade(drawing, frame, hollow, h);
    if (h >= spray_height)
      add_spray(drawing, frame, p, h, theRandom);
  }

  // The face of the last crest and the water ahead of it
  const double finish = end + 0.3 * heights.back();
  drawing.move(Pen::Outline, frame(hollow.p0));
  drawing.curve(Pen::Outline, frame(hollow.c1), frame(hollow.c2), frame(hollow.p3));
  drawing.line(Pen::Outline, frame(finish, 0));

  const double highest = *std::max_element(heights.begin(), heights.end());
  add_water_lines(drawing, frame, first - 0.6 * lead, end, highest, crests >= 3 ? 2 : 1, theRandom);

  const double xa = frame(start, 0).x;
  const double xb = frame(finish, 0).x;
  train.xmin = std::min(xa, xb);
  train.xmax = std::max(xa, xb);
  return train;
}

// ----------------------------------------------------------------------
// The trains of the cells
// ----------------------------------------------------------------------

std::optional<Drawing> waveDrawing(const NodeGrid& theGrid,
                                   const Lattice& theLattice,
                                   const Cell& theCell,
                                   const WaveSettings& theSettings)
{
  if (theSettings.classes.empty())
    return {};
  const auto place = theGrid.place(theLattice, theCell, theSettings.classes.front());
  if (!place)
    return {};
  const int classes = waveCrests(place->value, theSettings);
  if (classes == 0)
    return {};

  // The direction of the place itself: a node without data next to it must not hide it
  const auto travel = theGrid.direction(*place);
  const int facing = (travel && travel->x < 0 ? -1 : 1);
  const double slope = (travel ? waveSlope(*travel, theSettings.skew) : 0);

  // The drawing must stay inside its cell
  const double left = static_cast<double>(theCell.i) * theLattice.spacing + cellMargin;
  const double top = static_cast<double>(theCell.j) * theLattice.spacing + cellMargin;
  const double size = theLattice.spacing - 2 * cellMargin;

  // A train that would run ashore is moved sideways, then drawn with fewer crests
  for (int crests = classes; crests >= 2; crests--)
  {
    double height = crestHeight(place->value, theSettings);
    Random random(theCell.i, theCell.j, wave_salt);
    auto train = waveTrain(height, facing, crests, slope, random);

    // Too large for the cell: the whole train is drawn smaller. All sizes follow the height.
    const double fit = std::min(size / (train.drawing.xmax() - train.drawing.xmin()),
                                size / (train.drawing.ymax() - train.drawing.ymin()));
    if (fit < 1)
    {
      height *= 0.999 * fit;
      Random again(theCell.i, theCell.j, wave_salt);
      train = waveTrain(height, facing, crests, slope, again);
    }

    // Where the anchor may be
    const double xlo = left - train.drawing.xmin();
    const double xhi = left + size - train.drawing.xmax();
    const double ylo = top - train.drawing.ymin();
    const double yhi = top + size - train.drawing.ymax();
    if (xlo > xhi || ylo > yhi)
      continue;
    const double x0 = std::min(std::max(place->x, xlo), xhi);
    const double y0 = std::min(std::max(place->y, ylo), yhi);

    // Every cell moves its train by an offset of its own in the room which the train has in the
    // cell, so that the trains of a wide high sea do not stand in rows. A train that would not
    // float there stands where it would without the offset.
    const auto& outline = train.drawing;
    const auto offset = theLattice.offset(theCell,
                                          x0 + outline.xmin(),
                                          y0 + outline.ymin(),
                                          x0 + outline.xmax(),
                                          y0 + outline.ymax());
    std::vector<Point> spots;
    if (offset.x != 0 || offset.y != 0)
      spots.push_back({x0 + offset.x, y0 + offset.y});
    spots.push_back({x0, y0});

    for (const auto& spot : spots)
      for (const auto shift : shifts)
      {
        const double x = spot.x + shift;
        if (x < xlo - 0.01 || x > xhi + 0.01)
          continue;
        WaveTrain candidate = train;
        candidate.translate(x, spot.y);
        if (afloat(theGrid, candidate, height))
          return candidate.drawing;
      }
  }
  return {};
}

void drawWaves(Ink& theInk,
               const NodeGrid& theGrid,
               const Lattice& theLattice,
               const std::vector<Cell>& theCells,
               const WaveSettings& theSettings)
{
  for (const auto& cell : theCells)
  {
    const auto drawing = waveDrawing(theGrid, theLattice, cell, theSettings);
    if (drawing)
      theInk.add(*drawing);
  }
}

}  // namespace Pictorial
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
