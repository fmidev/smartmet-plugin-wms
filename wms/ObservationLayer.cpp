#ifndef WITHOUT_OBSERVATION

#include "ObservationLayer.h"
#include "Config.h"
#include "Hash.h"
#include "JsonTools.h"
#include "ObservationReader.h"
#include "ParameterInfo.h"
#include "PointData.h"  // IWYU pragma: keep (std::vector<PointData> results)
#include "Projection.h"
#include "State.h"
#include "Station.h"
#include "Stations.h"
#include <ctpp2/CDT.hpp>
#include <engines/observation/Engine.h>
#include <gis/Box.h>
#include <gis/CoordinateTransformation.h>
#include <gis/SpatialReference.h>
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/NearTree.h>
#include <macgyver/StringConversion.h>
#include <cmath>
#include <iostream>
#include <stdexcept>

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

void ObservationLayer::init(Json::Value& theJson,
                            const State& theState,
                            const Config& theConfig,
                            const Properties& theProperties)
{
  try
  {
    if (!theJson.isObject())
      throw Fmi::Exception(BCP, "Observation-layer JSON is not a JSON hash");

    Layer::init(theJson, theState, theConfig, theProperties);

    if (!paraminfo.producer)
      throw Fmi::Exception::Trace(BCP, "Producer must be defined for observation layer!");
    if (!timestep)
      throw Fmi::Exception::Trace(BCP, "Timestep must be defined for observation layer!");

    auto json = JsonTools::remove(theJson, "positions");
    if (!json.isNull())
    {
      positions = Positions{};
      positions->init(json, theConfig);
    }
    json = JsonTools::remove(theJson, "label");
    label.init(json, theConfig);

    // DEPRECATED:
    std::string keyword;
    JsonTools::remove_string(keyword, theJson, "keyword");
    if (!keyword.empty())
    {
      if (!positions)
      {
        positions = Positions{};
        positions->init(paraminfo.producer, projection, getValidTime(), theState);
      }
      positions->layout = Positions::Layout::Keyword;
      positions->keyword = keyword;
    }

    JsonTools::remove_uint(mindistance, theJson, "mindistance");
    JsonTools::remove_int(missing_symbol, theJson, "missing");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "ObservationLayer init failed!");
  }
}

