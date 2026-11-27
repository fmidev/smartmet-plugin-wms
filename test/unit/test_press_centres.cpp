// ======================================================================
// Unit tests for the pressure centre analysis of the press centres layer
// (method "persistence") on synthetic fields.
//
// Run with: make test
// ======================================================================

#define BOOST_TEST_MODULE PressCentresTest
#include <boost/test/unit_test.hpp>

#include "press/PressureCentres.h"

#include <macgyver/Exception.h>
#include <cmath>
#include <functional>
#include <limits>

using namespace SmartMet::Plugin::Dali::Press;

namespace
{
using Field = std::function<double(int t, int i, int j)>;

// A regular lon-lat grid (about 11 km cells at 58N) with hourly (or given) time steps
class Synthetic : public CentresData
{
 public:
  Synthetic(int nx,
            int ny,
            int nt,
            Field f,
            double lon0 = 10,
            double dlon = 0.2,
            double lat0 = 55,
            double dlat = 0.1,
            double step = 1)
      : nx_(nx),
        ny_(ny),
        nt_(nt),
        f_(std::move(f)),
        lon0_(lon0),
        dlon_(dlon),
        lat0_(lat0),
        dlat_(dlat),
        step_(step)
  {
  }
  int width() const override { return nx_; }
  int height() const override { return ny_; }
  int times() const override { return nt_; }
  double hours(int t) const override { return t * step_; }
  float value(int t, int i, int j) const override { return static_cast<float>(f_(t, i, j)); }
  void lonlat(int i, int j, double& lon, double& lat) const override
  {
    lon = lon0_ + i * dlon_;
    if (lon >= 180)
      lon -= 360;
    lat = lat0_ + j * dlat_;
  }

 private:
  int nx_, ny_, nt_;
  Field f_;
  double lon0_, dlon_, lat0_, dlat_, step_;
};

double gauss(double i, double j, double ci, double cj, double sigma)
{
  return std::exp(-((i - ci) * (i - ci) + (j - cj) * (j - cj)) / (2 * sigma * sigma));
}

int countKind(const CentresAnalysis& a, int t, bool is_max)
{
  int n = 0;
  for (const auto& c : a.centres[t])
    n += (c.is_max == is_max);
  return n;
}

// A low of the given minimum on a flat background, centred at (30,30) of a 60x60 grid
Field lowField(double background, std::function<double(int)> minimum)
{
  return [=](int t, int i, int j)
  { return background - (background - minimum(t)) * gauss(i, j, 30, 30, 8); };
}
}  // namespace

BOOST_AUTO_TEST_CASE(deep_low_kept)
{
  Synthetic data(60, 60, 24, lowField(1012, [](int) { return 990; }));
  PersistenceSettings p;
  const auto a = analysePressureCentres(data, p, {}, true);
  BOOST_REQUIRE_EQUAL(a.centres.size(), 24u);
  for (int t = 0; t < 24; t++)
  {
    BOOST_REQUIRE_EQUAL(a.centres[t].size(), 1u);
    const auto& c = a.centres[t][0];
    BOOST_CHECK(!c.is_max);
    BOOST_CHECK_EQUAL(c.i, 30);
    BOOST_CHECK_EQUAL(c.j, 30);
    BOOST_CHECK_CLOSE(c.value, 990.0, 1e-4);
    BOOST_CHECK_GT(c.depth, 20.0);
  }
  BOOST_CHECK_EQUAL(a.statistics.tracks, 1u);
  BOOST_CHECK(!a.statistics.wrap);
  // A coarse sample and small refinement windows: far less than the whole data is read
  BOOST_CHECK_LT(a.statistics.cells_read, a.statistics.cells / 4);
  BOOST_CHECK_GE(a.statistics.values_read, a.statistics.cells_read);
  // Without counting no cells are counted, the values read are
  const auto b = analysePressureCentres(data, p);
  BOOST_CHECK_EQUAL(b.statistics.cells_read, 0u);
  BOOST_CHECK_EQUAL(b.statistics.values_read, a.statistics.values_read);
}

