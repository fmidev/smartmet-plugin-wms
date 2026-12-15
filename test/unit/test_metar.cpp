// ======================================================================
/*!
 * \brief Regression tests for METAR functions.
 *
 * Most of the test cases are real METAR messages.  However, some test cases are marked as
 * "artificial".  This means that the corresponding METAR messages have been manually edited to
 * trigger edge cases, which may not necessarily appear in reality.
 */
// ======================================================================

#define BOOST_TEST_MODULE metar

#include "Metar.h"
#include <boost/test/unit_test.hpp>
#include <fmt/format.h>
#include <gis/CoordinateTransformation.h>
#include <gis/SpatialReference.h>
#include <macgyver/TemplateFactory.h>
#include <fstream>
#include <set>

using namespace boost::unit_test;
using namespace SmartMet::Plugin::Dali::Metar;

BOOST_AUTO_TEST_SUITE(Metar)

BOOST_AUTO_TEST_CASE(test_pressure)
{
  // clang-format off
  const std::vector<std::pair<std::string, std::string>> cases{
    // Pressure is 3018 inHg.
    {"METAR KLWB 010935Z AUTO 01003KT M1/4SM FG OVC001 10/10 A3018 RMK AO2=", "1022"},
    // Pressure is missing.
    {"METAR ZMUB 010000Z VRB02MPS CAVOK M27/M30 NOSIG RMK QFE655.9 73=", ""},
    // Pressure is in trend.
    {"METAR KLWB 010935Z AUTO 01003KT M1/4SM FG OVC001 10/10 TEMPO A3018 RMK AO2=", ""},
  };
  // clang-format on

  for (const auto& [tac, expected] : cases)
  {
    const auto data{parse(tac)};
    BOOST_TEST(data.pressure == expected);
  }
}

BOOST_AUTO_TEST_CASE(test_sky_info)
{
  // clang-format off
  const std::vector<std::pair<std::string, SkyInfo>> cases{
    // CAVOK.
    {"METAR ZMUB 010000Z VRB02MPS CAVOK M27/M30 Q1018 NOSIG RMK QFE655.9 73=", {"CAVOK"}},
    // SKC.
    {"METAR CYHM 010500Z 21004KT 15SM SKC 24/22 A2993 RMK SLP133 DENSITY ALT 2100FT=", {"SKC"}},
    // SKC in trend (artificial).
    {"METAR CYHM 010500Z 21004KT 15SM 24/22 A2993 BECMG SKC RMK SLP133 DENSITY ALT 2100FT=", {}},
    // Broken clouds.
    {"METAR OITL 010000Z 07010KT 0500 R15/0600D -DZ FG BKN005 BKN025 13/13 Q1019=", {"BKN025", "BKN005"}},
    // Overcast, broken, scattered clouds.
    {"METAR LFPV 010000Z AUTO 19002KT 9999 SCT035 BKN130 OVC150 17/17 Q1018 TEMPO 4000 -SHRA BKN006 BKN030CB=", {"OVC150", "BKN130", "SCT035"}},
    // Vertical visibility 200 ft should override overcast ceiling at 100 ft.
    {"METAR CYSB 010900Z 20007KT 1 1/2SM BR OVC001 VV002 15/15 A2982 RMK SF4DZ4 SLP101 DENSITY ALT 1600FT=", {"VV002"}},
    // \todo What about trailing ///s, should they be preserved or removed?
    {"METAR ESGT 010020Z AUTO VRB03KT 9999 FEW009/// BKN014/// BKN051/// 12/11 Q1012=", {"BKN051///", "BKN014///", "FEW009///"}}
  };
  // clang-format on

  for (const auto& [tac, expected] : cases)
  {
    const auto data{parse(tac)};
    BOOST_TEST(data.skyInfo == expected);
  }
}

BOOST_AUTO_TEST_CASE(test_status_color)
{
  // clang-format off
  const std::vector<std::pair<std::string, StatusColor>> cases{
    // Temporary drop of visibility to 4000 meters should be ignored.
    {"METAR LFPV 010000Z AUTO 19002KT 9999 SCT035 BKN130 OVC150 17/17 Q1018 TEMPO 4000 -SHRA BKN006 BKN030CB=", StatusColor::BLUE},
    // Visibility less than 1/4 statutory miles.
    {"METAR KLWB 010935Z AUTO 01003KT M1/4SM FG OVC001 10/10 A3018 RMK AO2=", StatusColor::RED},
    // CAVOK in trend (artificial).
    {"METAR KLWB 010935Z AUTO 01003KT M1/4SM FG OVC001 10/10 A3018 BECMG CAVOK RMK AO2=", StatusColor::RED},
    // Ceiling at 9800 ft.
    {"METAR CYHD 010000Z AUTO /////KT 9SM FEW066 OVC098 15/07 A2969 RMK WIND MISG SLP063 DENSITY ALT 2000FT=", StatusColor::BLUE},
    // Vertical visibility 200 ft.
    {"METAR CYZV 010000Z 07004KT 1/4SM R09/2000V2200FT/N FG VV002 07/07 A2993 RMK FG8 SLP139=", StatusColor::RED},
    // Vertical visibility 200 ft should override overcast ceiling at 100 ft.
    {"METAR CYSB 010900Z 20007KT 1 1/2SM BR OVC001 VV002 15/15 A2982 RMK SF4DZ4 SLP101 DENSITY ALT 1600FT=", StatusColor::ORANGE},
    // Visibility 5000 m, ceiling 400 ft.
    {"METAR EFHK 090720Z 15011KT 5000 -RA BKN004 12/12 Q0988 TEMPO 4000  BKN005=", StatusColor::YELLOW},
    // CAVOK.
    {"METAR OMSJ 010000Z 17009KT CAVOK 29/20 Q1003 NOSIG=", StatusColor::BLUE},
    // SKC.
    {"METAR KGYR 010047Z 27010KT 10SM SKC 36/M01 A2976=", StatusColor::BLUE},
    // No visibility.
    {"METAR EHDL 200355Z AUTO /////KT //// TS FG VV/// //////CB 19/18 Q1016 RERA=", StatusColor::NONE}
  };

  for (const auto& [tac, expected] : cases)
  {
    const auto data{parse(tac)};
    BOOST_TEST(data.statusColor == expected);
  }
}

