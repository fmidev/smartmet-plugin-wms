#include "WKTLayer.h"
#include "Geometry.h"
#include "JsonTools.h"
#include "Layer.h"
#include "Projection.h"
#include "State.h"
#include <boost/timer/timer.hpp>
#include <ctpp2/CDT.hpp>
#include <gis/Box.h>
#include <gis/CoordinateTransformation.h>
#include <gis/GeometryProjector.h>
#include <gis/OGR.h>
#include <gis/SpatialReference.h>
#include <gis/Types.h>
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <iostream>
#include <memory>
#include <ogr_geometry.h>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
// ----------------------------------------------------------------------
/*!
 * \brief Initialize from JSON
 */
// ----------------------------------------------------------------------

void WKTLayer::init(Json::Value& theJson,
                    const State& theState,
                    const Config& theConfig,
                    const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "WKT-layer JSON is not a JSON object");

    Layer::init(theJson, theState, theConfig, theProperties);

    precision = theState.getPrecision("wkt");

    // Extract member values

    JsonTools::remove_string(wkt, theJson, "wkt");
    JsonTools::remove_length_km(resolution, theJson, "resolution");
    JsonTools::remove_double(relativeresolution, theJson, "relativeresolution");
    JsonTools::remove_precision(precision, theJson, "precision");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Generate the layer details into the template hash
 */
// ----------------------------------------------------------------------

void WKTLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (wkt.empty())
      throw Fmi::Exception(BCP, "WKTLayer WKT must be defined and be non-empty");

    if (!validLayer(theState))
      return;

    if (resolution && relativeresolution)
      throw Fmi::Exception(BCP, "Cannot set both resolution and relativeresolution for WKT");

    std::unique_ptr<boost::timer::auto_cpu_timer> timer;
    if (theState.useTimer())
    {
      std::string report = "WKTLayer::generate finished in %t sec CPU, %w sec real\n";
      timer = std::make_unique<boost::timer::auto_cpu_timer>(2, report);
    }

    // Get projection details

    auto q = getModel(theState);

    projection.update(q);
    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();

    // And the box needed for clipping
    const auto clipbox = getClipBox(box);

    // Create the shape
    Fmi::SpatialReference wgs84("WGS84");

    OGRGeometry* ogeom = nullptr;
    OGRErr err = OGRGeometryFactory::createFromWkt(wkt.c_str(), wgs84.get(), &ogeom);

    if (err != OGRERR_NONE)
      throw Fmi::Exception(BCP, "Failed to convert WKT to OGRGeometry");

    if (wgs84.isAxisSwapped())
      ogeom->swapXY();

    OGRGeometryPtr geom(ogeom);
    Fmi::OGR::normalizeWindingOrder(geom.get());  // to make sure clipping works

    // Resample to get more accuracy if so requested

#if 0    
    if (resolution || relativeresolution)
    {
      if (!projection.resolution)
        throw Fmi::Exception(BCP,
                             "Cannot segmentize WKT layer if projection resolution is not known");

      double res = 0;
      if (resolution)
        res = *resolution;
      else
        res = (*projection.resolution) * (*relativeresolution);

      // Convert resolution in km to resolution in degrees (approximation only)

      double pi = boost::math::constants::pi<double>();
      double circumference = 2 * pi * 6371.220;  // km
      double delta = 360 * res / circumference;  // part of the earth circumference in

      geom->segmentize(delta);
    }
#endif

    // Establish coordinate transformation from WGS84 to image

    Fmi::CoordinateTransformation transformation(wgs84, *crs);

    Fmi::GeometryProjector projector(wgs84.get(), crs.get());
    projector.setProjectedBounds(clipbox.xmin(), clipbox.ymin(), clipbox.xmax(), clipbox.ymax());

    geom.reset(transformation.transformGeometry(*geom, projector));
    // if (geom) std::cout << "WKT: " << Fmi::OGR::exportToWkt(*geom) << "\n";

    if (!geom || geom->IsEmpty())
    {
      std::cerr << "Empty WKT result!\n";
      return;
    }

    // Clip the geometry to the bounding box

    geom.reset(Fmi::OGR::polyclip(*geom, clipbox));
    if (!geom || geom->IsEmpty())
      return;

    // Update the globals

    if (css)
    {
      std::string name = theState.getCustomer() + "/" + *css;
      theGlobals["css"][name] = theState.getStyle(*css);
    }

    std::string iri = qid;
    if (iri.empty())
      iri = theState.generateUniqueId();
    else if (!theState.addId(iri))
      throw Fmi::Exception(BCP, "Non-unique ID assigned to WKT layer").addParameter("ID", iri);

    CTPP::CDT wkt_cdt(CTPP::CDT::HASH_VAL);
    wkt_cdt["iri"] = iri;
    wkt_cdt["data"] = Geometry::toString(*geom, theState.getType(), box, crs, precision);
    wkt_cdt["type"] = Geometry::name(*geom, theState.getType());
    wkt_cdt["layertype"] = "wkt";

    theGlobals["paths"][iri] = wkt_cdt;

    addClipRect(theLayersCdt, theGlobals, box, theState);

    // The output consists of a rect tag only. We could output a group
    // only without any tags, but the output is nicer looking this way

    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "";
    group_cdt["end"] = "";
    group_cdt["attributes"] = CTPP::CDT(CTPP::CDT::HASH_VAL);

    // Add the SVG use element for the path data

    CTPP::CDT tag_cdt(CTPP::CDT::HASH_VAL);
    tag_cdt["start"] = "<use";
    tag_cdt["end"] = "/>";
    theState.addAttributes(theGlobals, tag_cdt, attributes);
    tag_cdt["attributes"]["xlink:href"] = "#" + iri;

    group_cdt["tags"].PushBack(tag_cdt);
    theLayersCdt.PushBack(group_cdt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!").addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo
 */
// ----------------------------------------------------------------------

void WKTLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t WKTLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
    Fmi::hash_combine(hash, Fmi::hash_value(wkt));
    Fmi::hash_combine(hash, Fmi::hash_value(resolution));
    Fmi::hash_combine(hash, Fmi::hash_value(relativeresolution));
    Fmi::hash_combine(hash, Fmi::hash_value(precision));
    return hash;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