BOOST_AUTO_TEST_CASE(shallow_noise_dropped)
{
  // A gradient with 1 hPa bumps: many local extrema, none deep enough
  Synthetic data(
      60,
      60,
      24,
      [](int t, int i, int j)
      { return 1000 + 0.3 * i + 0.5 * std::sin(i * 0.9 + t * 0.2) * std::cos(j * 0.8 - t * 0.1); });
  const auto a = analysePressureCentres(data, PersistenceSettings{});
  for (int t = 0; t < 24; t++)
    BOOST_CHECK_EQUAL(a.centres[t].size(), 0u);
}

BOOST_AUTO_TEST_CASE(edge_low_dropped)
{
  // A deep low centred on the grid edge has no closed isobar inside the data
  Synthetic data(60, 60, 12, [](int, int i, int j) { return 1012 - 22 * gauss(i, j, 0, 30, 8); });
  const auto a = analysePressureCentres(data, PersistenceSettings{});
  for (int t = 0; t < 12; t++)
    BOOST_CHECK_EQUAL(a.centres[t].size(), 0u);
}

BOOST_AUTO_TEST_CASE(missing_values_are_edges)
{
  // The same low inside the grid but next to a missing frame: the missing cells are an edge
  Synthetic data(60,
                 60,
                 12,
                 [](int, int i, int j)
                 {
                   if (i < 20)
                     return std::numeric_limits<double>::quiet_NaN();
                   return 1012 - 22 * gauss(i, j, 21, 30, 8);
                 });
  const auto a = analysePressureCentres(data, PersistenceSettings{});
  for (int t = 0; t < 12; t++)
    BOOST_CHECK_EQUAL(a.centres[t].size(), 0u);
}

BOOST_AUTO_TEST_CASE(high_and_low)
{
  Synthetic data(80,
                 60,
                 12,
                 [](int, int i, int j)
                 { return 1010 + 20 * gauss(i, j, 20, 30, 8) - 20 * gauss(i, j, 60, 30, 8); });
  const auto a = analysePressureCentres(data, PersistenceSettings{});
  for (int t = 0; t < 12; t++)
  {
    BOOST_REQUIRE_EQUAL(a.centres[t].size(), 2u);
    BOOST_CHECK_EQUAL(countKind(a, t, true), 1);
    BOOST_CHECK_EQUAL(countKind(a, t, false), 1);
    for (const auto& c : a.centres[t])
    {
      BOOST_CHECK_EQUAL(c.i, c.is_max ? 20 : 60);
      BOOST_CHECK_EQUAL(c.j, 30);
    }
  }
}

BOOST_AUTO_TEST_CASE(flat_high_letter_steady)
{
  // A flat-topped high with two bumps 18 cells apart whose top alternates every hour: the
  // extremum jumps 200 km each step, the letter stays put
  Synthetic data(80,
                 60,
                 24,
                 [](int t, int i, int j)
                 {
                   const double a = (t % 2 == 0 ? 0.15 : -0.15);
                   return 1001 + (20 + a) * gauss(i, j, 31, 30, 8) +
                          (20 - a) * gauss(i, j, 49, 30, 8);
                 });
  const auto a = analysePressureCentres(data, PersistenceSettings{});
  int prev = -1;
  for (int t = 0; t < 24; t++)
  {
    BOOST_REQUIRE_EQUAL(a.centres[t].size(), 1u);
    const auto& c = a.centres[t][0];
    BOOST_CHECK(c.is_max);
    // Within the plateau, between the bumps
    BOOST_CHECK_GE(c.i, 31);
    BOOST_CHECK_LE(c.i, 49);
    if (prev >= 0)
      BOOST_CHECK_LE(std::abs(c.i - prev), 2);
    prev = c.i;
  }
  BOOST_CHECK_EQUAL(a.statistics.tracks, 1u);
}

