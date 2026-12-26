// ======================================================================

#ifndef WITHOUT_AVI

#include "MetarLayer.h"
#include "JsonTools.h"
#include "Projection.h"
#include "State.h"
#include <boost/regex.hpp>
#include <boost/timer/timer.hpp>
#include <ctpp2/CDT.hpp>
#include <engines/avi/Engine.h>
#include <fmt/format.h>
#include <gis/Box.h>
#include <gis/CoordinateTransformation.h>
#include <gis/SpatialReference.h>
#include <json/value.h>
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <macgyver/StringConversion.h>
#include <newbase/NFmiPoint.h>
#include <timeseries/TimeSeries.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <list>
#include <map>
#include <memory>
#include <sstream>
#include <utility>
#include <variant>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{

// ======================================================================
// METAR TAC parser implementation
// ======================================================================

namespace
{

// Parse a cloud-layer token: FEW|SCT|BKN|OVC + 3-digit base-hft + optional CB/TCU, or ///
// when an automatic station cannot observe the cloud type
bool parseCloudToken(const std::string& tok, MetarData::CloudLayer& layer)
{
  static const boost::regex re(R"(^(FEW|SCT|BKN|OVC)(\d{3})(CB|TCU|///)?$)");
  boost::smatch m;
  if (!boost::regex_match(tok, m, re))
    return false;

  const std::string& amt = m[1].str();
  if (amt == "FEW")
    layer.amount_oktas = 2;
  else if (amt == "SCT")
    layer.amount_oktas = 4;
  else if (amt == "BKN")
    layer.amount_oktas = 6;
  else
    layer.amount_oktas = 8;  // OVC

  layer.base_hft = std::stoi(m[2].str());

  const std::string& tp = m[3].str();
  if (tp == "TCU")
    layer.type = 1;
  else if (tp == "CB")
    layer.type = 2;
  else
    layer.type = 0;

  return true;
}

// Returns true if the token looks like a METAR present-weather group.
// Handles optional intensity (+/-), optional VC prefix, optional descriptor
// (MI PR BC DR BL SH TS FZ), and phenomena. A descriptor may be alone (TS, VCSH, VCTS).
bool isWeatherToken(const std::string& tok)
{
  if (tok.empty())
    return false;
#define METAR_PHENOMENON "(?:DZ|RA|SN|SG|IC|PL|GR|GS|UP|BR|FG|FU|VA|DU|SA|HZ|PO|SQ|FC|SS|DS)"
  static const boost::regex re("^[+-]?(?:VC)?(?:(?:MI|PR|BC|DR|BL|SH|TS|FZ)" METAR_PHENOMENON
                               "*|" METAR_PHENOMENON "+)$");
#undef METAR_PHENOMENON
  return boost::regex_match(tok, re);
}

// Skip the type prefix, the station ICAO code and the time group
std::size_t skip_metar_header(const std::vector<std::string>& tokens, MetarData& d)
{
  std::size_t idx = 0;

  // Skip type prefix: METAR / SPECI / AUTO / COR
  if (idx < tokens.size() && (tokens[idx] == "METAR" || tokens[idx] == "SPECI"))
    ++idx;
  while (idx < tokens.size() &&
         (tokens[idx] == "AUTO" || tokens[idx] == "COR" || tokens[idx] == "NIL"))
    ++idx;

  // Station ICAO
  if (idx < tokens.size() && tokens[idx].size() == 4 && std::isalpha(tokens[idx][0]))
  {
    d.icao = tokens[idx];
    ++idx;
  }

  // Time group: DDHHMMz
  if (idx < tokens.size())
  {
    static const boost::regex time_re(R"(^\d{6}Z$)");
    if (boost::regex_match(tokens[idx], time_re))
      ++idx;
  }

  // Possibly more AUTO/COR/NIL
  while (idx < tokens.size() &&
         (tokens[idx] == "AUTO" || tokens[idx] == "COR" || tokens[idx] == "NIL"))
    ++idx;
  return idx;
}

// Compiled regexes for token identification
struct MetarRegexes
{
  boost::regex wind_re{R"(^(VRB|\d{3})(\d{2,3})(G(\d{2,3}))?(KT|MPS|KMH)$)"};
  boost::regex vis4_re{R"(^(\d{4})(NDV)?$)"};
  boost::regex rvr_re{R"(^R\d{2}[LCR]?/.+$)"};
  boost::regex cloud_re{R"(^(FEW|SCT|BKN|OVC)(\d{3})(CB|TCU|///)?$)"};
  boost::regex vv_re{R"(^VV(\d{3}|///)$)"};
  boost::regex tempdew_re{R"(^(M?\d{2})/(M?\d{2})$)"};
  boost::regex qnh_re{R"(^Q(\d{4})$)"};
  boost::regex alt_re{R"(^A(\d{4})$)"};
  boost::regex varwind_re{R"(^\d{3}V\d{3}$)"};
};

const MetarRegexes& metar_regexes()
{
  static const MetarRegexes regexes;
  return regexes;
}

// State machine states
enum class ParseState
{
  Wind,
  Vis,
  RVR,
  WX,
  Clouds,
  TempDew,
  Done
};

// The token handlers below return true if the token was consumed, false if the
// token should be passed on to the handler of the next state

void set_cavok(MetarData& d, ParseState& state)
{
  d.is_cavok = true;
  d.has_visibility = true;
  d.visibility = 9999;
  state = ParseState::TempDew;
}

// QNH or altimeter setting
bool parse_pressure(const std::string& t, MetarData& d, const MetarRegexes& re)
{
  boost::smatch m;
  if (boost::regex_match(t, m, re.qnh_re))
  {
    d.has_pressure = true;
    d.pressure = std::stoi(m[1].str());
    return true;
  }
  if (boost::regex_match(t, m, re.alt_re))
  {
    double inHg = std::stod(m[1].str()) / 100.0;
    d.has_pressure = true;
    d.pressure = static_cast<int>(std::round(inHg * 33.8639));
    return true;
  }
  return false;
}

// Vertical visibility
bool parse_vertical_visibility(const std::string& t,
                               MetarData& d,
                               ParseState& state,
                               const MetarRegexes& re)
{
  boost::smatch m;
  if (!boost::regex_match(t, m, re.vv_re))
    return false;
  const std::string& vv = m[1].str();
  if (vv != "///")
  {
    d.has_vertical_vis = true;
    d.vertical_vis_hft = std::stoi(vv);
  }
  state = ParseState::TempDew;
  return true;
}

bool parse_cloud(const std::string& t, MetarData& d, const MetarRegexes& re)
{
  if (!boost::regex_match(t, re.cloud_re))
    return false;
  MetarData::CloudLayer cl;
  parseCloudToken(t, cl);
  d.clouds.push_back(cl);
  return true;
}

bool is_skc(const std::string& t)
{
  return (t == "SKC" || t == "CLR" || t == "NSC" || t == "NCD");
}

bool handle_wind(const std::string& t, MetarData& d, ParseState& state, const MetarRegexes& re)
{
  if (t == "CAVOK")
  {
    set_cavok(d, state);
    return true;
  }
  boost::smatch m;
  if (boost::regex_match(t, m, re.wind_re))
  {
    d.has_wind = true;
    d.wind_variable = (m[1].str() == "VRB");
    if (!d.wind_variable)
      d.wind_direction = std::stoi(m[1].str());
    // The speeds are stored in knots
    const std::string unit = m[5].str();
    const double to_knots = (unit == "MPS" ? 1.943844 : (unit == "KMH" ? 0.539957 : 1.0));
    d.wind_speed = static_cast<int>(std::lround(std::stoi(m[2].str()) * to_knots));
    if (m[4].matched)
    {
      d.has_gust = true;
      d.wind_gust = static_cast<int>(std::lround(std::stoi(m[4].str()) * to_knots));
    }
    state = ParseState::Vis;
    return true;
  }
  // wind direction variability group is skipped, otherwise the token
  // doesn't look like wind – fall through to Vis
  return boost::regex_match(t, re.varwind_re);
}

bool handle_visibility(const std::string& t,
                       MetarData& d,
                       ParseState& state,
                       const MetarRegexes& re)
{
  if (t == "CAVOK")
  {
    set_cavok(d, state);
    return true;
  }
  // The wind direction variability group follows the wind group
  if (boost::regex_match(t, re.varwind_re))
    return true;
  boost::smatch m;
  if (boost::regex_match(t, m, re.vis4_re))
  {
    d.has_visibility = true;
    d.visibility = std::min(std::stoi(m[1].str()), 9999);
    state = ParseState::RVR;
    return true;
  }
  // Unrecognised visibility token; advance state and fall through
  state = ParseState::RVR;
  return false;
}

bool handle_rvr(const std::string& t, ParseState& state, const MetarRegexes& re)
{
  if (boost::regex_match(t, re.rvr_re))
    return true;  // skip RVR groups
  state = ParseState::WX;
  return false;
}

bool handle_tempdew(const std::string& t, MetarData& d, ParseState& state, const MetarRegexes& re)
{
  boost::smatch m;
  if (boost::regex_match(t, m, re.tempdew_re))
  {
    auto parse_td = [](const std::string& s) -> int
    {
      bool neg = (!s.empty() && s[0] == 'M');
      int v = std::stoi(s.substr(neg ? 1 : 0));
      return neg ? -v : v;
    };
    d.has_temperature = true;
    d.temperature = parse_td(m[1].str());
    d.has_dewpoint = true;
    d.dewpoint = parse_td(m[2].str());
    state = ParseState::Done;
    return true;
  }
  parse_pressure(t, d, re);
  return true;
}

bool handle_weather(const std::string& t, MetarData& d, ParseState& state, const MetarRegexes& re)
{
  if (is_skc(t))
  {
    d.is_skc = true;
    state = ParseState::Clouds;
    return true;
  }
  if (parse_vertical_visibility(t, d, state, re))
    return true;
  if (boost::regex_match(t, re.cloud_re))
  {
    state = ParseState::Clouds;
    return parse_cloud(t, d, re);
  }
  if (boost::regex_match(t, re.tempdew_re))
  {
    state = ParseState::TempDew;
    return handle_tempdew(t, d, state, re);
  }
  if (isWeatherToken(t) && d.weather_tokens.size() < 3)
  {
    d.weather_tokens.push_back(t);
    return true;
  }
  // Might be a cloud or temp group appearing without expected WX
  state = ParseState::Clouds;
  return false;
}

bool handle_clouds(const std::string& t, MetarData& d, ParseState& state, const MetarRegexes& re)
{
  if (is_skc(t))
  {
    d.is_skc = true;
    return true;
  }
  if (parse_vertical_visibility(t, d, state, re))
    return true;
  if (parse_cloud(t, d, re))
    return true;
  // Check for temp/dew appearing right after clouds
  if (boost::regex_match(t, re.tempdew_re))
  {
    state = ParseState::TempDew;
    return handle_tempdew(t, d, state, re);
  }
  // Try QNH too
  if (parse_pressure(t, d, re))
    return true;
  state = ParseState::TempDew;
  return false;
}

// Process one token. An unrecognised token is passed on to the handlers of the
// subsequent states in order. If none of them recognises it, the token is skipped
// and the state is kept, so that the groups following it are still read.
void parse_metar_token(const std::string& t,
                       MetarData& d,
                       ParseState& state,
                       const MetarRegexes& re)
{
  const ParseState start_state = state;
  switch (state)
  {
    case ParseState::Wind:
      if (handle_wind(t, d, state, re))
        return;
      [[fallthrough]];
    case ParseState::Vis:
      if (handle_visibility(t, d, state, re))
        return;
      [[fallthrough]];
    case ParseState::RVR:
      if (handle_rvr(t, state, re))
        return;
      [[fallthrough]];
    case ParseState::WX:
      if (handle_weather(t, d, state, re))
        return;
      [[fallthrough]];
    case ParseState::Clouds:
      if (handle_clouds(t, d, state, re))
        return;
      // handle_clouds tried the temperature and pressure groups too
      state = start_state;
      return;
    case ParseState::TempDew:
      handle_tempdew(t, d, state, re);
      return;
    case ParseState::Done:
      // Check for QNH that appears after temp/dew
      parse_pressure(t, d, re);
      return;
  }
}

// A station plot in pixel coordinates
struct StationPlot
{
  int x = 0;
  int y = 0;
  MetarData data;
};

// Extract the coordinates, the message and the ICAO code of a station. Returns false
// if a required value is missing.
bool station_message(const Engine::Avi::QueryValues& vals,
                     double& lon,
                     double& lat,
                     std::string& raw_message,
                     std::string& icao_str)
{
  if (vals.find("longitude") == vals.end() || vals.find("latitude") == vals.end() ||
      vals.find("message") == vals.end())
    return false;

  if (vals.at("longitude").empty() || vals.at("latitude").empty() || vals.at("message").empty())
    return false;

  lon = std::get<double>(*vals.at("longitude").cbegin());
  lat = std::get<double>(*vals.at("latitude").cbegin());

  const auto& msg_val = *vals.at("message").cbegin();
  if (!std::holds_alternative<std::string>(msg_val))
    return false;
  raw_message = std::get<std::string>(msg_val);

  if (vals.count("icao") && !vals.at("icao").empty())
  {
    const auto& iv = *vals.at("icao").cbegin();
    if (std::holds_alternative<std::string>(iv))
      icao_str = std::get<std::string>(iv);
  }
  return true;
}

// Drop stations closer than min_dist pixels to an already accepted station
std::vector<StationPlot> declutter(const std::vector<StationPlot>& plots, int min_dist)
{
  std::vector<StationPlot> rendered;
  rendered.reserve(plots.size());
  for (const auto& p : plots)
  {
    bool too_close = false;
    for (const auto& r : rendered)
    {
      if (std::abs(p.x - r.x) < min_dist && std::abs(p.y - r.y) < min_dist)
      {
        too_close = true;
        break;
      }
    }
    if (!too_close)
      rendered.push_back(p);
  }
  return rendered;
}

// Compute geographic-north direction in screen coordinates for
// true-north correction of the wind barb.
std::pair<double, double> north_direction(const MetarData& d,
                                          const Fmi::SpatialReference& crs,
                                          const Fmi::CoordinateTransformation& trans,
                                          const Fmi::Box& box)
{
  double north_dx = 0.0;
  double north_dy = -1.0;
  double x1 = d.longitude;
  double y1 = d.latitude;
  double x2 = d.longitude;
  double y2 = d.latitude + 0.1;
  bool ok = true;
  if (!crs.isGeographic())
    ok = trans.transform(x1, y1) && trans.transform(x2, y2);
  if (ok)
  {
    box.transform(x1, y1);
    box.transform(x2, y2);
    double dx = x2 - x1;
    double dy = y2 - y1;
    double len = std::sqrt(dx * dx + dy * dy);
    if (len > 1e-6)
    {
      north_dx = dx / len;
      north_dy = dy / len;
    }
  }
  return {north_dx, north_dy};
}

// Push a single <text> CDT
void push_text(CTPP::CDT& theLayersCdt,
               const std::string& text_val,
               int x,
               int y,
               const std::string& anchor,
               int font_size,
               const std::string& txt_color)
{
  CTPP::CDT tc(CTPP::CDT::HASH_VAL);
  tc["start"] = "<text";
  tc["end"] = "</text>";
  tc["cdata"] = Fmi::safexmlescape(text_val);
  tc["attributes"]["x"] = Fmi::to_string(x);
  tc["attributes"]["y"] = Fmi::to_string(y);
  tc["attributes"]["text-anchor"] = anchor;
  tc["attributes"]["font-size"] = Fmi::to_string(font_size);
  tc["attributes"]["fill"] = txt_color;
  theLayersCdt.PushBack(tc);
}

}  // namespace

