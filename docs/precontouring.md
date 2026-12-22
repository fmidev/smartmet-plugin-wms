# Precontouring (design)

Status: phases 1 to 6 implemented (see [Implementation phases](#11-implementation-phases))
and on master, as is request triggered contouring (see
[below](#request-triggered-contouring)).

## Goal

Isobands and isolines of heavily used or expensive data (global models, MEPS, radar
observations and nowcasts) should be ready in the cache when the first requests arrive,
instead of each request contouring its own bounding box. The data is contoured over the
entire grid in the most used spatial references as soon as it arrives, and normal requests
merely clip the full contours with their bounding box.

Precontouring everything would make memory use explode, hence only data that usage
statistics or configuration select is precontoured.

## Current behaviour

- **Querydata layers** call `Contour::Engine::contour(hash, crs, matrix, coords, clipbox,
  options)`. The clip box is part of the contour cache key and only the grid cells
  overlapping the box are contoured, so two tiles of the same field share nothing in the
  cache.
- **Grid layers** send `grid.bbox`, `grid.width` and `grid.height` to the query server,
  which interpolates the data onto the output pixel grid and contours that. The result
  depends on the zoom level by design.
- **Box dependent options**: `subdivide` is gated by the output pixel density
  (`effective_subdivide`), `minarea` despeckling is box dependent, and global data may be
  shifted across the antimeridian depending on `options.bbox`.

## Request triggered contouring

Precontouring prepares only the data that the statistics or the configuration select, and
only as the data arrives. With `triggered.enabled`, a request finding no stored contours
also queues the full grid contours of its field and spatial reference, so that the next
requests for any part of the field find them:

1. The request contours its own bounding box as before. It never waits for the job.
2. The job is queued with the highest priority (see [Job queue](#job-queue)) under the same
   key as precontouring uses (`Precontour::fullGridKey()`), so a field already queued or
   stored by precontouring is not contoured twice.
3. Only requests that could use full grid contours queue them: the recipe must be eligible
   (no sampling, heatmap, time aggregation, TFP, pixel based `minarea`, smoothing or Bezier
   filter), subdivision must not be active at the zoom level, and the data must not need
   shifting across the antimeridian.
4. The contours are kept in the memory store only, never on disk: frontends cache the tiles
   themselves. They are removed with their data like precontoured contours.

When the queue of requested jobs is full (`triggered.queue`, default 8), further requests
just contour their tiles. A failing field is not queued again for 60 seconds.

Layers with a smoothing or Bezier filter never use full grid contours, precontoured or not:
the filters depend on the vertices of whole rings and lines, and those differ near the edges
between contours of the tile and full grid contours clipped to it.

## Overview

```
 querydata engine ─┐  data event (added/removed)          ┌─> memory store (LRU, bytes)
                   ├──> WMS listener ─> queue ─> scheduler ┤
 grid engine ──────┘   (enqueue only, returns at once)  │  └─> disk store (WKB, optional)
                                                        v
                                       low priority contouring pool
                                       (full grid, no clip box, no subdivision)

 WMS request ─> usage tracker ─> store lookup ─ hit ─> clip with bbox ─> render
                                      └─ miss ─> contour on the fly as today
```

New data becomes visible to requests immediately. Nothing waits for precontouring, which
may take minutes; until it finishes requests contour on the fly as they do now.

## 1. Engine notifications

Both the querydata engine and the grid engine get a listener API:

```cpp
struct DataEvent
{
  enum class Type { Added, Removed };
  Type type;
  std::string producer;
  Fmi::DateTime origintime;                 // not_a_date_time for observations
  std::vector<std::filesystem::path> paths; // querydata only
  std::size_t hash;                         // same value the request path uses
};

using DataListener = std::function<void(const DataEvent&)>;

std::size_t addDataListener(DataListener listener);  // returns a token
void removeDataListener(std::size_t token);
```

- Listeners are registered on the `Engine` object, not inside the querydata
  `RepoManager`, since the manager is replaced when the configuration is reloaded.
- The engine removes all listeners on shutdown. The plugin removes its listener in its own
  shutdown.
- The listener list is a copy-on-write `std::shared_ptr` snapshot. Sending an event takes
  no lock that requests also take.
- Querydata events are sent from `RepoManager::update` after `itsRepo.add/remove`, once the
  repository lock has been released. The hash is `getModelHashValue(producer)`, so it
  matches `hash_value(q)` on the request path.
- Grid events are sent from the background `updateProcessing()` loop based on the content
  change events. The hash identifies the generation and its content.
- A listener must only copy the event into a queue and return. The engine catches and logs
  any exception a listener throws.
- The new member functions do not break the ABI, but the WMS spec file must require the
  new engine versions.

## 2. Usage tracking

Implemented in `wms/ContourUsage.{h,cpp}` and reported by the private admin request
`/admin?what=wms:precontour`. Recording is enabled by `precontour.statistics` (default
true). Without the statistics no recipes are selected, not even those of forced layers.
Request triggered contouring works without them.

`ContourUsage` records every querydata isoband and isoline contour call.

**Recipe key**: source (querydata/grid), producer, parameter, level, CRS hash and the box
independent parts of `Contour::Options`: limits or isovalues, closed range, interpolation,
extrapolation, multiplier and offset, smoothing filters, smoother, validate, strict and
desliver. Time, bounding box and subdivision are not part of the key. Producer aliases are
resolved to the producer names of the querydata engine. Layer specific processing (TFP) is
included in the key. Heatmaps, sampling, `time_aggregate`, TFP, `minarea` in pixels and
requests for a specific origin time are marked ineligible.

**Statistics per recipe**:

- request rate with exponential decay (half-life about one hour)
- measured contouring time of the requests which contoured the data themselves
- a decaying histogram of requested lead times, `valid_time - origintime`. For
  observations, which have no origin time, `valid_time - latest data time`.

**Score** is request rate times average contouring cost, i.e. milliseconds of contouring
per hour. Only producers enabled for precontouring are candidates, and the score must
exceed `score_threshold` seconds per hour.

**Lead times**: the precontoured lead times are those covering `leadtime_coverage` of the
requests (default 0.95). Other lead times are contoured on demand.

The tracker is lock sharded, has a bounded number of entries, and drops the least used
ones.

## 3. Spatial references

- `crs.default` lists the spatial references always used for selected recipes. The default
  is `["EPSG:3857"]`, which is needed by the existing animators.
- Recipes differing only by the CRS form a group. A group is selected when the combined
  score of its members exceeds `score_threshold`, and `max_recipes_per_producer` limits the
  number of groups, not the number of CRSs.
- A selected group is precontoured in every default CRS using the contouring options of
  its most used member, and in any other CRS whose own score exceeds `crs.threshold`.
  Finnish spatial references are expected to appear this way for radar observations and
  nowcasts.
- The default CRSs are WMS spatial reference names. The plugin converts them to the
  definitions GetMap uses, so that the stored contours match the recipes of real requests.
- Forced layers may list their own CRSs; otherwise they use the default list plus the
  statistics.

## 4. Forced precontouring

`force` lists WMS layers which are always precontoured, for example radar observations and
radar nowcasts, even when precontouring is not enabled for their producers.

The contouring options of a layer are known only once the layer is being generated, so the
plugin learns the recipes of a forced layer by making an internal GetMap request for it in
each of its CRSs. The request covers the whole valid area of the CRS (EPSG codes only) at
16x16 pixels, and carries a random token generated at startup, so that clients cannot
force recipes. The usage tracker marks the recipes recorded by such requests as forced; the
mark sticks and forced recipes are never evicted from the statistics. The worker repeats
the request hourly in case the product has changed, and in 5 minutes after a failure such
as missing data. The internal request contours the visible part of the data once like any
request, and an authenticated layer may refuse it.

Forced recipes are precontoured for all time steps in the newest data, before the
statistics based recipes. Usage statistics may add more recipes for the same producers if
their precontouring is enabled.

## 5. Precontour worker

The plugin registers a listener to both engines in `init()`. The listener pushes
`{source, producer, origintime, hash}` into a queue and returns. Duplicate events for the
same hash are merged.

A single scheduler thread processes the queue:

1. Fetch the newest data and check that its hash still matches the event. If newer data
   has arrived, drop the old job.
2. Select the recipes for the producer: forced recipes first, then statistics based
   recipes by score.
3. Select the time steps and levels: all for forced recipes, otherwise lead times in order
   of request frequency within the coverage limit.
4. Submit `(recipe, time)` jobs to a dedicated bounded pool of `threads` workers (default
   2) running at low priority (`setpriority` per thread). Each job contours the full grid
   with no clip box and no subdivision, using `options.threads` for parallel bands.
5. Back off when the server is busy (active requests or load average above a limit).

Jobs for a hash that is no longer the newest are cancelled.

### Job queue

All jobs go through one queue (`PrecontourQueue`) with three priorities:

1. **Requested**: queued by a request that found nothing stored, so that the next
   requests for the same field find it. A user is looking at the area right now. These
   jobs do not wait for the load to go down: while the load is too high the threads take
   only requested jobs, and check the load again every second.
2. **Forced**: the recipes of forced layers.
3. **Selected**: the recipes selected by the usage statistics.

A key is queued or running only once. A job queued again with a higher priority moves up,
for example when a request wants a field that the statistics already queued. The internal
requests made for forced layers never queue requested jobs, since their jobs are queued
by the scheduler. Requested
jobs have a small queue of their own (8 jobs). When it is full, requests just contour
their own bounding boxes. After 8 requested jobs in a row the threads take one of the
other jobs, so that a steady stream of requests does not stop precontouring. Forced and selected jobs share a limit of 10000 jobs. Further
jobs are selected in later rounds.

A failed job is not queued again for 60 seconds. Otherwise every request for a field that
cannot be contoured would queue it again.

Queued jobs are dropped as soon as their data is removed, and in full rounds also when
their data is no longer loaded. Running jobs check their data themselves: a grid job is
cancelled if the newest generation is no longer the one it was queued for.

Grid jobs are identified by the recipe, the generation and the time
(`Precontour::gridJobKey()`), since their store key depends on the values, which are
fetched only when the job runs. Precontouring and requests use the same job key, so the
queue holds one job per field. A grid job done is not run again while its contours are
stored. If the memory store has evicted them, the next round queues the job again.

A job which finds the contours already stored only in memory, for example contoured for
a request, writes them to the disk store if the job wants the disk.

## 6. Stores

The key is `(data hash, recipe hash, time)`, made by `Precontour::fullGridKey()`.
Precontouring, the jobs queued by requests and the lookups of requests must all use it.
Otherwise they would not find each other's contours. The recipe hash covers the
contouring options normalized by `ContourRecipe::optionsHash()`: without the time, the
bounding box, subdivision and threads. A request and a precontouring job of the same
field therefore get the same key. The data hash is the model hash of querydata for the
time, or the values hash of grid data. The stored value is the complete geometry of
each isoband or isoline; geometries are not split into tiles, since rejoining tile edges
would amount to contouring again, and clipping even global data is fast.

### Memory store

LRU with a budget in bytes (`max_memory`). Entries are removed when the data is removed or
replaced by newer data. Contours stored for requests are removed the same way. For grid
data, a full round keeps the contours of all generations that the content server still
lists, whether their producer is enabled for precontouring or not. If the generations
cannot be listed, that round removes nothing.

### Disk store (optional)

Enabled with `disk.enabled`. The disk store is a second tier behind the memory store: a
memory miss reads the file and inserts the contours into the memory store, and the worker
writes every result to both. Files are named

```
<disk.path>/<data hash>/<store key>[-f].wkb
```

where `-f` marks the contours of forced recipes. A file holds the WKB of each isoband or
isoline of one recipe and time (`PCW1`, count, then size and WKB of each geometry).

- Files are written to a `.tmp` name and renamed, so a crash never leaves partial files
  that look valid. A file which fails to read is deleted and counted as a miss.
- An in-memory index holds size, creation time and access order per file, plus the total
  size. Access is tracked in memory, since filesystem atime is unreliable.
- Only directories named like data hashes and files named like the store's own are ever
  deleted, so a misconfigured path cannot destroy foreign files.

**At startup** the scheduler thread scans the tree and rebuilds the index before the first
selection round. The hashes of the data (file path and modification time) and of the
recipes are stable across restarts. `<disk.path>/VERSION` identifies the binaries which
produced the files: the paths, sizes and modification times of the WMS plugin, the contour
engine and the trax library. If it differs, all files are deleted, so that an upgrade
changing the contouring results never serves stale contours.

**While running** the scheduler thread sweeps every `disk.cleanup_interval` (default 5
minutes). Removed-data events delete the files of the data immediately. Each sweep:

1. deletes the files of data no longer loaded, judged from the newest data of all producers
   in the last full selection round. This is not done during the first
   `cleanup_interval` after startup, while the engine may still be loading data;
2. deletes files older than `disk.max_age`;
3. while the total exceeds `disk.max_size`, deletes the least recently used files,
   statistics based recipes before forced ones;
4. stops writing and logs a warning when filesystem free space falls below
   `disk.min_free`, until a sweep finds enough space again. Misses are then contoured on
   the fly.

Deleted file and byte counts are reported in the admin statistics.

## 7. Request path

In `IsobandLayer` and `IsolineLayer`, before calling `contourer.contour(...)`:

1. Record the usage.
2. If the recipe is eligible and the subdivision gate does not activate subdivision at this
   zoom level, look the recipe up in the stores.
3. On a hit, clip the full geometries with the clip box (`Fmi::OGR::polyclip` for isobands,
   `Fmi::OGR::lineclip` for isolines) and continue exactly as today (filters,
   `clipIsoband`, rendering).
4. When subdivision is activated, or on a miss, contour on the fly with the clip box as
   today. Subdivision activates only at high zoom levels, where the contoured area is
   small.

Requests never wait for precontouring in progress.

Clipped precontoured geometries are the same as those contoured for the clip box, but the
order of the polygons and lines within a multi-geometry and the starting vertices of rings
may differ. Images are identical, while text outputs such as GeoJSON may list the parts in
a different order.

Global data shifted across the antimeridian for the requested bbox is stored in the
canonical longitude range. Requests needing a shifted variant use the on-the-fly path
until shifting stored geometries is implemented.

## 8. Grid layers

Grid layers are contoured in the native grid of the data, whether their producer is
precontoured or not. Formerly the query server interpolated the values to a grid fitted to
the request, and the layer contoured that. Each interpolation smooths away local extrema,
such as precipitation maxima, and the contours depended on the bounding box of the request,
so they could not be precontoured. The native grid path:

1. Get the native grid values from the query server with `grid.crs=data`, which returns
   the values of the data geometry without interpolation (`GridNative::fetch`). Rows are
   ordered from south to north as in querydata, and global grids get a column repeating
   the first one.
2. Project the geographic coordinates of the grid (`Identification::gridDef`) to the
   target CRS, cached by geometry id and CRS (`GridNative::coordinates`). As with
   querydata the coordinates are projected before contouring: the contour engine handles
   the antimeridian, the poles and projection interrupts in the projected grid, which is
   much easier than reprojecting contours calculated in the native grid.
3. Contour with the contour engine as querydata layers do. The query server has already
   applied the layer multiplier and offset.

The store key is made from a hash of the values (XXH64, about 1.5 ms for a 2880x1441
grid) instead of a model hash, since the grid engine has no cheap identity for the data
of a time step. The values are fetched once per request and shared by its layers, and are
converted into a matrix only when contouring: a hit in the store needs only the hash.

Fetching and hashing a global grid still costs about 3 ms per request, more than a tile
of stored contours otherwise takes. Requests therefore first identify the values without
fetching them (`GridNative::lookup`):

1. A metadata-only query (`NoReturnValues`) makes the same selection as the full query
   but does not read the values. Only a single message read as such qualifies: no time
   or level interpolation, no function of several parameters.
2. The local data server tells the value cache key and insert stamp of the decoded
   values of the message (`DataServer::ServiceImplementation::getValueCacheKey`). The
   cache never reuses an insert stamp, so the same key and stamp mean the same values.
   Values not in the cache, remote servers and other than GRIB messages have no
   identity.
3. The identity also includes the layer settings, the time, the selected producer,
   generation, geometry, file, message, level and forecast, and the conversion generation
   of the query server, which changes whenever the parameter mapping, Lua or alias files
   are reloaded.

A known identity gives the hash and properties of the values without the values. Any
other case runs the full query, and its values hash is remembered only if the identity
was the same before and after it. When the stored contours miss, the values are fetched
for contouring as before. Identities are kept in a bounded cache in memory, so a restart
starts from full fetches. The model hash of the
generation (producer and generation id) is used to remove the contours of removed
generations. The worker cannot know the store key before fetching the values, so its jobs
are identified by the recipe, the generation and the time, and the jobs done are
remembered until the generation is removed.

The worker listens to the grid engine data events. Generations of enabled producers are
scheduled when ready, and full rounds list the enabled producers of the content server.
Only the newest ready generation is precontoured, but the contours of all generations
are kept.

Cache misses use the same native path, so hits and misses look identical. Setting
`native_grid = false` restores the former method for all grid layers, which also disables
precontouring of grid data. A layer may override the setting with `"native_grid": true`,
which requires the original values and fails if they cannot be used, or with
`"native_grid": false`, which uses interpolated values. Layers with an origin time, heatmaps, time aggregation, TFP and the `data` CRS keep using the current method,
as does a layer whose values the query server does not return in the data geometry.

### Clipping stored contours

A stored global isoband set has about 1.7 million points, and clipping all of it with a
tile took about 18 ms. The store therefore indexes the paths of each geometry
(`PrecontourStore::Index`): the envelope of each ring and linestring, and for paths of at
least 256 points also the envelopes of chunks of 64 points and the signed area of the
rings. A request then

- skips polygons whose exterior is outside the box, and holes outside it,
- skips linestrings outside the box, and
- replaces each chunk of a long path that lies outside the box by a straight line between
  its ends. The line stays on the same side of the box, so the clipped result does not
  change. A shortened ring is used only if its orientation remains that of the original.

Clipping a tile of global isobands takes about 1-2 ms, a world map is unchanged.

## 9. Configuration

```
precontour:
{
  native_grid = true;             // contour grid data in its native grid
  enabled = false;                // global default

  statistics             = true;  // usage statistics (phase 2)
  statistics_max_recipes = 2000;
  statistics_half_life   = 3600;  // seconds

  producers:
  {
    ecmwf_world_surface: { enabled = true; };
    meps:                { enabled = true; };
  };

  threads           = 2;
  max_memory        = "4G";
  score_threshold   = 1.0;       // seconds of contouring per hour
  max_recipes_per_producer = 50;
  leadtime_coverage = 0.95;
  interval          = 60;        // seconds between selection rounds
  max_load          = 0;         // load average limit, 0 = number of cores

  crs:
  {
    default   = ["EPSG:3857"];
    threshold = 1.0;
  };

  force =
  (
    { layer = "radar/dbz";         crs = ["EPSG:3857", "EPSG:3067"]; },
    { layer = "radar/nowcast_dbz"; }
  );

  triggered:
  {
    enabled   = false;           // queue full grid contours on request
    producers = [];              // all producers if empty
    queue     = 8;               // max queued requested jobs
  };

  disk:
  {
    enabled          = false;
    path             = "/var/cache/smartmet/precontour";
    max_size         = "50G";
    max_age          = 86400;     // seconds
    min_free         = "10G";
    cleanup_interval = 300;       // seconds
  };
};
```

The producer `enabled` switch overrides the global one. The native grid contouring path of
grid producers is selected by `native_grid` (default true) and the `native_grid` setting of
the layers.

## 10. Monitoring

Two private admin requests:

- `what=wms:precontour` lists the recipes with their scores and lead time coverage.
- `what=wms:precontour-status` reports the data events, selection rounds, forced layer
  requests and failures, queue lengths per priority, running jobs, jobs queued by requests
  and requests that found the queue full, jobs backed off after failures, jobs done,
  cancelled and failed, contouring time, store sizes and hit, miss and eviction counts. Disk cleanup counts are added with the disk store.

A request using precontoured contours is counted in the request rate of its recipe but not
in its contouring cost, or precontoured recipes would soon look cheap and be dropped.

## 11. Implementation phases

1. Engine listener APIs (querydata engine, grid engine). Done: `Engine::addDataListener()`
   in both engines. The grid engine reports `Added`, `Updated` and `Removed` per
   generation, since content arrives file by file.
2. Usage tracker and the admin report, reporting only. Done for querydata isobands and
   isolines. Producers are recorded by the name the layer uses, aliases are not resolved
   yet.
3. Querydata precontouring with the memory store and clipping on request. Done:
   `PrecontourWorker`, `PrecontourStore` and the lookups in `IsobandLayer` and
   `IsolineLayer`. Not yet: TFP layers (ineligible for now), shifting stored geometries
   across the antimeridian, and the load based back-off ignores the number of active
   requests. The contour engine also caches the full grid contours it calculates for the
   worker, so they occupy memory twice until its cache drops them.
4. Forced recipes and CRS selection. Done: `PrecontourSelection` and the internal requests
   for forced layers. Forced grid layers need their producer to be enabled.
5. Disk store with reuse at startup and the sweeper. Done: `PrecontourDiskStore`.
6. Native grid path for grid producers. Done: `GridNative`, the native paths of
   `IsobandLayer` and `IsolineLayer`, and the grid jobs of `PrecontourWorker`. Native
   contours differ from the query server ones, which interpolate to the output pixels,
   so the expected test outputs are those of the current method with precontouring
   disabled.

Phase 2 is deployed first so that thresholds can be set from real usage statistics.
