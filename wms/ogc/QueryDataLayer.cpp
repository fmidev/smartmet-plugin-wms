#include "QueryDataLayer.h"
#include "ElevationDimension.h"
#include "TimeDimension.h"
#include <engines/querydata/Engine.h>
#include <engines/querydata/Envelope.h>
#include <engines/querydata/MetaData.h>
#include <engines/querydata/OriginTime.h>
#include <engines/querydata/Producer.h>
#include <engines/querydata/Q.h>
#include <engines/querydata/ValidTimeList.h>
#include <macgyver/Exception.h>
#include <newbase/NFmiLevelType.h>
#include <spine/Value.h>
#include <algorithm>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <set>

namespace SmartMet
{
namespace Plugin
{
namespace OGC
{
namespace
{
  // Return the valid times which are multiples of the timestep counted from UTC midnight.
  // The input list must not be modified: for a single model it is the engine's shared
  // Model::validTimes() list, and pruning it in place would change the time dimension of
  // every other layer using the same producer (and race with concurrent readers).
  std::shared_ptr<Engine::Querydata::ValidTimeList> apply_timestep(
      const std::shared_ptr<Engine::Querydata::ValidTimeList>& timelist,
      std::optional<int> timestep)
  {
    if (!timelist || !timestep || *timestep <= 0)
      return timelist;

    auto ret = std::make_shared<Engine::Querydata::ValidTimeList>();
    for (const auto& t : *timelist)
    {
      auto midnight = Fmi::DateTime(t.date(), Fmi::Minutes(0));
      auto since_midnight = (t - midnight).total_minutes();
      if (since_midnight % *timestep == 0)
        ret->push_back(t);
    }
    return ret;
  }

  // The producer may be given using an alias, which getProducerConfig does not accept
  std::string resolve_producer(const Engine::Querydata::Engine& theEngine,
                               const std::string& theProducer)
  {
    const auto& producers = theEngine.producers();
    if (std::find(producers.begin(), producers.end(), theProducer) != producers.end())
      return theProducer;
    for (const auto& producer : producers)
    {
      const auto& aliases = theEngine.getProducerConfig(producer).aliases;
      if (aliases.find(theProducer) != aliases.end())
        return producer;
    }
    return theProducer;
  }

  // A geographic bounding box cannot express an area across the antimeridian. The longitudes
  // of querydata in the Pacific view are 0...360: taken as such the box would be outside the
  // longitudes of the coordinate systems, and the bounding boxes in the projected coordinate
  // systems would be counted for the eastern hemisphere only.

