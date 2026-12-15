// ----------------------------------------------------------------------
/*!
 * \todo show_xxx parameters have not been implemented.
 *
 * \todo declutter is disabled, should it be parameter or depend on plot size?  prioritization while
 * de-cluttering?
 *
 * \todo should font size and/or plot size be parameters?
 *
 * \todo draw all ICAOs or a subset?  parameters?
 *
 * \todo is single color support needed?
 */
// ----------------------------------------------------------------------

#ifndef WITHOUT_AVI

#include "MetarLayer.h"
#include "Hash.h"
#include "JsonTools.h"
#include "Metar.h"
#include <boost/timer/timer.hpp>
#include <engines/avi/Engine.h>
#include <fmt/format.h>
#include <gis/Box.h>
#include <gis/CoordinateTransformation.h>
#include <macgyver/StringConversion.h>

namespace
{

struct Station
{
  int px, py;
  double lon, lat;
  SmartMet::Plugin::Dali::Metar::MetarData metar;
};

bool station_message(const SmartMet::Engine::Avi::QueryValues& vals,
                     double& lon,
                     double& lat,
                     std::string& raw_message,
                     std::string& icao_str)
{
  if (vals.find("longitude") == vals.end() || vals.find("latitude") == vals.end() ||
      vals.find("message") == vals.end())
  {
    return false;
  }

  if (vals.at("longitude").empty() || vals.at("latitude").empty() || vals.at("message").empty())
  {
    return false;
  }

  lon = std::get<double>(*vals.at("longitude").cbegin());
  lat = std::get<double>(*vals.at("latitude").cbegin());

  const auto& msg_val = *vals.at("message").cbegin();
  if (!std::holds_alternative<std::string>(msg_val))
  {
    return false;
  }
  raw_message = std::get<std::string>(msg_val);

  if (vals.count("icao") && !vals.at("icao").empty())
  {
    const auto& iv = *vals.at("icao").cbegin();
    if (std::holds_alternative<std::string>(iv))
    {
      icao_str = std::get<std::string>(iv);
    }
  }
  return true;
}

std::vector<Station> declutter(const std::vector<Station>& stations, int min_dist)
{
  std::vector<Station> chosen;
  for (const auto& s : stations)
  {
    bool too_close = false;
    for (const auto& c : chosen)
    {
      if (std::abs(s.px - c.px) < min_dist && std::abs(s.py - c.py) < min_dist)
      {
        too_close = true;
        break;
      }
    }
    if (!too_close)
    {
      chosen.push_back(s);
    }
  }
  return chosen;
}

}  // namespace

namespace SmartMet::Plugin::Dali
{

// ======================================================================
// init
// ======================================================================

void MetarLayer::init(Json::Value& theJson,
                      const State& theState,
                      const Config& theConfig,
                      const Properties& theProperties)
{
  try
  {
    Layer::init(theJson, theState, theConfig, theProperties);
    JsonTools::remove_bool(show_temperature, theJson, "show_temperature");
    JsonTools::remove_bool(show_dewpoint, theJson, "show_dewpoint");
    JsonTools::remove_bool(show_visibility, theJson, "show_visibility");
    JsonTools::remove_bool(show_status, theJson, "show_status");
    JsonTools::remove_bool(show_wind, theJson, "show_wind");
    JsonTools::remove_bool(show_pressure, theJson, "show_pressure");
    JsonTools::remove_bool(show_gust, theJson, "show_gust");
    JsonTools::remove_bool(show_weather, theJson, "show_weather");
    JsonTools::remove_bool(show_sky_info, theJson, "show_sky_info");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "MetarLayer::init failed!");
  }
}

// ======================================================================
// hash_value
// ======================================================================

std::size_t MetarLayer::hash_value(const State& theState) const
{
  try
  {
    // The aviation messages of the valid time may still arrive (they come minutes late), or the
    // AVI database may be out of reach. The AVI engine has no fingerprint of its data, so the
    // layer is not cached until late messages are no longer expected.
    const auto valid_time = getValidTime();
    if (theState.isOpenObservationWindow(Fmi::TimePeriod(valid_time, valid_time)))
      return Fmi::bad_hash;

    std::size_t seed = Layer::hash_value(theState);
    Fmi::hash_combine(seed, Fmi::hash_value(show_temperature));
    Fmi::hash_combine(seed, Fmi::hash_value(show_dewpoint));
    Fmi::hash_combine(seed, Fmi::hash_value(show_visibility));
    Fmi::hash_combine(seed, Fmi::hash_value(show_status));
    Fmi::hash_combine(seed, Fmi::hash_value(show_wind));
    Fmi::hash_combine(seed, Fmi::hash_value(show_pressure));
    Fmi::hash_combine(seed, Fmi::hash_value(show_gust));
    Fmi::hash_combine(seed, Fmi::hash_value(show_weather));
    Fmi::hash_combine(seed, Fmi::hash_value(show_sky_info));
    for (const auto& symbol : Metar::getSymbols())
    {
      Fmi::hash_combine(seed, Dali::hash_symbol(symbol, theState));
    }
    return seed;
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "MetarLayer::hash_value failed!");
  }
}

