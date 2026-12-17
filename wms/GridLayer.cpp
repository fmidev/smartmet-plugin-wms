#include "GridLayer.h"
#include "Geometry.h"
#include "Layer.h"
#include "Projection.h"
#include "State.h"
#include <ctpp2/CDT.hpp>
#include <engines/querydata/Engine.h>
#include <gis/BoolMatrix.h>
#include <gis/Box.h>
#include <gis/CoordinateMatrix.h>
#include <gis/CoordinateMatrixAnalysis.h>
#include <gis/OGR.h>
#include <gis/Types.h>
#include <json/value.h>
#include <macgyver/Cancellation.h>
#include <macgyver/Exception.h>
#include <ogr_geometry.h>
#include <optional>
#include <string>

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

void GridLayer::init(Json::Value& theJson,
                     const State& theState,
                     const Config& theConfig,
                     const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Grid-layer JSON is not a JSON object");

    Layer::init(theJson, theState, theConfig, theProperties);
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

void GridLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (!validLayer(theState))
      return;

    // Get projection details

    auto q = getModel(theState);
    if (!q)
      throw Fmi::Exception(BCP, "Grid layer needs gridded querydata");

    projection.update(q);
    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();

    // And the box needed for clipping
    const auto clipbox = getClipBox(box);

    // Get the grid

    const auto& qEngine = theState.getQEngine();
    auto coords = qEngine.getWorldCoordinates(q, crs);

    // Analyze the grid, do not render invalid cells. As in contouring, the cells must also
    // have the orientation of the grid, the others are folded over their neighbours.

    const auto analysis = Fmi::analysis(*coords);
    auto valid = analysis.valid;
    valid &= (analysis.clockwise ^ analysis.needs_flipping);

    // Create the shape, owned by geom so that it is not leaked if the request is cancelled

    auto* g = new OGRGeometryCollection;
    OGRGeometryPtr geom(g);

    for (std::size_t j = 0; j < valid.height(); j++)
    {
      Fmi::check_cancelled();
      for (std::size_t i = 0; i < valid.width(); i++)
      {
        if (valid(i, j))
        {
          auto* poly = new OGRPolygon;
          auto* ring = new OGRLinearRing;
          ring->addPoint(coords->x(i, j), coords->y(i, j));
          ring->addPoint(coords->x(i + 1, j), coords->y(i + 1, j));
          ring->addPoint(coords->x(i + 1, j + 1), coords->y(i + 1, j + 1));
          ring->addPoint(coords->x(i, j + 1), coords->y(i, j + 1));
          ring->addPoint(coords->x(i, j), coords->y(i, j));
          poly->addRingDirectly(ring);
          g->addGeometryDirectly(poly);
        }
      }
    }

    // geom->assignSpatialReference(crs.get()->Clone()); // not needed in following code

    // Clip the geometry to the bounding box

    OGRGeometryPtr geom2(Fmi::OGR::polyclip(*geom, clipbox));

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
      throw Fmi::Exception(BCP, "Non-unique ID assigned to Grid layer").addParameter("ID", iri);

    const double precision = 0.1;  // about 1 pixel accuracy should be sufficient
    CTPP::CDT grid_cdt(CTPP::CDT::HASH_VAL);
    grid_cdt["iri"] = iri;
    grid_cdt["data"] = Geometry::toString(*geom2, theState.getType(), box, crs, precision);
    grid_cdt["type"] = Geometry::name(*geom2, theState.getType());
    grid_cdt["layertype"] = "grid";

    theGlobals["paths"][iri] = grid_cdt;

    addClipRect(theLayersCdt, theGlobals, box, theState);

    // The output consists of a path tag only. We could output a group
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
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}  // namespace Dali

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo
 */
// ----------------------------------------------------------------------

void GridLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
  // no info available
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t GridLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);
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