// ======================================================================
// MetarLayer static helpers
// ======================================================================

// static
std::string MetarLayer::formatTemp(int t)
{
  if (t < 0)
    return "M" + (std::abs(t) < 10 ? std::string("0") : std::string{}) +
           Fmi::to_string(std::abs(t));
  return (t < 10 ? std::string("0") : std::string{}) + Fmi::to_string(t);
}

// static
std::string MetarLayer::formatCloudBase(int base_hft)
{
  if (base_hft < 10)
    return "00" + Fmi::to_string(base_hft);
  if (base_hft < 100)
    return "0" + Fmi::to_string(base_hft);
  return Fmi::to_string(base_hft);
}

// static
std::string MetarLayer::cloudAmountCode(int amount_oktas)
{
  if (amount_oktas <= 2)
    return "FEW";
  if (amount_oktas <= 4)
    return "SCT";
  if (amount_oktas <= 7)
    return "BKN";
  return "OVC";
}

// static
std::string MetarLayer::cloudTypeStr(int type)
{
  if (type == 1)
    return "TCU";
  if (type == 2)
    return "CB";
  return {};
}

// static
std::string MetarLayer::weatherString(const MetarData& d)
{
  // Join the raw TAC weather tokens with spaces
  std::string result;
  for (const auto& tok : d.weather_tokens)
  {
    if (!result.empty())
      result += ' ';
    result += tok;
  }
  return result;
}