BOOST_AUTO_TEST_CASE(one_system_one_letter)
{
  // One flat high with two tops 20 cells (240 km) apart through a col 2.4 hPa below them (less
  // than min_depth, more than keep_depth); the higher top swaps at hour 12 (as in a
  // production chart of a Norwegian high). Each top is a strong centre half of the time, so hysteresis used to keep the
  // weaker top as a second letter.
  Field f = [](int t, int i, int j)
  {
    const double a = (t < 12 ? 0.2 : -0.2);
    return 1028 + (4.75 + a) * gauss(i, j, 25, 30, 6) + (4.75 - a) * gauss(i, j, 45, 30, 6);
  };
  Synthetic data(70, 60, 24, f);
  const auto a = analysePressureCentres(data, PersistenceSettings{});
  for (int t = 0; t < 24; t++)
    BOOST_CHECK_EQUAL(countKind(a, t, true), 1);
  BOOST_CHECK_GT(a.statistics.merged_dropped, 0u);

  // Without the merge rule the second top is drawn as well
  PersistenceSettings nomerge;
  nomerge.merge = 0;
  const auto b = analysePressureCentres(data, nomerge);
  int two = 0;
  for (int t = 0; t < 24; t++)
    two += (countKind(b, t, true) == 2);
  BOOST_CHECK_GT(two, 0);

  // Two highs 22 cells (260 km) apart with a col 8 hPa deep are two systems
  Synthetic separate(70,
                     60,
                     24,
                     [](int, int i, int j)
                     { return 1010 + 10 * gauss(i, j, 24, 30, 5) + 10 * gauss(i, j, 46, 30, 5); });
  const auto c = analysePressureCentres(separate, PersistenceSettings{});
  for (int t = 0; t < 24; t++)
    BOOST_CHECK_EQUAL(countKind(c, t, true), 2);
  BOOST_CHECK_EQUAL(c.statistics.merged_dropped, 0u);
}

BOOST_AUTO_TEST_CASE(track_hysteresis)
{
  // Depth 8 hPa, every third hour only 2 hPa (above keep_depth 1.8, the 1010 isobar still
  // closes): shown throughout
  Synthetic kept(60, 60, 24, lowField(1011, [](int t) { return t % 3 == 1 ? 1009 : 1003; }));
  const auto a = analysePressureCentres(kept, PersistenceSettings{});
  for (int t = 0; t < 24; t++)
    BOOST_CHECK_EQUAL(a.centres[t].size(), 1u);

  // Never deeper than 2.5 hPa: never shown although a 1005 isobar closes
  Synthetic weak(60, 60, 24, lowField(1006.5, [](int) { return 1004; }));
  const auto b = analysePressureCentres(weak, PersistenceSettings{});
  for (int t = 0; t < 24; t++)
    BOOST_CHECK_EQUAL(b.centres[t].size(), 0u);

  // Too shallow for a tracked centre at hour 10 (1 hPa < keep_depth): the track breaks there
  Synthetic broken(60, 60, 24, lowField(1009, [](int t) { return t == 10 ? 1008 : 1003; }));
  const auto c = analysePressureCentres(broken, PersistenceSettings{});
  BOOST_CHECK_EQUAL(c.centres[10].size(), 0u);
  BOOST_CHECK_EQUAL(c.centres[9].size(), 1u);
  BOOST_CHECK_EQUAL(c.centres[11].size(), 1u);
  BOOST_CHECK_EQUAL(c.statistics.tracks, 2u);
}

BOOST_AUTO_TEST_CASE(minimum_lifetime)
{
  // A deep low for 3 hours in the middle of the data: a flash, dropped
  Synthetic flash(
      60, 60, 24, lowField(1012, [](int t) { return (t >= 10 && t < 13) ? 990 : 1011.9; }));
  const auto a = analysePressureCentres(flash, PersistenceSettings{});
  for (int t = 0; t < 24; t++)
    BOOST_CHECK_EQUAL(a.centres[t].size(), 0u);

  // The same at the start of the data is kept (it may have lived before)
  Synthetic start(60, 60, 24, lowField(1012, [](int t) { return t < 3 ? 990 : 1011.9; }));
  const auto b = analysePressureCentres(start, PersistenceSettings{});
  for (int t = 0; t < 3; t++)
    BOOST_CHECK_EQUAL(b.centres[t].size(), 1u);
  BOOST_CHECK_EQUAL(b.centres[3].size(), 0u);

  // With 3-hourly data 4 steps make 12 hours
  Synthetic three(60,
                  60,
                  12,
                  lowField(1012, [](int t) { return (t >= 4 && t < 8) ? 990 : 1011.9; }),
                  10,
                  0.2,
                  55,
                  0.1,
                  3);
  const auto c = analysePressureCentres(three, PersistenceSettings{});
  for (int t = 4; t < 8; t++)
    BOOST_CHECK_EQUAL(c.centres[t].size(), 1u);
}

