// ======================================================================
/*!
 * \brief Rewrite an RGB PDF (as produced by cairo) into a CMYK PDF
 *
 * Content streams of pages, Form XObjects, tiling patterns and Type 3 glyphs have their
 * rg/RG/g/G and DeviceRGB sc/scn operators replaced with CMYK equivalents. DeviceRGB images
 * (8 bits per component), axial/radial/function shadings with Type 2 (or Type 3 stitching
 * Type 2) functions and transparency groups are converted to DeviceCMYK.
 *
 * Throws Fmi::Exception naming the object if a colour construct cannot be converted. The result
 * is guaranteed to contain no /DeviceRGB names and no rg/RG operators.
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
class ColourConverter;

std::string pdfToCmyk(const std::string& pdf, const ColourConverter& conv);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
