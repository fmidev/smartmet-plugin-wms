// ======================================================================
/*!
 * \brief A Web Maps Service Layer data structure for grid data layer
 *
 * Characteristics:
 *
 *  -
 *  -
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include <grid-content/contentServer/definition/GenerationInfo.h>
#include <grid-files/common/Typedefs.h>
#include <set>
#include <string>

namespace SmartMet::ContentServer
{
class ServiceInterface;
}  // namespace SmartMet::ContentServer
namespace SmartMet::Engine::Grid
{
class Engine;
}  // namespace SmartMet::Engine::Grid
namespace SmartMet::Plugin::OGC
{
class LayerConfig;
}  // namespace SmartMet::Plugin::OGC

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
struct GridQuery;
struct GridMetaData;

class GridDataLayer : public Layer
{
 public:
  GridDataLayer(const LayerConfig& config,
                std::string producer,
                std::string parameter,
                int forecastType,
                int forecastNumber,
                uint geometryId,
                int levelId,
                std::string elevation_unit);

 protected:
  bool updateLayerMetaData() override;

 private:
  // The outcome of collecting the metadata from one producer
  enum class ProducerStatus
  {
    Ok,       // the metadata was collected
    Missing,  // the producer is unknown or has no generations
    Failed    // a content server query failed
  };

  const Engine::Grid::Engine* itsGridEngine;
  const std::string itsProducer;
  const std::string itsParameter;
  int itsForecastType = 0;
  int itsForecastNumber = -1;
  const int itsGeometryId = 0;  // 0: selected from the data
  int itsLevelId = 0;
  std::string itsElevationUnit;

  ProducerStatus getProducerMetaData(ContentServer::ServiceInterface& contentServer,
                                     const std::string& producerName,
                                     const GridQuery& theQuery,
                                     GridMetaData& metadata) const;

  bool getContentTimes(ContentServer::ServiceInterface& contentServer,
                       const T::GenerationInfo& generationInfo,
                       GridQuery& query,
                       const std::string& producerName,
                       int tmpGeometryId,
                       const std::set<int>& validGeometries,
                       std::set<std::string>& contentTimeList,
                       GridMetaData& metadata) const;
};

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
