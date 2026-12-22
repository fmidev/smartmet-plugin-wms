// ======================================================================
/*!
 * \brief The wave trains of the pictorial layer
 *
 * A wave train is a short row of cusped crests seen from the side, drawn
 * where the waves are high. The number of crests tells the class of the
 * wave height, the size of the crests the height itself. The train faces
 * the way the waves travel.
 */
// ======================================================================

#pragma once

#include "PictorialLattice.h"
#include "PictorialPaths.h"
#include <optional>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Pictorial
{
struct WaveSettings
{
  // Ascending limits of the wave height: two crests from the first one, then three and four
  std::vector<double> classes{3, 4, 5};
  // Pixels of crest height for one unit of wave height, and the limits of the crest height
  double scale = 2.6;
  double minheight = 8.5;
  double maxheight = 16.5;
  // The largest climb of the water line towards the direction of travel in degrees, 0 = none
  double skew = 0;

  // Throws if the settings cannot be used
  void validate() const;
};

// The number of crests for a wave height: 0 below the first limit, otherwise 2 to 4
int waveCrests(double theValue, const WaveSettings& theSettings);

// The height of the main crest in pixels
double crestHeight(double theValue, const WaveSettings& theSettings);

// The climb of the water line for each pixel forwards, for a direction of travel on the screen
// (y grows downwards). The climb follows the direction up to the skew.
double waveSlope(const Point& theTravel, double theSkew);

struct WaveTrain
{
  Drawing drawing;
  Point anchor;     // the drawing is made around this point
  double xmin = 0;  // the ends of the water line
  double xmax = 0;
  double base = 0;   // y of the water line at the anchor
  double slope = 0;  // climb of the water line for each pixel forwards
  int facing = 1;    // +1 = the waves travel to the right

  // y of the water line
  double waterline(double theX) const;

  void translate(double theDx, double theDy);
};

// A train around the origin. theHeight = the main crest in pixels. A slope shears the train:
// the water line climbs forwards and the crests stay upright.
WaveTrain waveTrain(
    double theHeight, int theFacing, int theCrests, double theSlope, Random& theRandom);

// The train of one cell, if the waves are high enough there and the train fits on the water
std::optional<Drawing> waveDrawing(const NodeGrid& theGrid,
                                   const Lattice& theLattice,
                                   const Cell& theCell,
                                   const WaveSettings& theSettings);

// The trains of the cells. The values of the grid are wave heights and its directions tell
// where the waves travel on the screen.
void drawWaves(Ink& theInk,
               const NodeGrid& theGrid,
               const Lattice& theLattice,
               const std::vector<Cell>& theCells,
               const WaveSettings& theSettings);

}  // namespace Pictorial
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
