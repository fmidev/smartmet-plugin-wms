#include "GridNative.h"
#include "GridQueryTools.h"
#include "Projection.h"
#include <engines/grid/Engine.h>
#include <gis/CoordinateTransformation.h>
#include <gis/SpatialReference.h>
#include <grid-content/queryServer/definition/ParameterValues.h>
#include <grid-content/queryServer/definition/Query.h>
#include <grid-content/queryServer/definition/QueryConfigurator.h>
#include <grid-content/queryServer/definition/QueryParameter.h>
#include <grid-files/common/AttributeList.h>
#include <grid-files/grid/Typedefs.h>
#include <grid-files/identification/GridDef.h>
#include <macgyver/Cache.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeParser.h>
#include <cmath>
#include <limits>
#include <string_view>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace GridNative
{
namespace
{
// Projected coordinates by geometry, wrap, flip and spatial reference
Fmi::Cache::Cache<std::size_t, std::shared_ptr<Fmi::CoordinateMatrix>> coordinate_cache(100);

}  // namespace

std::size_t Spec::hash() const
{
  auto seed = Fmi::hash_value(producer);
  Fmi::hash_combine(seed, Fmi::hash_value(parameter));
  Fmi::hash_combine(seed, Fmi::hash_value(multiplier));
  Fmi::hash_combine(seed, Fmi::hash_value(offset));
  Fmi::hash_combine(seed, paraminfo.hash_value());
  return seed;
}

std::size_t modelHash(unsigned int theProducerId, unsigned int theGenerationId)
{
  auto seed = Fmi::hash_value(std::string("grid"));
  Fmi::hash_combine(seed, Fmi::hash_value(theProducerId));
  Fmi::hash_combine(seed, Fmi::hash_value(theGenerationId));
  return seed;
}

// ----------------------------------------------------------------------
/*!
 * \brief Fetch the native values with a vector query in the data geometry
 */
// ----------------------------------------------------------------------

std::optional<Values> fetch(const Engine::Grid::Engine& theGridEngine,
                            const Spec& theSpec,
                            const Fmi::DateTime& theTime)
{
  try
  {
    auto query = std::make_shared<QueryServer::Query>();
    QueryServer::QueryConfigurator configurator;
    T::AttributeList attributes;
    Projection projection;  // add_grid_parameter may set its projection parameter

    add_grid_parameter(theGridEngine,
                       theSpec.producer,
                       theSpec.parameter,
                       theSpec.multiplier,
                       theSpec.offset,
                       projection,
                       attributes,
                       *query);
    add_time_attributes(attributes, theTime, std::nullopt);
    configurator.configure(*query, attributes);

    for (auto& p : query->mQueryParameterList)
    {
      p.mLocationType = QueryServer::QueryParameter::LocationType::Geometry;
      p.mType = QueryServer::QueryParameter::Type::Vector;
      set_query_parameter_selections(p, theSpec.paraminfo);
    }
    query->mSearchType = QueryServer::Query::SearchType::TimeSteps;
    query->mAttributeList.addAttribute("grid.crs", "data");

    auto result = theGridEngine.executeQuery(query);
    if (!result)
      return {};

    const T::Coordinate_vec* unused = nullptr;
    auto pval = first_value_vector(*result, unused);
    if (!pval || pval->mGeometryId <= 0)
      return {};

    // The values must be on the native grid of the geometry

    uint nx = 0;
    uint ny = 0;
    if (!Identification::gridDef.getGridDimensionsByGeometryId(pval->mGeometryId, nx, ny) ||
        nx < 2 || ny < 2 || pval->mValueVector.size() != std::size_t(nx) * ny)
      return {};

    auto latlons = Identification::gridDef.getGridLatLonCoordinatesByGeometryId(pval->mGeometryId);
    if (!latlons || latlons->size() != pval->mValueVector.size())
      return {};

    const auto& ll = *latlons;
    const auto& v = pval->mValueVector;

    Values ret;
    ret.geometry = pval->mGeometryId;
    ret.model = modelHash(pval->mProducerId, pval->mGenerationId);
    if (pval->mAnalysisTime.length() >= 15)
      ret.origintime = Fmi::TimeParser::parse_iso(pval->mAnalysisTime);

    // Order the rows from south to north as in querydata
    const std::size_t mid = nx / 2;
    ret.flipped = (ll[mid].y() > ll[(ny - 1) * nx + mid].y());

    // A global grid needs a column repeating the first one to close the seam
    const double dx = ll[1].x() - ll[0].x();
    const double span = ll[nx - 1].x() - ll[0].x() + dx;
    ret.global = (dx > 0 && std::abs(span - 360) < 0.5 * dx);

    const std::size_t width = nx + (ret.global ? 1 : 0);
    ret.matrix = std::make_shared<NFmiDataMatrix<float>>(width, ny);
    auto& m = *ret.matrix;
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    for (std::size_t j = 0; j < ny; j++)
    {
      const std::size_t row = (ret.flipped ? ny - 1 - j : j) * nx;
      for (std::size_t i = 0; i < width; i++)
      {
        const float value = v[row + (i < nx ? i : 0)];
        m[i][j] = (value == ParamValueMissing || std::isnan(value) ? nan : value);
      }
    }

    ret.hash = std::hash<std::string_view>()(
        std::string_view(reinterpret_cast<const char*>(v.data()), v.size() * sizeof(v[0])));
    Fmi::hash_combine(ret.hash, Fmi::hash_value(ret.geometry));
    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to fetch native grid values")
        .addParameter("Producer", theSpec.producer)
        .addParameter("Parameter", theSpec.parameter);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The coordinates of the values projected to the spatial reference
 *
 * The geographic coordinates of the grid are taken to be WGS84, as the grid
 * engine does.
 */
// ----------------------------------------------------------------------

std::shared_ptr<Fmi::CoordinateMatrix> coordinates(const Values& theValues,
                                                   const Fmi::SpatialReference& theCRS)
{
  try
  {
    auto key = Fmi::hash_value(theValues.geometry);
    Fmi::hash_combine(key, Fmi::hash_value(theValues.global));
    Fmi::hash_combine(key, Fmi::hash_value(theValues.flipped));
    Fmi::hash_combine(key, theCRS.hashValue());

    auto cached = coordinate_cache.find(key);
    if (cached)
      return *cached;

    auto latlons = Identification::gridDef.getGridLatLonCoordinatesByGeometryId(theValues.geometry);
    const auto width = theValues.matrix->NX();
    const auto ny = theValues.matrix->NY();
    const auto nx = width - (theValues.global ? 1 : 0);
    if (!latlons || latlons->size() != nx * ny)
      throw Fmi::Exception(BCP, "Grid geometry coordinates do not match the values");

    const auto& ll = *latlons;
    auto coords = std::make_shared<Fmi::CoordinateMatrix>(width, ny);
    for (std::size_t j = 0; j < ny; j++)
    {
      const std::size_t row = (theValues.flipped ? ny - 1 - j : j) * nx;
      for (std::size_t i = 0; i < width; i++)
      {
        if (i < nx)
          coords->set(i, j, ll[row + i].x(), ll[row + i].y());
        else
          coords->set(i, j, ll[row].x() + 360, ll[row].y());
      }
    }

    Fmi::CoordinateTransformation transformation("WGS84", theCRS);
    coords->transform(transformation);

    coordinate_cache.insert(key, coords);
    return coords;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to project native grid coordinates")
        .addParameter("Geometry", Fmi::to_string(theValues.geometry));
  }
}

}  // namespace GridNative
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