BOOST_AUTO_TEST_CASE(test_temperatures)
{
  // clang-format off
  using Temperatures = std::pair<std::string, std::string>;
  const std::vector<std::pair<std::string, Temperatures>> cases{
    // Positive temperatures in [0..10[ range.
    {"METAR UBBQ 010000Z 16006KT 9999 BKN006 OVC016 02/00 Q1020 NOSIG RMK MT OBSC=", {"02", "00"}},
    // Positive temperatures with two digits.
    {"METAR LFPV 010000Z AUTO 19002KT 9999 SCT035 BKN130 OVC150 17/17 Q1018 TEMPO 4000 -SHRA BKN006 BKN030CB=", {"17", "17"}},
    // Negative temperatures with two digits.
    {"METAR EFHK 010150Z 34004KT 9999 BKN004 M22/M23 Q1034 TEMPO BKN006=", {"M22", "M23"}},
    // Negative temperatures in [-0..-10[ range.
    {"METAR LBPD 010000Z AUTO 26003KT 6000 NCD M03/M03 Q1029=", {"M03", "M03"}},
    // High-precision temperatures in the remark section should be ignored.
    {"METAR KMRF 010001Z AUTO 27010KT 10SM CLR 27/M04 A3004 RMK AO2 SLP121 T02721044 10294 20272 55009 $=", {"27", "M04"}},
    // No temperature information.
    {"METAR KBVI 122347Z MISGKT MISGSM MISG RMK AWOS UNA BVI TWR OPEN UNTIL FURTHER NOTICE=", {"", ""}},
    // Temperatures in trend should be ignored (artificial).
    {"METAR UBBQ 010000Z 16006KT 9999 BKN006 OVC016 Q1020 NOSIG TEMPO 02/00 RMK MT OBSC=", {"", ""}},
    // Temperatures in remarks should be ignored (artificial).
    {"METAR UBBQ 010000Z 16006KT 9999 BKN006 OVC016 Q1020 NOSIG RMK 02/00 MT OBSC=", {"", ""}}
  };
  // clang-format on

  for (const auto& [tac, temps] : cases)
  {
    const auto data{parse(tac)};
    BOOST_TEST(data.temp.air == temps.first);
    BOOST_TEST(data.temp.dewPoint == temps.second);
  }
}

BOOST_AUTO_TEST_CASE(test_visibility)
{
  // clang-format off
  const std::vector<std::pair<std::string, std::string>> cases{
    // Temporary drop of visibility to 4000 meters should be ignored.
    {"METAR LFPV 010000Z AUTO 19002KT 9999 SCT035 BKN130 OVC150 17/17 Q1018 TEMPO 4000 -SHRA BKN006 BKN030CB=", "9999"},
    // Visibility less than 1/4 statutory miles.
    {"METAR KLWB 010935Z AUTO 01003KT M1/4SM FG OVC001 10/10 A3018 RMK AO2=", "402"},
    // CAVOK.
    {"METAR ZMUB 010000Z VRB02MPS CAVOK M27/M30 Q1018 NOSIG RMK QFE655.9 73=", ""},
    // Temporary visibility should be ignored (artificial).
    {"METAR LIPX 282145Z 08002KT 24/18 Q1019 TEMPO 9999 RMK SKC VIS MIN 9999 BLU=", ""}
  };
  // clang-format on

  for (const auto& [tac, expected] : cases)
  {
    const auto data{parse(tac)};
    BOOST_TEST(data.visibility == expected);
  }
}

BOOST_AUTO_TEST_CASE(test_weather_info)
{
  // clang-format off
  const std::vector<std::pair<std::string, std::string>> cases{
    // Light drizzle and fog.
    {"METAR OITL 010000Z 07010KT 0500 R15/0600D -DZ FG BKN005 BKN025 13/13 Q1019=", "-DZ FG"},
    // Temporary light showers of rain should be ignored.
    {"METAR LFPV 010000Z AUTO 19002KT 9999 SCT035 BKN130 OVC150 17/17 Q1018 TEMPO 4000 -SHRA BKN006 BKN030CB=", ""}
  };
  // clang-format on

  for (const auto& [tac, expected] : cases)
  {
    const auto data{parse(tac)};
    BOOST_TEST(data.weatherInfo == expected);
  }
}