// static
std::string MetarLayer::skyInfoString(const MetarData& d)
{
  if (d.is_cavok)
    return "CAVOK";
  if (d.is_skc)
    return "SKC";

  // Vertical visibility overrides cloud layers
  if (d.has_vertical_vis)
    return "VV" + formatCloudBase(d.vertical_vis_hft);

  if (d.clouds.empty())
    return {};

  // One cloud layer per line, lowest first (closest to ground = first element)
  std::string result;
  for (const auto& cl : d.clouds)
  {
    if (!result.empty())
      result += '\n';
    result += cloudAmountCode(cl.amount_oktas) + formatCloudBase(cl.base_hft) +
              cloudTypeStr(cl.type);
  }
  return result;
}

// static
std::string MetarLayer::statusColor(const MetarData& d)
{
  // Effective ceiling: vertical vis preferred, else lowest cloud base
  int base_ft = -1;
  if (d.has_vertical_vis)
    base_ft = d.vertical_vis_hft * 100;
  else if (!d.clouds.empty())
    base_ft = d.clouds.front().base_hft * 100;

  int vis_m = -1;
  if (d.is_cavok)
    vis_m = 9999;
  else if (d.has_visibility)
    vis_m = d.visibility;

  if (vis_m < 0 && base_ft < 0)
    return {};  // insufficient data

  auto lt = [](int v, int limit) { return v >= 0 && v < limit; };

  if (lt(vis_m, 800) || lt(base_ft, 200))
    return "#FF0000";  // red   – LIFR
  if (lt(vis_m, 1600) || lt(base_ft, 300))
    return "#FF8C00";  // orange – IFR low
  if (lt(vis_m, 3700) || lt(base_ft, 700))
    return "#FFFF00";  // yellow
  if (lt(vis_m, 5000) || lt(base_ft, 1500))
    return "#00CC00";  // green  – MVFR
  if (lt(vis_m, 8000) || lt(base_ft, 2500))
    return "#FFFFFF";  // white
  return "#0066FF";    // blue   – VFR
}

