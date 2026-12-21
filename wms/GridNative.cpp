#include "GridNative.h"
#include "FastHash.h"
#include "GridQueryTools.h"
#include "Projection.h"
#include <engines/grid/Engine.h>
#include <gis/CoordinateTransformation.h>
#include <gis/SpatialReference.h>
#include <grid-content/dataServer/implementation/ServiceImplementation.h>
#include <grid-content/queryServer/definition/ParameterValues.h>
#include <grid-content/queryServer/definition/Query.h>
#include <grid-content/queryServer/definition/QueryConfigurator.h>
#include <grid-content/queryServer/definition/QueryParameter.h>
#include <grid-content/queryServer/implementation/ServiceImplementation.h>
#include <grid-files/common/AttributeList.h>
#include <grid-files/grid/Typedefs.h>
#include <grid-files/identification/GridDef.h>
#include <macgyver/Cache.h>
#include <macgyver/Cancellation.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <macgyver/TimeParser.h>
#include <array>
#include <cmath>
#include <limits>
#include <mutex>
#include <string>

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
// Projected coordinates by geometry, wrap, flip and spatial reference. A global grid of
// 2881x1441 points takes 66 MB, hence only a few are kept.
Fmi::Cache::Cache<std::size_t, std::shared_ptr<Fmi::CoordinateMatrix>> coordinate_cache(32);

// The longitudes of the columns of a regular latitude-longitude grid made continuous and
// centred on the range -180...180, or nothing if the longitudes depend on the row. Grid
// definitions may for example start a global grid at 180 and continue from -179.875.
std::optional<std::vector<double>> column_longitudes(const T::Coordinate_vec& theLatLons,
                                                     std::size_t theNX,
                                                     std::size_t theNY)
{
  auto modulo_difference = [](double theA, double theB)
  {
    double d = std::fmod(theA - theB, 360.0);
    if (d > 180)
      d -= 360;
    else if (d <= -180)
      d += 360;
    return d;
  };

  const std::size_t last_row = (theNY - 1) * theNX;
  for (std::size_t i : {std::size_t(0), theNX / 2, theNX - 1})
    if (std::abs(modulo_difference(theLatLons[i].x(), theLatLons[last_row + i].x())) > 1e-6)
      return {};

  std::vector<double> lons(theNX);
  lons[0] = theLatLons[0].x();
  for (std::size_t i = 1; i < theNX; i++)
    lons[i] = lons[i - 1] + modulo_difference(theLatLons[i].x(), theLatLons[i - 1].x());

  const double shift = 360 * std::round(0.5 * (lons[0] + lons[theNX - 1]) / 360);
  if (shift != 0)
    for (auto& lon : lons)
      lon -= shift;
  return lons;
}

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

namespace
{
// ----------------------------------------------------------------------
/*!
 * \brief A vector query for the native values in the data geometry
 *
 * With theMetadataOnly the query server selects the data as usual but does
 * not read the values.
 */
// ----------------------------------------------------------------------

std::shared_ptr<QueryServer::Query> make_query(const Engine::Grid::Engine& theGridEngine,
                                               const Spec& theSpec,
                                               const Fmi::DateTime& theTime,
                                               bool theMetadataOnly)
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
    if (theMetadataOnly)
      p.mFlags |= QueryServer::QueryParameter::Flags::NoReturnValues;
  }
  query->mSearchType = QueryServer::Query::SearchType::TimeSteps;
  query->mAttributeList.addAttribute("grid.crs", "data");
  return query;
}

// ----------------------------------------------------------------------
/*!
 * \brief The native values of a query result, or nothing
 */
// ----------------------------------------------------------------------