BOOST_AUTO_TEST_CASE(single_time)
{
  // Data of one time: a deep low with a closed isobar is drawn on its own merits
  Synthetic one(60, 60, 1, lowField(1012, [](int) { return 995; }));
  const auto a = analysePressureCentres(one, PersistenceSettings{});
  BOOST_REQUIRE_EQUAL(a.centres.size(), 1u);
  BOOST_CHECK_EQUAL(a.centres[0].size(), 1u);

  // ... but not one only deep enough for a tracked centre (no hysteresis without a track)
  Synthetic weak(60, 60, 1, lowField(1011, [](int) { return 1008.5; }));
  BOOST_CHECK_EQUAL(analysePressureCentres(weak, PersistenceSettings{}).centres[0].size(), 0u);

  // ... nor one without a strictly closed isobar (the slack is for tracked centres)
  Synthetic open(60, 60, 1, lowField(1009, [](int) { return 1005.2; }));
  BOOST_CHECK_EQUAL(analysePressureCentres(open, PersistenceSettings{}).centres[0].size(), 0u);

  // A low formed at the last time of the data is drawn there; the same one time in the middle
  // of the data is a flash
  Synthetic last(60, 60, 12, lowField(1012, [](int t) { return t == 11 ? 995 : 1011.9; }));
  const auto b = analysePressureCentres(last, PersistenceSettings{});
  BOOST_CHECK_EQUAL(b.centres[11].size(), 1u);
  Synthetic middle(60, 60, 12, lowField(1012, [](int t) { return t == 5 ? 995 : 1011.9; }));
  const auto c = analysePressureCentres(middle, PersistenceSettings{});
  for (int t = 0; t < 12; t++)
    BOOST_CHECK_EQUAL(c.centres[t].size(), 0u);
}

BOOST_AUTO_TEST_CASE(isobar_slack_and_hold)
{
  // Depth 5 with the 1005 isobar closed, except at hour 15 the minimum 1005.2 sits just above
  // the level and no drawn isobar closes (depth still 3.8)
  auto field = lowField(1009, [](int t) { return t == 15 ? 1005.2 : 1004; });
  Synthetic data(60, 60, 30, field);

  PersistenceSettings strict;
  strict.slack = 0;
  strict.hold = 0;
  const auto a = analysePressureCentres(data, strict);
  BOOST_CHECK_EQUAL(a.centres[15].size(), 0u);
  BOOST_CHECK_EQUAL(a.centres[14].size(), 1u);
  BOOST_CHECK_EQUAL(a.centres[16].size(), 1u);

  // The default slack 1 hPa: within 1 hPa of closing counts
  const auto b = analysePressureCentres(data, PersistenceSettings{});
  BOOST_CHECK_EQUAL(b.centres[15].size(), 1u);
  BOOST_CHECK_EQUAL(b.statistics.tracks, 1u);

  // No slack, but a hold of one step bridges the gap
  PersistenceSettings hold = strict;
  hold.hold = 1;
  const auto c = analysePressureCentres(data, hold);
  BOOST_CHECK_EQUAL(c.centres[15].size(), 1u);
  BOOST_CHECK_EQUAL(c.statistics.tracks, 1u);
}

BOOST_AUTO_TEST_CASE(terrain_mask)
{
  Synthetic data(60, 60, 12, lowField(1012, [](int) { return 995; }));
  // The low at (30,30) = 16E 58N is on a mountain, the rest is low land
  HeightFunction height = [](double lon, double lat)
  { return (std::abs(lon - 16) < 0.5 && std::abs(lat - 58) < 0.3) ? 2000.0 : 100.0; };

  const auto a = analysePressureCentres(data, PersistenceSettings{}, height);
  for (int t = 0; t < 12; t++)
    BOOST_CHECK_EQUAL(a.centres[t].size(), 0u);
  BOOST_CHECK_GT(a.statistics.terrain_dropped, 0u);

  // A higher cut-off keeps it
  PersistenceSettings high;
  high.max_height = 2500;
  const auto b = analysePressureCentres(data, high, height);
  BOOST_CHECK_EQUAL(b.centres[0].size(), 1u);

  // No mask
  PersistenceSettings off;
  off.max_height.reset();
  const auto c = analysePressureCentres(data, off, height);
  BOOST_CHECK_EQUAL(c.centres[0].size(), 1u);

  // Unknown height (no DEM there): no mask
  const auto d = analysePressureCentres(data,
                                        PersistenceSettings{},
                                        [](double, double)
                                        { return std::numeric_limits<double>::quiet_NaN(); });
  BOOST_CHECK_EQUAL(d.centres[0].size(), 1u);
}

