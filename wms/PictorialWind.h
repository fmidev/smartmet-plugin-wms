// ======================================================================
/*!
 * \brief The wind marks of the pictorial layer
 *
 * A wind mark is a small comb of lines that follow the wind through a
 * place and end in curls. The number of curled lines tells the class of
 * the wind speed. On land a lighter wind may get the one line mark drawn
 * smaller, to show where the wind blows.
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
struct WindSettings
{
  // Ascending limits of the wind speed: one curled line from the first one, up to four
  std::vector<double> classes{10.8, 13.9, 17.2, 20.8};
  // On land winds from the land limit up to the first class limit get a small mark
  bool land = false;
  double landLimit = 3.4;
  double landScale = 0.75;

  // Throws if the settings cannot be used
  void validate() const;
};

// The number of curled lines for a wind speed: 0 below the first limit
int windLines(double theSpeed, const WindSettings& theSettings);

// How one mark is drawn
struct WindMark
{
  int lines = 1;       // curled lines
  double scale = 1;    // the size of the whole mark
  double shorten = 1;  // the length of the lines
  bool dash = true;    // the dash behind the first line
  bool stroke = true;  // the thin stroke on the back of the first line
};

// One mark through the place along the wind, or nothing if the wind is not known all along
// the mark. The directions of the grid tell where the wind blows on the screen.
std::optional<Drawing> windMark(const NodeGrid& theGrid,
                                const Place& thePlace,
                                const WindMark& theMark,
                                Random& theRandom);

// The mark of one cell, if the wind is strong enough there
std::optional<Drawing> windDrawing(const NodeGrid& theGrid,
                                   const Lattice& theLattice,
                                   const Cell& theCell,
                                   const WindSettings& theSettings);

// The marks of the cells. The values of the grid are wind speeds.
void drawWind(Ink& theInk,
              const NodeGrid& theGrid,
              const Lattice& theLattice,
              const std::vector<Cell>& theCells,
              const WindSettings& theSettings);

}  // namespace Pictorial
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
