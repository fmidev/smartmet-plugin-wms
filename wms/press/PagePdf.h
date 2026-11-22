// ======================================================================
/*!
 * \brief PDF output of a press page at its exact size
 *
 * Giza::Svg::topdf rounds the page size to whole points. A press page must be exact (the PDF
 * MediaBox is the trim size plus the bleed), so the page products are rendered here.
 */
// ======================================================================

#pragma once

#include "press/Page.h"
#include <string>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
std::string pageSvgToPdf(const std::string& theSvg, const PageGeometry& thePage);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