StationSymbolPriorities ObservationLayer::getProcessedData(const State& theState) const
{
  try
  {
    auto valid_time = getValidTime();
    auto valid_time_period = getValidTimePeriod();

    auto parameters = getParameters();

    Fmi::SpatialReference crs = projection.getCRS();
    Fmi::Box box = projection.getBox();

    auto pointvalues = ObservationReader::read(theState,
                                               parameters,
                                               *this,
                                               *positions,
                                               maxdistance_km,
                                               crs,
                                               box,
                                               valid_time,
                                               valid_time_period);

    return processResultSet(pointvalues);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

void ObservationLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    if (theState.getConfig().obsEngineDisabled())
      throw std::runtime_error(
          "Cannot use ObservationLayer when the observation engine is disabled");

    // Make sure positions are initialized
    if (!positions)
    {
      positions = Positions{};
      positions->layout = Positions::Layout::Data;
    }

    // Initialize the engines, the inside/outside shapes and the intersection isobands
    positions->init(paraminfo.producer, projection, getValidTime(), theState);

    // Generate numbers as text layers inside <g>..</g>
    // Tags do not work, they do not have cdata enabled in the template

    addCss(theGlobals, theState);

    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";
    group_cdt["end"] = "";

    // Add attributes to the group, not the text tags
    theState.addAttributes(theGlobals, group_cdt, attributes);

    theLayersCdt.PushBack(group_cdt);

    // Get data from obsengine, do the aggregation, transform longitude/latitude to screen
    // coordinates, prioritize stations
    StationSymbolPriorities ssps = getProcessedData(theState);

    Fmi::NearTree<StationSymbolPriority> stations_to_show;

    for (const auto& ssp : ssps)
    {
      // Skip the station if it is too close to some station already on map
      if (mindistance > 0)
      {
        auto match = stations_to_show.nearest(ssp, mindistance);

        if (match)
          continue;

        stations_to_show.insert(ssp);
      }

      std::string chr;
      chr.append(1, ssp.symbol);
      if (chr.empty())
      {
        std::cout << "No symbol for station: " << ssp.fmisid << '\n';
        continue;
      }

      // Start generating the hash
      CTPP::CDT text_cdt(CTPP::CDT::HASH_VAL);
      text_cdt["start"] = "<text";
      text_cdt["end"] = "</text>";
      text_cdt["cdata"] = ("&#" + Fmi::to_string(ssp.symbol) + ";");

      auto xpos = lround(ssp.x() + label.dx);
      auto ypos = lround(ssp.y() + label.dy);

      text_cdt["attributes"]["x"] = Fmi::to_string(xpos);
      text_cdt["attributes"]["y"] = Fmi::to_string(ypos);
      theLayersCdt.PushBack(text_cdt);
    }

    // Close the grouping
    theLayersCdt[theLayersCdt.Size() - 1]["end"].Concat("\n  </g>");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Generating template hash for observations failed!")
        .addParameter("qid", qid);
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief GetFeatureInfo
 */
// ----------------------------------------------------------------------

void ObservationLayer::getFeatureInfo(CTPP::CDT& theInfo, const State& theState)
{
  try
  {
    // Establish the valid time
    auto valid_time = getValidTime();
    auto valid_time_period = getValidTimePeriod();

    // Get projection details

    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();

    // Pixel coordinate to latlon
    Fmi::CoordinateTransformation transformation(crs, "WGS84");
    double x = theInfo["x"].GetFloat();
    double y = theInfo["y"].GetFloat();
    double lon = x;
    double lat = y;
    box.itransform(lon, lat);
    if (!transformation.transform(lon, lat))
      return;

    // Create list of stations to read
    Station station;
    station.longitude = lon;
    station.latitude = lat;

    Positions positions;
    positions.layout = Positions::Layout::Station;
    positions.stations.stations.emplace_back(station);

    // Fetch observations for the single coordinate

    auto params = getParameters();

    auto pointvalues = ObservationReader::read(theState,
                                               params,
                                               *this,
                                               positions,
                                               maxdistance_km,
                                               crs,
                                               box,
                                               valid_time,
                                               valid_time_period);

    auto results = processResultSet(pointvalues);

    if (!results.empty())
    {
      const auto& result = results.front();
      const auto fmisid = result.fmisid;

      // processResultSet has replaced the station coordinates by pixel coordinates
      double station_lon = result.x();
      double station_lat = result.y();
      box.itransform(station_lon, station_lat);
      if (!transformation.transform(station_lon, station_lat))
        return;

      // Output results
      theInfo["time"] = Fmi::to_iso_string(valid_time);
      theInfo["longitude"] = std::round(station_lon * 1e5) / 1e5;
      theInfo["latitude"] = std::round(station_lat * 1e5) / 1e5;
      theInfo["features"]["Value"] = result.symbol;
      enrich_with_station_info(theInfo, theState, fmisid);
    }
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Operation failed!");
  }
}

// ----------------------------------------------------------------------
/*!
 * \brief Hash value
 */
// ----------------------------------------------------------------------

std::size_t ObservationLayer::hash_value(const State& theState) const
{
  try
  {
    auto hash = Layer::hash_value(theState);

    Fmi::hash_combine(hash, Dali::hash_value(positions, theState));
    Fmi::hash_combine(hash, Dali::hash_value(label, theState));

    Fmi::hash_combine(hash, Fmi::hash_value(mindistance));
    Fmi::hash_combine(hash, Fmi::hash_value(missing_symbol));

    // The observations change when new data arrives, so the cached map must not be reused
    if (paraminfo.producer)
      Fmi::hash_combine(hash,
                        Fmi::hash_value(theState.getObsEngine().getLatestDataUpdateTime(
                            *paraminfo.producer, getValidTimePeriod().begin())));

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

#endif  // WITHOUT_OBSERVATION
