// ======================================================================
/*!
 * \brief OGC API - Tiles request handler
 *
 * Implements the OGC API - Tiles 1.0 (OGC 20-057) REST interface:
 *
 *   GET /tiles                                                   → Landing page
 *   GET /tiles/conformance                                       → Conformance classes
 *   GET /tiles/api                                               → OpenAPI definition
 *   GET /tiles/api/docs                                          → API documentation
 *   GET /tiles/tileMatrixSets                                    → TileMatrixSet list
 *   GET /tiles/tileMatrixSets/{tmsId}                           → TileMatrixSet definition
 *   GET /tiles/collections                                       → Collection list
 *   GET /tiles/collections/{collId}                             → Collection metadata
 *   GET /tiles/collections/{collId}/tiles                       → Available tile sets
 *   GET /tiles/collections/{collId}/tiles/{tmsId}               → Tileset metadata
 *   GET /tiles/collections/{collId}/tiles/{tmsId}/{tm}/{row}/{col} → Tile image
 *   GET /tiles/collections/{collId}/tiles/{tmsId}/{tm}/{row}/{col}/{j}/{i}
 *                                                                 → Feature info
 *
 * The feature-info resource is a non-standard extension (OGC API - Tiles has
 * no GetFeatureInfo equivalent): it mirrors the WMTS RESTful FeatureInfo
 * resource shape and is delegated to the shared WMS pipeline. Info format
 * negotiated via 'f' (json default, html); dimension query parameters
 * (datetime, elevation, reference_time, style) apply like the tile route.
 *
 * OGC API - Styles (Mapbox style encoding), for styling the MVT output with the
 * real wms-conf colours:
 *
 *   GET /tiles/styles                                            → Style set list
 *   GET /tiles/collections/{collId}/styles                       → Styles for a collection
 *   GET /tiles/collections/{collId}/styles/{styleId}?f=mapbox    → Mapbox GL style document
 *
 * Tile format negotiated via 'f' query parameter or Accept header: PNG, WebP,
 * SVG, GeoTIFF, MVT and DataTile.
 */
// ======================================================================

#pragma once

#include "../MapboxStyle.h"
#include "../ogc/OpenApiLayers.h"
#include "Config.h"
#include <json/json.h>
#include <spine/OpenApi.h>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace SmartMet::Plugin::OGC
{
enum class QueryStatus;
}  // namespace SmartMet::Plugin::OGC
namespace SmartMet::Spine::HTTP
{
class Request;
class Response;
}  // namespace SmartMet::Spine::HTTP

namespace SmartMet
{
namespace Spine
{
class Reactor;
}
namespace Plugin
{
namespace Dali
{
class Product;
class State;
}  // namespace Dali
namespace WMS
{
class Handler;
}
namespace Tiles
{

using OGC::QueryStatus;

class Handler
{
 public:
  Handler(const Dali::Config& daliConfig);
  ~Handler() = default;
  Handler(const Handler&) = delete;
  Handler& operator=(const Handler&) = delete;
  Handler(Handler&&) = delete;
  Handler& operator=(Handler&&) = delete;

  void init(std::unique_ptr<Config> tilesConfig);
  void shutdown();

  // Feature info is delegated to the WMS handler (the request is translated
  // into WMS GetFeatureInfo vocabulary); the pointer is wired by the Plugin
  // after both handlers exist. Not owned.
  void setWMSHandler(WMS::Handler* wmsHandler) { itsWMSHandler = wmsHandler; }

  QueryStatus query(const Spine::Reactor& theReactor,
                    Dali::State& theState,
                    const Spine::HTTP::Request& theRequest,
                    Spine::HTTP::Response& theResponse);

 private:
  // Build "protocol://host[/apikey]/tiles" base URL for link generation
  std::string computeBaseUrl(const Spine::HTTP::Request& req) const;

  // Negotiate tile image format from 'f' param or Accept header; default image/png
  std::string negotiateFormat(const Spine::HTTP::Request& req) const;

  // Metadata endpoints — all return JSON
  QueryStatus handleLandingPage(const std::string& base, Spine::HTTP::Response& resp);
  QueryStatus handleConformance(const std::string& base, Spine::HTTP::Response& resp);
  QueryStatus handleApi(const Spine::HTTP::Request& theRequest, Spine::HTTP::Response& theResponse);
  QueryStatus handleTileMatrixSets(const std::string& base, Spine::HTTP::Response& resp);
  QueryStatus handleTileMatrixSet(const std::string& base,
                                  const std::string& tmsId,
                                  Spine::HTTP::Response& resp);
  QueryStatus handleCollections(const std::string& base,
                                Dali::State& theState,
                                const Spine::HTTP::Request& theRequest,
                                Spine::HTTP::Response& resp);
  QueryStatus handleCollection(const std::string& base,
                               const std::string& collId,
                               Dali::State& theState,
                               const Spine::HTTP::Request& theRequest,
                               Spine::HTTP::Response& resp);
  QueryStatus handleCollectionTilesets(const std::string& base,
                                       const std::string& collId,
                                       Spine::HTTP::Response& resp);
  QueryStatus handleTilesetMetadata(const std::string& base,
                                    const std::string& collId,
                                    const std::string& tmsId,
                                    Spine::HTTP::Response& resp);

