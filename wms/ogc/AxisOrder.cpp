#include "AxisOrder.h"
#include <boost/algorithm/string/predicate.hpp>
#include <boost/algorithm/string/replace.hpp>
#include <macgyver/Exception.h>
#include <ogr_spatialref.h>

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
bool is_north_first(const std::string& theCRS)
{
  try
  {
    if (!boost::algorithm::starts_with(theCRS, "EPSG:"))
      return false;

    // SetFromUserInput wants 'EPSGA' - code in order to understand axis ordering
    std::string definition = theCRS;
    boost::algorithm::replace_first(definition, "EPSG:", "EPSGA:");

    OGRSpatialReference crs;
    if (crs.SetFromUserInput(definition.c_str()) != OGRERR_NONE)
      return false;

    return (crs.EPSGTreatsAsLatLong() != 0 || crs.EPSGTreatsAsNorthingEasting() != 0);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to resolve the axis order of a CRS")
        .addParameter("CRS", theCRS);
  }
}

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
