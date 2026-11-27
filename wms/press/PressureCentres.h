// ======================================================================
/*!
 * \brief Pressure centres by merge-tree persistence over a whole data set
 *
 * The analysis of the press centres layer method "persistence": every time of
 * a data set is analysed together, so that the highs and lows of an animation
 * do not flicker or jump. Per time a union-find sweep on a coarse sample of
 * the grid gives each minimum (maximum) its persistence, the depth to the
 * saddle where it merges with a deeper centre or reaches the edge of the data.
 * A centre needs that depth and a closed drawn isobar (a multiple of the
 * isobar interval between the extremum and the saddle). The centres are then
 * tracked in time (hysteresis, minimum lifetime, isobar slack and hold) and
 * the letter is placed on the plateau of the extremum, smoothed in time.
 *
 * See docs/press-layers.md section 14 and
 * docs/superpowers/specs/2026-11-26-pressure-centres-design.md.
 */
// ======================================================================

#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
// Access to the data set being analysed
class CentresData
{
 public:
  virtual ~CentresData() = default;
  virtual int width() const = 0;   // grid columns (i)
  virtual int height() const = 0;  // grid rows (j)
  virtual int times() const = 0;
  // Valid time of a time index in hours from any fixed epoch, increasing
  virtual double hours(int theTime) const = 0;
  // The value, NaN if missing
  virtual float value(int theTime, int theI, int theJ) const = 0;
  // Geographic coordinates of a grid point (longitude, latitude)
  virtual void lonlat(int theI, int theJ, double& theLon, double& theLat) const = 0;
};

// Terrain height in metres at a point, NaN if unknown
using HeightFunction = std::function<double(double theLon, double theLat)>;

struct PersistenceSettings
{
  double interval = 5;               // drawn isobar interval
  double min_depth = 3;              // depth of a new centre
  std::optional<double> keep_depth;  // depth of a tracked centre, default 0.6 * min_depth
  int coarse = 4;                    // coarse block size in grid cells
  bool minmax = false;               // coarse value: false = one sample, true = block min/max
  double slack = 1;                  // closed-isobar slack
  int hold = 1;                      // hidden steps bridged inside a track
  std::optional<double> max_height = 1000;  // terrain cut-off in metres, none = no mask
  double speed = 100;                       // tracking speed limit, km/h
  double cluster = 300;                     // cluster link distance, km
  double merge = 600;    // a shallow second top within this of a deeper centre is not drawn, km
  double min_life = 12;  // minimum lifetime, hours (and always 2 steps)
  double plateau = 1;    // plateau depth of the letter position
  double seed = 0.5;     // the previous position is kept within this of the extremum
  int smooth = 0;        // smoothing window in steps, 0 = 5 (3 for >= 3 h steps)

  double keepDepth() const { return keep_depth ? *keep_depth : 0.6 * min_depth; }
  std::size_t hash_value() const;
};

struct PressureCentre
{
  int i = 0;        // grid column of the letter
  int j = 0;        // grid row of the letter
  float value = 0;  // the value at the letter
  bool is_max = false;
  int track = 0;    // track identifier
  float depth = 0;  // persistence of the centre at this time
};

struct CentresStatistics
{
  double seconds = 0;           // analysis wall time
  std::size_t cells = 0;        // grid cells of all times
  std::size_t values_read = 0;  // grid values read, repeats included
  std::size_t cells_read = 0;   // distinct grid cells read, only with theCountCells
  std::size_t candidates = 0;   // centre candidates of all times
  std::size_t terrain_dropped = 0;
  std::size_t merged_dropped = 0;  // second tops of one system
  std::size_t tracks = 0;
  bool wrap = false;  // global grid, columns wrap around
};

struct CentresAnalysis
{
  std::vector<std::vector<PressureCentre>> centres;  // per time index, in row-major order
  CentresStatistics statistics;
};

// Analyse all times of the data. theHeight may be empty (no terrain mask). theCountCells counts
// the distinct cells read (statistics.cells_read) at the cost of one bit per cell and time.
// The interval must be at least 0.01 and the coarse block at least 1, else throws.
CentresAnalysis analysePressureCentres(const CentresData& theData,
                                       const PersistenceSettings& theSettings,
                                       const HeightFunction& theHeight = {},
                                       bool theCountCells = false);

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
