#include "press/ShapeSpans.h"
#include <algorithm>
#include <macgyver/Exception.h>
#include <memory>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
double polygonTop(const Polygon& thePolygon)
{
  double top = thePolygon.empty() ? 0.0 : thePolygon.front().second;
  for (const auto& p : thePolygon)
    top = std::min(top, p.second);
  return top;
}

std::optional<std::pair<double, double>> stripSpan(const Polygon& thePolygon,
                                                   double theBaseline,
                                                   double theHalf)
{
  const double lo = theBaseline - theHalf;
  const double hi = theBaseline + theHalf;

  bool found = false;
  double x0 = 0;
  double x1 = 0;
  const auto add = [&](double x)
  {
    if (!found)
    {
      x0 = x1 = x;
      found = true;
    }
    else
    {
      x0 = std::min(x0, x);
      x1 = std::max(x1, x);
    }
  };

  const auto n = thePolygon.size();
  for (std::size_t i = 0; i < n; ++i)
  {
    const auto& a = thePolygon[i];
    const auto& b = thePolygon[(i + 1) % n];

    // The edge clipped to the strip
    const double ymin = std::min(a.second, b.second);
    const double ymax = std::max(a.second, b.second);
    if (ymax < lo || ymin > hi)
      continue;

    if (a.second == b.second)
    {
      // A horizontal edge in the strip
      add(a.first);
      add(b.first);
      continue;
    }

    const auto x_at = [&](double y)
    { return a.first + (b.first - a.first) * (y - a.second) / (b.second - a.second); };
    const double ya = std::max(ymin, lo);
    const double yb = std::min(ymax, hi);
    add(x_at(ya));
    add(x_at(yb));
  }

  if (!found)
    return std::nullopt;
  return std::make_pair(x0, x1);
}

LineSpan shapeLineSpans(const Polygon& thePolygon, double theFirstBaseline, double theLineHeight)
{
  if (thePolygon.size() < 3)
    throw Fmi::Exception(BCP, "A text shape needs at least 3 points");

  // The extent of the polygon, for a text that never meets it
  double min_x = thePolygon.front().first;
  double max_x = min_x;
  for (const auto& p : thePolygon)
  {
    min_x = std::min(min_x, p.first);
    max_x = std::max(max_x, p.first);
  }

  // The spans are found line by line from the first and kept
  struct State
  {
    Polygon polygon;
    std::vector<std::pair<double, double>> spans;
    std::optional<std::pair<double, double>> wide;  // the last span with a width
  };
  auto state = std::make_shared<State>();
  state->polygon = thePolygon;

  return [state, theFirstBaseline, theLineHeight, min_x, max_x](std::size_t theLine)
  {
    while (state->spans.size() <= theLine)
    {
      const double baseline =
          theFirstBaseline + static_cast<double>(state->spans.size()) * theLineHeight;
      const auto span = stripSpan(state->polygon, baseline);
      if (span)
      {
        state->spans.push_back(*span);
        if (span->second > span->first)
          state->wide = *span;
      }
      else if (state->wide)
        state->spans.push_back(*state->wide);
      else if (!state->spans.empty())
        state->spans.push_back(state->spans.back());
      else
        state->spans.emplace_back(min_x, max_x);
    }
    return state->spans[theLine];
  };
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