// ======================================================================
// getFeatureInfo (stub)
// ======================================================================

void MetarLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */) {}

// ======================================================================
// generate
// ======================================================================

void MetarLayer::generate(CTPP::CDT& theGlobals, CTPP::CDT& theLayersCdt, State& theState)
{
  try
  {
    std::unique_ptr<boost::timer::auto_cpu_timer> timer;
    if (theState.useTimer())
    {
      std::string report = "MetarLayer::generate finished in %t sec CPU, %w sec real\n";
      timer = std::make_unique<boost::timer::auto_cpu_timer>(2, report);
    }

    if (!validLayer(theState))
    {
      return;
    }

    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();
    Fmi::CoordinateTransformation trans("WGS84", crs);
    const auto& sw = projection.bottomLeftLatLon();
    const auto& ne = projection.topRightLatLon();

    Engine::Avi::QueryOptions opts;
    opts.itsParameters.emplace_back("icao");
    opts.itsParameters.emplace_back("messagetime");
    opts.itsParameters.emplace_back("message");
    opts.itsParameters.emplace_back("longitude");
    opts.itsParameters.emplace_back("latitude");
    opts.itsValidity = Engine::Avi::Validity::Accepted;
    opts.itsMessageTypes.push_back("METAR");
    opts.itsMessageFormat = "TAC";
    auto valid_time = getValidTime();
    std::string ts = Fmi::to_iso_string(valid_time);
    opts.itsTimeOptions.itsObservationTime = "timestamptz '" + ts + "Z'";
    opts.itsTimeOptions.itsTimeFormat = "iso";
    opts.itsTimeOptions.itsMessageTimeChecks = false;
    opts.itsTimeOptions.itsQueryValidRangeMessages = true;
    opts.itsDistinctMessages = true;
    opts.itsFilterMETARs = true;
    opts.itsExcludeSPECIs = true;
    opts.itsMaxMessageStations = -1;
    opts.itsMaxMessageRows = -1;
    Engine::Avi::BBox avibox(sw.X(), ne.X(), sw.Y(), ne.Y());
    opts.itsLocationOptions.itsBBoxes.push_back(avibox);
    auto& aviEngine = theState.getAviEngine();
    auto aviData = aviEngine.queryStationsAndMessages(opts);

    std::vector<Station> stations;
    for (auto stationId : aviData.itsStationIds)
    {
      auto& vals = aviData.itsValues[stationId];

      double lon = 0;
      double lat = 0;
      std::string raw_message;
      std::string icao_str;
      if (!station_message(vals, lon, lat, raw_message, icao_str))
        continue;

      // Transform to pixel
      double px = lon;
      double py = lat;
      if (!crs.isGeographic() && !trans.transform(px, py))
        continue;
      box.transform(px, py);

      if (!inside(box, px, py))
        continue;

      const auto metar{Metar::parse(raw_message)};
      stations.push_back(
          {static_cast<int>(std::lround(px)), static_cast<int>(std::lround(py)), lon, lat, metar});
    }

    addCss(theGlobals, theState);
    addClipRect(theLayersCdt, theGlobals, box, theState);

    std::set<std::string> symbols;
    CTPP::CDT group_start_cdt{CTPP::CDT::HASH_VAL};
    group_start_cdt["start"] = "<g";
    group_start_cdt["end"] = "";
    theState.addAttributes(theGlobals, group_start_cdt, attributes);
    theLayersCdt.PushBack(group_start_cdt);
    const auto visible{declutter(stations, 0)};
    for (const auto& station : visible)
    {
      CTPP::CDT plot_start_cdt{CTPP::CDT::HASH_VAL};
      plot_start_cdt["start"] = "<g";
      plot_start_cdt["attributes"]["transform"] =
          fmt::format("translate({:d} {:d})", station.px, station.py);
      plot_start_cdt["end"] = "";
      const auto drawing{Metar::draw(station.metar, trans, station.lon, station.lat)};
      theLayersCdt.PushBack(plot_start_cdt);
      theLayersCdt.MergeCDT(drawing.cdt);
      if (!drawing.windBarb.empty() && theState.addId(drawing.windBarb))
      {
        theGlobals["includes"][drawing.windBarb] = theState.getSymbol(drawing.windBarb);
      }
      CTPP::CDT plot_end_cdt{CTPP::CDT::HASH_VAL};
      plot_end_cdt["start"] = "";
      plot_end_cdt["end"] = "</g>";
      theLayersCdt.PushBack(plot_end_cdt);
    }
    CTPP::CDT group_end_cdt{CTPP::CDT::HASH_VAL};
    group_end_cdt["start"] = "";
    group_end_cdt["end"] = "</g>";
    theLayersCdt.PushBack(group_end_cdt);
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "MetarLayer::generate failed!").addParameter("qid", qid);
  }
}

}  // namespace SmartMet::Plugin::Dali

#endif  // WITHOUT_AVI