std::optional<Values> values_from(const QueryServer::Query& theResult)
{
  const T::Coordinate_vec* unused = nullptr;
  auto pval = first_value_vector(theResult, unused);
  if (!pval || pval->mGeometryId <= 0)
    return {};

  // The values must be on the native grid of the geometry

  uint nx = 0;
  uint ny = 0;
  if (!Identification::gridDef.getGridDimensionsByGeometryId(pval->mGeometryId, nx, ny) || nx < 2 ||
      ny < 2 || pval->mValueVector.size() != std::size_t(nx) * ny)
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

  // A global grid needs a column repeating the first one to close the seam, unless
  // its last column already repeats the first meridian
  const auto lons = column_longitudes(ll, nx, ny);
  if (lons)
  {
    const double step = std::abs(((*lons)[nx - 1] - (*lons)[0]) / (nx - 1));
    const double width = std::abs((*lons)[nx - 1] - (*lons)[0]);
    ret.global = (step > 0 && std::abs(width + step - 360) < 0.5 * step);
  }

  ret.nx = nx;
  ret.ny = ny;
  ret.data = std::shared_ptr<const std::vector<float>>(pval, &pval->mValueVector);

  ret.hash = FastHash::xxh64(v.data(), v.size() * sizeof(v[0]));
  Fmi::hash_combine(ret.hash, Fmi::hash_value(ret.geometry));
  return ret;
}

// ----------------------------------------------------------------------
/*!
 * \brief What exactly decides the values of a query
 *
 * The values come from a single message read as such: no interpolation in
 * time or level, no function of several parameters. The data server has
 * cached the decoded values of the message under a key and an insert stamp
 * which is never reused, and the conversion files have not been reloaded
 * since. Equal identities therefore mean equal values.
 */
// ----------------------------------------------------------------------

struct Identity
{
  std::size_t spec = 0;
  std::string producer;
  std::string parameter;
  std::optional<double> multiplier;
  std::optional<double> offset;
  Fmi::DateTime time;
  UInt64 conversion = 0;  // the query server conversion generation

  unsigned int producerId = 0;
  unsigned int generationId = 0;
  int geometryId = 0;
  unsigned int fileId = 0;
  unsigned int messageIndex = 0;
  unsigned int cacheKey = 0;
  UInt64 cacheStamp = 0;
  std::string analysisTime;
  int forecastType = 0;
  int forecastNumber = 0;
  unsigned int parameterKeyType = 0;
  std::string parameterKey;
  int levelId = 0;
  int level = 0;

  bool operator==(const Identity& theOther) const
  {
    return (
        spec == theOther.spec && producer == theOther.producer && parameter == theOther.parameter &&
        multiplier == theOther.multiplier && offset == theOther.offset && time == theOther.time &&
        conversion == theOther.conversion && producerId == theOther.producerId &&
        generationId == theOther.generationId && geometryId == theOther.geometryId &&
        fileId == theOther.fileId && messageIndex == theOther.messageIndex &&
        cacheKey == theOther.cacheKey && cacheStamp == theOther.cacheStamp &&
        analysisTime == theOther.analysisTime && forecastType == theOther.forecastType &&
        forecastNumber == theOther.forecastNumber &&
        parameterKeyType == theOther.parameterKeyType && parameterKey == theOther.parameterKey &&
        levelId == theOther.levelId && level == theOther.level);
  }

  std::size_t hash() const
  {
    auto seed = spec;
    Fmi::hash_combine(seed, Fmi::hash_value(time));
    Fmi::hash_combine(seed, Fmi::hash_value(fileId));
    Fmi::hash_combine(seed, Fmi::hash_value(messageIndex));
    Fmi::hash_combine(seed, Fmi::hash_value(cacheKey));
    Fmi::hash_combine(seed, Fmi::hash_value(cacheStamp));
    return seed;
  }
};

// The identity of the values of a query result, or nothing if the values do not come
// from a single cached message as such
std::optional<Identity> identity(const QueryServer::Query& theResult,
                                 DataServer::ServiceImplementation& theDataServer,
                                 const Spec& theSpec,
                                 const Fmi::DateTime& theTime,
                                 UInt64 theConversion)
{
  if (theResult.mQueryParameterList.size() != 1)
    return {};
  const auto& qp = theResult.mQueryParameterList.front();
  if (!qp.mFunction.empty() || !qp.mFunctionParams.empty() || qp.mValueList.size() != 1 ||
      !qp.mValueList.front())
    return {};

  const auto& v = *qp.mValueList.front();
  if (v.mFlags != QueryServer::ParameterValues::Flags::DataAvailable || v.mGeometryId <= 0 ||
      v.mFileId[0] == 0 || v.mFileId[1] != 0 || v.mFileId[2] != 0 || v.mFileId[3] != 0)
    return {};

  Identity id;
  if (!theDataServer.getValueCacheKey(v.mFileId[0], v.mMessageIndex[0], id.cacheKey, id.cacheStamp))
    return {};

  id.spec = theSpec.hash();
  id.producer = theSpec.producer;
  id.parameter = theSpec.parameter;
  id.multiplier = theSpec.multiplier;
  id.offset = theSpec.offset;
  id.time = theTime;
  id.conversion = theConversion;
  id.producerId = v.mProducerId;
  id.generationId = v.mGenerationId;
  id.geometryId = v.mGeometryId;
  id.fileId = v.mFileId[0];
  id.messageIndex = v.mMessageIndex[0];
  id.analysisTime = v.mAnalysisTime;
  id.forecastType = v.mForecastType;
  id.forecastNumber = v.mForecastNumber;
  id.parameterKeyType = v.mParameterKeyType;
  id.parameterKey = v.mParameterKey;
  id.levelId = v.mParameterLevelId;
  id.level = v.mParameterLevel;
  return id;
}

