# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

The WMS/Dali plugin for SmartMet Server. It implements OGC Web Map Service (WMS 1.3.0), WMTS, and OGC API - Tiles, plus a richer non-standard "Dali" interface for meteorological map product rendering. Produces SVG, PNG, WebP, PDF, GeoJSON, KML, GeoTIFF, Mapbox Vector Tiles (MVT), and DataTiles (RGBA-encoded float data in PNG for client-side weather animations).

## Build and test commands

```bash
make                    # Build wms.so plugin
make test               # Run all ~840 integration tests (needs Redis + test databases)
make test-no-maps       # All but the map projection tests, enough for contouring changes
make test-dali          # Run only Dali tests (non-WMS/WMTS/tiles/maps)
make test-maps          # Run only the map projection tests (map_*, ~40% of the run time)
make test-wms           # Run only WMS tests
make test-wmts          # Run only WMTS tests
make test-tiles         # Run only OGC API Tiles tests
make format             # clang-format all source files
```

### Running specific tests

Override the test variable for the relevant group, and use that group's target. The plain
`test` target runs all of `ALL_TESTS` (every test except the `full_global_osm_*` tests when no OSM
data is installed) in one parallel run, and `test-no-maps` all of them but `MAP_TESTS`, so they
ignore these variables -- only `test-dali`, `test-maps`, `test-wms`, `test-wmts` and
`test-tiles` consume them.

The `map_*` tests render coastlines, graticules and WKT shapes in about 140 projections without
any data layers. They take about 40% of the run time, so `test-no-maps` is the quicker choice
when changing contouring or other data layers.

```bash
cd test
make test-dali  DALI_TESTS="input/autoclass.get"
make test-maps  MAP_TESTS="input/map_aea.get"
make test-wms   WMS_TESTS="input/wms_getcapabilities.get"
make test-wmts  WMTS_TESTS="input/wmts_getcapabilities.get"
make test-tiles TILES_TESTS="input/tiles_landing.get"
```

All targets also work from the plugin root, which delegates to `test/`.

### Accepting changed test output

After running tests, inspect `test/failures/` for actual outputs, then:

```bash
make update-outputs     # Copies all failures/*.get to output/*.get
```

The expected outputs in `test/output/` are rendered on RHEL 8. A platform whose results differ may
have its own expected outputs in `test/output-el<N>/` (e.g. `output-el10/`), which `TestRunner.sh`
prefers on that platform; `make update-outputs` on such a platform writes there instead (and
removes an override equal to `output/`). Currently no overrides are needed.

Individual acceptance: `cp test/failures/foo.get test/output/foo.get`

### Test infrastructure

Tests are integration tests: `PluginTest.cpp` starts a SmartMet Reactor with the plugin loaded, `TestRunner.sh` feeds HTTP requests from `test/input/*.get` (and `.post`) via named pipes, and `CompareImages.pl` compares actual output against `test/output/` expected files. The make targets run `ParallelTestRunner.sh`, which deals the tests to `WMS_TEST_SHARDS` (default 3) `TestRunner.sh` processes running in parallel and prints the results in the original order once all are done; each process starts its own PluginTest of about 3 GB, and `WMS_TEST_SHARDS=1` runs the tests serially. Comparison is format-aware: images are compared with `smartimagediff` of smartmet-library-regression (tolerates displacements of 1-2 pixels, fails on solid changes and large pale-colour area changes; the PSNR is printed for information only), SVG is rasterized then compared, XML uses xmllint, JSON uses jq, MVT uses protoc decode.

Tests to skip are listed in `test/input/.testignore`.

WMS and WMTS GetCapabilities are validated offline against the OGC XML schemas vendored in
`test/schemas/xsd/` (an XML catalog maps the schemaLocation URLs to the local copies), by the
`validate-xml-schemas` Makefile target that runs after `test`, `test-wms` and `test-wmts`.
OGC API Tiles JSON responses are additionally validated against the OGC API Common Part 2 schemas vendored in
`test/schemas/ogcapi/` by `test/ValidateJsonSchema.py` (needs python3-jsonschema and
python3-pyyaml). The `validate-tiles-schemas` Makefile target runs after `test` and `test-tiles`
and checks both `test/output/` and `test/failures/`; a schema violation fails the target. See
`test/schemas/ogcapi/README.md` for provenance and the one local wrapper schema.

`make update-schemas` re-downloads both schema sets (needs network; the JSON schemas are pinned to
a commit in `test/schemas/update-schemas.sh`). The test targets end with `make check-schemas`, which
prints a WARNING if upstream has changed since the vendored copies were taken. It never fails and is
silent offline; `SMARTMET_SCHEMA_CHECK=0` skips it.

The generated OpenAPI definitions (`/tiles/api`, `/wmts/api`; `wms/tiles/ApiDefinition.cpp`,
`wms/wmts/ApiDefinition.cpp`, layer listing in `wms/ogc/OpenApiLayers.cpp`) are validated by
`validate-openapi` against the OpenAPI 3.1 schema, and every successful `tiles_*`/`wmts_*` test
request must match an operation with its enums and declared parameters, so new request
parameters must be added to the definitions.

Unit tests exist in `test/unit/` (Boost.Test: label placement, isoline filter validation, smoother
options, subdivide gate, Mapbox styles, MVT geometry, empty layer hashes, time dimension
intervals, SVG resource references and the drawings of the pictorial layer).

## Source layout

