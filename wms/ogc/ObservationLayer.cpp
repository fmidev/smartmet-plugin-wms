#include "ObservationLayer.h"
#include "TimeDimension.h"
#include <engines/observation/Engine.h>
#include <engines/observation/MetaData.h>
#include <macgyver/DateTime.h>
#include <macgyver/Exception.h>
#include <spine/Value.h>
#include <map>
#include <memory>
#include <optional>

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
bool ObservationLayer::updateLayerMetaData()
{
  try
  {
    // bounding box from metadata
    Engine::Observation::MetaData metaData(itsObsEngine->metaData(itsProducer));
    if (timestep  > -1)
      metaData.timestep = *timestep;
    geographicBoundingBox = metaData.bbox;

    metadataTimestamp = Fmi::SecondClock::universal_time();

    std::map<Fmi::DateTime, std::shared_ptr<TimeDimension>> newTimeDimensions;

    // The observation engine ends the period at the wall clock time, at a full minute.
    // Round it down to the time step of the layer, so that the last time and the
    // default time are times of the layer, and the capabilities change only once
    // per time step.
    const auto starttime = metaData.period.begin();
    auto endtime = metaData.period.end();
    const auto resolution = Fmi::Minutes(metaData.timestep);
    if (metaData.timestep > 0 && endtime > starttime)
    {
      const auto step_seconds = resolution.total_seconds();
      const auto elapsed_seconds = (endtime - starttime).total_seconds();
      endtime -= Fmi::Seconds(static_cast<int>(elapsed_seconds % step_seconds));
    }

    tag_interval interval(starttime, endtime, resolution);
    time_intervals timeintervals{interval};
    auto newTimeDimension = std::make_shared<IntervalTimeDimension>(timeintervals);

    Fmi::DateTime origintime(Fmi::DateTime::NOT_A_DATE_TIME);
    newTimeDimensions.insert(std::make_pair(origintime, newTimeDimension));
    timeDimensions = std::make_shared<TimeDimensions>(newTimeDimensions);
    timeDimensions->useWallClockTimeAsEndTime(true);
    timeDimensions->useLatestTimeAsDefault(true);

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to update observation layer metadata!");
  }
}

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
