// ======================================================================
/*!
 * \brief Minimum stroke width of screen previews (press.preview.min_stroke_width)
 *
 * Converted EPS artwork has hairlines (a 0.5 stroke in a symbol drawn at scale 0.73 is 0.37 px).
 * Ghostscript draws every stroke at least one device pixel wide, browsers and librsvg fade such a
 * stroke to nearly nothing. raiseStrokeWidths rewrites the stroke widths of an SVG document so
 * that every effective stroke width (the declared width times the scale of the accumulated
 * transforms where it is drawn) is at least the given minimum in root user units (the pixels of
 * the product). Only the svg and png outputs of a product with the setting go through it; print
 * outputs (pdf, ps) are never changed.
 *
 * The rewrite:
 *  - parses the elements of the document (comments, CDATA and processing instructions are kept
 *    as they are) and walks the rendered tree from the root: the children of defs, symbol,
 *    clipPath, mask, marker, pattern, gradients and filters are visited only through a <use>,
 *    with the scale of the use site (its transform and the symbol viewBox scale) and the
 *    inheritance of the use (the shadow tree inherits from the use)
 *  - the scale of a transform is its smaller singular value (the thinnest direction), the
 *    product of the transform attributes of the element and its ancestors (also the element's
 *    own transform: a stroke is drawn in the coordinates of its element) and the root viewBox
 *  - the stroke-width in effect at a drawn element (path, rect, circle, ellipse, line, polyline,
 *    polygon, text, tspan, textPath) is the first of: the stroke-width of its style attribute, of
 *    the last matching rule of the <style> sheets (simple selectors only: tag, .class, #id,
 *    tag.class; the last compound of a complex selector), its stroke-width attribute, else the
 *    one inherited from the parent; the root default is 1 (only when a stroke is set)
 *  - every declaration gets the smallest scale of the drawn elements it applies to; when its
 *    width (a number, optionally with px) times that scale is below the minimum the declaration
 *    is rewritten to minimum / scale. A shape with a stroke but no declared width gets a
 *    stroke-width attribute. Zero widths, other units and values like inherit stay as they are;
 *    "none" strokes are not affected (a raised width of an element without a stroke draws
 *    nothing). vector-effect: non-scaling-stroke uses the root scale.
 *  - a declaration used at several scales (one symbol at two sizes) is raised for the smallest
 *    one, so the larger copies may get a wider stroke than the minimum.
 */
// ======================================================================

#pragma once

#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// The SVG with the stroke widths raised to at least theMinWidth (> 0); unchanged when nothing
// is below it
std::string raiseStrokeWidths(const std::string& theSvg, double theMinWidth);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