// ======================================================================
// Wind barb SVG path
// Shaft points FROM the station TOWARD the wind source (upwind direction).
// north_dx/north_dy: unit vector pointing toward geographic north in screen coords.
// In screen coords Y increases downward, so north_dy is typically negative.
// ======================================================================

// static
std::string MetarLayer::windBarbPath(int direction_deg,
                                      int speed_kt,
                                      double north_dx,
                                      double north_dy,
                                      double cx,
                                      double cy,
                                      double shaft_len,
                                      double barb_len)
{
  if (speed_kt < 3)
  {
    // Calm: small open circle centred on station
    double r = barb_len * 0.5;
    return fmt::format(
        "M {:.1f} {:.1f} m -{:.1f} 0 "
        "a {:.1f} {:.1f} 0 1 0 {:.1f} 0 "
        "a {:.1f} {:.1f} 0 1 0 -{:.1f} 0",
        cx, cy, r, r, r, 2 * r, r, r, 2 * r);
  }

  // Direction vector for the shaft (from station toward wind source).
  // In screen space, rotating the north direction vector clockwise by
  // direction_deg gives the wind-from direction.  Because screen Y is
  // flipped relative to math Y, a clockwise geographic rotation maps to
  // the CCW formula: x' = x·cosθ - y·sinθ, y' = x·sinθ + y·cosθ.
  const double theta = direction_deg * M_PI / 180.0;
  const double sdx = north_dx * std::cos(theta) - north_dy * std::sin(theta);
  const double sdy = north_dx * std::sin(theta) + north_dy * std::cos(theta);

  // Shaft tip (barbs are drawn here)
  const double tx = cx + sdx * shaft_len;
  const double ty = cy + sdy * shaft_len;

  // Right-perpendicular to shaft when looking from station toward tip
  const double pdx = -sdy;
  const double pdy = sdx;

  std::ostringstream path;
  path.precision(1);
  path << std::fixed;

  // Main shaft
  path << "M " << cx << " " << cy << " L " << tx << " " << ty;

  int kt = speed_kt;
  int pennants  = kt / 50;  kt -= pennants * 50;
  int full_barbs = kt / 10;  kt -= full_barbs * 10;
  int half_barbs = kt / 5;

  int n_barbs = pennants + full_barbs + half_barbs;
  double spacing = (n_barbs > 0) ? std::min(shaft_len / (n_barbs + 1), barb_len * 0.9) : 0.0;

  double bx = tx;
  double by = ty;

  for (int i = 0; i < pennants; i++)
  {
    double b2x = bx - sdx * spacing;
    double b2y = by - sdy * spacing;
    path << " M " << bx << " " << by
         << " L " << (bx + pdx * barb_len) << " " << (by + pdy * barb_len)
         << " L " << b2x << " " << b2y << " Z";
    bx = b2x;
    by = b2y;
  }

  for (int i = 0; i < full_barbs; i++)
  {
    path << " M " << bx << " " << by
         << " L " << (bx + pdx * barb_len) << " " << (by + pdy * barb_len);
    bx -= sdx * spacing;
    by -= sdy * spacing;
  }

  for (int i = 0; i < half_barbs; i++)
  {
    path << " M " << bx << " " << by
         << " L " << (bx + pdx * barb_len * 0.5) << " " << (by + pdy * barb_len * 0.5);
    bx -= sdx * spacing;
    by -= sdy * spacing;
  }

  return path.str();
}