// The values of known identities without the values themselves
struct Known
{
  Identity identity;
  Values values;
};

Fmi::Cache::Cache<std::size_t, Known> known_cache(10000);

}  // namespace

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
    auto result = theGridEngine.executeQuery(make_query(theGridEngine, theSpec, theTime, false));
    if (!result)
      return {};
    return values_from(*result);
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
 * \brief Fetch the native values, or only their hash if the values are known
 *
 * The values are known if an earlier fetch had the same identity: then only the
 * metadata is queried, and the values themselves are left out. Otherwise the
 * values are fetched, and remembered if both the metadata query before and the
 * full query after it give the same identity.
 */
// ----------------------------------------------------------------------

std::optional<Values> lookup(const Engine::Grid::Engine& theGridEngine,
                             const Spec& theSpec,
                             const Fmi::DateTime& theTime)
{
  try
  {
    auto* dataServer =
        dynamic_cast<DataServer::ServiceImplementation*>(theGridEngine.getDataServer_sptr().get());
    auto* queryServer = dynamic_cast<QueryServer::ServiceImplementation*>(
        theGridEngine.getQueryServer_sptr().get());

    // Only local servers can tell the identity of the values
    if (dataServer == nullptr || queryServer == nullptr)
      return fetch(theGridEngine, theSpec, theTime);

    // Any problem in identifying the values only means they are fetched
    const auto conversion = queryServer->getConversionGeneration();
    std::optional<Identity> id;
    try
    {
      auto meta = theGridEngine.executeQuery(make_query(theGridEngine, theSpec, theTime, true));
      if (meta)
        id = identity(*meta, *dataServer, theSpec, theTime, conversion);
    }
    catch (...)
    {
      Fmi::rethrow_if_cancelled();
      id.reset();
    }

    if (id && queryServer->getConversionGeneration() == conversion)
    {
      auto known = known_cache.find(id->hash());
      if (known && known->identity == *id)
        return known->values;
    }

    auto result = theGridEngine.executeQuery(make_query(theGridEngine, theSpec, theTime, false));
    if (!result)
      return {};
    auto values = values_from(*result);

    // Remember the values only if the selection, the cached values and the conversions
    // remained the same over the full query
    if (values && id)
    {
      std::optional<Identity> after;
      try
      {
        after = identity(
            *result, *dataServer, theSpec, theTime, queryServer->getConversionGeneration());
      }
      catch (...)
      {
        Fmi::rethrow_if_cancelled();
      }
      if (after && *after == *id)
      {
        Known known{*id, *values};
        known.values.data.reset();
        known_cache.upsert(id->hash(), std::move(known));
      }
    }
    return values;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to look up native grid values")
        .addParameter("Producer", theSpec.producer)
        .addParameter("Parameter", theSpec.parameter);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief The values as a matrix for the contour engine
 *
 * NFmiDataMatrix stores columns, the query server rows. The copy goes through
 * blocks of rows so that both stay in the cache.
 */
// ----------------------------------------------------------------------

std::shared_ptr<NFmiDataMatrix<float>> matrix(const Values& theValues)
{
  try
  {
    if (!theValues.data)
      throw Fmi::Exception(BCP, "The native grid values have not been fetched");
    const auto nx = theValues.nx;
    const auto ny = theValues.ny;
    const auto& v = *theValues.data;
    const std::size_t width = nx + (theValues.global ? 1 : 0);
    auto ret = std::make_shared<NFmiDataMatrix<float>>(width, ny);
    auto& m = *ret;

    const auto nan = std::numeric_limits<float>::quiet_NaN();
    const std::size_t block = 64;
    for (std::size_t j0 = 0; j0 < ny; j0 += block)
    {
      const std::size_t j1 = std::min(ny, j0 + block);
      for (std::size_t i = 0; i < width; i++)
      {
        const std::size_t col = (i < nx ? i : 0);
        auto& column = m[i];
        for (std::size_t j = j0; j < j1; j++)
        {
          const float value = v[(theValues.flipped ? ny - 1 - j : j) * nx + col];
          column[j] = (value == ParamValueMissing || std::isnan(value) ? nan : value);
        }
      }
    }
    return ret;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to build the native grid matrix");
  }
}

namespace
{
// ----------------------------------------------------------------------
/*!
 * \brief Continue the seam column of a global grid east of the last column
 *
 * The column closing a global grid lies at the longitude of the first column plus
 * 360 degrees. Cylindrical projections such as EPSG:3857 wrap that back to the west
 * edge of the world, which would make the cells of the last column span the whole
 * map. If the projected x grows along the row, the seam column is continued one
 * step east of the last column instead. Elsewhere, for example in polar projections,
 * the seam column correctly coincides with the first one and is kept.
 */
// ----------------------------------------------------------------------

void close_seam(std::vector<double>& theX, std::size_t theWidth, std::size_t theHeight)
{
  if (theWidth < 3)
    return;
  for (std::size_t j = 0; j < theHeight; j++)
  {
    double* x = &theX[j * theWidth];
    const auto last = theWidth - 2;
    if (!std::isfinite(x[last + 1]) || x[last + 1] > x[last])
      continue;
    bool increasing = true;
    for (std::size_t i = 1; i <= last && increasing; i++)
      increasing = (std::isfinite(x[i]) && std::isfinite(x[i - 1]) && x[i] > x[i - 1]);
    if (increasing)
      x[last + 1] = x[last] + (x[last] - x[last - 1]);
  }
}
}  // namespace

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

    // Cold tiles of a new view ask for the same projection on many threads at once. Let
    // one of them project the coordinates while the others wait for the result.
    static std::array<std::mutex, 64> projection_locks;
    std::lock_guard<std::mutex> guard(projection_locks[key % projection_locks.size()]);
    cached = coordinate_cache.find(key);
    if (cached)
      return *cached;

    auto latlons = Identification::gridDef.getGridLatLonCoordinatesByGeometryId(theValues.geometry);
    const auto nx = theValues.nx;
    const auto ny = theValues.ny;
    const auto width = nx + (theValues.global ? 1 : 0);
    if (!latlons || latlons->size() != nx * ny)
      throw Fmi::Exception(BCP, "Grid geometry coordinates do not match the values");

    const auto& ll = *latlons;
    const auto lons = column_longitudes(ll, nx, ny);
    std::vector<double> x(width * ny);
    std::vector<double> y(width * ny);
    for (std::size_t j = 0; j < ny; j++)
    {
      const std::size_t row = (theValues.flipped ? ny - 1 - j : j) * nx;
      for (std::size_t i = 0; i < width; i++)
      {
        const std::size_t col = (i < nx ? i : 0);
        double lon = (lons ? (*lons)[col] : ll[row + col].x());
        if (i >= nx)
          lon += 360;
        x[j * width + i] = lon;
        y[j * width + i] = ll[row + col].y();
      }
    }

    Fmi::CoordinateTransformation transformation("WGS84", theCRS);
    transformation.transform(x, y);

    if (theValues.global)
      close_seam(x, width, ny);

    // The coordinates are identified by how they were made, which lets the contour engine
    // cache its work on them
    auto hash = Fmi::hash_value(std::string("GridNative::coordinates"));
    Fmi::hash_combine(hash, Fmi::hash_value(theValues.geometry));
    Fmi::hash_combine(hash, Fmi::hash_value(theValues.global));
    Fmi::hash_combine(hash, Fmi::hash_value(theValues.flipped));
    Fmi::hash_combine(hash, transformation.hashValue());

    auto coords =
        std::make_shared<Fmi::CoordinateMatrix>(width, ny, std::move(x), std::move(y), hash);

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
