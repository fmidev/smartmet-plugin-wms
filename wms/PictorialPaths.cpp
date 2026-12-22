#include "PictorialPaths.h"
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
std::uint64_t mix(std::uint64_t theValue)
{
  theValue = (theValue ^ (theValue >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  theValue = (theValue ^ (theValue >> 27U)) * 0x94D049BB133111EBULL;
  return theValue ^ (theValue >> 31U);
}

std::size_t index(Pen thePen)
{
  return static_cast<std::size_t>(thePen);
}

Point lerp(const Point& theA, const Point& theB, double theT)
{
  return {theA.x + (theB.x - theA.x) * theT, theA.y + (theB.y - theA.y) * theT};
}

// How many points a command has
int points(const Drawing::Command& theCommand)
{
  switch (theCommand.op)
  {
    case 'M':
    case 'L':
      return 1;
    case 'C':
      return 3;
    default:
      return 0;
  }
}

const Point& point(const Drawing::Command& theCommand, int theIndex)
{
  if (theIndex == 0)
    return theCommand.p1;
  return theIndex == 1 ? theCommand.p2 : theCommand.p3;
}

Point& point(Drawing::Command& theCommand, int theIndex)
{
  if (theIndex == 0)
    return theCommand.p1;
  return theIndex == 1 ? theCommand.p2 : theCommand.p3;
}

template <typename Function>
void for_each_point(const std::array<std::vector<Drawing::Command>, 3>& theCommands,
                    Function theFunction)
{
  for (const auto& commands : theCommands)
    for (const auto& command : commands)
      for (int k = 0; k < points(command); k++)
        theFunction(point(command, k));
}

// Tenths of a pixel in the image. The rounding is done in world pixels, so that the same
// drawing gets the same digits in every image.
long long tenths(double theValue, long theOrigin)
{
  return std::llround(theValue * 10) - 10LL * theOrigin;
}

void append_number(std::string& theOut, long long theTenths)
{
  if (theTenths < 0)
  {
    theOut += '-';
    theTenths = -theTenths;
  }
  theOut += std::to_string(theTenths / 10);
  if (theTenths % 10 != 0)
  {
    theOut += '.';
    theOut += static_cast<char>('0' + theTenths % 10);
  }
}

}  // namespace

// ----------------------------------------------------------------------
// Random
// ----------------------------------------------------------------------

Random::Random(long theI, long theJ, int theSalt)
    : itsState(mix(static_cast<std::uint64_t>(theI) + 0x9E3779B97F4A7C15ULL))
{
  // Mixing after every part keeps the numbers of neighbouring cells unrelated
  itsState = mix(itsState ^ (static_cast<std::uint64_t>(theJ) + 0xC2B2AE3D27D4EB4FULL));
  itsState = mix(itsState ^ (static_cast<std::uint64_t>(theSalt) + 0x165667B19E3779F9ULL));
}

double Random::uniform()
{
  itsState += 0x9E3779B97F4A7C15ULL;
  // The top 53 bits make a double in [0, 1)
  return static_cast<double>(mix(itsState) >> 11U) * (1.0 / 9007199254740992.0);
}

double Random::uniform(double theLo, double theHi)
{
  return theLo + (theHi - theLo) * uniform();
}

// ----------------------------------------------------------------------
// Drawing
// ----------------------------------------------------------------------

void Drawing::move(Pen thePen, const Point& thePoint)
{
  itsCommands[index(thePen)].push_back({'M', thePoint, {}, {}});
}

void Drawing::line(Pen thePen, const Point& thePoint)
{
  itsCommands[index(thePen)].push_back({'L', thePoint, {}, {}});
}

void Drawing::curve(Pen thePen,
                    const Point& theControl1,
                    const Point& theControl2,
                    const Point& thePoint)
{
  itsCommands[index(thePen)].push_back({'C', theControl1, theControl2, thePoint});
}

void Drawing::close(Pen thePen)
{
  itsCommands[index(thePen)].push_back({'Z', {}, {}, {}});
}

void Drawing::polyline(Pen thePen, const std::vector<Point>& thePoints)
{
  if (thePoints.size() < 2)
    return;
  move(thePen, thePoints[0]);
  for (std::size_t i = 1; i < thePoints.size(); i++)
    line(thePen, thePoints[i]);
}

void Drawing::smooth(Pen thePen, const std::vector<Point>& thePoints)
{
  const auto n = thePoints.size();
  if (n < 3)
  {
    polyline(thePen, thePoints);
    return;
  }
  move(thePen, thePoints[0]);
  for (std::size_t i = 0; i + 1 < n; i++)
  {
    const auto& p0 = thePoints[i == 0 ? 0 : i - 1];
    const auto& p1 = thePoints[i];
    const auto& p2 = thePoints[i + 1];
    const auto& p3 = thePoints[std::min(i + 2, n - 1)];
    curve(thePen,
          {p1.x + (p2.x - p0.x) / 6, p1.y + (p2.y - p0.y) / 6},
          {p2.x - (p3.x - p1.x) / 6, p2.y - (p3.y - p1.y) / 6},
          p2);
  }
}

void Drawing::translate(double theDx, double theDy)
{
  for (auto& commands : itsCommands)
    for (auto& command : commands)
      for (int k = 0; k < points(command); k++)
      {
        auto& p = point(command, k);
        p.x += theDx;
        p.y += theDy;
      }
}

bool Drawing::empty() const
{
  return std::all_of(itsCommands.begin(),
                     itsCommands.end(),
                     [](const std::vector<Command>& theCommands) { return theCommands.empty(); });
}

std::size_t Drawing::subpaths(Pen thePen) const
{
  const auto& commands = itsCommands[index(thePen)];
  return std::count_if(commands.begin(),
                       commands.end(),
                       [](const Command& theCommand) { return theCommand.op == 'M'; });
}

const std::vector<Drawing::Command>& Drawing::commands(Pen thePen) const
{
  return itsCommands[index(thePen)];
}

double Drawing::xmin() const
{
  double ret = std::numeric_limits<double>::infinity();
  for_each_point(itsCommands, [&ret](const Point& thePoint) { ret = std::min(ret, thePoint.x); });
  return ret;
}

double Drawing::xmax() const
{
  double ret = -std::numeric_limits<double>::infinity();
  for_each_point(itsCommands, [&ret](const Point& thePoint) { ret = std::max(ret, thePoint.x); });
  return ret;
}

double Drawing::ymin() const
{
  double ret = std::numeric_limits<double>::infinity();
  for_each_point(itsCommands, [&ret](const Point& thePoint) { ret = std::min(ret, thePoint.y); });
  return ret;
}

double Drawing::ymax() const
{
  double ret = -std::numeric_limits<double>::infinity();
  for_each_point(itsCommands, [&ret](const Point& thePoint) { ret = std::max(ret, thePoint.y); });
  return ret;
}

bool Drawing::finite() const
{
  bool ret = true;
  for_each_point(itsCommands,
                 [&ret](const Point& thePoint)
                 {
                   if (!std::isfinite(thePoint.x) || !std::isfinite(thePoint.y))
                     ret = false;
                 });
  return ret;
}

// ----------------------------------------------------------------------
// Ink
// ----------------------------------------------------------------------

Ink::Ink(long theX, long theY) : itsX(theX), itsY(theY) {}

void Ink::add(const Drawing& theDrawing)
{
  for (std::size_t pen = 0; pen < itsPaths.size(); pen++)
  {
    auto& out = itsPaths[pen];
    auto& last = itsLast[pen];
    for (const auto& command : theDrawing.commands(static_cast<Pen>(pen)))
    {
      // A repeated line or curve command needs no letter, only a separator
      if (command.op == last && (command.op == 'L' || command.op == 'C'))
        out += ' ';
      else
        out += command.op;
      last = command.op;
      for (int k = 0; k < points(command); k++)
      {
        if (k > 0)
          out += ' ';
        const auto& p = point(command, k);
        append_number(out, tenths(p.x, itsX));
        out += ' ';
        append_number(out, tenths(p.y, itsY));
      }
    }
  }
}

bool Ink::empty() const
{
  return std::all_of(itsPaths.begin(),
                     itsPaths.end(),
                     [](const std::string& thePath) { return thePath.empty(); });
}

std::string Ink::svg() const
{
  const auto& outline = itsPaths[index(Pen::Outline)];
  const auto& detail = itsPaths[index(Pen::Detail)];
  const auto& shade = itsPaths[index(Pen::Shade)];

  std::string ret;
  if (!outline.empty() || !detail.empty())
  {
    ret += R"(<g fill="none" stroke-linecap="round" stroke-linejoin="round">)";
    if (!outline.empty())
      ret += R"(<path stroke-width="1.1" d=")" + outline + R"("/>)";
    if (!detail.empty())
      ret += R"(<path stroke-width=".76" d=")" + detail + R"("/>)";
    ret += "</g>";
  }
  if (!shade.empty())
    ret += R"(<path stroke="none" d=")" + shade + R"("/>)";
  return ret;
}

// ----------------------------------------------------------------------
// Curves
// ----------------------------------------------------------------------

Point cubicPoint(const Point& theP0,
                 const Point& theC1,
                 const Point& theC2,
                 const Point& theP3,
                 double theT)
{
  const double s = 1 - theT;
  const double a = s * s * s;
  const double b = 3 * theT * s * s;
  const double c = 3 * theT * theT * s;
  const double d = theT * theT * theT;
  return {a * theP0.x + b * theC1.x + c * theC2.x + d * theP3.x,
          a * theP0.y + b * theC1.y + c * theC2.y + d * theP3.y};
}

std::array<Point, 4> subCubic(const Point& theP0,
                              const Point& theC1,
                              const Point& theC2,
                              const Point& theP3,
                              double theT0,
                              double theT1)
{
  // de Casteljau: cut at t1 and keep the first part...
  const auto ab = lerp(theP0, theC1, theT1);
  const auto bc = lerp(theC1, theC2, theT1);
  const auto cd = lerp(theC2, theP3, theT1);
  const auto abc = lerp(ab, bc, theT1);
  const auto bcd = lerp(bc, cd, theT1);
  const auto end = lerp(abc, bcd, theT1);

  // ...then cut the first part at t0 and keep its second part
  const double t = (theT1 > 0 ? theT0 / theT1 : 0);
  const auto ab2 = lerp(theP0, ab, t);
  const auto bc2 = lerp(ab, abc, t);
  const auto cd2 = lerp(abc, end, t);
  const auto abc2 = lerp(ab2, bc2, t);
  const auto bcd2 = lerp(bc2, cd2, t);
  const auto start = lerp(abc2, bcd2, t);

  return {{start, bcd2, cd2, end}};
}

}  // namespace Pictorial
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