// ======================================================================
// METAR TAC parser
// ======================================================================

// static
MetarData MetarLayer::parseTAC(const std::string& message,
                                double lon,
                                double lat,
                                const std::string& icao_hint)
{
  MetarData d;
  d.longitude = lon;
  d.latitude = lat;
  d.icao = icao_hint;

  // Tokenise on whitespace
  std::istringstream iss(message);
  std::vector<std::string> tokens;
  std::string tok;
  while (iss >> tok)
    tokens.push_back(tok);

  if (tokens.empty())
    return d;

  std::size_t idx = skip_metar_header(tokens, d);

  const auto& re = metar_regexes();

  ParseState state = ParseState::Wind;

  for (; idx < tokens.size(); ++idx)
  {
    const std::string& t = tokens[idx];

    // Hard terminators
    if (t == "NOSIG" || t == "BECMG" || t == "TEMPO" || t == "RMK" || t == "=" ||
        t == "INTER")
      break;

    parse_metar_token(t, d, state, re);
  }

  // Final sweep for QNH in case it appeared in an unexpected position
  if (!d.has_pressure)
  {
    for (const auto& token : tokens)
    {
      if (parse_pressure(token, d, re))
        break;
    }
  }

  return d;
}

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

    JsonTools::remove_string(message_type, theJson, "message_type");
    JsonTools::remove_string(message_format, theJson, "message_format");
    JsonTools::remove_bool(exclude_specis, theJson, "exclude_specis");
    JsonTools::remove_int(font_size, theJson, "font_size");
    JsonTools::remove_int(plot_size, theJson, "plot_size");
    JsonTools::remove_bool(show_temperature, theJson, "show_temperature");
    JsonTools::remove_bool(show_dewpoint, theJson, "show_dewpoint");
    JsonTools::remove_bool(show_visibility, theJson, "show_visibility");
    JsonTools::remove_bool(show_status, theJson, "show_status");
    JsonTools::remove_bool(show_wind, theJson, "show_wind");
    JsonTools::remove_bool(show_pressure, theJson, "show_pressure");
    JsonTools::remove_bool(show_gust, theJson, "show_gust");
    JsonTools::remove_bool(show_weather, theJson, "show_weather");
    JsonTools::remove_bool(show_sky_info, theJson, "show_sky_info");
    JsonTools::remove_string(color, theJson, "color");
    color = Fmi::safexmlescape(color);  // used in SVG attributes
    JsonTools::remove_int(mindistance, theJson, "mindistance");

    auto icao_json = JsonTools::remove(theJson, "icaos");
    if (!icao_json.isNull() && icao_json.isArray())
      for (const auto& j : icao_json)
        icaos.push_back(j.asString());

    auto country_json = JsonTools::remove(theJson, "countries");
    if (!country_json.isNull() && country_json.isArray())
      for (const auto& j : country_json)
        countries.push_back(j.asString());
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
    Fmi::hash_combine(seed, Fmi::hash_value(message_type));
    Fmi::hash_combine(seed, Fmi::hash_value(message_format));
    Fmi::hash_combine(seed, Fmi::hash_value(exclude_specis));
    Fmi::hash_combine(seed, Fmi::hash_value(font_size));
    Fmi::hash_combine(seed, Fmi::hash_value(plot_size));
    Fmi::hash_combine(seed, Fmi::hash_value(show_temperature));
    Fmi::hash_combine(seed, Fmi::hash_value(show_dewpoint));
    Fmi::hash_combine(seed, Fmi::hash_value(show_visibility));
    Fmi::hash_combine(seed, Fmi::hash_value(show_status));
    Fmi::hash_combine(seed, Fmi::hash_value(show_wind));
    Fmi::hash_combine(seed, Fmi::hash_value(show_pressure));
    Fmi::hash_combine(seed, Fmi::hash_value(show_gust));
    Fmi::hash_combine(seed, Fmi::hash_value(show_weather));
    Fmi::hash_combine(seed, Fmi::hash_value(show_sky_info));
    Fmi::hash_combine(seed, Fmi::hash_value(color));
    Fmi::hash_combine(seed, Fmi::hash_value(mindistance));
    for (const auto& s : icaos)
      Fmi::hash_combine(seed, Fmi::hash_value(s));
    for (const auto& s : countries)
      Fmi::hash_combine(seed, Fmi::hash_value(s));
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

