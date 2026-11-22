// ======================================================================
/*!
 * \brief Local extrema (highs and lows) of a gridded field
 *
 * Used by the press centres layer to find the pressure highs and lows.
 */
// ======================================================================

#pragma once

#include <newbase/NFmiDataMatrix.h>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
struct Extremum
{
  int i = 0;  // grid column (first matrix index)
  int j = 0;  // grid row (second matrix index)
  float value = 0;
  bool is_max = false;
};

// A point is a maximum (minimum) if it is the strict maximum (minimum) of the square window of
// 'radius' cells around it (clipped at the grid edges) and the range (maximum - minimum) of the
// window is at least min_prominence. Of equal values (a plateau) the first point in row-major
// order (rows j, columns i) is kept. Missing values (kFloatMissing) are ignored. Points within
// 'radius' of the grid edge are skipped, extrema there are artefacts of the window clipping.
// The result is in row-major order. A negative radius throws.
std::vector<Extremum> findLocalExtrema(const NFmiDataMatrix<float>& theGrid,
                                       int theRadius,
                                       double theMinProminence);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