```
wms/              # Core Dali rendering: Product, View, Layer base, all layer types,
                  #   State, Config, rendering helpers, color painters
wms/wms/          # WMS protocol: Handler, GetMap, GetCapabilities, GetFeatureInfo,
                  #   GetLegendGraphic, RequestType dispatch
wms/ogc/          # OGC layer metadata: wraps Dali layers for GetCapabilities,
                  #   time/elevation dimensions, legend caching
wms/wmts/         # WMTS handler (GetTile, GetCapabilities)
wms/tiles/        # OGC API - Tiles 1.0 REST handler
wms/gridding/     # Gridded observations: point observations gridded with the terrain
                  #   (gis PointGridding) and served as in-memory querydata, see docs/gridding.md
tmpl/             # CTPP2 templates: svg.tmpl, geojson.tmpl, kml.tmpl, topojson.tmpl
cnf/              # Configuration
docs/             # Documentation and reference images
test/             # Integration test suite
```

Protobuf: `wms/vector_tile.proto` is compiled during build to `vector_tile.pb.{h,cc}` for MVT encoding.

DataTile: `wms/DataTile.{h,cpp}` provides RGBA-encoded PNG output for client-side weather animations. Uses libpng directly, embeds scale/offset in PNG tEXt chunks. The `test/canvas/` directory contains standalone browser demos (rain, snow, wind particle systems) that consume this kind of data. The particle system libraries (`WeatherParticles.js`, `WeatherTimeline.js`) are written to be reusable from map frameworks such as Leaflet.

## Architecture

### Rendering pipeline

```
HTTP request
  -> Plugin::requestHandler() routes by URL path (/wms, /wmts, /tiles, /dali)
    -> Handler parses request into JSON product definition
      -> Product::init() parses JSON, creates Views and Layers via LayerFactory
        -> [SVG path] Product::generate() builds CTPP2 CDT tree
          -> Each Layer::generate() produces SVG elements
            -> CTPP2 template processes CDT into SVG string
              -> formatResponse() converts SVG to final format (PNG/WebP/PDF via Giza/Cairo)
        -> [GeoTIFF path] Product::generateGeoTiff() -> Layer::generateGeoTiff() -> GDAL
        -> [MVT path] Product::generateMVT() -> Layer::addMVTLayer() -> protobuf
        -> [DataTile path] Product::generateDataTile() -> Layer::generateDataTile() -> PNG
          -> Result cached by content hash, ETag set
```

WMS GetMap requests are translated into Dali product JSON internally -- the WMS protocol is a thin wrapper around the Dali engine. Three output types (GeoTIFF, MVT, DataTile) bypass the SVG pipeline entirely and query the grid engine directly.

### Key classes

- **Plugin** (`Plugin.h`): Entry point. Routes requests, owns handlers and caches (image, file, JSON, stylesheet).
- **State** (`State.h`): Per-request context carrying engine references, caches, producer/time selection. Passed through the entire rendering stack.
- **Product** (`Product.h`): Top-level rendering unit. Contains views, defs (shared SVG resources), output format settings.
- **View** (`View.h`): A single map panel within a product. Contains layers and projection.
- **Layer** (`Layer.h`): Abstract base for all renderable layer types (~30 subclasses). Key virtuals: `init()`, `generate()`, `getFeatureInfo()`, `hash_value()`, `generateGeoTiff()`, `generateDataTile()`, `addMVTLayer()`.
- **LayerFactory** (`LayerFactory.h`): Creates layer instances from JSON `layer_type` field.
- **WMS::Handler** (`wms/Handler.h`): Dispatches WMS operations by `REQUEST` parameter.
- **WMS::Config** (`wms/Config.h`): WMS layer registry and GetCapabilities metadata.

### Engine dependencies

Required engines (loaded at runtime via SmartMet Server):
- **Querydata** -- forecast model data
- **Grid** -- grid data (GRIB/NetCDF via Redis)
- **Contour** -- isoline/isoband generation
- **GIS** -- PostGIS features, projections, DEM
- **OSM** -- OpenStreetMap vector tile datasets and their MapLibre rendering for the `osm`
  layer, optional at runtime (obtained with `static_pointer_cast` so the plugin does not link
  against it)
- **Geonames** -- location/place name lookup

Optional engines: **Observation**, **Avi** (aviation), **Authentication**

### Product definitions

Products are JSON files organized as `{root}/customers/{customer}/products/{product}.json`. Layers can be defined inline or referenced via `"json:path/to/layer.json"`. A product contains views, each view contains layers. Layer types include: `isoband`, `isoline`, `isolabel`, `arrow`, `symbol`, `number`, `circle`, `stream`, `map`, `postgis`, `location`, `time`, `background`, `legend`, `raster`, `fronts`, `windrose`, `graticule`, `frame`, `pictorial`, and others `osm` (see `LayerFactory.cpp`).

Dali requests: `?customer=X&product=Y&time=...&type=png`

### OGC layer system

The `wms/ogc/` directory contains a separate layer hierarchy that wraps Dali layers for OGC metadata (GetCapabilities). OGC layer types: `GridDataLayer`, `QueryDataLayer`, `PostGISLayer`, `ObservationLayer`, `NonTemporalLayer`. These handle time/elevation dimensions, style enumeration, and legend graphic generation.

### Caching

Multi-level: in-memory image cache (hash-keyed), filesystem cache for templates/JSON, ETag-based HTTP caching. Cache keys computed via `hash_value()` methods throughout the Product/View/Layer hierarchy.

## External dependencies

`REQUIRES = gdal jsoncpp cairo fmt librsvg ctpp2 configpp webp`

SmartMet libraries linked: `grid-content`, `grid-files`, `timeseries`, `spine`, `newbase`, `macgyver`, `trax`, `gis`, `giza`, `locus`, `dynlib`. Also: `heatmap`, `protobuf`, `boost_thread`, `boost_regex`, `boost_iostreams`.