void MetarLayer::getFeatureInfo(CTPP::CDT& /* theInfo */, const State& /* theState */)
{
}

// ----------------------------------------------------------------------
/*!
 * \brief Add the status box and the wind barb of a station
 */
// ----------------------------------------------------------------------

void MetarLayer::addStationSymbols(CTPP::CDT& theLayersCdt,
                                   int sx,
                                   int sy,
                                   const MetarData& d,
                                   double north_dx,
                                   double north_dy,
                                   int B) const
{
  const std::string txt_color = color.empty() ? "black" : color;
  const double shaft_len = B * 0.32;
  const double barb_len = B * 0.14;
  const int box_sz = std::max(4, font_size - 2);

  // Container for the self-closing status box and wind barb tags
  CTPP::CDT symbols_cdt(CTPP::CDT::HASH_VAL);
  symbols_cdt["start"] = "";
  symbols_cdt["end"] = "";

  // -- Status colour box (centred on station) --
  std::string sc = (show_status ? statusColor(d) : std::string());
  if (!sc.empty())
  {
    CTPP::CDT r(CTPP::CDT::HASH_VAL);
    r["start"] = "<rect";
    r["end"] = "/>";
    r["attributes"]["x"] = Fmi::to_string(sx - box_sz / 2);
    r["attributes"]["y"] = Fmi::to_string(sy - box_sz / 2);
    r["attributes"]["width"] = Fmi::to_string(box_sz);
    r["attributes"]["height"] = Fmi::to_string(box_sz);
    r["attributes"]["fill"] = (color.empty() ? sc : color);
    r["attributes"]["stroke"] = "black";
    r["attributes"]["stroke-width"] = "0.5";
    symbols_cdt["tags"].PushBack(r);
  }

  // -- Wind barb --
  if (show_wind && d.has_wind)
  {
    int spd = d.wind_variable ? 0 : d.wind_speed;
    int dir = d.wind_variable ? 0 : d.wind_direction;
    std::string bp = windBarbPath(dir,
                                  spd,
                                  north_dx,
                                  north_dy,
                                  static_cast<double>(sx),
                                  static_cast<double>(sy),
                                  shaft_len,
                                  barb_len);
    if (!bp.empty())
    {
      CTPP::CDT pc(CTPP::CDT::HASH_VAL);
      pc["start"] = "<path";
      pc["end"] = "/>";
      pc["attributes"]["d"] = bp;
      pc["attributes"]["stroke"] = txt_color;
      pc["attributes"]["stroke-width"] = "1.5";
      pc["attributes"]["fill"] = txt_color;
      pc["attributes"]["stroke-linecap"] = "round";
      symbols_cdt["tags"].PushBack(pc);
    }
  }

  // Self-closing tags must be output as tags of a layer, layer-level
  // elements are always terminated with '>' by the template
  if (symbols_cdt.Exists("tags"))
    theLayersCdt.PushBack(symbols_cdt);
}