  void normalize_longitudes(Spine::BoundingBox& theBox)
  {
    if (theBox.xMax <= 180)
      return;

    if (theBox.xMin >= 180)
    {
      theBox.xMin -= 360;
      theBox.xMax -= 360;
    }
    else
    {
      theBox.xMin = -180;
      theBox.xMax = 180;
    }
  }
}

bool QueryDataLayer::updateLayerMetaData()
{
  try
  {
    const auto producer = resolve_producer(*itsQEngine, itsProducer);
    auto queryDataConf = itsQEngine->getProducerConfig(producer);
    itsUpdateInterval = queryDataConf.update_interval;

    // Lazy radar producer: build the time dimension from the engine's catalogue
    // (header-only) without decoding any frame, so GetCapabilities stays complete
    // and cheap for a cold (unloaded) producer. Engine::get() would decode the
    // whole servable window of every lazy producer on each metadata pass.
    if (queryDataConf.islazy)
    {
      auto md = itsQEngine->getRadarLayerMetaData(producer);
      if (md.valid && md.validtimes && !md.validtimes->empty())
      {
        itsModificationTime = md.modificationTime;
        geographicBoundingBox.xMin = md.west;
        geographicBoundingBox.xMax = md.east;
        geographicBoundingBox.yMin = md.south;
        geographicBoundingBox.yMax = md.north;
        normalize_longitudes(geographicBoundingBox);

        std::map<Fmi::DateTime, std::shared_ptr<TimeDimension>> newTimeDimensions;
        auto validtimes = apply_timestep(md.validtimes, timestep);
        std::shared_ptr<TimeDimension> timeDimension = make_time_dimension(*validtimes);
        newTimeDimensions.insert(std::make_pair(Fmi::DateTime::NOT_A_DATE_TIME, timeDimension));
        timeDimensions = std::make_shared<TimeDimensions>(newTimeDimensions);
        timeDimensions->useLatestTimeAsDefault(!queryDataConf.isforecast);
        metadataTimestamp = Fmi::SecondClock::universal_time();
        return true;
      }
      // Catalogue empty (e.g. before the first directory scan): fall through to
      // the normal path, which decodes on access.
    }

    auto q = itsQEngine->get(producer);
    itsModificationTime = q->modificationTime();

    std::string level_name = q->levelName();
    FmiLevelType level_type = q->levelType();
    std::set<int> elevations;

    if (q->firstLevel())
      elevations.insert(q->levelValue());
    while (q->nextLevel())
      elevations.insert(q->levelValue());
    if (!elevations.empty())
      elevationDimension =
          std::make_shared<ElevationDimension>(level_name, level_type, elevations);

    // bounding box from metadata
    Engine::Querydata::MetaData metaData(q->metaData());
    geographicBoundingBox.xMin = metaData.wgs84Envelope.getRangeLon().getMin();
    geographicBoundingBox.xMax = metaData.wgs84Envelope.getRangeLon().getMax();
    geographicBoundingBox.yMin = metaData.wgs84Envelope.getRangeLat().getMin();
    geographicBoundingBox.yMax = metaData.wgs84Envelope.getRangeLat().getMax();
    normalize_longitudes(geographicBoundingBox);

    // time dimension is sniffed from querydata

    std::map<Fmi::DateTime, std::shared_ptr<TimeDimension>> newTimeDimensions;

    // We do not want a reference time for multifiles
    if (queryDataConf.ismultifile)
    {
      auto validtimes = apply_timestep(q->validTimes(), timestep);

      if (validtimes && !validtimes->empty())
      {
        std::shared_ptr<TimeDimension> timeDimension = make_time_dimension(*validtimes);

        newTimeDimensions.insert(std::make_pair(Fmi::DateTime::NOT_A_DATE_TIME, timeDimension));
      }
    }
    else
    {
      Engine::Querydata::OriginTimes origintimes = itsQEngine->origintimes(producer);
      for (const auto& t : origintimes)
      {
        q = itsQEngine->get(producer, t);
        auto vt = apply_timestep(q->validTimes(), timestep);
        if (!vt)
          continue;

        std::shared_ptr<TimeDimension> timeDimension = make_time_dimension(*vt);

        newTimeDimensions.insert(std::make_pair(t, timeDimension));
      }
    }
    if (!newTimeDimensions.empty())
    {
      timeDimensions = std::make_shared<TimeDimensions>(newTimeDimensions);
      // Producers configured with forecast = false (radar, analyses) are
      // observations: their default time is the latest one available.
      timeDimensions->useLatestTimeAsDefault(!queryDataConf.isforecast);
    }
    else
      timeDimensions = nullptr;

    metadataTimestamp = Fmi::SecondClock::universal_time();

    return true;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Failed to update querydata layer metadata!");
  }
}

const Fmi::DateTime& QueryDataLayer::modificationTime() const
{
  return std::max(itsModificationTime, itsProductFileModificationTime);
}

// ----------------------------------------------------------------------
/*!
 * \brief Estimated time when the capabilities of the layer change
 *
 * The time dimension changes when the next data arrives, which is expected
 * update_interval after the newest data. The minimum_expires setting of the
 * producer is meant for the data itself and is not used here: an image for a
 * given time does not change, but the list of available times does.
 *
 * Nothing is estimated if the next data is overdue, the capabilities then
 * expire after the configured wms.get_capabilities.expiration_time. This also
 * covers producers whose data is not updated at all, such as climatologies.
 */
// ----------------------------------------------------------------------

std::optional<Fmi::DateTime> QueryDataLayer::capabilitiesExpirationTime() const
{
  if (itsUpdateInterval == 0 || itsModificationTime <= Fmi::date_time::from_time_t(0))
    return std::nullopt;

  const auto expected = itsModificationTime + Fmi::Seconds(itsUpdateInterval);
  if (expected <= Fmi::SecondClock::universal_time())
    return std::nullopt;

  return expected;
}

}  // namespace OGC
}  // namespace Plugin
}  // namespace SmartMet
