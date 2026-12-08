// ======================================================================
/*!
 * \brief A Web Maps Service Layer data structure for observation data layer
 *
 * Characteristics:
 *
 *  -
 *  -
 */
// ======================================================================

#pragma once

#include "Layer.h"
#include "LayerConfig.h"
#include <macgyver/DateTime.h>
#include <optional>
#include <string>
#include <utility>

namespace SmartMet::Engine::Observation
{
class Engine;
}  // namespace SmartMet::Engine::Observation

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
class ObservationLayer : public Layer
{
 private:
  const Engine::Observation::Engine* itsObsEngine;
  std::string itsProducer;
  // The time the time dimension gets its next time step
  Fmi::DateTime itsNextTimeStep{Fmi::DateTime::NOT_A_DATE_TIME};

 protected:
  bool updateLayerMetaData() override;

 public:
  std::optional<Fmi::DateTime> capabilitiesExpirationTime() const override;

  ObservationLayer(const LayerConfig& config, std::string producer)
      : Layer(config), itsObsEngine(config.obsEngine()), itsProducer(std::move(producer))
  {
  }
};

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