BOOST_AUTO_TEST_CASE(moving_low_tracked)
{
  // A low moving 30 km/h east: one track, the letter follows the minimum
  Synthetic data(100,
                 60,
                 24,
                 [](int t, int i, int j) { return 1010 - 20 * gauss(i, j, 20 + 2.6 * t, 30, 8); });
  const auto a = analysePressureCentres(data, PersistenceSettings{});
  BOOST_CHECK_EQUAL(a.statistics.tracks, 1u);
  for (int t = 0; t < 24; t++)
  {
    BOOST_REQUIRE_EQUAL(a.centres[t].size(), 1u);
    BOOST_CHECK_LE(std::abs(a.centres[t][0].i - (20 + 2.6 * t)), 1.5);
  }
}

BOOST_AUTO_TEST_CASE(global_grid_wraps)
{
  // A global 5 degree grid, a low centred on column 0 at 45N and a high at 180E 40S: columns
  // wrap, so the low is not at an edge. The pole rows are not edges either.
  Synthetic data(
      72,
      37,
      6,
      [](int, int i, int j)
      {
        const double di = std::min(i, 72 - i);
        return 1012 - 25 * gauss(di, j, 0, 27, 2.5) + 20 * gauss(i, j, 36, 10, 2.5);
      },
      0,
      5,
      -90,
      5);
  const auto a = analysePressureCentres(data, PersistenceSettings{});
  BOOST_CHECK(a.statistics.wrap);
  for (int t = 0; t < 6; t++)
  {
    BOOST_REQUIRE_EQUAL(a.centres[t].size(), 2u);
    // Row-major order: the high (row 10) first
    BOOST_CHECK(a.centres[t][0].is_max);
    BOOST_CHECK_EQUAL(a.centres[t][0].i, 36);
    BOOST_CHECK_EQUAL(a.centres[t][0].j, 10);
    BOOST_CHECK(!a.centres[t][1].is_max);
    BOOST_CHECK_EQUAL(a.centres[t][1].i, 0);
    BOOST_CHECK_EQUAL(a.centres[t][1].j, 27);
  }
}

BOOST_AUTO_TEST_CASE(settings_hash)
{
  PersistenceSettings a;
  PersistenceSettings b;
  BOOST_CHECK_EQUAL(a.hash_value(), b.hash_value());
  b.slack = 0;
  BOOST_CHECK_NE(a.hash_value(), b.hash_value());
  b = a;
  b.max_height.reset();
  BOOST_CHECK_NE(a.hash_value(), b.hash_value());
  // The default keep_depth equals an explicit 0.6 * min_depth
  b = a;
  b.keep_depth = 0.6 * b.min_depth;
  BOOST_CHECK_EQUAL(a.hash_value(), b.hash_value());
}

BOOST_AUTO_TEST_CASE(bad_settings_throw)
{
  Synthetic data(10, 10, 1, [](int, int, int) { return 1000.0; });
  PersistenceSettings p;
  p.interval = 0;
  BOOST_CHECK_THROW(analysePressureCentres(data, p), Fmi::Exception);
  p.interval = 0.001;
  BOOST_CHECK_THROW(analysePressureCentres(data, p), Fmi::Exception);
  p.interval = 0.01;
  BOOST_CHECK_NO_THROW(analysePressureCentres(data, p));
  p = PersistenceSettings{};
  p.coarse = 0;
  BOOST_CHECK_THROW(analysePressureCentres(data, p), Fmi::Exception);
}
