#include "press/LocalExtrema.h"
#include <macgyver/Exception.h>
#include <newbase/NFmiGlobals.h>
#include <algorithm>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
std::vector<Extremum> findLocalExtrema(const NFmiDataMatrix<float>& theGrid,
                                       int theRadius,
                                       double theMinProminence)
{
  try
  {
    if (theRadius < 0)
      throw Fmi::Exception(BCP, "Local extrema: radius must not be negative");

    std::vector<Extremum> result;
    const int nx = static_cast<int>(theGrid.NX());
    const int ny = static_cast<int>(theGrid.NY());
    const int r = theRadius;

    for (int j = r; j < ny - r; j++)
      for (int i = r; i < nx - r; i++)
      {
        const float v = theGrid[i][j];
        if (v == kFloatMissing)
          continue;

        // Candidate for both kinds until the window says otherwise
        bool is_max = true;
        bool is_min = true;
        float hi = v;
        float lo = v;

        // The window scan stops as soon as the point is neither, hi and lo are needed for the
        // surviving candidates only
        for (int jj = j - r; jj <= j + r && (is_max || is_min); jj++)
          for (int ii = i - r; ii <= i + r; ii++)
          {
            if (ii == i && jj == j)
              continue;
            const float w = theGrid[ii][jj];
            if (w == kFloatMissing)
              continue;
            hi = std::max(hi, w);
            lo = std::min(lo, w);
            // Equal values: the first point in row-major order wins
            const bool earlier = (jj < j || (jj == j && ii < i));
            if (w > v || (w == v && earlier))
              is_max = false;
            if (w < v || (w == v && earlier))
              is_min = false;
            if (!is_max && !is_min)
              break;
          }

        if (!is_max && !is_min)
          continue;
        if (static_cast<double>(hi) - static_cast<double>(lo) < theMinProminence)
          continue;
        // A constant window is both; it only passes with prominence 0 and counts as a maximum
        result.push_back(Extremum{i, j, v, is_max});
      }

    return result;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
