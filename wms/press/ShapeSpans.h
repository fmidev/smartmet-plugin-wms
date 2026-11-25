// ======================================================================
/*!
 * \brief Line spans of a text block inside a polygon
 *
 * As in qdpress (SetNewMargins): the start and the end of a line are the extent of the polygon in
 * a narrow strip around the baseline of the line.
 */
// ======================================================================

#pragma once

#include "press/UnicodeLayout.h"
#include <optional>
#include <utility>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
using Polygon = std::vector<std::pair<double, double>>;

// The smallest and largest x of the polygon inside the strip theBaseline +- theHalf (borders
// included): the edge crossings and the vertices in the strip. None if the strip misses the polygon.
std::optional<std::pair<double, double>> stripSpan(const Polygon& thePolygon,
                                                   double theBaseline,
                                                   double theHalf = 1);

// The span of line i of a text whose first baseline is theFirstBaseline and whose baselines are
// theLineHeight apart. A line missing the polygon (below it, in a gap) has the span of the
// previous line, so that the text keeps going down as in qdpress; if no line has one yet, the
// extent of the polygon.
LineSpan shapeLineSpans(const Polygon& thePolygon, double theFirstBaseline, double theLineHeight);

// The smallest y of the polygon
double polygonTop(const Polygon& thePolygon);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
