#include "SatelliteLayer.h"
#include "TimeDimension.h"
#include <engines/satellite/Engine.h>
#include <engines/satellite/ProductInfo.h>
#include <macgyver/Exception.h>
#include <spine/Value.h>
#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
namespace
{
// Drop the times which are not multiples of the timestep requested in
// the product definition
void apply_timestep(std::vector<Fmi::DateTime>& timelist, std::optional<int> timestep)
{
  if (!timestep || *timestep <= 0)
    return;

  auto pos = std::remove_if(timelist.begin(),
                            timelist.end(),
                            [&](const Fmi::DateTime& t)
                            {
                              // Anchor to UTC midnight of that day
                              auto midnight = Fmi::DateTime(t.date(), Fmi::Minutes(0));
                              auto since_midnight = (t - midnight).total_minutes();
                              return (since_midnight % *timestep) != 0;
                            });

  timelist.erase(pos, timelist.end());
}
}  // namespace

// ----------------------------------------------------------------------
/*!
 * \brief Update the bounding box and the time dimension
 */
// ----------------------------------------------------------------------

bool SatelliteLayer::updateLayerMetaData()
{
  try
  {
    if (itsSatelliteEngine == nullptr)
      return false;  // The engine is not loaded, hence the layer is not available

    if (!itsSatelliteEngine->hasProduct(itsProducer, itsParameter))
      return false;

    auto info = itsSatelliteEngine->productInfo(itsProducer, itsParameter);

    // Without a bounding box the layer cannot be advertised. The engine
    // estimates it from the newest image, hence this can only happen
    // when no images have been found yet.
    if (!info.bbox)
      return false;

    geographicBoundingBox.xMin = (*info.bbox)[0];
    geographicBoundingBox.yMin = (*info.bbox)[1];
    geographicBoundingBox.xMax = (*info.bbox)[2];
    geographicBoundingBox.yMax = (*info.bbox)[3];

    auto times = itsSatelliteEngine->times(itsProducer, itsParameter);
    itsImageCount = times.size();

    std::map<Fmi::DateTime, std::shared_ptr<TimeDimension>> newTimeDimensions;

    if (!times.empty())
    {
      // The newest image of the engine, which is what mustUpdateLayerMetaData compares to
      itsModificationTime = times.back();

      apply_timestep(times, timestep);
    }

    // The timestep may have dropped all the images
    if (!times.empty())
    {
      std::shared_ptr<TimeDimension> timeDimension = make_time_dimension(times);

      // Satellite images have no reference time
      newTimeDimensions.insert({Fmi::DateTime::NOT_A_DATE_TIME, timeDimension});
    }

    timeDimensions =
        newTimeDimensions.empty() ? nullptr : std::make_shared<TimeDimensions>(newTimeDimensions);
    if (timeDimensions)
      timeDimensions->useLatestTimeAsDefault(true);  // images are observations

    metadataTimestamp = Fmi::SecondClock::universal_time();

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to update satellite layer metadata!")
        .addParameter("Producer", itsProducer)
        .addParameter("Parameter", itsParameter);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Whether the layer must be created again from its product file
 *
 * Creating a layer means expanding its JSON and projecting its bounding
 * box to every supported reference, and the capabilities update does
 * it for every layer whose metadata has expired, every few seconds. A
 * satellite layer changes only when an image arrives or is deleted, and
 * the engine answers both questions from memory.
 */
// ----------------------------------------------------------------------

bool SatelliteLayer::isValidTime(const Fmi::DateTime& theTime,
                                 const std::optional<Fmi::DateTime>& theReferenceTime) const
{
  // Unlike other layers without a time dimension a satellite layer draws an image of
  // some time, so a requested time it does not have must be refused
  if (!timeDimensions)
    return false;
  return Layer::isValidTime(theTime, theReferenceTime);
}

// ----------------------------------------------------------------------

bool SatelliteLayer::mustUpdateLayerMetaData()
{
  try
  {
    if (itsSatelliteEngine == nullptr)
      return false;

    if (itsSatelliteEngine->latestTime(itsProducer, itsParameter) != itsModificationTime)
      return true;

    return itsSatelliteEngine->imageCount(itsProducer, itsParameter) != itsImageCount;
  }
  catch (...)
  {
    return true;
  }
}

// ----------------------------------------------------------------------

const Fmi::DateTime& SatelliteLayer::modificationTime() const
{
  return std::max(itsModificationTime, itsProductFileModificationTime);
}

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
