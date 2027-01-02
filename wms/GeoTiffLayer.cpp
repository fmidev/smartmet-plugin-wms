// ======================================================================

#include "GeoTiffLayer.h"

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{

// ----------------------------------------------------------------------
/*!
 * \brief No-op generate — geotiff products bypass the template pipeline
 */
// ----------------------------------------------------------------------
void GeoTiffLayer::generate(Fmi::CDT& /*theGlobals*/,
                             Fmi::CDT& /*theLayersCdt*/,
                             State& /*theState*/)
{
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
