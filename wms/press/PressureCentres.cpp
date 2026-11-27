#include "press/PressureCentres.h"
#include <macgyver/Exception.h>
#include <macgyver/Hash.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <unordered_set>

namespace SmartMet
{
namespace Plugin
{
namespace Dali
{
namespace Press
{
namespace
{
// Smallest isobar interval
constexpr double kMinInterval = 0.01;

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();

// Candidates failing the closed-isobar rule by up to this much (or the slack, if larger) stay
// members of a track, so that the slack and hold rules can bridge them
constexpr double kGhostSlack = 2.5;

// Steepest-descent steps when refining an extremum
constexpr int kClimbSteps = 200;

double haversine(double lon1, double lat1, double lon2, double lat2)
{
  constexpr double r = 6371.0;
  constexpr double rad = M_PI / 180.0;
  const double dlat = (lat2 - lat1) * rad;
  const double dlon = (lon2 - lon1) * rad;
  const double a =
      std::sin(dlat / 2) * std::sin(dlat / 2) +
      std::cos(lat1 * rad) * std::cos(lat2 * rad) * std::sin(dlon / 2) * std::sin(dlon / 2);
  return 2 * r * std::asin(std::min(1.0, std::sqrt(a)));
}

// Number of multiples of L strictly between a and b (a <= b), 64-bit so that small intervals of
// large values do not overflow
int levelsBetween(double a, double b, double L)
{
  const auto kmin = static_cast<long long>(std::floor(a / L + 1e-9)) + 1;
  const auto kmax = static_cast<long long>(std::ceil(b / L - 1e-9)) - 1;
  return static_cast<int>(std::min<long long>(std::max<long long>(0, kmax - kmin + 1), 1000000));
}

// The grid with wrap-around, closed pole rows, distances and read accounting
class Grid
{
 public:
  Grid(const CentresData& theData, bool theCountCells)
      : data(theData), nx(theData.width()), ny(theData.height()), T(theData.times())
  {
    W = nx;
    detectWrap();
    if (theCountCells)
      touched.resize(T);
  }

  const CentresData& data;
  int nx;
  int ny;
  int T;
  int W;  // distinct columns (nx, or nx - 1 if the last column repeats the first)
  bool wrap = false;
  bool closed_bottom = false;  // row 0 is a pole row of a global grid
  bool closed_top = false;     // row ny-1 is a pole row of a global grid

  // Distinct cells read per time, only when asked (tests, measurements): T x W x ny bits
  std::vector<std::vector<std::uint64_t>> touched;
  std::size_t reads = 0;  // values read, repeats included

  // Normalize a column, false if outside the grid
  bool column(int& i) const
  {
    if (i >= 0 && i < W)
      return true;
    if (!wrap)
      return false;
    i = ((i % W) + W) % W;
    return true;
  }

  // Signed column difference a - b, the shorter way round on a global grid
  int columnDelta(int a, int b) const
  {
    int d = a - b;
    if (wrap)
    {
      if (d > W / 2)
        d -= W;
      else if (d < -W / 2)
        d += W;
    }
    return d;
  }

  float value(int t, int i, int j)
  {
    reads++;
    if (!touched.empty())
    {
      auto& bits = touched[t];
      if (bits.empty())
        bits.assign((static_cast<std::size_t>(W) * ny + 63) / 64, 0);
      const std::size_t k = static_cast<std::size_t>(j) * W + i;
      bits[k / 64] |= (std::uint64_t{1} << (k % 64));
    }
    return data.value(t, i, j);
  }

  void lonlat(int i, int j, double& lon, double& lat) const { data.lonlat(i, j, lon, lat); }

  double distance(int i1, int j1, int i2, int j2) const
  {
    double lon1 = 0;
    double lat1 = 0;
    double lon2 = 0;
    double lat2 = 0;
    data.lonlat(i1, j1, lon1, lat1);
    data.lonlat(i2, j2, lon2, lat2);
    return haversine(lon1, lat1, lon2, lat2);
  }

