// ======================================================================
/*!
 * \brief Functions and data structures for decoding and drawing METAR messages.
 */
// ======================================================================

#pragma once

#include <ctpp2/CDT.hpp>
#include <deque>
#include <iosfwd>
#include <string>

namespace Fmi
{
class CoordinateTransformation;
}

namespace SmartMet::Plugin::Dali::Metar
{

using SkyInfo = std::deque<std::string>;

/*! Station box color for general aviation weather status. */
enum class StatusColor
{
  RED,
  ORANGE,
  YELLOW,
  GREEN,
  WHITE,
  BLUE,
  NONE
};

/*! Formatted temperatures. */
struct Temperature
{
  std::string air;
  std::string dewPoint;
};

/*! Formatted wind gust and numeric wind measurements. */
struct Wind
{
  double speed{-1};
  double dir{-1};
  std::string gust;
};

/*! Formatted METAR data for display. */
struct MetarData
{
  Temperature temp;
  std::string pressure;
  SkyInfo skyInfo;
  StatusColor statusColor;
  std::string visibility;
  std::string weatherInfo;
  Wind wind;
};

/*! Station drawing packed into CDT and its wind barb symbol. */
struct Drawing
{
  CTPP::CDT cdt;
  std::string windBarb;
};

/*! Parse raw METAR message and format it contents into MetarData. */
MetarData parse(const std::string& msg);

/*! Draw METAR data for a single station.  Apply coordinate transformation to correct wind direction
  at position lon/lat. */
Drawing draw(const MetarData& metar,
             const Fmi::CoordinateTransformation& ct,
             double lon,
             double lat);

/*! Return a list of all possible wind barb symbols. */
std::vector<std::string> getSymbols();

std::ostream& operator<<(std::ostream& os, const StatusColor& c);

}  // namespace SmartMet::Plugin::Dali::Metar