BOOST_AUTO_TEST_CASE(test_wind_gust)
{
  // clang-format off
  const std::vector<std::pair<std::string, std::string>> cases{
    // Wind gusts in knots.
    {"METAR MROC 010000Z 10012G22KT 9999 FEW035 SCT060 24/18 A2993 NOSIG =", "G22"},
    // Wind gusts in m/s.
    {"METAR USNN 010000Z 32003G08MPS 9999 SCT009 BKN023CB 09/08 Q0997 R03/290352 NOSIG RMK QFE744=", "G16"},
    // Temporary wind gusts should be ignored (artificial).
    {"METAR VRMG 010100Z 7000 -TSRA SCT016 FEW017CB BKN120 26/24 Q1012 RETS CB N,SW,W,NW,OVERHEAD TEMPO 23015G30KT 3000 TSRA=", ""},
    // No wind gusts.
    {"METAR LFPV 010000Z AUTO 19002KT 9999 SCT035 BKN130 OVC150 17/17 Q1018 TEMPO 4000 -SHRA BKN006 BKN030CB=", ""}
  };
  // clang-format on

  for (const auto& [tac, expected] : cases)
  {
    const auto data{parse(tac)};
    BOOST_TEST(data.wind.gust == expected);
  }
}

// clang-format off
/*
BOOST_AUTO_TEST_CASE(test_draw)
{
  struct Station
  {
    double lon, lat;
    int x, y;
    std::string metar;
  };

  // clang-format off
  const std::vector<Station> stations{
      {8.840700, 44.41200, 200, 400, "METAR LIMJ 140650Z 03004KT 350V050 CAVOK 10/06 Q1018"},
      {-6.21580, 54.65750, 100, 300, "METAR EGAA 140650Z AUTO 22013KT 9999 BKN009 OVC012 12/10 Q1008"},
      {24.84680, 67.70100, 400, 50,  "METAR EFKT 140650Z AUTO VRB01KT 9999 -SHSN BKN022 M21/M23 Q1019"},
      {14.50420, 63.19350, 300, 100, "METAR ESNZ 140720Z 09008KT 9999 -SN FEW002 OVC005 M07/M08 Q1013"},
      {13.76780, 51.13410, 300, 250, "METAR EDDC 140720Z AUTO 30003KT 270V330 2700 -SN BR BKN002 BKN006 BKN030 00/M00 Q1018 TEMPO 2500 SN BKN005"},
      {11.14610, 64.83830, 175, 125, "METAR ENRM 141320Z 13015G25KT 090V170 9999 BKN030 M01/M07 Q1008"}
  };
  // clang-format on

  const Fmi::CoordinateTransformation ct{Fmi::SpatialReference{"WGS84"},
                                         Fmi::SpatialReference{"EPSG:3995"}};
  CTPP::CDT cdt(CTPP::CDT::HASH_VAL);
  cdt["width"] = 500;
  cdt["height"] = 500;
  cdt["start"] = "<g";
  cdt["end"] = "</g>";
  cdt["views"] = CTPP::CDT(CTPP::CDT::ARRAY_VAL);
  cdt["css"]["metar"] =
      ".MetarText	{ font-family: sans-serif; font-size: 16px; fill: black }\n"
      ".MetarStatus	{ stroke: black; stroke-width: 0.5px }\n"
      ".BarbLine { stroke: black; fill: none; stroke-width: 0.8px }\n"
      ".BarbFill { stroke: none; fill: black; stroke-width: 0.8px }\n";
  std::set<std::string> symbols;
  for (const auto& station : stations)
  {
    auto view{CTPP::CDT(CTPP::CDT::HASH_VAL)};
    view["start"] = "<g";
    view["end"] = "</g>";
    view["attributes"]["transform"] = fmt::format("translate({:d} {:d})", station.x, station.y);
    const auto data{parse(station.metar)};
    const auto drawing{draw(data, ct, station.lon, station.lat)};
    view["layers"] = drawing.cdt;
    cdt["views"].PushBack(view);
    if (!drawing.windBarb.empty())
    {
      symbols.insert(drawing.windBarb);
    }
  }
  const std::filesystem::path dir{"test/dali/customers/test/symbols"};
  for (const auto& symbol : symbols)
  {
    std::ifstream in{dir / symbol};
    cdt["includes"][symbol] = std::string(std::istreambuf_iterator<char>(in), {});
  }

  Fmi::TemplateFactory factory;
  std::string svg, log;
  auto fmt{factory.get("tmpl/svg.c2t")};
  if (fmt)
  {
    fmt->process(cdt, svg, log);
  }
  std::ofstream ofs{"metartest.svg"};
  ofs << svg;
}
*/

BOOST_AUTO_TEST_SUITE_END()