  // Cell size in km along the columns and the rows at a point
  void cellSize(int i, int j, double& dx, double& dy) const
  {
    int i2 = i + 1;
    if (!column(i2))
      i2 = i - 1;
    const int j2 = (j + 1 < ny ? j + 1 : j - 1);
    dx = (nx > 1 ? distance(i, j, i2, j) : 1.0);
    dy = (ny > 1 ? distance(i, j, i, j2) : 1.0);
    // Near a pole the column spacing vanishes
    dx = std::max(dx, 1e-3);
    dy = std::max(dy, 1e-3);
  }

  // A distance in km as a window half width in cells at a point
  int cells(double km, int i, int j) const
  {
    double dx = 0;
    double dy = 0;
    cellSize(i, j, dx, dy);
    const double r = std::ceil(km / std::min(dx, dy));
    return static_cast<int>(std::min<double>(r, std::max(W, ny)));
  }

  std::size_t cellsRead() const
  {
    std::size_t n = 0;
    for (const auto& bits : touched)
      for (auto b : bits)
        n += static_cast<std::size_t>(__builtin_popcountll(b));
    return n;
  }

 private:
  void detectWrap()
  {
    if (nx < 4 || ny < 1)
      return;
    // The column after the last one (or the last one itself) coincides with the first one on
    // every tested row. Distances work for rotated grids too.
    bool next = true;
    bool same = true;
    for (int j : {ny / 4, ny / 2, (3 * ny) / 4})
    {
      const double step = distance(0, j, 1, j);
      const double gap = distance(nx - 1, j, 0, j);
      if (step <= 0)
        return;
      next = next && std::abs(gap - step) < 0.01 * step;
      same = same && gap < 0.01 * step;
    }
    if (same)
    {
      wrap = true;
      W = nx - 1;
    }
    else if (next)
      wrap = true;
    if (!wrap)
      return;
    auto pole = [this](int j)
    {
      double lon = 0;
      double lat1 = 0;
      double lat2 = 0;
      data.lonlat(0, j, lon, lat1);
      data.lonlat(W / 2, j, lon, lat2);
      return std::abs(lat1) > 85 && std::abs(lat2) > 85;
    };
    closed_bottom = pole(0);
    closed_top = pole(ny - 1);
  }
};

struct Candidate
{
  int t = 0;
  int kind = 0;  // 0 low, 1 high
  int i = 0;
  int j = 0;
  double g = 0;    // signed value at the extremum (value for lows, -value for highs)
  double sad = 0;  // signed saddle
  double pers = 0;
  int nlev = 0;   // drawn levels strictly between the extremum and the saddle
  int nlevK = 0;  // the same with the slack
  double lon = 0;
  double lat = 0;
};

class Analyser
{
 public:
  Analyser(const CentresData& theData,
           bool theCountCells,
           const PersistenceSettings& theSettings,
           const HeightFunction& theHeight)
      : grid(theData, theCountCells), p(theSettings), height(theHeight)
  {
  }

  CentresAnalysis run();

 private:
  Grid grid;
  const PersistenceSettings& p;
  const HeightFunction& height;
  std::map<std::size_t, double> elevations;  // cell -> terrain height
  std::size_t terrain_dropped = 0;
  std::size_t merged_dropped = 0;

  double signedValue(int t, int s, int i, int j)
  {
    const float v = grid.value(t, i, j);
    return std::isnan(v) ? std::numeric_limits<double>::quiet_NaN() : s * static_cast<double>(v);
  }