  // OGC API - Styles endpoints (Mapbox style encoding)
  QueryStatus handleStyles(const std::string& base,
                           Dali::State& theState,
                           const Spine::HTTP::Request& theRequest,
                           Spine::HTTP::Response& resp);
  QueryStatus handleCollectionStyles(const std::string& base,
                                     const std::string& collId,
                                     const Spine::HTTP::Request& theRequest,
                                     Spine::HTTP::Response& resp);
  QueryStatus handleStyle(const std::string& base,
                          const std::string& collId,
                          const std::string& styleId,
                          Dali::State& theState,
                          const Spine::HTTP::Request& theRequest,
                          Spine::HTTP::Response& resp);

  // Resolve every styleable (isoband/isoline) MVT layer in a collection's
  // product: source-layer (qid), level table and CSS — the join material for a
  // Mapbox style. Returns the layers in product order (empty when none).
  // The product JSON of a collection as rendered, with the style applied
  Json::Value resolveProductJson(const std::string& collId,
                                 const std::string& styleId,
                                 Dali::State& theState,
                                 const Spine::HTTP::Request& theRequest);

#ifndef WITHOUT_OSM
  // MapLibre style of a collection rendered from an OSM dataset
  std::optional<std::string> osmStyle(const Json::Value& theProduct,
                                      const Dali::State& theState,
                                      const std::string& theTileUrlTemplate) const;
#endif

  std::vector<Dali::MapboxStyleLayer> resolveStyleLayers(const std::string& collId,
                                                         const std::string& styleId,
                                                         Dali::State& theState,
                                                         const Spine::HTTP::Request& theRequest);

  // Expiration and modification times of the metadata responses
  void setMetadataCacheTimes(const Dali::State& theState,
                             const std::optional<std::string>& theCollection,
                             const std::optional<std::string>& theNamespace = std::nullopt) const;

  // Tile rendering endpoint
  std::optional<QueryStatus> routeCollections(const Spine::Reactor& theReactor,
                                              const std::string& base,
                                              const std::vector<std::string>& parts,
                                              Dali::State& theState,
                                              const Spine::HTTP::Request& theRequest,
                                              Spine::HTTP::Response& theResponse);
  QueryStatus routeGetTile(Dali::State& theState,
                           const Spine::HTTP::Request& theRequest,
                           Spine::HTTP::Response& theResponse,
                           const std::vector<std::string>& parts);
  QueryStatus routeGetFeatureInfo(const Spine::Reactor& theReactor,
                                  Dali::State& theState,
                                  const Spine::HTTP::Request& theRequest,
                                  Spine::HTTP::Response& theResponse,
                                  const std::vector<std::string>& parts);
  QueryStatus handleGetTile(Dali::State& theState,
                            const Spine::HTTP::Request& theRequest,
                            Spine::HTTP::Response& theResponse,
                            const std::string& collId,
                            const std::string& tmsId,
                            const std::string& tmId,
                            unsigned row,
                            unsigned col,
                            const std::string& format);

  QueryStatus handleGetFeatureInfo(const Spine::Reactor& theReactor,
                                   Dali::State& theState,
                                   const Spine::HTTP::Request& theRequest,
                                   Spine::HTTP::Response& theResponse,
                                   const std::string& collId,
                                   const std::string& tmsId,
                                   const std::string& tmId,
                                   unsigned row,
                                   unsigned col,
                                   unsigned pixel_j,
                                   unsigned pixel_i);

  QueryStatus generateTile(Dali::State& theState,
                           const Spine::HTTP::Request& theRequest,
                           Spine::HTTP::Response& theResponse,
                           Dali::Product& product);

  // Send application/problem+json error response (RFC 7807)
  void sendError(int status,
                 const std::string& title,
                 const std::string& detail,
                 Spine::HTTP::Response& resp);

  static void setJsonResponse(Spine::HTTP::Response& resp, const std::string& body);

  const Dali::Config& itsDaliConfig;
  std::unique_ptr<Config> itsTilesConfig;
  WMS::Handler* itsWMSHandler = nullptr;  // not owned; see setWMSHandler()

  // The generated OpenAPI definition, null if disabled
  std::unique_ptr<Spine::OpenAPI::Publisher> itsApi;
  OGC::OpenApiCache itsApiCache;  // definitions for each apikey
};

}  // namespace Tiles
}  // namespace Plugin
}  // namespace SmartMet