// ----------------------------------------------------------------------
/*!
 * \brief Add the texts of a station
 */
// ----------------------------------------------------------------------

void MetarLayer::addStationTexts(
    CTPP::CDT& theLayersCdt, int sx, int sy, const MetarData& d, int B) const
{
  const std::string txt_color = color.empty() ? "black" : color;
  const int line_h = static_cast<int>(font_size * 1.25);

  // Plot-layout offsets (from PDF, relative coords 0-1, station at 0.5,0.5):
  //   T:       (0.35, 0.9)  → dx = -0.15*B, dy = -0.40*B  right-aligned
  //   Vis:     (0.35, 0.675)→ dx = -0.15*B, dy = -0.175*B right-aligned
  //   Td:      (0.35, 0.45) → dx = -0.15*B, dy = +0.05*B  right-aligned
  //   Status+Wind at centre (0, 0)
  //   P:       (0.6,  0.9)  → dx = +0.10*B, dy = -0.40*B  left-aligned
  //   Gust:    (0.6,  0.675)→ dx = +0.10*B, dy = -0.175*B left-aligned
  //   Weather: (0.6,  0.45) → dx = +0.10*B, dy = +0.05*B  left-aligned
  //   Sky:     (0.5,  0.25) → dx = 0,        dy = +0.25*B  centre-aligned

  auto ox = [&](double rel) { return sx + static_cast<int>(std::lround(rel * B)); };
  auto oy = [&](double rel) { return sy + static_cast<int>(std::lround(rel * B)); };

  auto text = [&](const std::string& text_val, int x, int y, const std::string& anchor)
  { push_text(theLayersCdt, text_val, x, y, anchor, font_size, txt_color); };

  // -- Temperature (upper left, right-aligned) --
  if (show_temperature && d.has_temperature)
    text(formatTemp(d.temperature), ox(-0.15), oy(-0.40), "end");

  // -- Visibility (middle left, right-aligned) --
  if (show_visibility && d.has_visibility && !d.is_cavok && !d.is_skc)
    text(Fmi::to_string(d.visibility), ox(-0.15), oy(-0.175), "end");

  // -- Dew point (lower left, right-aligned) --
  if (show_dewpoint && d.has_dewpoint)
    text(formatTemp(d.dewpoint), ox(-0.15), oy(+0.05), "end");

  // -- QNH pressure (upper right, left-aligned) --
  if (show_pressure && d.has_pressure)
    text(Fmi::to_string(d.pressure), ox(+0.10), oy(-0.40), "start");

  // -- Wind gust (middle right, left-aligned) --
  if (show_gust && d.has_gust)
    text("G" + Fmi::to_string(d.wind_gust), ox(+0.10), oy(-0.175), "start");

  // -- Present weather (lower right, left-aligned) --
  const std::string wx =
      (show_weather && !d.weather_tokens.empty()) ? weatherString(d) : std::string();
  if (!wx.empty())
    text(wx, ox(+0.10), oy(+0.05), "start");

  // -- Sky info (below centre, centre-aligned, one line per layer) --
  const std::string sky = (show_sky_info ? skyInfoString(d) : std::string());
  if (!sky.empty())
  {
    int tx = sx;
    int ty = oy(+0.25);
    std::istringstream sky_ss(sky);
    std::string line;
    int n = 0;
    while (std::getline(sky_ss, line))
    {
      if (!line.empty())
        text(line, tx, ty + n * line_h, "middle");
      ++n;
    }
  }
}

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
      return;

    // ----------------------------------------------------------------
    // Projection and coordinate transformation
    // ----------------------------------------------------------------
    const auto& crs = projection.getCRS();
    const auto& box = projection.getBox();
    Fmi::CoordinateTransformation trans("WGS84", crs);

    // ----------------------------------------------------------------
    // Build AVI engine query
    // ----------------------------------------------------------------
    Engine::Avi::QueryOptions opts;

    opts.itsParameters.emplace_back("icao");
    opts.itsParameters.emplace_back("messagetime");
    opts.itsParameters.emplace_back("message");
    opts.itsParameters.emplace_back("longitude");
    opts.itsParameters.emplace_back("latitude");

    opts.itsValidity = Engine::Avi::Validity::Accepted;
    opts.itsMessageTypes.push_back(message_type);
    opts.itsMessageFormat = message_format;

    // Time: format as PostgreSQL timestamptz literal accepted by the AVI engine
    auto valid_time = getValidTime();
    std::string ts = Fmi::to_iso_string(valid_time);  // "YYYYMMDDTHHmmSS"
    opts.itsTimeOptions.itsObservationTime = "timestamptz '" + ts + "Z'";
    opts.itsTimeOptions.itsTimeFormat = "iso";
    opts.itsTimeOptions.itsMessageTimeChecks = false;
    opts.itsTimeOptions.itsQueryValidRangeMessages = true;

    opts.itsDistinctMessages = true;
    opts.itsFilterMETARs = (message_format == "TAC");
    opts.itsExcludeSPECIs = exclude_specis;
    opts.itsMaxMessageStations = -1;
    opts.itsMaxMessageRows = -1;

    // Location filtering: explicit ICAOs or countries override map bbox
    if (!icaos.empty())
    {
      for (const auto& ic : icaos)
        opts.itsLocationOptions.itsIcaos.push_back(ic);
    }
    else if (!countries.empty())
    {
      for (const auto& c : countries)
        opts.itsLocationOptions.itsIncludeCountryFilters.push_back(c);
    }
    else
    {
      // Use map bounding box, expanded slightly to capture border stations
      // The corners are not sufficient, since the edges may be curved in geographic coordinates
      auto bounds = getClipBoundingBox(box, crs);
      if (bounds.empty())
        bounds = {{"minx", -180.0}, {"maxx", 180.0}, {"miny", -90.0}, {"maxy", 90.0}};

      Engine::Avi::BBox avibox(
          bounds["minx"] - 0.5, bounds["maxx"] + 0.5, bounds["miny"] - 0.5, bounds["maxy"] + 0.5);
      opts.itsLocationOptions.itsBBoxes.push_back(avibox);
    }

    // ----------------------------------------------------------------
    // Execute query
    // ----------------------------------------------------------------
    auto& aviEngine = theState.getAviEngine();
    auto aviData = aviEngine.queryStationsAndMessages(opts);

    // ----------------------------------------------------------------
    // Parse messages and transform to pixel coordinates
    // ----------------------------------------------------------------
    std::vector<StationPlot> plots;
    plots.reserve(aviData.itsStationIds.size());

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

      MetarData d = parseTAC(raw_message, lon, lat, icao_str);
      plots.push_back({static_cast<int>(std::lround(px)),
                       static_cast<int>(std::lround(py)),
                       std::move(d)});
    }

    // ----------------------------------------------------------------
    // Declutter: drop stations whose bounding box overlaps an already-
    // rendered one.  Sort by ICAO so well-known airports (shorter/earlier
    // codes) tend to be drawn first.
    // ----------------------------------------------------------------
    std::sort(plots.begin(), plots.end(), [](const StationPlot& a, const StationPlot& b) {
      return a.data.icao < b.data.icao;
    });

    const int B = (plot_size > 0) ? plot_size : 6 * font_size;
    const int min_dist = (mindistance > 0) ? mindistance : B;

    std::vector<StationPlot> rendered = declutter(plots, min_dist);

    // ----------------------------------------------------------------
    // CSS
    // ----------------------------------------------------------------
    addCss(theGlobals, theState);

    // ----------------------------------------------------------------
    // SVG generation
    // ----------------------------------------------------------------
    addClipRect(theLayersCdt, theGlobals, box, theState);

    // Outer SVG group
    CTPP::CDT group_cdt(CTPP::CDT::HASH_VAL);
    group_cdt["start"] = "<g";
    group_cdt["end"] = "";
    theState.addAttributes(theGlobals, group_cdt, attributes);
    theLayersCdt.PushBack(group_cdt);

    for (const auto& p : rendered)
    {
      const int sx = p.x;
      const int sy = p.y;
      const auto& d = p.data;

      // Compute geographic-north direction in screen coordinates for
      // true-north correction of the wind barb.
      const auto [north_dx, north_dy] = north_direction(d, crs, trans, box);

      addStationSymbols(theLayersCdt, sx, sy, d, north_dx, north_dy, B);
      addStationTexts(theLayersCdt, sx, sy, d, B);
    }  // for each rendered station

    // Close the outer <g> by appending to the last CDT's "end" field
    theLayersCdt[theLayersCdt.Size() - 1]["end"].Concat("\n</g>");
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "MetarLayer::generate failed!")
        .addParameter("qid", qid)
        .addParameter("message_type", message_type);
  }
}

}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet

#endif  // WITHOUT_AVI