  void climb(int t, int s, int& i, int& j, int maxsteps = kClimbSteps);
  bool flood(
      int t, int s, int si, int sj, double level, int R, std::vector<int>* cells, int target = -1);
  double elevation(int i, int j);
  void candidates(int t, std::vector<Candidate>& out);
};

void Analyser::climb(int t, int s, int& i, int& j, int maxsteps)
{
  for (int k = 0; k < maxsteps; k++)
  {
    double best = signedValue(t, s, i, j);
    if (std::isnan(best))
      return;
    int bi = i;
    int bj = j;
    for (int dj = -1; dj <= 1; dj++)
      for (int di = -1; di <= 1; di++)
      {
        int ii = i + di;
        const int jj = j + dj;
        if ((di == 0 && dj == 0) || jj < 0 || jj >= grid.ny || !grid.column(ii))
          continue;
        const double w = signedValue(t, s, ii, jj);
        if (!std::isnan(w) && w < best)
        {
          best = w;
          bi = ii;
          bj = jj;
        }
      }
    if (bi == i && bj == j)
      return;
    i = bi;
    j = bj;
  }
}

// Flood fill of {signed value <= level} from the seed within a window of R cells. Returns true
// if the target cell (j * W + i) was reached; stops there if cells is null.
bool Analyser::flood(
    int t, int s, int si, int sj, double level, int R, std::vector<int>* cells, int target)
{
  const int W = grid.W;
  if (cells != nullptr)
    cells->clear();
  // The fill stays within the window of R cells: a local visited set, not a grid-sized array
  std::unordered_set<int> visited{sj * W + si};
  std::vector<int> stack{sj * W + si};
  bool found = false;
  while (!stack.empty())
  {
    const int k = stack.back();
    stack.pop_back();
    if (k == target)
    {
      found = true;
      if (cells == nullptr)
        return true;
    }
    if (cells != nullptr)
      cells->push_back(k);
    const int i = k % W;
    const int j = k / W;
    for (int dj = -1; dj <= 1; dj++)
      for (int di = -1; di <= 1; di++)
      {
        int ii = i + di;
        const int jj = j + dj;
        if (jj < 0 || jj >= grid.ny || !grid.column(ii) || std::abs(jj - sj) > R ||
            std::abs(grid.columnDelta(ii, si)) > R)
          continue;
        const int k2 = jj * W + ii;
        if (visited.count(k2) > 0)
          continue;
        const double w = signedValue(t, s, ii, jj);
        if (!std::isnan(w) && w <= level)
        {
          visited.insert(k2);
          stack.push_back(k2);
        }
      }
  }
  return found;
}

// Mean terrain height of a grid cell: the centre and the 8 half-way points to the neighbours
double Analyser::elevation(int i, int j)
{
  const std::size_t key = static_cast<std::size_t>(j) * grid.W + i;
  auto it = elevations.find(key);
  if (it != elevations.end())
    return it->second;

  double lon0 = 0;
  double lat0 = 0;
  grid.lonlat(i, j, lon0, lat0);
  double sum = 0;
  int n = 0;
  for (int dj = -1; dj <= 1; dj++)
    for (int di = -1; di <= 1; di++)
    {
      double lon = lon0;
      double lat = lat0;
      int ii = i + di;
      const int jj = j + dj;
      if ((di != 0 || dj != 0) && jj >= 0 && jj < grid.ny && grid.column(ii))
      {
        double lon2 = 0;
        double lat2 = 0;
        grid.lonlat(ii, jj, lon2, lat2);
        double dlon = lon2 - lon0;
        if (dlon > 180)
          dlon -= 360;
        else if (dlon < -180)
          dlon += 360;
        lon = lon0 + dlon / 2;
        lat = (lat0 + lat2) / 2;
      }
      else if (di != 0 || dj != 0)
        continue;
      while (lon > 180)
        lon -= 360;
      while (lon < -180)
        lon += 360;
      const double h = height(lon, std::max(-90.0, std::min(90.0, lat)));
      if (!std::isnan(h))
      {
        sum += h;
        n++;
      }
    }
  const double h = (n > 0 ? sum / n : std::numeric_limits<double>::quiet_NaN());
  elevations[key] = h;
  return h;
}

// Union-find over the coarse cells
struct UnionFind
{
  std::vector<int> parent;
  std::vector<int> birth_cell;
  std::vector<double> birth;
  int find(int a)
  {
    while (parent[a] != a)
    {
      parent[a] = parent[parent[a]];
      a = parent[a];
    }
    return a;
  }
};

void Analyser::candidates(int t, std::vector<Candidate>& out)
{
  const int W = grid.W;
  const int ny = grid.ny;
  const int b = std::max(1, p.coarse);
  const int cnx = (W + b - 1) / b;
  const int cny = (ny + b - 1) / b;
  const int n = cnx * cny;
  const double keep = p.keepDepth();
  const double ghost = std::max(kGhostSlack, p.slack);

  // Coarse values: one sample at the block centre, or the block minimum and maximum
  std::vector<double> lo(n, kNaN);
  std::vector<double> hi(n, kNaN);
  for (int cy = 0; cy < cny; cy++)
    for (int cx = 0; cx < cnx; cx++)
    {
      const int x0 = cx * b;
      const int y0 = cy * b;
      const int k = cy * cnx + cx;
      if (!p.minmax)
      {
        const float v = grid.value(t, std::min(W - 1, x0 + b / 2), std::min(ny - 1, y0 + b / 2));
        lo[k] = hi[k] = v;
      }
      else
      {
        double mn = std::numeric_limits<double>::infinity();
        double mx = -mn;
        bool bad = false;
        for (int j = y0; j < std::min(ny, y0 + b) && !bad; j++)
          for (int i = x0; i < std::min(W, x0 + b); i++)
          {
            const float v = grid.value(t, i, j);
            if (std::isnan(v))
            {
              bad = true;
              break;
            }
            mn = std::min<double>(mn, v);
            mx = std::max<double>(mx, v);
          }
        if (!bad)
        {
          lo[k] = mn;
          hi[k] = mx;
        }
      }
    }

  // Coarse neighbours, -1 = outside the data (an edge), wrapping columns on a global grid
  auto neighbour = [&](int cx, int cy, int di, int dj) -> int
  {
    int xx = cx + di;
    const int yy = cy + dj;
    if (yy < 0 && grid.closed_bottom)
      return -2;  // no neighbour, not an edge either
    if (yy >= cny && grid.closed_top)
      return -2;
    if (yy < 0 || yy >= cny)
      return -1;
    if (xx < 0 || xx >= cnx)
    {
      if (!grid.wrap)
        return -1;
      xx = (xx + cnx) % cnx;
    }
    return yy * cnx + xx;
  };

  for (int kind = 0; kind < 2; kind++)
  {
    const int s = (kind == 0 ? 1 : -1);
    std::vector<double> g(n, kNaN);
    for (int k = 0; k < n; k++)
      g[k] = (kind == 0 ? lo[k] : -hi[k]);

    std::vector<char> edge(n, 0);
    for (int cy = 0; cy < cny; cy++)
      for (int cx = 0; cx < cnx; cx++)
      {
        const int k = cy * cnx + cx;
        if (std::isnan(g[k]))
          continue;
        for (int dj = -1; dj <= 1 && !edge[k]; dj++)
          for (int di = -1; di <= 1; di++)
          {
            const int k2 = neighbour(cx, cy, di, dj);
            if (k2 == -1 || (k2 >= 0 && std::isnan(g[k2])))
            {
              edge[k] = 1;
              break;
            }
          }
      }

    std::vector<int> order;
    order.reserve(n);
    for (int k = 0; k < n; k++)
      if (!std::isnan(g[k]))
        order.push_back(k);
    std::sort(order.begin(),
              order.end(),
              [&](int a, int c) { return g[a] < g[c] || (g[a] == g[c] && a < c); });
    if (order.empty())
      continue;

    // Elder rule: when two components meet the younger (higher birth) dies at the level of the
    // meeting, its persistence is the difference. The edge is a component born at -infinity, so
    // touching the edge ends a centre as well.
    UnionFind uf;
    uf.parent.assign(n + 1, -1);
    uf.birth_cell.assign(n + 1, -1);
    uf.birth.assign(n + 1, 0);
    const int V = n;
    uf.parent[V] = V;
    uf.birth[V] = -std::numeric_limits<double>::infinity();
    std::vector<double> pers(n, -1);
    std::vector<double> sad(n, kNaN);
    std::vector<int> killer(n, -1);  // the birth cell of the elder basin, -1 = the edge

    auto unite = [&](int a, int c, double level)
    {
      int ra = uf.find(a);
      int rc = uf.find(c);
      if (ra == rc)
        return;
      if (uf.birth[rc] < uf.birth[ra])
        std::swap(ra, rc);
      // ra is the elder, rc dies
      const int m = uf.birth_cell[rc];
      if (m >= 0)
      {
        pers[m] = level - uf.birth[rc];
        sad[m] = level;
        killer[m] = uf.birth_cell[ra];
      }
      uf.parent[rc] = ra;
    };

    for (int k : order)
    {
      uf.parent[k] = k;
      uf.birth_cell[k] = k;
      uf.birth[k] = g[k];
      const int cx = k % cnx;
      const int cy = k / cnx;
      for (int dj = -1; dj <= 1; dj++)
        for (int di = -1; di <= 1; di++)
        {
          if (di == 0 && dj == 0)
            continue;
          const int k2 = neighbour(cx, cy, di, dj);
          if (k2 < 0 || k2 == k || std::isnan(g[k2]) || uf.parent[k2] < 0)
            continue;
          unite(k, k2, g[k]);
        }
      if (edge[k])
        unite(k, V, g[k]);
    }

    // A component that never met the edge (a global field without missing values) keeps its
    // centre with the whole range as the depth
    const double gmax = g[order.back()];
    for (int k : order)
      if (uf.birth_cell[k] == k && pers[k] < 0 && uf.find(k) == k)
      {
        pers[k] = gmax - g[k];
        sad[k] = gmax;
      }

    for (int k : order)
    {
      if (pers[k] < keep)
        continue;
      // Refine at full resolution: the block and one block around it, then climb
      const int cx = k % cnx;
      const int cy = k / cnx;
      double best = std::numeric_limits<double>::infinity();
      int bi = -1;
      int bj = -1;
      for (int j = std::max(0, cy * b - b); j < std::min(ny, cy * b + 2 * b); j++)
        for (int i0 = cx * b - b; i0 < cx * b + 2 * b; i0++)
        {
          int i = i0;
          if (!grid.column(i))
            continue;
          const double w = signedValue(t, s, i, j);
          if (!std::isnan(w) && w < best)
          {
            best = w;
            bi = i;
            bj = j;
          }
        }
      if (bi < 0)
        continue;
      climb(t, s, bi, bj);
      const double gm = signedValue(t, s, bi, bj);
      if (levelsBetween(gm - ghost, sad[k] + ghost, p.interval) < 1)
        continue;
      if (sad[k] - gm < keep)
        continue;
      // One system: a basin that merged with a deeper one of the same kind within the merge
      // distance through a col shallower than min_depth is a second top of that centre, not a
      // centre of its own, also for a tracked centre (no hysteresis for it)
      if (killer[k] >= 0 && sad[k] - gm < p.min_depth)
      {
        const int kx = killer[k] % cnx;
        const int ky = killer[k] / cnx;
        const int ki = std::min(W - 1, kx * b + b / 2);
        const int kj = std::min(ny - 1, ky * b + b / 2);
        if (grid.distance(bi, bj, ki, kj) <= p.merge)
        {
          merged_dropped++;
          continue;
        }
      }
      if (p.max_height && height)
      {
        const double h = elevation(bi, bj);
        if (!std::isnan(h) && h > *p.max_height)
        {
          terrain_dropped++;
          continue;
        }
      }
      Candidate c;
      c.t = t;
      c.kind = kind;
      c.i = bi;
      c.j = bj;
      c.g = gm;
      c.sad = sad[k];
      c.pers = sad[k] - gm;
      c.nlev = levelsBetween(gm, sad[k], p.interval);
      c.nlevK = levelsBetween(gm - p.slack, sad[k] + p.slack, p.interval);
      grid.lonlat(bi, bj, c.lon, c.lat);
      out.push_back(c);
    }
  }

  // Two coarse cells may refine to the same extremum: keep the deeper one
  std::sort(out.begin(),
            out.end(),
            [](const Candidate& a, const Candidate& c)
            {
              if (a.kind != c.kind)
                return a.kind < c.kind;
              if (a.j != c.j)
                return a.j < c.j;
              if (a.i != c.i)
                return a.i < c.i;
              return a.pers > c.pers;
            });
  std::vector<Candidate> unique;
  for (const auto& c : out)
    if (unique.empty() || unique.back().kind != c.kind || unique.back().i != c.i ||
        unique.back().j != c.j)
      unique.push_back(c);
  out.swap(unique);
}

CentresAnalysis Analyser::run()
{
  const auto start = std::chrono::steady_clock::now();
  const int T = grid.T;
  const int W = grid.W;
  CentresAnalysis result;
  result.centres.resize(T);
  result.statistics.wrap = grid.wrap;
  result.statistics.cells = static_cast<std::size_t>(W) * grid.ny * T;
  if (T == 0 || W == 0 || grid.ny == 0)
    return result;

  std::vector<std::vector<Candidate>> cands(T);
  for (int t = 0; t < T; t++)
  {
    candidates(t, cands[t]);
    result.statistics.candidates += cands[t].size();
  }

  std::vector<double> hours(T);
  for (int t = 0; t < T; t++)
    hours[t] = grid.data.hours(t);

  // Link consecutive times: nearest same-kind pairs within the speed limit, then the cluster
  // link of a flat system whose top jumped between two maxima
  std::vector<std::vector<int>> prev(T);
  std::vector<std::vector<int>> next(T);
  for (int t = 0; t < T; t++)
  {
    prev[t].assign(cands[t].size(), -1);
    next[t].assign(cands[t].size(), -1);
  }
  struct Pair
  {
    double dist;
    int a;
    int b;
  };
  for (int t = 1; t < T; t++)
  {
    const double maxdist = p.speed * std::max(0.0, hours[t] - hours[t - 1]);
    std::vector<Pair> pairs;
    std::vector<Pair> far;
    for (std::size_t a = 0; a < cands[t - 1].size(); a++)
      for (std::size_t b = 0; b < cands[t].size(); b++)
      {
        const auto& A = cands[t - 1][a];
        const auto& B = cands[t][b];
        if (A.kind != B.kind)
          continue;
        const double d = haversine(A.lon, A.lat, B.lon, B.lat);
        if (d <= maxdist)
          pairs.push_back({d, static_cast<int>(a), static_cast<int>(b)});
        else if (d <= p.cluster)
          far.push_back({d, static_cast<int>(a), static_cast<int>(b)});
      }
    auto byDistance = [](const Pair& x, const Pair& y)
    { return x.dist < y.dist || (x.dist == y.dist && (x.a < y.a || (x.a == y.a && x.b < y.b))); };
    std::sort(pairs.begin(), pairs.end(), byDistance);
    for (const auto& q : pairs)
      if (next[t - 1][q.a] < 0 && prev[t][q.b] < 0)
      {
        next[t - 1][q.a] = q.b;
        prev[t][q.b] = q.a;
      }
    std::sort(far.begin(), far.end(), byDistance);
    for (const auto& q : far)
    {
      if (next[t - 1][q.a] >= 0 || prev[t][q.b] >= 0)
        continue;
      const auto& A = cands[t - 1][q.a];
      const auto& B = cands[t][q.b];
      const int s = (B.kind == 0 ? 1 : -1);
      int qi = A.i;
      int qj = A.j;
      climb(t, s, qi, qj, 100);
      const int R = grid.cells(p.cluster, B.i, B.j);
      if (flood(t, s, B.i, B.j, B.g + p.min_depth, R, nullptr, qj * W + qi))
      {
        next[t - 1][q.a] = q.b;
        prev[t][q.b] = q.a;
      }
    }
  }

  // The interval each time represents, for the minimum lifetime
  std::vector<double> span(T, 0);
  for (int t = 0; t < T; t++)
  {
    if (T == 1)
      span[t] = 0;
    else if (t == 0)
      span[t] = hours[1] - hours[0];
    else if (t == T - 1)
      span[t] = hours[T - 1] - hours[T - 2];
    else
      span[t] = (hours[t + 1] - hours[t - 1]) / 2;
  }
  int smooth = p.smooth;
  if (smooth <= 0)
  {
    std::vector<double> steps;
    for (int t = 1; t < T; t++)
      steps.push_back(hours[t] - hours[t - 1]);
    double median = 1;
    if (!steps.empty())
    {
      std::nth_element(steps.begin(), steps.begin() + steps.size() / 2, steps.end());
      median = steps[steps.size() / 2];
    }
    smooth = (median >= 3 - 1e-6 ? 3 : 5);
  }
  const int half = smooth / 2;

  int ntracks = 0;
  std::vector<int> cells;
  for (int t0 = 0; t0 < T; t0++)
    for (std::size_t a = 0; a < cands[t0].size(); a++)
    {
      if (prev[t0][a] >= 0)
        continue;
      // The chain starting here
      std::vector<const Candidate*> chain;
      int t = t0;
      int idx = static_cast<int>(a);
      while (idx >= 0)
      {
        chain.push_back(&cands[t][idx]);
        idx = next[t][idx];
        t++;
      }
      const int n = static_cast<int>(chain.size());
      std::vector<char> shown(n);
      std::vector<char> strong(n);
      bool anystrong = false;
      for (int k = 0; k < n; k++)
      {
        shown[k] = (chain[k]->nlevK >= 1);
        strong[k] = (chain[k]->pers >= p.min_depth && chain[k]->nlev >= 1);
        anystrong = anystrong || strong[k];
      }
      if (!anystrong)
        continue;
      // Bridge short hidden gaps inside the chain
      if (p.hold > 0)
      {
        int k = 0;
        while (k < n)
        {
          if (shown[k])
          {
            k++;
            continue;
          }
          int e = k;
          while (e < n && !shown[e])
            e++;
          if (k > 0 && e < n && e - k <= p.hold)
            for (int q = k; q < e; q++)
              shown[q] = 1;
          k = e;
        }
      }

      for (int k0 = 0; k0 < n;)
      {
        if (!shown[k0])
        {
          k0++;
          continue;
        }
        int k1 = k0;
        while (k1 + 1 < n && shown[k1 + 1])
          k1++;
        const int first = k0;
        const int last = k1;
        k0 = k1 + 1;

        bool st = false;
        double life = 0;
        for (int k = first; k <= last; k++)
        {
          st = st || strong[k];
          life += span[chain[k]->t];
        }
        if (!st)
          continue;
        const int len = last - first + 1;
        const bool touches = (chain[first]->t == 0 || chain[last]->t == T - 1);
        // A single time is drawn only where the track cannot be judged (one time in the data, or
        // at the first or last time) and then only on its own merits (depth and a strictly
        // closed isobar), without hysteresis
        if (len == 1 && !((T == 1 || touches) && strong[first]))
          continue;
        if (len > 1 && !touches && life < p.min_life - 1e-9)
          continue;

        // Letter positions: the plateau of the extremum, seeded at the previous position when
        // that is still nearly as extreme in the same system, centroid smoothed in time and
        // snapped to the nearest plateau cell
        const int track = ntracks++;
        const int m = len;
        std::vector<std::vector<int>> plateaus(m);
        std::vector<std::array<double, 2>> raw(m);
        std::vector<std::array<int, 2>> seeds(m);
        int pi = 0;
        int pj = 0;
        for (int k = 0; k < m; k++)
        {
          const Candidate& c = *chain[first + k];
          const int s = (c.kind == 0 ? 1 : -1);
          int si = c.i;
          int sj = c.j;
          double gm = c.g;
          const int R = grid.cells(p.cluster, c.i, c.j);
          if (k > 0)
          {
            int qi = pi;
            int qj = pj;
            climb(c.t, s, qi, qj, 100);
            const double gq = signedValue(c.t, s, qi, qj);
            if ((qi != si || qj != sj) && !std::isnan(gq) && gq <= gm + p.seed &&
                grid.distance(qi, qj, c.i, c.j) <= p.cluster &&
                flood(c.t, s, c.i, c.j, gm + p.min_depth, R, nullptr, qj * W + qi))
            {
              si = qi;
              sj = qj;
              gm = gq;
            }
          }
          pi = si;
          pj = sj;
          seeds[k] = {si, sj};
          const double m1 = (std::floor(gm / p.interval + 1e-9) + 1) * p.interval;
          double thr = std::min(gm + p.plateau, m1 - 1e-3);
          if (thr < gm + 1e-4)
            thr = gm + 1e-4;
          flood(c.t, s, si, sj, thr, R, &plateaus[k]);
          double sw = 0;
          double sx = 0;
          double sy = 0;
          for (int q : plateaus[k])
          {
            const int qi = q % W;
            const int qj = q / W;
            const double w = thr - signedValue(c.t, s, qi, qj) + 0.05;
            sw += w;
            sx += w * (si + grid.columnDelta(qi, si));
            sy += w * qj;
          }
          raw[k] = {sx / sw, sy / sw};
        }
        for (int k = 0; k < m; k++)
        {
          const Candidate& c = *chain[first + k];
          double sx = 0;
          double sy = 0;
          int cnt = 0;
          // A centred window, narrower at the ends of the track so that the letter does not lag
          const int h = std::min({half, k, m - 1 - k});
          for (int q = k - h; q <= k + h; q++)
          {
            double x = raw[q][0];
            if (grid.wrap)
              x += W * std::round((raw[k][0] - x) / W);
            sx += x;
            sy += raw[q][1];
            cnt++;
          }
          sx /= cnt;
          sy /= cnt;
          double dx = 0;
          double dy = 0;
          grid.cellSize(seeds[k][0], seeds[k][1], dx, dy);
          double bd = std::numeric_limits<double>::infinity();
          int bi = seeds[k][0];
          int bj = seeds[k][1];
          for (int q : plateaus[k])
          {
            const int qi = q % W;
            const int qj = q / W;
            double x = seeds[k][0] + grid.columnDelta(qi, seeds[k][0]);
            if (grid.wrap)
              x += W * std::round((sx - x) / W);
            const double dd = std::hypot((x - sx) * dx, (qj - sy) * dy);
            if (dd < bd)
            {
              bd = dd;
              bi = qi;
              bj = qj;
            }
          }
          PressureCentre centre;
          centre.i = bi;
          centre.j = bj;
          centre.value = grid.value(c.t, bi, bj);
          centre.is_max = (c.kind == 1);
          centre.track = track;
          centre.depth = static_cast<float>(c.pers);
          result.centres[c.t].push_back(centre);
        }
      }
    }

  for (auto& list : result.centres)
  {
    std::sort(list.begin(),
              list.end(),
              [](const PressureCentre& a, const PressureCentre& b)
              {
                if (a.j != b.j)
                  return a.j < b.j;
                if (a.i != b.i)
                  return a.i < b.i;
                if (a.is_max != b.is_max)
                  return !a.is_max;
                return a.track < b.track;
              });
    list.erase(std::unique(list.begin(),
                           list.end(),
                           [](const PressureCentre& a, const PressureCentre& b)
                           { return a.i == b.i && a.j == b.j && a.is_max == b.is_max; }),
               list.end());
  }

  result.statistics.tracks = static_cast<std::size_t>(ntracks);
  result.statistics.terrain_dropped = terrain_dropped;
  result.statistics.merged_dropped = merged_dropped;
  result.statistics.values_read = grid.reads;
  result.statistics.cells_read = grid.cellsRead();
  result.statistics.seconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  return result;
}

}  // namespace

std::size_t PersistenceSettings::hash_value() const
{
  auto hash = Fmi::hash_value(interval);
  Fmi::hash_combine(hash, Fmi::hash_value(min_depth));
  Fmi::hash_combine(hash, Fmi::hash_value(keepDepth()));
  Fmi::hash_combine(hash, Fmi::hash_value(coarse));
  Fmi::hash_combine(hash, Fmi::hash_value(minmax));
  Fmi::hash_combine(hash, Fmi::hash_value(slack));
  Fmi::hash_combine(hash, Fmi::hash_value(hold));
  Fmi::hash_combine(hash, Fmi::hash_value(max_height.has_value()));
  Fmi::hash_combine(hash, Fmi::hash_value(max_height ? *max_height : 0.0));
  Fmi::hash_combine(hash, Fmi::hash_value(speed));
  Fmi::hash_combine(hash, Fmi::hash_value(cluster));
  Fmi::hash_combine(hash, Fmi::hash_value(merge));
  Fmi::hash_combine(hash, Fmi::hash_value(min_life));
  Fmi::hash_combine(hash, Fmi::hash_value(plateau));
  Fmi::hash_combine(hash, Fmi::hash_value(seed));
  Fmi::hash_combine(hash, Fmi::hash_value(smooth));
  return hash;
}

CentresAnalysis analysePressureCentres(const CentresData& theData,
                                       const PersistenceSettings& theSettings,
                                       const HeightFunction& theHeight,
                                       bool theCountCells)
{
  try
  {
    if (!(theSettings.interval >= kMinInterval))
      throw Fmi::Exception(BCP, "Pressure centres: the isobar interval must be at least 0.01");
    if (theSettings.coarse < 1)
      throw Fmi::Exception(BCP, "Pressure centres: the coarse block must be at least 1 cell");
    Analyser analyser(theData, theCountCells, theSettings, theHeight);
    return analyser.run();
  }
  catch (...)
  {
    throw Fmi::Exception::Trace(BCP, "Pressure centre analysis failed!");
  }
}

}  // namespace Press
}  // namespace Dali
}  // namespace Plugin
}  // namespace SmartMet
