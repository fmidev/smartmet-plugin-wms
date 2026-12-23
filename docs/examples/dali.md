# Dali Test Examples

The Dali tests exercise the `/dali` endpoint directly, bypassing the WMS/WMTS layers.  Test inputs are `.get` files in [`test/input/`](../../test/input/) and expected outputs in [`test/output/`](../../test/output/).  Product JSON configurations are under [`test/dali/customers/`](../../test/dali/customers/).

Each request URL is decomposed into a table showing every query parameter and its effect.  Layer-specific URL overrides follow the pattern `l.{qid}.{setting}` and view overrides follow `v{n}.{setting}`.

## Contents

- [Product Basics](#product-basics)
  - [Output Formats](#output-formats)
    - <sub>[t2m_p](#t2m_p--svg-default) · [png](#png--png-output) · [png_truecolor](#png_truecolor--24-bit-png) · [png_maxcolors_20](#png_maxcolors_20--limited-palette-png) · [pdf](#pdf--pdf-output) · [t2m_p_geojson](#t2m_p_geojson--geojson-output) · [t2m_p_kml](#t2m_p_kml--kml-output)</sub>
  - [Data Tiles](#data-tiles)
    - <sub>[datatile_temperature](#datatile_temperature--datatile-single-band-temperature) · [datatile_wind](#datatile_wind--datatile-dual-band-wind-direction--speed) · [datatile_precipitation](#datatile_precipitation--datatile-single-band-precipitation-rasterlayer)</sub>
  - [Product Definition Conveniences](#product-definition-conveniences)
    - <sub>[autoclass](#autoclass--automatic-css-class-names) · [autoqid](#autoqid--automatic-query-ids) · [t2m_p_noqid](#t2m_p_noqid--layers-without-qid)</sub>
  - [Enabling and Hiding Layers](#enabling-and-hiding-layers)
    - <sub>[disable_svg](#disable_svg--conditionally-disabled-layer) · [enable_png](#enable_png--conditionally-enabled-layer) · [t2m_p_display_none](#t2m_p_display_none--hidden-layer-with-optimizesize)</sub>
- [Projections, Views and Data Selection](#projections-views-and-data-selection)
  - [CRS and Bounding Box](#crs-and-bounding-box)
    - <sub>[crs_bbox](#crs_bbox--crs-bounding-box-handling) · [symbols_coloured](#symbols_coloured--weather-symbols-in-multiple-projections)</sub>
  - [Pressure Levels and Elevations](#pressure-levels-and-elevations)
    - <sub>[t2m_level_\*](#t2m_level_--named-pressure-levels) · [t2m_elevation_\*](#t2m_elevation_--elevation-in-metres)</sub>
  - [Resolution](#resolution)
    - <sub>[resolution](#resolution--view-level-projection-resolution) · [high_resolution](#high_resolution--high-resolution-rendering)</sub>
  - [Multiple Views and Side-by-Side Products](#multiple-views-and-side-by-side-products)
    - <sub>[t2m_twice](#t2m_twice--two-views-side-by-side) · [t2m_twice_altered](#t2m_twice_altered--transformed-second-view) · [t2m_twice_margins](#t2m_twice_margins--views-with-margins-unclipped) · [t2m_twice_margins_clipped](#t2m_twice_margins_clipped--views-with-margins-clipped) · [ely_overlay](#ely_overlay--multi-customer-overlay)</sub>
  - [World Map Products](#world-map-products)
    - [ECMWF global temperature](#ecmwf-global-temperature)
    - [GFS global temperature](#gfs-global-temperature)
- [Isobands, Isolines and Labels](#isobands-isolines-and-labels)
  - [Basic Isobands](#basic-isobands)
    - <sub>[feelslike](#feelslike--feelslike-parameter) · [precipitation](#precipitation--precipitation-isobands) · [precipitation_warm](#precipitation_warm--precipitation-warm-season) · [radar](#radar--radar-precipitation)</sub>
  - [Suppressing Small Polygons](#suppressing-small-polygons)
    - <sub>[precipitation_minarea](#precipitation_minarea--suppress-small-polygons-geographic-area) · [precipitation_minarea_px](#precipitation_minarea_px--suppress-small-polygons-pixel-area)</sub>
  - [TFP — Thermal-Front Parameter diagnostics](#tfp--thermal-front-parameter-diagnostics)
  - [Isoband Labels](#isoband-labels)
    - <sub>[t2m_isoband_labels](#t2m_isoband_labels--labels-embedded-in-isoband-layer)</sub>
  - [Isolabels](#isolabels)
    - <sub>[isolabel](#isolabel--basic-isolabels) · [isolabel_angles](#isolabel_angles--angle-following-labels) · [isolabel_horizontal](#isolabel_horizontal--horizontal-labels-only) · [isolabel_cut](#isolabel_cut--cut-through-labels) · [isolabel_styles](#isolabel_styles--multiple-label-styles) · [isolabel_wide](#isolabel_wide--wide-formatted-labels) · [isolabel_concentric](#isolabel_concentric--concentric-closed-contours) · [isolabel_crossing](#isolabel_crossing--two-parameters-labelled-together) · [isolabel_dense](#isolabel_dense--dense-isovalue-grid)</sub>
- [Smoothing and Gridding](#smoothing-and-gridding)
  - [Cell Subdivision](#cell-subdivision)
    - <sub>[radar_subdivide](#radar_subdivide--bilinear-cell-subdivision-comparison-k--0-2-4-8)</sub>
  - [Smoothed Contours](#smoothed-contours)
    - <sub>[tmax_smooth](#tmax_smooth--smoothed-maximum-temperature) · [t2m_p_smooth](#t2m_p_smooth--smoothed-temperature)</sub>
  - [Pressure Smoothing Comparison](#pressure-smoothing-comparison)
  - [Grid Smoothers](#grid-smoothers)
    - [Grid smoother comparison](#grid-smoother-comparison)
    - [Grid smoother comparison — low cost](#grid-smoother-comparison--low-cost)
  - [Gridded Observations](#gridded-observations)
    - <sub>[obsgrid_temperature](#obsgrid_temperature--temperature-gridded-with-the-terrain) · [obsgrid_pressure](#obsgrid_pressure--pressure-with-the-plain-barnes-method) · [obsgrid_humidity](#obsgrid_humidity--humidity-limited-to-0100-) · [obsgrid_windspeed](#obsgrid_windspeed--wind-speed-without-negative-values) · [obsgrid_opendata_temperature](#obsgrid_opendata_temperature--observation-engine-source) · [obsgrid_bg_\*](#obsgrid_bg_--observations-correcting-a-forecast)</sub>
- [Maps and Geometry Layers](#maps-and-geometry-layers)
  - [Map Simplification](#map-simplification)
    - <sub>[map_baseline](#map_baseline--no-simplification-reference-image) · [map_simplifier_vw](#map_simplifier_vw--visvalingam-whyatt-simplification) · [map_amalgamate](#map_amalgamate--polygon-amalgamation) · [map_amalgamate_wide](#map_amalgamate_wide--doubled-gap-distance) · [map_amalgamate_extreme](#map_amalgamate_extreme--excessive-gap-distance-do-not-exceed) · [map_amalgamate_pathological](#map_amalgamate_pathological--algorithm-breakdown-at-10-the-recommended-distance) · [map_amalgamate_simplified](#map_amalgamate_simplified--amalgamation-followed-by-visvalingam-whyatt)</sub>
  - [Clipping to Geographic Boundaries](#clipping-to-geographic-boundaries)
    - <sub>[t2m_inside_finland](#t2m_inside_finland--clip-to-country-polygon) · [t2m_inside_simplified_finland](#t2m_inside_simplified_finland--clip-to-simplified-country-polygon) · [t2m_outside_finland](#t2m_outside_finland--clip-to-outside-country) · [frost_inside_simplified_finland](#frost_inside_simplified_finland--frost-probability-inside-finland)</sub>
  - [Clipping to Data Areas](#clipping-to-data-areas)
    - <sub>[t2m_inside_rain](#t2m_inside_rain--clip-isobands-to-rain-area) · [t2m_lines_inside_rain](#t2m_lines_inside_rain--isolines-clipped-to-rain-area)</sub>
  - [OpenStreetMap Background Maps](#openstreetmap-background-maps)
    - [Styles](#styles)
    - [Labels and weather data overlays](#labels-and-weather-data-overlays)
    - [Zoom levels and data resolution](#zoom-levels-and-data-resolution)
    - [Projections](#projections)
    - [Coastlines](#coastlines)
    - [Full OpenStreetMap data](#full-openstreetmap-data)
      - [Radar precipitation map](#radar-precipitation-map)
  - [PostGIS and WKT Geometry](#postgis-and-wkt-geometry)
    - <sub>[ice](#ice--ice-chart-from-postgis) · [wkt](#wkt--well-known-text-geometry)</sub>
  - [Graticule](#graticule)
    - <sub>[graticule](#graticule--basic-latlon-grid) · [graticule_goode](#graticule_goode--graticule-in-goode-projection) · [graticule_num_center](#graticule_num_center--centred-labels) · [graticule_num_center_edge](#graticule_num_center_edge--edge-centred-labels) · [graticule_num_cross](#graticule_num_cross--crossing-point-labels) · [graticule_ticks](#graticule_ticks--tick-marks-at-frame)</sub>
  - [Circles](#circles)
    - <sub>[circles](#circles--concentric-circles-at-cities) · [circles_labels_sw](#circles_labels_sw--circle-labels-sw-anchor) · [circles_labels_tr](#circles_labels_tr--circle-labels-tr-anchor)</sub>
  - [Location Label Placement](#location-label-placement)
    - <sub>[location_labels_fixed](#location_labels_fixed--fixed-ne-position) · [location_labels_greedy](#location_labels_greedy--greedy-placement) · [location_labels_priority_greedy](#location_labels_priority_greedy--population-sorted-greedy) · [location_labels_priority_greedy_bucketed](#location_labels_priority_greedy_bucketed--population-buckets--shorter-name-tiebreak) · [location_labels_sa](#location_labels_sa--simulated-annealing) · [location_labels_freespace](#location_labels_freespace--greedy-with-free-space-bias) · [location_labels_sa_freespace](#location_labels_sa_freespace--simulated-annealing-with-free-space-bias) · [location_labels_pan_invariant](#location_labels_pan_invariant--pan-invariant-greedy) · [location_labels_pan_invariant_shifted](#location_labels_pan_invariant_shifted--same-view-panned-05-east) · [location_labels_country_off / _on](#location_labels_country_off--_on--country-constraint)</sub>
- [Point Data: Numbers and Symbols](#point-data-numbers-and-symbols)
  - [Station Selection](#station-selection)
    - <sub>[latlon_positions](#latlon_positions--latlon-coordinate-list) · [latlon_positions_shifted](#latlon_positions_shifted--positions-with-per-station-label-offset) · [keyword](#keyword--keyword-based-station-selection) · [keyword_shifted](#keyword_shifted--keyword-stations-with-shifted-labels)</sub>
  - [Observation Numbers](#observation-numbers)
    - <sub>[temperature_fmisid](#temperature_fmisid--station-temperatures-by-fmi-id) · [opendata_temperature_fmisid](#opendata_temperature_fmisid--opendata-station-temperatures) · [opendata_temperature_fmisid_shift](#opendata_temperature_fmisid_shift--station-numbers-with-label-offset) · [opendata_temperature_grid](#opendata_temperature_grid--grid-spaced-observation-numbers) · [opendata_temperature_keyword](#opendata_temperature_keyword--keyword-selected-stations) · [synop_numbers](#synop_numbers--synop-observation-values)</sub>
  - [Model Values as Numbers](#model-values-as-numbers)
    - <sub>[ecmwf_data_numbers](#ecmwf_data_numbers--ecmwf-grid-point-values) · [ecmwfpoint_data_numbers](#ecmwfpoint_data_numbers--ecmwf-point-values) · [ecmwf_world_numbers](#ecmwf_world_numbers--ecmwf-global-grid-values)</sub>
  - [Weather Symbols](#weather-symbols)
    - <sub>[opendata_temperature_symbols](#opendata_temperature_symbols--smartmet-symbols) · [opendata_temperature_symbols_oddmitime](#opendata_temperature_symbols_oddmitime--odd-minute-valid-time) · [opendata_temperature_symbols_oddmitime_interval_back](#opendata_temperature_symbols_oddmitime_interval_back--time-interval-backward) · [opendata_temperature_symbols_oddmitime_interval_forward](#opendata_temperature_symbols_oddmitime_interval_forward--time-interval-forward) · [smartsymbol](#smartsymbol--smartmet-numeric-symbol-codes) · [smartsymbolnumber](#smartsymbolnumber--symbol-codes-as-numbers) · [weather](#weather--standard-weather-symbols)</sub>
  - [Overriding Symbols at Request Time](#overriding-symbols-at-request-time)
    - <sub>[weather-cssdef](#weather-cssdef--inline-css-override-via-url) · [weather-symbol-dataurl-get](#weather-symbol-dataurl-get--inline-svg-symbol-override) · [weather-base64json-symbol](#weather-base64json-symbol--base64-symbol-from-json)</sub>
  - [Lightning and Flash Density](#lightning-and-flash-density)
    - <sub>[flash_symbols](#flash_symbols--combined-flash-symbols) · [flash_cloud_symbols](#flash_cloud_symbols--cloud-flash-only) · [flash_ground_symbols](#flash_ground_symbols--ground-flash-only) · [flash_cloud_and_ground_symbols](#flash_cloud_and_ground_symbols--separate-symbol-types) · [heatmap](#heatmap--kernel-density-heatmap)</sub>
- [Wind](#wind)
  - [Wind Arrows](#wind-arrows)
    - <sub>[wind](#wind--basic-wind-arrows) · [wind_margin](#wind_margin--wind-arrows-with-map-margin) · [wind_minrotationspeed](#wind_minrotationspeed--arrow-rotation-threshold) · [wind_scaled](#wind_scaled--scaled-wind-arrows) · [wind_without_speed](#wind_without_speed--direction-only-arrows)</sub>
  - [Speed and Direction vs U/V Components](#speed-and-direction-vs-uv-components)
    - <sub>[hirlam_wind](#hirlam_wind--hirlam-wind-direction--speed) · [hirlam_uv](#hirlam_uv--hirlam-wind-uv-components)</sub>
  - [Wind Barbs and Wind Roses](#wind-barbs-and-wind-roses)
    - <sub>[windbarb](#windbarb--classic-wind-barbs) · [windrose](#windrose--wind-roses-at-stations)</sub>
  - [Observed Wind with Temperature](#observed-wind-with-temperature)
    - <sub>[opendata_meteorological_wind_keyword](#opendata_meteorological_wind_keyword--wind-by-keyword) · [opendata_meteorological_wind_keyword_plustemperatures](#opendata_meteorological_wind_keyword_plustemperatures--wind--temperature) · [opendata_meteorological_wind_grid](#opendata_meteorological_wind_grid--wind-on-grid) · [opendata_meteorological_wind_data_plustemperatures](#opendata_meteorological_wind_data_plustemperatures--wind--temperature-data) · [opendata_meteorological_wind_data_plustemperatures_aggregate_max](#opendata_meteorological_wind_data_plustemperatures_aggregate_max--time-aggregated-max-wind)</sub>
  - [Pictorial Waves and Wind](#pictorial-waves-and-wind)
    - <sub>[pictorial_waves](#pictorial_waves--wave-trains-on-a-rough-sea) · [pictorial_waves_skew](#pictorial_waves_skew--wave-trains-leaning-to-their-direction) · [pictorial_wind](#pictorial_wind--curling-wind-marks) · [pictorial_wind_land](#pictorial_wind_land--small-wind-marks-on-land) · [pictorial_wind_direction](#pictorial_wind_direction--wind-marks-from-speed-and-direction) · [pictorial_map](#pictorial_map--waves-and-wind-over-temperature) · [pictorial_tiles](#pictorial_tiles--pictures-which-continue-over-tile-edges) · [pictorial_jitter](#pictorial_jitter--pictures-moved-by-the-offsets-of-their-cells) · [pictorial_wind_grid](#pictorial_wind_grid--wind-marks-from-grid-data)</sub>
- [Annotations and SVG Styling](#annotations-and-svg-styling)
  - [Time and Timezone](#time-and-timezone)
    - <sub>[timelayer](#timelayer--time-annotation) · [timezone](#timezone--time-in-local-timezone)</sub>
  - [Text Output](#text-output)
    - <sub>[text](#text--svg-text-layer) · [monitoring](#monitoring--health-monitoring-text)</sub>
  - [SVG Effects and Reusable Definitions](#svg-effects-and-reusable-definitions)
    - <sub>[t2m_p_shadow](#t2m_p_shadow--svg-drop-shadow) · [t2m_pattern](#t2m_pattern--svg-pattern-fill) · [defs_circle](#defs_circle--svg-defs-with-reusable-shapes)</sub>
  - [SVG Clip Paths](#svg-clip-paths)
    - <sub>[clip](#clip--explicit-clippath-layer) · [circle](#circle--circular-clip-with-isobands)</sub>
- [Application Products](#application-products)
  - [Aviation Numbers and METAR](#aviation-numbers-and-metar)
    - <sub>[aviation_numbers](#aviation_numbers--aviation-temperature-numbers) · [aviation_numbers_multiple5](#aviation_numbers_multiple5--rounded-to-5-numbers) · [metar_basic](#metar_basic--aviation-metar-observations)</sub>
  - [WAFS Aviation Charts](#wafs-aviation-charts)
    - <sub>[wafs_temperature](#wafs_temperature--upper-level-temperature) · [wafs_wind](#wafs_wind--upper-level-wind-arrows) · [wafs_leveldata](#wafs_leveldata--level-data-display) · [wafs_windbarb](#wafs_windbarb--wafs-wind-barbs) · [wafs_windbarb_shifted](#wafs_windbarb_shifted--wind-barbs-with-label-offset) · [wafs_windbarb_graticulefill](#wafs_windbarb_graticulefill--wind-barbs-with-graticule-fill)</sub>
  - [Fire Weather](#fire-weather)
    - <sub>[forestfire](#forestfire--forest-fire-index-isobands) · [grassfire](#grassfire--grassfire-risk-by-named-region) · [grassfire_automatic](#grassfire_automatic--grassfire-risk-by-attribute-range)</sub>
  - [Fronts](#fronts)
    - <sub>[fronts](#fronts--weather-fronts)</sub>
  - [Hovmoeller Diagrams](#hovmoeller-diagrams)
    - <sub>[hovmoeller_geoph500](#hovmoeller_geoph500--geopotential-time--longitude) · [hovmoeller_geoph500_time_lat](#hovmoeller_geoph500_time_lat--geopotential-time--latitude) · [hovmoeller_temperature_time_level](#hovmoeller_temperature_time_level--temperature-time--pressure-level)</sub>

---

## Product Basics

### Output Formats

Dali can produce SVG (default), PNG, PDF, GeoJSON, KML, GeoTIFF, MVT, and DataTile from the same product definition.

#### t2m_p — SVG (default)

**Input:** [`test/input/t2m_p.get`](../../test/input/t2m_p.get)

```
GET /dali?customer=test&product=t2m_p&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `customer` | `test` | Customer directory |
| `product` | `t2m_p` | Product JSON: [`test/dali/customers/test/products/t2m_p.json`](../../test/dali/customers/test/products/t2m_p.json) |
| `time` | `200808050300` | Valid time: 2008-08-05 03:00 UTC |

Renders Scandinavian temperature isobands and isolines from the `kap` producer in the data's native CRS (500×500 px).  The product uses a `defs` block to define SVG symbols and CSS styles.  Output is SVG (default when no `type` is specified).

**Output:**

![t2m_p](../images/dali/t2m_p.png)

---

#### png — PNG output

**Input:** [`test/input/png.get`](../../test/input/png.get)

```
GET /dali?customer=test&product=t2m_p&type=png&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `customer` | `test` | Customer directory |
| `product` | `t2m_p` | Same product as above |
| `type` | `png` | Forces 8-bit palette PNG raster output |
| `time` | `200808050300` | Valid time: 2008-08-05 03:00 UTC |

Any product can be rasterised to PNG by supplying `type=png`.  Output is 500×500 px, 8-bit colour-mapped PNG (default ≤256 colours).

**Output:**

![png](../images/dali/png.png)

---

#### png_truecolor — 24-bit PNG

**Input:** [`test/input/png_truecolor.get`](../../test/input/png_truecolor.get)

```
GET /dali?customer=test&product=t2m_p&type=png&time=200808050300&png.truecolor=1 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `type` | `png` | PNG output |
| `png.truecolor` | `1` | Forces 24-bit true-colour PNG instead of palette |

**Output:**

![png_truecolor](../images/dali/png_truecolor.png)

---

#### png_maxcolors_20 — Limited palette PNG

**Input:** [`test/input/png_maxcolors_20.get`](../../test/input/png_maxcolors_20.get)

```
GET /dali?customer=test&product=t2m_p&type=png&time=200808050300&png.maxcolors=20 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `type` | `png` | PNG output |
| `png.maxcolors` | `20` | Caps the palette at 20 colours; reduces file size but introduces posterisation |

**Output:**

![png_maxcolors_20](../images/dali/png_maxcolors_20.png)

---

#### pdf — PDF output

**Input:** [`test/input/pdf.get`](../../test/input/pdf.get)

```
GET /dali?customer=test&product=t2m_p&time=200808050300&type=pdf HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `type` | `pdf` | Produces a vector PDF document |

Output is a scalable PDF (no rasterisation).

---

#### t2m_p_geojson — GeoJSON output

**Input:** [`test/input/t2m_p_geojson.get`](../../test/input/t2m_p_geojson.get)

```
GET /dali?customer=test&product=t2m_p&time=200808050300&type=geojson HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `type` | `geojson` | Exports isoband/isoline geometries as GeoJSON |

Polygon and line features are reprojected to WGS84 (EPSG:4326) in the output.

---

#### t2m_p_kml — KML output

**Input:** [`test/input/t2m_p_kml.get`](../../test/input/t2m_p_kml.get)

```
GET /dali?customer=test&product=t2m_p&time=200808050300&type=kml HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `type` | `kml` | Exports isoband/isoline geometries as KML (Google Earth) |

Note: listed in `.testignore` — output precision can vary between RHEL 7 and RHEL 8 environments.

---

### Data Tiles

#### datatile_temperature — DataTile: single-band temperature

**Input:** [`test/input/datatile_temperature.get`](../../test/input/datatile_temperature.get)

```
GET /dali?customer=grid&type=datatile&product=datatile_temperature&time=200808050800 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `customer` | `grid` | Grid data customer directory |
| `type` | `datatile` | RGBA-encoded float data PNG (bypasses SVG pipeline) |
| `product` | `datatile_temperature` | Product JSON: [`test/dali/customers/grid/products/datatile_temperature.json`](../../test/dali/customers/grid/products/datatile_temperature.json) |
| `time` | `200808050800` | Valid time: 2008-08-05 08:00 UTC |

Returns a 64x64 PNG tile where each pixel encodes a temperature value (parameter `T-K`) as a 16-bit quantised value in the R and G channels.  The A channel is 255 for valid pixels, 0 for missing data.  Scale and offset metadata are embedded in PNG `tEXt` chunks (`datatile:min`, `datatile:max`).

**Output:** [`test/output/datatile_temperature.get`](../../test/output/datatile_temperature.get) — PNG (binary, not a visual image)

---

#### datatile_wind — DataTile: dual-band wind direction + speed

**Input:** [`test/input/datatile_wind.get`](../../test/input/datatile_wind.get)

```
GET /dali?customer=grid&type=datatile&product=datatile_wind&time=200808050800 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `customer` | `grid` | Grid data customer directory |
| `type` | `datatile` | RGBA-encoded float data PNG |
| `product` | `datatile_wind` | Product JSON: [`test/dali/customers/grid/products/datatile_wind.json`](../../test/dali/customers/grid/products/datatile_wind.json) |
| `time` | `200808050800` | Valid time: 2008-08-05 08:00 UTC |

Returns a 64x64 PNG tile with two bands encoded in the RGBA channels: wind direction (DD-D) in R+G and wind speed (FF-MS) in B+A.  This is the dual-band encoding where valid values occupy [1, 65535] and 0 indicates missing data.  Metadata chunks include `datatile:min1/max1` (direction) and `datatile:min2/max2` (speed).

**Output:** [`test/output/datatile_wind.get`](../../test/output/datatile_wind.get) — PNG (binary)

---

#### datatile_precipitation — DataTile: single-band precipitation (RasterLayer)

**Input:** [`test/input/datatile_precipitation.get`](../../test/input/datatile_precipitation.get)

```
GET /dali?customer=grid&type=datatile&product=datatile_precipitation&time=200808050800 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `customer` | `grid` | Grid data customer directory |
| `type` | `datatile` | RGBA-encoded float data PNG |
| `product` | `datatile_precipitation` | Product JSON: [`test/dali/customers/grid/products/datatile_precipitation.json`](../../test/dali/customers/grid/products/datatile_precipitation.json) |
| `time` | `200808050800` | Valid time: 2008-08-05 08:00 UTC |

Returns a 64x64 PNG tile with 1-hour precipitation (PRECIP1H-KGM2) encoded as a single-band datatile via the `raster` layer type.

**Output:** [`test/output/datatile_precipitation.get`](../../test/output/datatile_precipitation.get) — PNG (binary)

---

### Product Definition Conveniences

#### autoclass — Automatic CSS class names

**Input:** [`test/input/autoclass.get`](../../test/input/autoclass.get)

```
GET /dali?customer=test&product=autoclass&time=200808050300&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `autoclass` | Product JSON: [`test/dali/customers/test/products/autoclass.json`](../../test/dali/customers/test/products/autoclass.json) |
| `type` | `svg` | Forces SVG output |

The `autoclass` feature generates CSS class names automatically from isoband/isoline limit values using a template such as `"Temperature_{}_{}"`; the lower and upper limits substitute the placeholders (using `None` for open-ended bands).  This eliminates the need to assign class names manually in every isoband specification.

**Output:**

![autoclass](../images/dali/autoclass.png)

---

#### autoqid — Automatic query IDs

**Input:** [`test/input/autoqid.get`](../../test/input/autoqid.get)

```
GET /dali?customer=test&product=autoqid&time=200808050300&format=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `autoqid` | Product JSON: [`test/dali/customers/test/products/autoqid.json`](../../test/dali/customers/test/products/autoqid.json) |
| `format` | `svg` | Alternative to `type=svg` for specifying SVG output |

The `autoqid` feature auto-generates `qid` values for each isoband/isoline from the band limits using a template such as `"temperature_{}_{}"`; the resulting `qid` can then be referenced in URL parameter overrides.  Unlike `autoclass` (which generates CSS class names), `autoqid` generates the query IDs used for URL-based overrides.

**Output:**

![autoqid](../images/dali/autoqid.png)

---

#### t2m_p_noqid — Layers without qid

**Input:** [`test/input/t2m_p_noqid.get`](../../test/input/t2m_p_noqid.get)

```
GET /dali?customer=test&product=t2m_p_noqid&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_p_noqid` | Product JSON: [`test/dali/customers/test/products/t2m_p_noqid.json`](../../test/dali/customers/test/products/t2m_p_noqid.json) |

Like `t2m_p` but the layers omit `qid` fields.  Without a `qid`, layers cannot be overridden via URL parameters but the product still renders correctly.

**Output:**

![t2m_p_noqid](../images/dali/t2m_p_noqid.png)

---

### Enabling and Hiding Layers

#### disable_svg — Conditionally disabled layer

**Input:** [`test/input/disable_svg.get`](../../test/input/disable_svg.get)

```
GET /dali?customer=test&product=disable_svg&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `disable_svg` | Product JSON: [`test/dali/customers/test/products/disable_svg.json`](../../test/dali/customers/test/products/disable_svg.json) |

A layer carrying `"disable": "svg"` is skipped entirely when rendering to SVG but rendered for PNG/PDF.  Useful for layers (e.g. pressure isolines) that are visually acceptable as vector but are too slow or heavy in SVG.

**Output:**

![disable_svg](../images/dali/disable_svg.png)

---

#### enable_png — Conditionally enabled layer

**Input:** [`test/input/enable_png.get`](../../test/input/enable_png.get)

```
GET /dali?customer=test&product=enable_png&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `enable_png` | Product JSON: [`test/dali/customers/test/products/enable_png.json`](../../test/dali/customers/test/products/enable_png.json) |

A layer carrying `"enable": ["png","pdf"]` is rendered only for those output formats and suppressed for SVG.  The product adds pressure isolines only for raster/PDF output.

**Output:**

![enable_png](../images/dali/enable_png.png)

---

#### t2m_p_display_none — Hidden layer with optimizesize

**Input:** [`test/input/t2m_p_display_none.get`](../../test/input/t2m_p_display_none.get)

```
GET /dali?customer=test&product=t2m_p&time=200808050300&l3.attributes.display=none&optimizesize=1 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `l3.attributes.display` | `none` | Sets `display=none` on layer `l3` via URL override, making it invisible |
| `optimizesize` | `1` | When set, layers with `display=none` are omitted from the output entirely (reducing file size) |

The `optimizesize` flag strips out hidden layers rather than leaving them as invisible elements in the SVG.

**Output:**

![t2m_p_display_none](../images/dali/t2m_p_display_none.png)

---

## Projections, Views and Data Selection

### CRS and Bounding Box

#### crs_bbox — CRS bounding box handling

**Input:** [`test/input/crs_bbox.get`](../../test/input/crs_bbox.get)

```
GET /dali?customer=test&product=crs_bbox&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `crs_bbox` | Product JSON: [`test/dali/customers/test/products/crs_bbox.json`](../../test/dali/customers/test/products/crs_bbox.json) |

Tests that the bounding box specified in the product is interpreted correctly in the product's CRS.  The product uses `"crs": "data"` with a smoother applied.

**Output:**

![crs_bbox](../images/dali/crs_bbox.png)

---

#### symbols_coloured — Weather symbols in multiple projections

The same `symbols_coloured` product is rendered in four different projections using the `projection.crs` URL override:

**Inputs:**
- [`test/input/symbols_coloured_native.get`](../../test/input/symbols_coloured_native.get) — data native CRS
- [`test/input/symbols_coloured_fin.get`](../../test/input/symbols_coloured_fin.get) — `projection.crs=EPSG:3067`
- [`test/input/symbols_coloured_webmercator.get`](../../test/input/symbols_coloured_webmercator.get) — `projection.crs=EPSG:3857`
- [`test/input/symbols_coloured_wgs84.get`](../../test/input/symbols_coloured_wgs84.get) — `projection.crs=WGS84`

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `symbols_coloured` | Product JSON: [`test/dali/customers/test/products/symbols_coloured.json`](../../test/dali/customers/test/products/symbols_coloured.json) |
| `projection.crs` | *(varies)* | Overrides the product's CRS on-the-fly |

Demonstrates that `projection.crs` can reproject any product at request time without modifying the JSON.

| Projection | Output |
|------------|--------|
| Native CRS | ![symbols_coloured_native](../images/dali/symbols_coloured_native.png) |
| EPSG:3067 (ETRS-TM35FIN) | ![symbols_coloured_fin](../images/dali/symbols_coloured_fin.png) |
| EPSG:3857 (WebMercator) | ![symbols_coloured_webmercator](../images/dali/symbols_coloured_webmercator.png) |
| WGS84 | ![symbols_coloured_wgs84](../images/dali/symbols_coloured_wgs84.png) |

---

### Pressure Levels and Elevations

#### t2m_level_* — Named pressure levels

**Input files:** [`test/input/t2m_level_1000.get`](../../test/input/t2m_level_1000.get), [`test/input/t2m_level_850.get`](../../test/input/t2m_level_850.get), [`test/input/t2m_level_300.get`](../../test/input/t2m_level_300.get)

```
GET /dali?customer=test&product=t2m_pressurelevel&time=20080909T1200&level=1000 HTTP/1.0
GET /dali?customer=test&product=t2m_pressurelevel&time=20080909T1200&level=850  HTTP/1.0
GET /dali?customer=test&product=t2m_pressurelevel&time=20080909T1200&level=300  HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_pressurelevel` | Product JSON: [`test/dali/customers/test/products/t2m_pressurelevel.json`](../../test/dali/customers/test/products/t2m_pressurelevel.json) |
| `time` | `20080909T1200` | Valid time: 2008-09-09 12:00 UTC |
| `level` | `1000` / `850` / `300` | Selects the pressure level in hPa from the `ecmwf_skandinavia_painepinta` producer |

The `level` parameter selects a pressure level slice; the producer must have data for that level.

| Level | Output |
|-------|--------|
| 1000 hPa | ![t2m_level_1000](../images/dali/t2m_level_1000.png) |
| 850 hPa | ![t2m_level_850](../images/dali/t2m_level_850.png) |
| 300 hPa | ![t2m_level_300](../images/dali/t2m_level_300.png) |

---

#### t2m_elevation_* — Elevation in metres

**Input files:** [`test/input/t2m_elevation_1000.get`](../../test/input/t2m_elevation_1000.get), [`test/input/t2m_elevation_850.get`](../../test/input/t2m_elevation_850.get), [`test/input/t2m_elevation_300.get`](../../test/input/t2m_elevation_300.get)

```
GET /dali?customer=test&product=t2m_pressurelevel&time=20080909T1200&elevation=1000 HTTP/1.0
GET /dali?customer=test&product=t2m_pressurelevel&time=20080909T1200&elevation=850  HTTP/1.0
GET /dali?customer=test&product=t2m_pressurelevel&time=20080909T1200&elevation=300  HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `elevation` | `1000` / `850` / `300` | Selects the level using the `elevation` parameter (in metres or hPa depending on data convention) |

The `elevation` parameter is an alternative to `level`; which one is applicable depends on the data source's level type convention.

| Elevation | Output |
|-----------|--------|
| 1000 m | ![t2m_elevation_1000](../images/dali/t2m_elevation_1000.png) |
| 850 m | ![t2m_elevation_850](../images/dali/t2m_elevation_850.png) |
| 300 m | ![t2m_elevation_300](../images/dali/t2m_elevation_300.png) |

---

### Resolution

#### resolution — View-level projection resolution

**Input:** [`test/input/resolution.get`](../../test/input/resolution.get)

```
GET /dali?customer=test&product=resolution&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `resolution` | Product JSON: [`test/dali/customers/test/products/resolution.json`](../../test/dali/customers/test/products/resolution.json) |

Two 500×500 views centred on Finland are placed side by side, each with a different `resolution` setting in their `projection` block (2.5 and 1.5 km/px).  Map layers use `minresolution` and `maxresolution` to select detail levels: a layer is drawn only when `minresolution <= resolution < maxresolution`.  The generalized borders (`minarea` 50, red) have `minresolution` 2 and are drawn in the coarser left view, the detailed borders (black) have `maxresolution` 2 and are drawn in the finer right view.

**Output:**

![resolution](../images/dali/resolution.png)

---

#### resolution_bbox — Resolution of a rectangular bounding box

**Input:** [`test/input/resolution_bbox_fine.get`](../../test/input/resolution_bbox_fine.get), [`test/input/resolution_bbox_coarse.get`](../../test/input/resolution_bbox_coarse.get)

```
GET /dali?customer=test&product=resolution_bbox&time=200808050300&type=svg HTTP/1.0
GET /dali?customer=test&product=resolution_bbox&time=200808050300&p.bbox=-500000,6400000,1500000,8400000&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `resolution_bbox` | Product JSON: [`test/dali/customers/test/products/resolution_bbox.json`](../../test/dali/customers/test/products/resolution_bbox.json) |
| `p.bbox` | `-500000,6400000,1500000,8400000` | A four times larger EPSG:3067 bounding box in the coarse test |

The same layer selection as above, but with the projection given as a bounding box and an image size, as in WMS GetMap requests: the resolution is computed from them (1 km/px and 4 km/px).  The fine image draws only the detailed black borders, the coarse one only the generalized red borders.

| Test | Output |
|------|--------|
| `resolution_bbox_fine` | ![resolution_bbox_fine](../images/dali/resolution_bbox_fine.png) |
| `resolution_bbox_coarse` | ![resolution_bbox_coarse](../images/dali/resolution_bbox_coarse.png) |

---

#### high_resolution — High resolution rendering

**Input:** [`test/input/high_resolution.get`](../../test/input/high_resolution.get)

```
GET /dali?customer=test&product=high_resolution&time=202006051200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `high_resolution` | Product JSON: [`test/dali/customers/test/products/high_resolution.json`](../../test/dali/customers/test/products/high_resolution.json) |
| `time` | `202006051200` | Valid time: 2020-06-05 12:00 UTC |

Tests rendering of a high-resolution model grid (e.g. HARMONIE/AROME).  Listed in `.testignore` as a debugging test case with non-deterministic output in CI.

*No reference output image available.*

---

### Multiple Views and Side-by-Side Products

#### t2m_twice — Two views side by side

**Input:** [`test/input/t2m_twice.get`](../../test/input/t2m_twice.get)

```
GET /dali?customer=test&product=t2m_twice&time=200808050300&v2.time_offset=1440 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_twice` | Product JSON: [`test/dali/customers/test/products/t2m_twice.json`](../../test/dali/customers/test/products/t2m_twice.json) |
| `v2.time_offset` | `1440` | Advances the valid time of view 2 by 1440 minutes (24 hours) |

The product defines two 500×500 px views (`v1`, `v2`) side by side in a 1030×520 canvas.  Each view includes temperature isobands, isolines, and a time label.  The URL overrides `v2.time_offset` to show T+24 h in the second panel.

**Output:**

![t2m_twice](../images/dali/t2m_twice.png)

---

#### t2m_twice_altered — Transformed second view

**Input:** [`test/input/t2m_twice_altered.get`](../../test/input/t2m_twice_altered.get)

```
GET /dali?customer=test&product=t2m_twice&time=200808050300
    &v2.time_offset=1440
    &v2.attributes.transform=translate%28500,1%29+rotate%2830%29+scale%280.75%29
    &v1.attributes.filter=url%28#shadow%29
    &v2.attributes.filter=url%28#shadow%29 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `v2.attributes.transform` | `translate(500,1) rotate(30) scale(0.75)` | Applies an SVG transform to view 2: shifted, rotated 30°, scaled 75% |
| `v1.attributes.filter` | `url(#shadow)` | Adds a drop-shadow filter to view 1 |
| `v2.attributes.filter` | `url(#shadow)` | Adds a drop-shadow filter to view 2 |

Demonstrates that SVG attributes (including `transform` and `filter`) can be set on any view via URL overrides.  The URL-encoded values `%28` = `(`, `%29` = `)`.

**Output:**

![t2m_twice_altered](../images/dali/t2m_twice_altered.png)

---

#### t2m_twice_margins — Views with margins (unclipped)

**Input:** [`test/input/t2m_twice_margins.get`](../../test/input/t2m_twice_margins.get)

```
GET /dali?customer=test&product=t2m_twice&time=200808050300
    &v2.time_offset=1440
    &v1.clip=0&v2.clip=0
    &v1.margin=5&v2.margin=10
    &projection.place=Helsinki&projection.resolution=1 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `v1.clip` | `0` | Disables clipping for view 1 (data may extend beyond the view boundary) |
| `v2.clip` | `0` | Disables clipping for view 2 |
| `v1.margin` | `5` | Adds a 5-pixel margin around view 1's data extent |
| `v2.margin` | `10` | Adds a 10-pixel margin around view 2's data extent |
| `projection.place` | `Helsinki` | Centres the projection on Helsinki |
| `projection.resolution` | `1` | Sets projection resolution to 1 km/px |

**Output:**

![t2m_twice_margins](../images/dali/t2m_twice_margins.png)

---

#### t2m_twice_margins_clipped — Views with margins (clipped)

**Input:** [`test/input/t2m_twice_margins_clipped.get`](../../test/input/t2m_twice_margins_clipped.get)

```
GET /dali?customer=test&product=t2m_twice&time=200808050300
    &v2.time_offset=1440
    &v1.clip=1&v2.clip=1
    &v1.margin=5&v2.margin=10
    &projection.place=Helsinki&projection.resolution=1 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `v1.clip` | `1` | Enables clipping for view 1 |
| `v2.clip` | `1` | Enables clipping for view 2 |

Same as `t2m_twice_margins` but clipping is re-enabled.  Layers are clipped to the view boundary even though a margin is specified.

**Output:**

![t2m_twice_margins_clipped](../images/dali/t2m_twice_margins_clipped.png)

---

#### ely_overlay — Multi-customer overlay

**Input:** [`test/input/ely_overlay.get`](../../test/input/ely_overlay.get)

```
GET /dali?customer=ely&product=temperatureoverlay&time=200808080000&type=svg HTTP/1.1
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `customer` | `ely` | Selects the `ely` customer directory (separate from `test`) |
| `product` | `temperatureoverlay` | Product JSON: [`test/dali/customers/ely/products/temperatureoverlay.json`](../../test/dali/customers/ely/products/temperatureoverlay.json) |
| `type` | `svg` | SVG output |

A second customer (`ely`) demonstrating that multiple customer configurations can coexist.  This overlay product uses a `number` layer with a masked legend background.

**Output:**

![ely_overlay](../images/dali/ely_overlay.png)

---

### World Map Products

These products render global-scale model data in various projections.  Each family (ECMWF, GFS) covers a standard set of projections; Pacific-centred views are available for equidistant cylindrical and WGS84 projections.

#### ECMWF global temperature

All EC world products use the `ecmwf_maailma_pinta` producer and a 1440×720 px canvas:

| Test | Projection | CRS | Input |
|------|-----------|-----|-------|
| `ec_world_eqc` | Equidistant Cylindrical (Atlantic) | `EPSG:4087` | [`ec_world_eqc.get`](../../test/input/ec_world_eqc.get) |
| `ec_world_eqc_pacific` | Equidistant Cylindrical (Pacific, lon₀=180°) | `+init=epsg:4087 +lon_0=180` | [`ec_world_eqc_pacific.get`](../../test/input/ec_world_eqc_pacific.get) |
| `ec_world_webmercator` | Web Mercator | `EPSG:3857` | [`ec_world_webmercator.get`](../../test/input/ec_world_webmercator.get) |
| `ec_world_wgs84_atlantic` | Geographic WGS84 (Atlantic) | `+init=epsg:4326` | [`ec_world_wgs84_atlantic.get`](../../test/input/ec_world_wgs84_atlantic.get) |
| `ec_world_wgs84_pacific` | Geographic WGS84 (Pacific, lon_wrap=180) | `+init=epsg:4326 +lon_wrap=180` | [`ec_world_wgs84_pacific.get`](../../test/input/ec_world_wgs84_pacific.get) |

The `+lon_wrap=180` modifier shifts the longitude seam to the antimeridian so that the Pacific Ocean is unbroken.

| Projection | Output |
|-----------|--------|
| EQC Atlantic | ![ec_world_eqc](../images/dali/ec_world_eqc.png) |
| EQC Pacific | ![ec_world_eqc_pacific](../images/dali/ec_world_eqc_pacific.png) |
| Web Mercator | ![ec_world_webmercator](../images/dali/ec_world_webmercator.png) |
| WGS84 Atlantic | ![ec_world_wgs84_atlantic](../images/dali/ec_world_wgs84_atlantic.png) |
| WGS84 Pacific | ![ec_world_wgs84_pacific](../images/dali/ec_world_wgs84_pacific.png) |

---

#### GFS global temperature

All GFS world products use the `gfs` producer.  In addition to the five standard projections, GFS also includes polar, Goode, Natural Earth, and Near-side Perspective views:

| Test | Projection | CRS |
|------|-----------|-----|
| `gfs_world_eqc` | EQC Atlantic | `+init=epsg:4087` |
| `gfs_world_eqc_pacific` | EQC Pacific (lon₀=180°) | `+init=epsg:4087 +lon_0=180` |
| `gfs_world_webmercator` | Web Mercator (Atlantic) | `EPSG:3857` |
| `gfs_world_webmercator_pacific` | Web Mercator (Pacific bbox) | `EPSG:3857` |
| `gfs_world_wgs84_atlantic` | Geographic WGS84 Atlantic | `+init=epsg:4326` |
| `gfs_world_wgs84_pacific` | Geographic WGS84 Pacific | `+init=epsg:4326 +lon_wrap=180` |
| `gfs_world_arctic` | Polar Stereographic (N) | `+proj=stere +lat_0=90` |
| `gfs_world_antarctic` | Polar Stereographic (S) | `+proj=stere +lat_0=-90` |
| `gfs_world_goode` | Goode Homolosine | `+proj=igh +lon_0=0` |
| `gfs_world_natural_earth` | Natural Earth | `+proj=natearth` |
| `gfs_world_perspective` | Near-side Perspective (h=3000 km) | `+proj=nsper +h=3000000 +lat_0=60 +lon_0=25` |
| `gfs_world_stereographic` | Polar Stereographic (Europe) | `+proj=stere +lat_0=90 +lat_ts=60 +lon_0=20` |

| Projection | Output |
|-----------|--------|
| EQC Atlantic | ![gfs_world_eqc](../images/dali/gfs_world_eqc.png) |
| EQC Pacific | ![gfs_world_eqc_pacific](../images/dali/gfs_world_eqc_pacific.png) |
| Web Mercator | ![gfs_world_webmercator](../images/dali/gfs_world_webmercator.png) |
| Web Mercator Pacific | ![gfs_world_webmercator_pacific](../images/dali/gfs_world_webmercator_pacific.png) |
| WGS84 Atlantic | ![gfs_world_wgs84_atlantic](../images/dali/gfs_world_wgs84_atlantic.png) |
| WGS84 Pacific | ![gfs_world_wgs84_pacific](../images/dali/gfs_world_wgs84_pacific.png) |
| Arctic | ![gfs_world_arctic](../images/dali/gfs_world_arctic.png) |
| Antarctic | ![gfs_world_antarctic](../images/dali/gfs_world_antarctic.png) |
| Goode Homolosine | ![gfs_world_goode](../images/dali/gfs_world_goode.png) |
| Natural Earth | ![gfs_world_natural_earth](../images/dali/gfs_world_natural_earth.png) |
| Perspective (h=3000 km) | ![gfs_world_perspective](../images/dali/gfs_world_perspective.png) |
| Stereographic (Europe) | ![gfs_world_stereographic](../images/dali/gfs_world_stereographic.png) |

---

## Isobands, Isolines and Labels

### Basic Isobands

#### feelslike — FeelsLike parameter

**Input:** [`test/input/feelslike.get`](../../test/input/feelslike.get)

```
GET /dali?customer=test&product=feelslike&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `feelslike` | Product JSON: [`test/dali/customers/test/products/feelslike.json`](../../test/dali/customers/test/products/feelslike.json) |

Renders isobands and isolines of the `FeelsLike` apparent-temperature parameter from the `pal_skandinavia` producer, using the same colour scale as regular temperature.

**Output:**

![feelslike](../images/dali/feelslike.png)

---

#### precipitation — Precipitation isobands

**Input:** [`test/input/precipitation.get`](../../test/input/precipitation.get)

```
GET /dali?customer=test&product=precipitation&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `precipitation` | Product JSON: [`test/dali/customers/test/products/precipitation.json`](../../test/dali/customers/test/products/precipitation.json) |

Renders precipitation isobands and isolines from `pal_skandinavia` in the data's native CRS.

**Output:**

![precipitation](../images/dali/precipitation.png)

---

#### precipitation_warm — Precipitation warm season

**Input:** [`test/input/precipitation_warm.get`](../../test/input/precipitation_warm.get)

```
GET /dali?customer=test&product=precipitation_warm&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `precipitation_warm` | Product JSON: [`test/dali/customers/test/products/precipitation_warm.json`](../../test/dali/customers/test/products/precipitation_warm.json) |

Uses a warm-season precipitation colour scale with finer class resolution in the low-intensity range.

**Output:**

![precipitation_warm](../images/dali/precipitation_warm.png)

---

#### radar — Radar precipitation

**Input:** [`test/input/radar.get`](../../test/input/radar.get)

```
GET /dali?customer=test&product=radar&time=20130910T1000 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `radar` | Product JSON: [`test/dali/customers/test/products/radar.json`](../../test/dali/customers/test/products/radar.json) |
| `time` | `20130910T1000` | Valid time: 2013-09-10 10:00 UTC |

Renders radar-derived precipitation rate (`PrecipitationRate`) from the `tutka_suomi_rr` producer with a blue sea background and country-fill.  Demonstrates isoband rendering on a 500×800 px product in the data's native CRS.

**Output:**

![radar](../images/dali/radar.png)

---

### Suppressing Small Polygons

#### precipitation_minarea — Suppress small polygons (geographic area)

**Input:** [`test/input/precipitation_minarea.get`](../../test/input/precipitation_minarea.get)

```
GET /dali?customer=test&product=precipitation&time=200808050300&l1.minarea=5000&l2.minarea=5000 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `l1.minarea` | `5000` | Drops isoband polygons smaller than 5000 m² for layer `l1` |
| `l2.minarea` | `5000` | Same for layer `l2` |

The `minarea` setting removes noise from scattered small polygons.  The default unit is m².

**Output:**

![precipitation_minarea](../images/dali/precipitation_minarea.png)

---

#### precipitation_minarea_px — Suppress small polygons (pixel area)

**Input:** [`test/input/precipitation_minarea_px.get`](../../test/input/precipitation_minarea_px.get)

```
GET /dali?customer=test&product=precipitation&time=200808050300&l1.minarea=1000&l2.minarea=1000&l1.areaunit=px^2&l2.areaunit=px^2 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `l1.minarea` | `1000` | Minimum polygon area threshold for layer `l1` |
| `l1.areaunit` | `px^2` | Interprets the area threshold in pixels² (screen-space) instead of m² |

Using `areaunit=px^2` makes the filter resolution-independent: useful when the product may be rendered at different map scales.

**Output:**

![precipitation_minarea_px](../images/dali/precipitation_minarea_px.png)

---

### TFP — Thermal-Front Parameter diagnostics

The TFP (Thermal-Front Parameter) diagnostic highlights baroclinic zones — boundaries where temperature/humidity changes sharply.  These three tests apply TFP isobands to different upper-level fields to reveal jet-stream edges, moisture boundaries, and frontal surfaces.  Each test is a `/dali?customer=test&product=tfp_*&type=png&time=200809101200` request.  See the [TFP metaparameter section in the reference](../reference.md) for the underlying scalar field options.

| Test | Field / Level | Product JSON | Output |
|------|---------------|--------------|--------|
| [`tfp_humidity.get`](../../test/input/tfp_humidity.get) | Humidity at 850 hPa (moisture boundaries) | [`tfp_humidity.json`](../../test/dali/customers/test/products/tfp_humidity.json) | ![tfp_h](../images/dali/tfp_humidity.png) |
| [`tfp_theta.get`](../../test/input/tfp_theta.get) | Potential temperature at 850 hPa (frontal surface marker) | [`tfp_theta.json`](../../test/dali/customers/test/products/tfp_theta.json) | ![tfp_t](../images/dali/tfp_theta.png) |
| [`tfp_wind.get`](../../test/input/tfp_wind.get) | Wind speed at 300 hPa (jet-stream edges) | [`tfp_wind.json`](../../test/dali/customers/test/products/tfp_wind.json) | ![tfp_w](../images/dali/tfp_wind.png) |

All three use the `ecmwf_skandinavia_painepinta` pressure-level producer, render to PNG (700×500 px) over Northern Europe in Web Mercator.

---

### Isoband Labels

Labels can be placed directly in the isoband definition with the `t2m_isoband_labels` test, or as a separate `IsolabelLayer` — see [Isolabels](#isolabels) below.

#### t2m_isoband_labels — Labels embedded in isoband layer

**Input:** [`test/input/t2m_isoband_labels.get`](../../test/input/t2m_isoband_labels.get)

```
GET /dali?customer=test&product=t2m_isoband_labels&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_isoband_labels` | Product JSON: [`test/dali/customers/test/products/t2m_isoband_labels.json`](../../test/dali/customers/test/products/t2m_isoband_labels.json) |

Demonstrates value labels embedded directly in the isoband layer specification.  Labels are drawn along the contour lines at a configured spacing.

**Output:**

![t2m_isoband_labels](../images/dali/t2m_isoband_labels.png)

---

### Isolabels

Labels along isolines using the dedicated `IsolabelLayer`.  The placement algorithm — multi-angle local-extremum scan, divisibility-weighted MST selection, data-probed orientation — is documented in [`isolabel_algorithms.md`](../isolabel_algorithms.md).  The tests below exercise each tunable in turn (angle handling, cut-through style, multi-style, wide labels, concentric/dense/crossing isolines).

#### isolabel — Basic isolabels

**Input:** [`test/input/isolabel.get`](../../test/input/isolabel.get)

```
GET /dali?customer=test&product=isolabel&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `isolabel` | Product JSON: [`test/dali/customers/test/products/isolabel.json`](../../test/dali/customers/test/products/isolabel.json) |

Uses the dedicated `isolabel` layer type to draw contour labels at a fixed spacing along isoline paths.

**Output:**

![isolabel](../images/dali/isolabel.png)

---

#### isolabel_angles — Angle-following labels

**Input:** [`test/input/isolabel_angles.get`](../../test/input/isolabel_angles.get)

```
GET /dali?customer=test&product=isolabel_angles&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `isolabel_angles` | Product JSON: [`test/dali/customers/test/products/isolabel_angles.json`](../../test/dali/customers/test/products/isolabel_angles.json) |

Labels are rotated to follow the tangent direction of the isoline.

**Output:**

![isolabel_angles](../images/dali/isolabel_angles.png)

---

#### isolabel_horizontal — Horizontal labels only

**Input:** [`test/input/isolabel_horizontal.get`](../../test/input/isolabel_horizontal.get)

```
GET /dali?customer=test&product=isolabel_horizontal&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `isolabel_horizontal` | Product JSON: [`test/dali/customers/test/products/isolabel_horizontal.json`](../../test/dali/customers/test/products/isolabel_horizontal.json) |

All labels are rendered horizontally regardless of isoline orientation; suitable when readability is prioritised over alignment with the contour.

**Output:**

![isolabel_horizontal](../images/dali/isolabel_horizontal.png)

---

#### isolabel_cut — Cut-through labels

**Input:** [`test/input/isolabel_cut.get`](../../test/input/isolabel_cut.get)

```
GET /dali?customer=test&product=isolabel_cut&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `isolabel_cut` | Product JSON: [`test/dali/customers/test/products/isolabel_cut.json`](../../test/dali/customers/test/products/isolabel_cut.json) |

The isoline is cut at each label position so the label appears embedded in the line rather than on top of it.

**Output:**

![isolabel_cut](../images/dali/isolabel_cut.png)

---

#### isolabel_styles — Multiple label styles

**Input:** [`test/input/isolabel_styles.get`](../../test/input/isolabel_styles.get)

```
GET /dali?customer=test&product=isolabel_styles&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `isolabel_styles` | Product JSON: [`test/dali/customers/test/products/isolabel_styles.json`](../../test/dali/customers/test/products/isolabel_styles.json) |

Demonstrates per-isoline label styling: each contour level can have its own font size, colour, and background.

**Output:**

![isolabel_styles](../images/dali/isolabel_styles.png)

---

#### isolabel_wide — Wide formatted labels

**Input:** [`test/input/isolabel_wide.get`](../../test/input/isolabel_wide.get)

```
GET /dali?customer=test&product=isolabel_wide&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `isolabel_wide` | Product JSON: [`test/dali/customers/test/products/isolabel_wide.json`](../../test/dali/customers/test/products/isolabel_wide.json) |

Sets `label.precision: 1` and `label.suffix: " hPa"` so labels render as `1015.0 hPa`.  Each candidate's collision box is sized from the actual rendered text, so wider labels reserve more space and the MST drops nearby competitors that would have fit at the default width.

**Output:**

![isolabel_wide](../images/dali/isolabel_wide.png)

---

#### isolabel_concentric — Concentric closed contours

**Input:** [`test/input/isolabel_concentric.get`](../../test/input/isolabel_concentric.get)

```
GET /dali?customer=test&product=isolabel_concentric&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `isolabel_concentric` | Product JSON: [`test/dali/customers/test/products/isolabel_concentric.json`](../../test/dali/customers/test/products/isolabel_concentric.json) |

Tightens the spacing thresholds (`min_distance_self: 80`, `min_distance_same: 30`, `min_distance_other: 15`) so closely nested closed pressure rings can each carry a label.  The MST keeps the ladder placement readable instead of collapsing labels into clusters.

**Output:**

![isolabel_concentric](../images/dali/isolabel_concentric.png)

---

#### isolabel_crossing — Two parameters labelled together

**Input:** [`test/input/isolabel_crossing.get`](../../test/input/isolabel_crossing.get)

```
GET /dali?customer=test&product=isolabel_crossing&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `isolabel_crossing` | Product JSON: [`test/dali/customers/test/products/isolabel_crossing.json`](../../test/dali/customers/test/products/isolabel_crossing.json) |

Labels two parameters at once — pressure plus temperature.  The SAT-based overlap test catches places where the two label sets cross at large angles; without SAT a corner-to-corner-only test would miss those collisions.

**Output:**

![isolabel_crossing](../images/dali/isolabel_crossing.png)

---

#### isolabel_dense — Dense isovalue grid

**Input:** [`test/input/isolabel_dense.get`](../../test/input/isolabel_dense.get)

```
GET /dali?customer=test&product=isolabel_dense&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `isolabel_dense` | Product JSON: [`test/dali/customers/test/products/isolabel_dense.json`](../../test/dali/customers/test/products/isolabel_dense.json) |

Generates pressure isolines at every 1 hPa via `isovalues: { start: 990, stop: 1010, step: 1 }`.  Every divisibility class — multiples of 10, 5, 2, and others — competes for placement; the divisibility weighting keeps the round numbers visible while the rest fill in only where there is room.

**Output:**

![isolabel_dense](../images/dali/isolabel_dense.png)

---

## Smoothing and Gridding

### Cell Subdivision

#### radar_subdivide — Bilinear cell subdivision comparison (K = 0, 2, 4, 8)

**Input:** [`test/input/radar_subdivide.get`](../../test/input/radar_subdivide.get)

```
GET /dali?customer=test&product=radar_subdivide&time=20130910T1000 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `radar_subdivide` | Product JSON: [`test/dali/customers/test/products/radar_subdivide.json`](../../test/dali/customers/test/products/radar_subdivide.json) |
| `time` | `20130910T1000` | Valid time: 2013-09-10 10:00 UTC |

Four-panel comparison over the SW Finland / Åland archipelago zoom at the same radar timestamp, each panel using a different value of the isoband layer's `subdivide` key. The top-left panel (`K = 0`) is the classic linear marching-squares output — note the sharp diamond-shaped lone-pixel polygons. With increasing `K` every interior level-curve segment is split into `K` shorter chords on the true bilinear level curve between the cell-edge intersections, turning the diamonds into progressively rounded four-lobed blobs. The cell-edge intersections themselves are identical across all four panels, which is what lets adjacent cells keep stitching together cleanly regardless of the `K` value. `K = 8` is close to the analytical bilinear shape; `K = 10` is the hard cap and produces only a sub-1 % further change.

See the [`subdivide` row in the isoband layer reference](../reference.md) and the [Bilinear cell subdivision section of the trax docs](https://github.com/fmidev/smartmet-library-trax/blob/master/docs/trax.md#bilinear-cell-subdivision) for the underlying math and limitations.

**Output:**

![radar_subdivide](../images/dali/radar_subdivide.png)

---

### Smoothed Contours

#### tmax_smooth — Smoothed maximum temperature

**Input:** [`test/input/tmax_smooth.get`](../../test/input/tmax_smooth.get)

```
GET /dali?customer=test&product=tmax_smooth&time=200101011200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `tmax_smooth` | Product JSON: [`test/dali/customers/test/products/tmax_smooth.json`](../../test/dali/customers/test/products/tmax_smooth.json) |

Applies a contouring smoother (`"smoother": {"degree": 1, "size": 1}`) to maximum temperature before rendering isobands; reduces jagged edges in coarse-resolution data.

**Output:**

![tmax_smooth](../images/dali/tmax_smooth.png)

---

#### t2m_p_smooth — Smoothed temperature

**Input:** [`test/input/t2m_p_smooth.get`](../../test/input/t2m_p_smooth.get)

```
GET /dali?customer=test&product=t2m_p_smooth&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_p_smooth` | Product JSON: [`test/dali/customers/test/products/t2m_p_smooth.json`](../../test/dali/customers/test/products/t2m_p_smooth.json) |

Same as `t2m_p` but with a stronger smoother applied to the temperature field, producing fewer and smoother contours.

**Output:**

![t2m_p_smooth](../images/dali/t2m_p_smooth.png)

---

### Pressure Smoothing Comparison

The same European pressure field is rendered with several smoothing pipelines so the visual effect of each can be compared side by side.

Each test is a `/dali?customer=test&product=pressure_europe[_variant]&time=200808050300` request.  All variants share the same product structure — only the `filter` block on the isoband/isoline layers changes.

| Test | Filter | Product JSON | Output |
|------|--------|--------------|--------|
| [`pressure_europe.get`](../../test/input/pressure_europe.get) | None — raw isobands and isolines | [`pressure_europe.json`](../../test/dali/customers/test/products/pressure_europe.json) | ![pe](../images/dali/pressure_europe.png) |
| [`pressure_europe_bezier.get`](../../test/input/pressure_europe_bezier.get) | Bezier curve fitting on the contour polylines, accuracy `5.0 px` (no pre-smoothing of the field) | [`pressure_europe_bezier.json`](../../test/dali/customers/test/products/pressure_europe_bezier.json) | ![pe_b](../images/dali/pressure_europe_bezier.png) |
| [`pressure_europe_bezier_compare.get`](../../test/input/pressure_europe_bezier_compare.get) | Side-by-side comparison: no Bezier vs accuracy `2`/`3`/`5 px` | [`pressure_europe_bezier_compare.json`](../../test/dali/customers/test/products/pressure_europe_bezier_compare.json) | ![pe_bc](../images/dali/pressure_europe_bezier_compare.png) |
| [`pressure_europe_gaussian.get`](../../test/input/pressure_europe_gaussian.get) | Gaussian filter applied to the field before contouring | [`pressure_europe_gaussian.json`](../../test/dali/customers/test/products/pressure_europe_gaussian.json) | ![pe_g](../images/dali/pressure_europe_gaussian.png) |
| [`pressure_europe_gaussian_bezier.get`](../../test/input/pressure_europe_gaussian_bezier.get) | Gaussian filter on the field + Bezier fitting on the contours | [`pressure_europe_gaussian_bezier.json`](../../test/dali/customers/test/products/pressure_europe_gaussian_bezier.json) | ![pe_gb](../images/dali/pressure_europe_gaussian_bezier.png) |
| [`pressure_europe_tukey.get`](../../test/input/pressure_europe_tukey.get) | Tukey biweight filter (robust to outliers) on the field | [`pressure_europe_tukey.json`](../../test/dali/customers/test/products/pressure_europe_tukey.json) | ![pe_t](../images/dali/pressure_europe_tukey.png) |

The Bezier `accuracy` parameter is the maximum allowed deviation (in pixels) of the fitted cubic curve from the source polyline.  The minimum allowed value is 2 px — below that the moment-matching fitter starts producing extreme control points that project far outside the view.  Higher accuracy values give smoother, more compact paths at the cost of (mostly imperceptible) visual fidelity.  The `_compare` test renders the same field at four accuracy settings in a 2×2 grid for direct visual comparison.

To eliminate gaps between adjacent isobands' shared edges, the bezier code keeps a per-request cache of fitted cubics keyed by canonical-direction polyline.  The cache works for whole rings (rotation- and direction-invariant via canonical-form lookup) and for sub-segments split at counter-flagged corners and at view-boundary vertices.  Isolines drawn over isobands hit the same cache.  Sub-pixel residual differences may remain where contour ghostlines diverge between rings, but they fall well below the chosen accuracy threshold.

The fitting algorithm is a C++ port of [Raph Levien](https://raphlinus.github.io/)'s moment-matching cubic Bezier fitter from the Rust [`kurbo`](https://github.com/linebender/kurbo) library, which itself implements ideas from his 2009 UC Berkeley PhD thesis [*From Spiral to Spline: Optimal Techniques in Interactive Curve Design*](https://www.levien.com/phd/thesis.pdf).  The algorithm computes the signed area and first moment of the source curve segment and solves a quartic polynomial for cubic control points whose moments match.  The original Rust implementation is dual-licensed Apache-2.0 / MIT.

---

### Grid Smoothers

#### Grid smoother comparison

**Input:** [`test/input/smoother_compare.get`](../../test/input/smoother_compare.get)

```
GET /dali?customer=test&product=smoother_compare&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `smoother_compare` | Product JSON: [`test/dali/customers/test/products/smoother_compare.json`](../../test/dali/customers/test/products/smoother_compare.json) |
| `time` | `200808050300` | Valid time: 2008-08-05 03:00 UTC |

Five panels over the same `pal_skandinavia` temperature field: the unsmoothed original followed by the four grid smoothers applied **at a matched scale** so the comparison is about each filter's *character* rather than how hard it happens to be pushed. The Savitzky-Golay `size 3` (7×7) window sets the reference scale; `box`, `median` and `morphology` are tuned to remove the same spatial scale (`box radius 1, passes 3`; `median radius 2`; `morphology radius 2`) — note that at equal `radius` the rank/morphological filters would remove far more than the polynomial fit, which is what made the earlier per-method gallery misleading.

At this matched scale the differences are qualitative: **Savitzky-Golay** keeps the most fine detail and the strongest extrema (and costs the most); **box** removes the same scale of structure but, as a linear low-pass, attenuates the cold pockets the most; **median** gives sharp, overshoot-free edges (every output value existed in the input) and holds features broader than its window; **morphology** (openclose) keeps the magnitude of the broad extrema but leaves visibly blocky, axis-aligned boundaries. See the [Smoother structure section of the reference](../reference.md) for the full parameter list and the [Trax grid smoother docs](https://github.com/fmidev/smartmet-library-trax) for the algorithms.

**Output:**

![smoother_compare](../images/smoother_compare.png)

---

#### Grid smoother comparison — low cost

**Input:** [`test/input/smoother_compare_small.get`](../../test/input/smoother_compare_small.get)

```
GET /dali?customer=test&product=smoother_compare_small&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `smoother_compare_small` | Product JSON: [`test/dali/customers/test/products/smoother_compare_small.json`](../../test/dali/customers/test/products/smoother_compare_small.json) |
| `time` | `200808050300` | Valid time: 2008-08-05 03:00 UTC |

The companion to the comparison above, but with every method at its **minimal setting** (Savitzky-Golay reduced to a 5×5 window; `box`, `median` and `morphology` to a single 3×3-class pass). The previous example is tuned to equal smoothing *quality*, which makes Savitzky-Golay look like the obvious choice — but it is the slowest filter, whereas `box` and `morphology` cost O(N) per pass independent of radius and `median` grows with radius. This panel answers the practical question on a loaded server: *which is the cheapest filter that smooths well enough?* A single cheap `box r1 p1` pass already removes the grid speckle nearly as well as the much more expensive Savitzky-Golay fit. Prefer `box` for plain smoothing, `median`/`morphology` for their edge/speckle behaviour, and reserve Savitzky-Golay for when exact extremum-height preservation is genuinely required. See the [Smoother structure section of the reference](../reference.md) for the per-method cost notes.

**Output:**

![smoother_compare_small](../images/smoother_compare_small.png)

---

### Gridded Observations

These products draw point observations gridded with the terrain by the plugin itself (see
[Gridded observations](../gridding.md)). The producers are defined in the `gridding` group of
`test/cnf/wms.conf`: `synop_europe` grids the European SYNOP point querydata of
smartmet-test-data, `opendata_europe` the Finnish observations of the observation engine's test
database. Both use the 20 km Europe terrain `test/cnf/gridding/europe_3035_20km.tif` in
EPSG:3035; the Europe products draw the whole gridding area, the extent of the grid points
`2010000,1210000,6990000,5590000` in EPSG:3035.

On top of the gridded field the products draw the observations themselves as small circles, with
a symbol layer reading the source of the gridding (`synop` point querydata or `opendata`
observations) at every station (`"layout": "data"`):

```json
{
    "qid": "obs",
    "layer_type": "symbol",
    "producer": "synop",
    "parameter": "Temperature",
    "symbols": "json:obsgrid/temperature_markers.json",
    "css": "isobands/temperature.css",
    "positions": { "layout": "data" }
}
```

The marker selections (`layers/obsgrid/*_markers.json`) are the isoband limits with the `obsdot`
symbol (radius 1.5 px, a 0.2 px black outline), so each circle has the colour of the isoband its
observed value belongs to. Where the colour of a circle differs from the field around it, the
gridded value at the station differs from the observation by at least the band boundary.
Stations without a value are not drawn.

---

#### obsgrid_temperature — Temperature gridded with the terrain

**Input:** [`test/input/obsgrid_temperature.get`](../../test/input/obsgrid_temperature.get)

```
GET /dali?customer=test&product=obsgrid_temperature&time=200812050600 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `obsgrid_temperature` | Product JSON: [`test/dali/customers/test/products/obsgrid_temperature.json`](../../test/dali/customers/test/products/obsgrid_temperature.json) |

Isobands and isolines of the SYNOP temperatures of 2008-12-05 06 UTC. The default method fits a
local regression on the height, the terrain position and the fraction of sea (the producer has a
`sea_fraction` raster), and spreads the residuals with height-aware optimal interpolation, so the
Alps, the Scandinavian mountains and the other ranges come out colder than the valleys and the
sea, although no station lies on most of the summits. Over the open sea the trend keeps the sea
effect seen at the coastal stations instead of extrapolating it. The image is 1024x901
pixels so that the individual stations can be told apart. The same product as PNG is tested by
`obsgrid_temperature_png`.

**Output:**

![obsgrid_temperature](../images/dali/obsgrid_temperature.png)

---

#### obsgrid_pressure — Pressure with the plain Barnes method

**Input:** [`test/input/obsgrid_pressure.get`](../../test/input/obsgrid_pressure.get)

```
GET /dali?customer=test&product=obsgrid_pressure&time=200812050600 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `obsgrid_pressure` | Product JSON: [`test/dali/customers/test/products/obsgrid_pressure.json`](../../test/dali/customers/test/products/obsgrid_pressure.json) |

The `Pressure` parameter of `synop_europe` is configured with `method = "barnes"`: no terrain
predictors, one 80 km residual pass and a looser gross error threshold. Sea level pressure has
no height dependency, so the result is a smooth field: here a low over the North Sea and high
pressure over Russia and the eastern Mediterranean. Country borders are drawn from the
`natural_earth` test database. The station circles show the smoothing: some stations on the west
coast of Britain observe 980-990 hPa inside the 970-980 hPa low, and single stations north of
Scotland and in the North Sea observe 970-980 hPa outside it.

**Output:**

![obsgrid_pressure](../images/dali/obsgrid_pressure.png)

---

#### obsgrid_humidity — Humidity limited to 0...100 %

**Input:** [`test/input/obsgrid_humidity.get`](../../test/input/obsgrid_humidity.get)

```
GET /dali?customer=test&product=obsgrid_humidity&time=200812050600 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `obsgrid_humidity` | Product JSON: [`test/dali/customers/test/products/obsgrid_humidity.json`](../../test/dali/customers/test/products/obsgrid_humidity.json) |

The `Humidity` parameter of `synop_europe` is gridded with the terrain method with
`prior_lapse_rate = 0`, `lolimit = 0` and `hilimit = 100` (see
[Limited values](../gridding.md#limited-values)). The isobands have a red class above 100 % and
below 0 %, and none is drawn. Without the limits the same field reaches 101.3 % in the tile of
`tiles_gettile_geotiff_obsgrid_humidity`, which delivers the values as GeoTIFF; with them its
maximum is 100 %. Most of central and eastern Europe is saturated (95...100 %) on this
December morning.

**Output:**

![obsgrid_humidity](../images/dali/obsgrid_humidity.png)

---

#### obsgrid_windspeed — Wind speed without negative values

**Input:** [`test/input/obsgrid_windspeed.get`](../../test/input/obsgrid_windspeed.get)

```
GET /dali?customer=test&product=obsgrid_windspeed&time=200812050600 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `obsgrid_windspeed` | Product JSON: [`test/dali/customers/test/products/obsgrid_windspeed.json`](../../test/dali/customers/test/products/obsgrid_windspeed.json) |

`WindSpeedMS`, read from the combined wind parameter of the SYNOP querydata, gridded with the
terrain method, `prior_lapse_rate = 0` and `lolimit = 0`. A second isoband layer draws negative
values in red. Without the limit the trend goes negative at the calm eastern edge of the grid
and in a few spots in the Balkans; with it there are none, and the rest of the field is the
same.

| Without `lolimit` | With `lolimit = 0` (the test) |
|-------------------|-------------------------------|
| ![obsgrid_windspeed without the limit](../images/dali/obsgrid_windspeed_unlimited.png) | ![obsgrid_windspeed](../images/dali/obsgrid_windspeed.png) |

---

#### obsgrid_opendata_temperature — Observation engine source

**Input:** [`test/input/obsgrid_opendata_temperature.get`](../../test/input/obsgrid_opendata_temperature.get)

```
GET /dali?customer=test&product=obsgrid_opendata_temperature&time=201308051500&type=png HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `obsgrid_opendata_temperature` | Product JSON: [`test/dali/customers/test/products/obsgrid_opendata_temperature.json`](../../test/dali/customers/test/products/obsgrid_opendata_temperature.json) |
| `type` | `png` | PNG output |

Temperatures of 2013-08-05 15 UTC from the observation engine (`opendata`, hourly), gridded on
the same European terrain and drawn in EPSG:3067 over Finland at 614x1024 pixels. The test
database holds Finnish stations only, so the field is defined by them alone.

**Output:**

![obsgrid_opendata_temperature](../images/dali/obsgrid_opendata_temperature.png)

---

#### obsgrid_bg_* — Observations correcting a forecast

With a `background` setting the observations correct a forecast instead of being gridded on
their own (see [Correcting a background](../gridding.md#correcting-a-background)). Each case
has the forecast alone and the corrected analysis on the same map, both with the stations drawn
as circles coloured like the isobands: on the forecast they show where it goes wrong, on the
corrected analysis they blend in.

| Test | Producer | Time | Product |
|------|----------|------|---------|
| [`obsgrid_bg_ifs_background`](../../test/input/obsgrid_bg_ifs_background.get) | `ifs_europe` | 2026-01-21 06 UTC | [JSON](../../test/dali/customers/test/products/obsgrid_bg_ifs_background.json) |
| [`obsgrid_bg_ifs_temperature`](../../test/input/obsgrid_bg_ifs_temperature.get) | `ifs_europe_corrected` | 2026-01-21 06 UTC | [JSON](../../test/dali/customers/test/products/obsgrid_bg_ifs_temperature.json) |
| [`obsgrid_bg_ifs_pressure_background`](../../test/input/obsgrid_bg_ifs_pressure_background.get) | `ifs_europe` | 2026-01-21 06 UTC | [JSON](../../test/dali/customers/test/products/obsgrid_bg_ifs_pressure_background.json) |
| [`obsgrid_bg_ifs_pressure`](../../test/input/obsgrid_bg_ifs_pressure.get) | `ifs_europe_corrected` | 2026-01-21 06 UTC | [JSON](../../test/dali/customers/test/products/obsgrid_bg_ifs_pressure.json) |
| [`obsgrid_bg_hirlam_background`](../../test/input/obsgrid_bg_hirlam_background.get) | `hirlam` | 2013-03-19 12 UTC | [JSON](../../test/dali/customers/test/products/obsgrid_bg_hirlam_background.json) |
| [`obsgrid_bg_hirlam_temperature`](../../test/input/obsgrid_bg_hirlam_temperature.get) | `fmi_hirlam` | 2013-03-19 12 UTC | [JSON](../../test/dali/customers/test/products/obsgrid_bg_hirlam_temperature.json) |

**ECMWF IFS +24 h temperature corrected by 2966 European stations.** On the forecast many
stations differ from the isobands around them; on the corrected analysis they blend in, while
over the seas the forecast is kept.

| Forecast | Corrected |
|----------|-----------|
| ![obsgrid_bg_ifs_background](../images/dali/obsgrid_bg_ifs_background.png) | ![obsgrid_bg_ifs_temperature](../images/dali/obsgrid_bg_ifs_temperature.png) |

**Sea level pressure, method `barnes` without a height dependency.** The Atlantic low keeps
its forecast depth where there are no observations, and the stations adjust it near the
coasts.

| Forecast | Corrected |
|----------|-----------|
| ![obsgrid_bg_ifs_pressure_background](../images/dali/obsgrid_bg_ifs_pressure_background.png) | ![obsgrid_bg_ifs_pressure](../images/dali/obsgrid_bg_ifs_pressure.png) |

**HIRLAM +36 h temperature corrected by 189 FMI stations on a 5 km terrain.** HIRLAM's own
orography moves the forecast to the actual heights. The cropped test HIRLAM covers only the
slanted strip of the left image; outside it the observations alone are used, and the
background fades out over about 50 km from the edges of its data.

| Forecast | Corrected |
|----------|-----------|
| ![obsgrid_bg_hirlam_background](../images/dali/obsgrid_bg_hirlam_background.png) | ![obsgrid_bg_hirlam_temperature](../images/dali/obsgrid_bg_hirlam_temperature.png) |

---

## Maps and Geometry Layers

### Map Simplification

The `MapLayer` honours four optional settings that thin the polygons returned by PostGIS before they are clipped, projected and rendered:

- an amalgamator that merges nearby polygons via constrained Delaunay triangulation,
- a Visvalingam-Whyatt simplifier with a pixel-based tolerance (Douglas-Peucker is no longer supported — see the [Map structure documentation](../reference.md#map-amalgamation-and-simplification) for why),
- the legacy `minarea` (km²) and `mindistance` (km) filters.

The GIS engine applies them in the order amalgamator → `minarea` → `mindistance` → simplifier, so that `minarea` and the new simplifier operate on the merged outline. See the [Map structure documentation](../reference.md#map-amalgamation-and-simplification) for the algorithmic background and a "Choosing an algorithm" comparison.

The seven examples below all render the same Northern-Baltic view (lon 18°–27°, lat 59°–65°, 900×600 px) using the `gshhg.gshhs_h_l1` table (the GSHHG high-resolution L1 land polygons, ≈ 200 m vertex spacing). A bbox prefilter (`the_geom && ST_MakeEnvelope(17, 58, 28, 66, 4326)`) is added to every test so that the engine reads only the ~14 000 polygons in the area instead of all 144 000 globally — without that filter the amalgamator would attempt a Delaunay triangulation of every island in the world. They are directly comparable so that the visual effect of each option is easy to read.

The four amalgamation examples (`map_amalgamate`, `map_amalgamate_wide`, `map_amalgamate_extreme`, `map_amalgamate_pathological`) form a deliberate calibration sequence at `amalgamation_length` 0.01 → 0.02 → 0.05 → 0.1, so that the visual cost of pushing the gap distance past a sensible value for the rendering pixel scale is easy to read off the gallery PNGs. The pathological case is included to show that the algorithm degrades gracefully — it produces valid topology even at clearly absurd distances.

Apart from the baseline (which keeps every vertex), every other example applies `minarea=2` (km²) after simplification / amalgamation. This is the standard "drop islands that are below ~2 px² at the rendered scale" filter; the point of running the amalgamator first is that nearby small islands first merge into one larger landmass and only then face the area filter, so an archipelago survives as a chunky shape instead of being thrown away entirely.

> **Units.** A plain number for `amalgamation_length` is in **CRS coordinate units** of the map data — at this latitude (≈ 60° N), 1° lat ≈ 111 km and 1° lon ≈ 56 km, so `amalgamation_length=0.01` ≈ 0.6 km. Prefer explicit units such as `"amalgamation_length": "0.01deg"` or `"1km"`, see [Lengths and areas](../reference.md#lengths-and-areas); `map_amalgamate_units` renders `map_amalgamate` with units and gives the identical image. The simplifier's `tolerance` is in **pixels** at the active projection. `minarea` is in **km²** unless given with a unit.

#### map_baseline — No simplification (reference image)

**Input:** [`test/input/map_baseline.get`](../../test/input/map_baseline.get)

```
GET /dali?customer=test&product=map_baseline HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `map_baseline` | [`test/dali/customers/test/products/map_baseline.json`](../../test/dali/customers/test/products/map_baseline.json) |

The unfiltered source data from `gshhg.gshhs_h_l1`: every coastline vertex from the high-resolution GSHHG product is kept (≈ 45 000 vertices in the rendered output). The Stockholm archipelago, Finland's southwestern archipelago and Åland are visible as dense clusters of individual skerries — exactly the kind of data the simplifier and amalgamator are designed to thin. This image is the reference against which the simplification settings below should be compared.

**Output:**

![map_baseline](../images/dali/map_baseline.png)

---

#### map_simplifier_vw — Visvalingam-Whyatt simplification

**Input:** [`test/input/map_simplifier_vw.get`](../../test/input/map_simplifier_vw.get)

```
GET /dali?customer=test&product=map_simplifier_vw HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `map_simplifier_vw` | [`test/dali/customers/test/products/map_simplifier_vw.json`](../../test/dali/customers/test/products/map_simplifier_vw.json) |

Same data as the baseline with `simplifier="visvalingam_whyatt"`, `tolerance=5.0` pixels, and `minarea=2` (km²). About 89 % of the source vertices are removed (≈ 5 200 vertices remain). VW iteratively removes the vertex whose triangle with its neighbours has the smallest area, which preserves the overall shape character — bays and peninsulas remain recognisable, and the silhouette is blockier rather than ragged. Note that without amalgamation, `minarea` deletes every individual island that is below the threshold; large stretches of the archipelago that would survive amalgamation are lost.

**Output:**

![map_simplifier_vw](../images/dali/map_simplifier_vw.png)

---

#### map_amalgamate — Polygon amalgamation

**Input:** [`test/input/map_amalgamate.get`](../../test/input/map_amalgamate.get)

```
GET /dali?customer=test&product=map_amalgamate HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `map_amalgamate` | [`test/dali/customers/test/products/map_amalgamate.json`](../../test/dali/customers/test/products/map_amalgamate.json) |

Same data as the baseline with `amalgamation_length=0.01` (≈ 0.6 km gap-bridging), `amalgamation_mainland_area=1000` km² with `amalgamation_mainland_amalgamate=true`, and `minarea=2` (km²). The amalgamator triangulates the gaps between polygons via constrained Delaunay; gap triangles whose edges are all shorter than `amalgamation_length` are accepted as part of the merged outline. Mainland polygons (Finnish, Estonian, Latvian coasts in this view) are above the 1000 km² threshold and would otherwise dominate the CDT input vertex count, so they are routed to a per-polygon CDT pass instead — far cheaper than including them in the global cluster CDT, but it still closes their own bays/inlets below the gap-triangle threshold. The visible result is a coastline that reads as solid rather than fingered.

Compared to the simplifier-only examples above, far more of the archipelago survives: nearby skerries that are individually smaller than 2 km² merge into a single landmass that exceeds the threshold and is therefore kept. This is a topology change that GEOS' `SimplifyPreserveTopology` cannot perform — that simplifier would leave each tiny island as its own (simplified) polygon.

**Output:**

![map_amalgamate](../images/dali/map_amalgamate.png)

---

#### map_amalgamate_wide — Doubled gap distance

**Input:** [`test/input/map_amalgamate_wide.get`](../../test/input/map_amalgamate_wide.get)

```
GET /dali?customer=test&product=map_amalgamate_wide HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `map_amalgamate_wide` | [`test/dali/customers/test/products/map_amalgamate_wide.json`](../../test/dali/customers/test/products/map_amalgamate_wide.json) |

Same as `map_amalgamate` with `amalgamation_length` doubled from `0.01` to `0.02` (≈ 1.2 km gap-bridging at 60° N). Useful for calibrating how aggressive the gap distance should be at a given rendering pixel scale: at this view the silhouette still reads cleanly along the Finnish coast, but the Stockholm and Åland archipelagos dissolve further into solid blobs and clusters of small skerries in the southern bbox start to merge into single landmasses. Pushing the distance further would eventually produce a coastline that no longer looks like the source dataset — at twice the default the result is still recognisable but visibly more abstract than `map_amalgamate`.

**Output:**

![map_amalgamate_wide](../images/dali/map_amalgamate_wide.png)

---

#### map_amalgamate_extreme — Excessive gap distance (do not exceed)

**Input:** [`test/input/map_amalgamate_extreme.get`](../../test/input/map_amalgamate_extreme.get)

```
GET /dali?customer=test&product=map_amalgamate_extreme HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `map_amalgamate_extreme` | [`test/dali/customers/test/products/map_amalgamate_extreme.json`](../../test/dali/customers/test/products/map_amalgamate_extreme.json) |

Same as `map_amalgamate` with `amalgamation_length` raised to `0.05` (≈ 3 km gap-bridging at 60° N) — five times the recommended default. Included as a deliberate "do not exceed" reference: the Stockholm archipelago has dissolved into the Swedish mainland, Åland has become a single solid blob no longer recognisable as an archipelago, the Estonian and Latvian coasts have lost most of their detail, and shallow Finnish bays have filled in. The output is faster to render than the default (less geometry to draw) but is no longer a faithful representation of the source dataset. Useful for calibrating an upper limit when picking `amalgamation_length` for a new view or zoom level.

**Output:**

![map_amalgamate_extreme](../images/dali/map_amalgamate_extreme.png)

---

#### map_amalgamate_pathological — Algorithm breakdown at 10× the recommended distance

**Input:** [`test/input/map_amalgamate_pathological.get`](../../test/input/map_amalgamate_pathological.get)

```
GET /dali?customer=test&product=map_amalgamate_pathological HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `map_amalgamate_pathological` | [`test/dali/customers/test/products/map_amalgamate_pathological.json`](../../test/dali/customers/test/products/map_amalgamate_pathological.json) |

`amalgamation_length=0.1` (≈ 6 km gap-bridging at 60° N), 10 × the recommended default and well past the source data's natural island spacing. Mainland coastlines reduce to cartoonish silhouettes, the Stockholm archipelago is fully fused with the Swedish mainland, and the gap-triangle pass starts producing scattered "ghost" white spots in the Bothnian Sea and Gulf of Finland — narrow interior holes inside the merged region that survive the boundary walk. The algorithm is degrading gracefully (it still produces valid topology, just nonsensical output) rather than failing. Included to make the upper edge of the calibration sequence visible.

**Output:**

![map_amalgamate_pathological](../images/dali/map_amalgamate_pathological.png)

---

#### map_amalgamate_simplified — Amalgamation followed by Visvalingam-Whyatt

**Input:** [`test/input/map_amalgamate_simplified.get`](../../test/input/map_amalgamate_simplified.get)

```
GET /dali?customer=test&product=map_amalgamate_simplified HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `map_amalgamate_simplified` | [`test/dali/customers/test/products/map_amalgamate_simplified.json`](../../test/dali/customers/test/products/map_amalgamate_simplified.json) |

Same amalgamation, mainland-amalgamate flag and `minarea` as `map_amalgamate` with `simplifier="visvalingam_whyatt"` and `tolerance=1.5` pixels chained on. This combination is the recommended pipeline for archipelago and dense-coastline datasets: amalgamation gets the silhouette right by merging nearby islands and closing mainland bays, `minarea` drops the merged blobs that are still too small to render meaningfully, and the simplifier then thins out the redundant vertices on what's left.

**Output:**

![map_amalgamate_simplified](../images/dali/map_amalgamate_simplified.png)

---

### Clipping to Geographic Boundaries

#### t2m_inside_finland — Clip to country polygon

**Input:** [`test/input/t2m_inside_finland.get`](../../test/input/t2m_inside_finland.get)

```
GET /dali?customer=test&product=t2m_inside_finland&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_inside_finland` | Product JSON: [`test/dali/customers/test/products/t2m_inside_finland.json`](../../test/dali/customers/test/products/t2m_inside_finland.json) |

Uses `"inside"` on the isoband layer referencing a PostGIS query for the Finland border (`iso_a2='FI'`) to clip the rendered isobands to inside Finland.

**Output:**

![t2m_inside_finland](../images/dali/t2m_inside_finland.png)

---

#### t2m_inside_simplified_finland — Clip to simplified country polygon

**Input:** [`test/input/t2m_inside_simplified_finland.get`](../../test/input/t2m_inside_simplified_finland.get)

```
GET /dali?customer=test&product=t2m_inside_simplified_finland&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_inside_simplified_finland` | Product JSON: [`test/dali/customers/test/products/t2m_inside_simplified_finland.json`](../../test/dali/customers/test/products/t2m_inside_simplified_finland.json) |

Same as above but uses a `mindistance` tolerance to simplify the clip polygon, producing a smoother (less precise) boundary and faster rendering.

**Output:**

![t2m_inside_simplified_finland](../images/dali/t2m_inside_simplified_finland.png)

---

#### t2m_outside_finland — Clip to outside country

**Input:** [`test/input/t2m_outside_finland.get`](../../test/input/t2m_outside_finland.get)

```
GET /dali?customer=test&product=t2m_outside_finland&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_outside_finland` | Product JSON: [`test/dali/customers/test/products/t2m_outside_finland.json`](../../test/dali/customers/test/products/t2m_outside_finland.json) |

Uses `"outside"` to clip isobands to the area outside Finland — the inverse of `t2m_inside_finland`.

**Output:**

![t2m_outside_finland](../images/dali/t2m_outside_finland.png)

---

#### frost_inside_simplified_finland — Frost probability inside Finland

**Input:** [`test/input/frost_inside_simplified_finland.get`](../../test/input/frost_inside_simplified_finland.get)

```
GET /dali?customer=test&product=frost_inside_simplified_finland&time=201604140000 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `frost_inside_simplified_finland` | Product JSON: [`test/dali/customers/test/products/frost_inside_simplified_finland.json`](../../test/dali/customers/test/products/frost_inside_simplified_finland.json) |
| `time` | `201604140000` | Valid time: 2016-04-14 00:00 UTC |

Renders `FrostProbability` isobands from the `ground` producer at 1200×1200 px in EPSG:4326.  Uses `"inside": "ref:refs.finland"` where the `refs.finland` entry queries the Natural Earth countries table with `iso_a2 IN ('FI','AX')` and a `mindistance` simplification tolerance.

**Output:**

![frost_inside_simplified_finland](../images/dali/frost_inside_simplified_finland.png)

---

### Clipping to Data Areas

#### t2m_inside_rain — Clip isobands to rain area

**Input:** [`test/input/t2m_inside_rain.get`](../../test/input/t2m_inside_rain.get)

```
GET /dali?customer=test&product=t2m_inside_rain&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_inside_rain` | Product JSON: [`test/dali/customers/test/products/t2m_inside_rain.json`](../../test/dali/customers/test/products/t2m_inside_rain.json) |

Clips temperature isobands to areas where precipitation exceeds 0 mm/h (the rain area).  The `inside` polygon is derived dynamically from another data layer rather than from a static geographic boundary.

**Output:**

![t2m_inside_rain](../images/dali/t2m_inside_rain.png)

---

#### t2m_lines_inside_rain — Isolines clipped to rain area

**Input:** [`test/input/t2m_lines_inside_rain.get`](../../test/input/t2m_lines_inside_rain.get)

```
GET /dali?customer=test&product=t2m_lines_inside_rain&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_lines_inside_rain` | Product JSON: [`test/dali/customers/test/products/t2m_lines_inside_rain.json`](../../test/dali/customers/test/products/t2m_lines_inside_rain.json) |

Temperature isolines (not isobands) are clipped to the rain area.  Shows that the `inside` clipping mechanism works equally for line layers.

**Output:**

![t2m_lines_inside_rain](../images/dali/t2m_lines_inside_rain.png)

---

### OpenStreetMap Background Maps

The `osm` layer renders the vector tile datasets of the OSM engine with MapLibre styles (see [OSMLayer](../reference.md#osmlayer)).  The tests below use a small OpenStreetMap extract committed with the tests: Helsinki in detail (zoom levels 0-12) and the whole world coarsely (zoom levels 0-4), see [`test/osm/README.md`](../../test/osm/README.md).  Map data © OpenStreetMap contributors, available under the Open Database License.

The `osm` product ([`test/dali/customers/test/products/osm.json`](../../test/dali/customers/test/products/osm.json)) shows the Helsinki area in ETRS-TM35FIN:

```json
{
    "qid": "osm",
    "layer_type": "osm",
    "dataset": "extract",
    "style": "meteo-light"
}
```

The layer settings can be overridden in the request with the `osm.` prefix, for example `osm.style=meteo-dark`, `osm.labels=0` or `osm.zoom=3`.

#### Styles

The `meteo-*` styles are muted backgrounds for weather data, the `protomaps-*` styles general purpose basemaps.

| Test | Style | Input |
|------|-------|-------|
| `osm_helsinki_meteo_light` | `meteo-light` (the product default) | [`osm_helsinki_meteo_light.get`](../../test/input/osm_helsinki_meteo_light.get) |
| `osm_helsinki_meteo_dark` | `meteo-dark` | [`osm_helsinki_meteo_dark.get`](../../test/input/osm_helsinki_meteo_dark.get) |
| `osm_helsinki_meteo_white` | `meteo-white` | [`osm_helsinki_meteo_white.get`](../../test/input/osm_helsinki_meteo_white.get) |
| `osm_helsinki_protomaps_light` | `protomaps-light` | [`osm_helsinki_protomaps_light.get`](../../test/input/osm_helsinki_protomaps_light.get) |
| `osm_helsinki_protomaps_dark` | `protomaps-dark` | [`osm_helsinki_protomaps_dark.get`](../../test/input/osm_helsinki_protomaps_dark.get) |
| `osm_helsinki_svg` | `meteo-light`, SVG output | [`osm_helsinki_svg.get`](../../test/input/osm_helsinki_svg.get) |

| Style | Output |
|-------|--------|
| meteo-light | ![osm_helsinki_meteo_light](../images/dali/osm_helsinki_meteo_light.png) |
| meteo-dark | ![osm_helsinki_meteo_dark](../images/dali/osm_helsinki_meteo_dark.png) |
| meteo-white | ![osm_helsinki_meteo_white](../images/dali/osm_helsinki_meteo_white.png) |
| protomaps-light | ![osm_helsinki_protomaps_light](../images/dali/osm_helsinki_protomaps_light.png) |
| protomaps-dark | ![osm_helsinki_protomaps_dark](../images/dali/osm_helsinki_protomaps_dark.png) |
| meteo-light (SVG) | ![osm_helsinki_svg](../images/dali/osm_helsinki_svg.png) |

#### Labels and weather data overlays

`osm_no_labels` ([input](../../test/input/osm_no_labels.get)) disables the labels with `osm.labels=0`.

`osm_overlay` ([input](../../test/input/osm_overlay.get)) places weather data between the background and its labels.  The product ([`osm_overlay.json`](../../test/dali/customers/test/products/osm_overlay.json)) uses the same style twice: first without the place, boundary and water labels (`"exclude"`), then only them (`"include"`) on top of a semi-transparent WKT polygon over central Helsinki.  The second layer also draws the attribution (`"attribution": true`).

| Test | Output |
|------|--------|
| `osm_no_labels` | ![osm_no_labels](../images/dali/osm_no_labels.png) |
| `osm_overlay` | ![osm_overlay](../images/dali/osm_overlay.png) |

#### Zoom levels and data resolution

The style zoom level is chosen from the map resolution, and the tiles are read from the most detailed data file covering them.

- `osm_overzoom` ([input](../../test/input/osm_overzoom.get)) shows a 2×2 km area of downtown Helsinki, beyond zoom level 12 of the data.  The tiles are cut from their zoom level 12 ancestors.
- `osm_mixed_resolution` ([input](../../test/input/osm_mixed_resolution.get)) straddles the eastern edge of the detailed Helsinki data in Web Mercator.  The western part comes from the detailed file, the eastern part from the coarse world file.
- `osm_fixed_zoom` ([input](../../test/input/osm_fixed_zoom.get)) forces style zoom level 3 with `osm.zoom=3`, which shows the coarse world data even at the Helsinki scale.

| Test | Output |
|------|--------|
| `osm_overzoom` | ![osm_overzoom](../images/dali/osm_overzoom.png) |
| `osm_mixed_resolution` | ![osm_mixed_resolution](../images/dali/osm_mixed_resolution.png) |
| `osm_fixed_zoom` | ![osm_fixed_zoom](../images/dali/osm_fixed_zoom.png) |

#### Projections

The vector tiles are in Web Mercator, but the layer can be drawn in any projection.  These tests use the coarse world data.

| Test | Projection | CRS | Input |
|------|-----------|-----|-------|
| `osm_europe_laea` | Lambert Azimuthal Equal Area (Europe) | `EPSG:3035` | [`osm_europe_laea.get`](../../test/input/osm_europe_laea.get) |
| `osm_polar_stereographic` | Arctic Polar Stereographic | `EPSG:3995` | [`osm_polar_stereographic.get`](../../test/input/osm_polar_stereographic.get) |
| `osm_webmercator` | Web Mercator | `EPSG:3857` | [`osm_webmercator.get`](../../test/input/osm_webmercator.get) |
| `osm_world_robinson` | Robinson | `ESRI:54030` | [`osm_world_robinson.get`](../../test/input/osm_world_robinson.get) |
| `osm_world_wgs84` | Geographic WGS84 | `WGS84` | [`osm_world_wgs84.get`](../../test/input/osm_world_wgs84.get) |

| Projection | Output |
|-----------|--------|
| LAEA Europe | ![osm_europe_laea](../images/dali/osm_europe_laea.png) |
| Polar Stereographic | ![osm_polar_stereographic](../images/dali/osm_polar_stereographic.png) |
| Web Mercator | ![osm_webmercator](../images/dali/osm_webmercator.png) |
| Robinson | ![osm_world_robinson](../images/dali/osm_world_robinson.png) |
| WGS84 | ![osm_world_wgs84](../images/dali/osm_world_wgs84.png) |

`osm_unknown_dataset` and `osm_unknown_style` check that an unknown `osm.dataset` or `osm.style` is an error.

#### Coastlines

The `coastline-*` styles draw only the sea coastline (and with `coastline-lakes-*` also the shores of lakes) on a transparent background, so the layer goes on top of the weather data.  The shores are those of lakes only: OpenStreetMap river and canal areas are water polygons too, and the styles leave them out by their `kind_detail`.  The test products draw an ocean blue `background`, then the land in light gray from the same tiles (the test-only `land-lightgray` style, with lakes in blue in `land-lakes-lightgray` using the lake filter of the shore styles), and the coastline on top, so the lines must match the edges of the fill exactly; the background also keeps the images opaque.  The `override` setting replaces the SVG attributes of the rendered paths, for example the colour and the width of the line (see [OSMLayer](../reference.md#osmlayer)).

- `osm_coastline` ([input](../../test/input/osm_coastline.get), [product](../../test/dali/customers/test/products/osm_coastline.json)) draws `coastline-black` over the land.
- `osm_coastline_override` ([input](../../test/input/osm_coastline_override.get), [product](../../test/dali/customers/test/products/osm_coastline_override.json)) draws `coastline-lakes-black` with `"override": {"stroke": "#c00000", "stroke-width": 2, "stroke-opacity": 0.8}`.  The Vantaa and Kerava river areas in the view are not outlined, only the lakes.  `osm_coastline_override_svg` is the same product as SVG.
- `osm_coastline_world` ([input](../../test/input/osm_coastline_world.get), [product](../../test/dali/customers/test/products/osm_coastline_world.json)) draws `coastline-gray` over the land of the whole world.

| Test | Output |
|------|--------|
| `osm_coastline` | ![osm_coastline](../images/dali/osm_coastline.png) |
| `osm_coastline_override` | ![osm_coastline_override](../images/dali/osm_coastline_override.png) |
| `osm_coastline_world` | ![osm_coastline_world](../images/dali/osm_coastline_world.png) |

`osm_coastline_bad_override` checks that overriding an attribute other than the stroke and fill ones (here `font-size`) is an error.

#### Full OpenStreetMap data

**These tests are optional and local only.** Unlike the `osm_*` tests, which use the small
extract committed with the tests, the `full_global_osm_*` tests need the full OpenStreetMap data
(the whole planet is about 140 GB), which is never packaged and is not available in CI: without
it they are skipped, and the test run says so. The images below were rendered from the full
Protomaps build 20261017.

The `full_global_osm_*` tests render the full Protomaps OpenStreetMap build with the `full_global_osm` product ([`full_global_osm.json`](../../test/dali/customers/test/products/full_global_osm.json)).  The data is not distributed with the tests, so they run only when it is installed, see [`test/osm/README.md`](../../test/osm/README.md).

| Test | Style | CRS | Output |
|------|-------|-----|--------|
| [`full_global_osm_world_meteo_light`](../../test/input/full_global_osm_world_meteo_light.get) | `meteo-light` | `WGS84` | ![full_global_osm_world_meteo_light](../images/dali/full_global_osm_world_meteo_light.png) |
| [`full_global_osm_world_meteo_dark`](../../test/input/full_global_osm_world_meteo_dark.get) | `meteo-dark` | `WGS84` | ![full_global_osm_world_meteo_dark](../images/dali/full_global_osm_world_meteo_dark.png) |
| [`full_global_osm_world_robinson_positrino`](../../test/input/full_global_osm_world_robinson_positrino.get) | `versatiles-positrino` | `ESRI:54030` | ![full_global_osm_world_robinson_positrino](../images/dali/full_global_osm_world_robinson_positrino.png) |
| [`full_global_osm_europe_meteo_light`](../../test/input/full_global_osm_europe_meteo_light.get) | `meteo-light` | `EPSG:3035` | ![full_global_osm_europe_meteo_light](../images/dali/full_global_osm_europe_meteo_light.png) |
| [`full_global_osm_europe_meteo_white`](../../test/input/full_global_osm_europe_meteo_white.get) | `meteo-white` | `EPSG:3035` | ![full_global_osm_europe_meteo_white](../images/dali/full_global_osm_europe_meteo_white.png) |
| [`full_global_osm_europe_positrino_dark`](../../test/input/full_global_osm_europe_positrino_dark.get) | `versatiles-positrino-dark` | `EPSG:3035` | ![full_global_osm_europe_positrino_dark](../images/dali/full_global_osm_europe_positrino_dark.png) |
| [`full_global_osm_europe_protomaps_grayscale`](../../test/input/full_global_osm_europe_protomaps_grayscale.get) | `protomaps-grayscale` | `EPSG:3035` | ![full_global_osm_europe_protomaps_grayscale](../images/dali/full_global_osm_europe_protomaps_grayscale.png) |
| [`full_global_osm_scandinavia_meteo_light`](../../test/input/full_global_osm_scandinavia_meteo_light.get) | `meteo-light` | `EPSG:3067` | ![full_global_osm_scandinavia_meteo_light](../images/dali/full_global_osm_scandinavia_meteo_light.png) |
| [`full_global_osm_scandinavia_meteo_dark`](../../test/input/full_global_osm_scandinavia_meteo_dark.get) | `meteo-dark` | `EPSG:3067` | ![full_global_osm_scandinavia_meteo_dark](../images/dali/full_global_osm_scandinavia_meteo_dark.png) |
| [`full_global_osm_scandinavia_protomaps_light`](../../test/input/full_global_osm_scandinavia_protomaps_light.get) | `protomaps-light` | `EPSG:3067` | ![full_global_osm_scandinavia_protomaps_light](../images/dali/full_global_osm_scandinavia_protomaps_light.png) |
| [`full_global_osm_scandinavia_protomaps_white`](../../test/input/full_global_osm_scandinavia_protomaps_white.get) | `protomaps-white` | `EPSG:3067` | ![full_global_osm_scandinavia_protomaps_white](../images/dali/full_global_osm_scandinavia_protomaps_white.png) |
| [`full_global_osm_scandinavia_versatiles_gray`](../../test/input/full_global_osm_scandinavia_versatiles_gray.get) | `versatiles-gray` | `EPSG:3067` | ![full_global_osm_scandinavia_versatiles_gray](../images/dali/full_global_osm_scandinavia_versatiles_gray.png) |
| [`full_global_osm_finland_meteo_light`](../../test/input/full_global_osm_finland_meteo_light.get) | `meteo-light` | `EPSG:3067` | ![full_global_osm_finland_meteo_light](../images/dali/full_global_osm_finland_meteo_light.png) |
| [`full_global_osm_finland_positrino`](../../test/input/full_global_osm_finland_positrino.get) | `versatiles-positrino` | `EPSG:3067` | ![full_global_osm_finland_positrino](../images/dali/full_global_osm_finland_positrino.png) |
| [`full_global_osm_helsinki_meteo_light`](../../test/input/full_global_osm_helsinki_meteo_light.get) | `meteo-light` | `EPSG:3067` | ![full_global_osm_helsinki_meteo_light](../images/dali/full_global_osm_helsinki_meteo_light.png) |
| [`full_global_osm_helsinki_protomaps_light`](../../test/input/full_global_osm_helsinki_protomaps_light.get) | `protomaps-light` | `EPSG:3067` | ![full_global_osm_helsinki_protomaps_light](../images/dali/full_global_osm_helsinki_protomaps_light.png) |
| [`full_global_osm_helsinki_protomaps_dark`](../../test/input/full_global_osm_helsinki_protomaps_dark.get) | `protomaps-dark` | `EPSG:3067` | ![full_global_osm_helsinki_protomaps_dark](../images/dali/full_global_osm_helsinki_protomaps_dark.png) |

##### Radar precipitation map

The `full_global_osm_radar_*` tests replicate the radar animation of the FMI precipitation map at
[www.ilmatieteenlaitos.fi/sadekartta](https://www.ilmatieteenlaitos.fi/sadekartta) at several
scales, but in the Finnish EPSG:3067 and in LAEA instead of the Web Mercator of the web page, which
exaggerates the areas in the north. The product
([`full_global_osm_radar.json`](../../test/dali/customers/test/products/full_global_osm_radar.json))
draws the rain rate composite of 2026-07-18 18:15 UTC with the isobands of the production layer
`wwwfmifi:tutkahavainto_isoband` between two OSM layers: the `sadekartta-base` style draws the land
and water under the radar, the `sadekartta-overlay` style the coastline, roads, boundaries and place
names over it, so that the rain can be located. The translucent band of missing values darkens the
area outside the radar coverage. The styles are copies of those of the web page with the fonts
changed to Roboto.

When rain covers the whole map the lakes and the coast under it would be lost, so at regional and
finer scales a third OSM style, `sadekartta-lakes` (from zoom level 6), draws the water over the
isobands with `mix-blend-mode: multiply` in a grey of 0.92, which darkens the rain colours slightly
where there is water. The layer is masked by the rain area, so dry land and water are unchanged:
the `rate` isobands are given the id `rainarea`, and a `mask` tag layer draws them with the
`alphawhite` filter, which turns every covered pixel white. The masking is done per pixel by the
renderer, no polygons are clipped. `mix-blend-mode` must be listed in `presentation_attributes`
of the configuration.

| Test | Scale | CRS | Output |
|------|-------|-----|--------|
| [`full_global_osm_radar_finland`](../../test/input/full_global_osm_radar_finland.get) | Finland | `EPSG:3067` | ![full_global_osm_radar_finland](../images/dali/full_global_osm_radar_finland.png) |
| [`full_global_osm_radar_finland_laea`](../../test/input/full_global_osm_radar_finland_laea.get) | Finland, LAEA | `EPSG:3035` | ![full_global_osm_radar_finland_laea](../images/dali/full_global_osm_radar_finland_laea.png) |
| [`full_global_osm_radar_region`](../../test/input/full_global_osm_radar_region.get) | Western Finland, Vaasa to Lahti | `EPSG:3067` | ![full_global_osm_radar_region](../images/dali/full_global_osm_radar_region.png) |
| [`full_global_osm_radar_tampere`](../../test/input/full_global_osm_radar_tampere.get) | Tampere | `EPSG:3067` | ![full_global_osm_radar_tampere](../images/dali/full_global_osm_radar_tampere.png) |

---

### PostGIS and WKT Geometry

#### ice — Ice chart from PostGIS

**Input:** [`test/input/ice.get`](../../test/input/ice.get)

```
GET /dali?customer=test&product=ice HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `ice` | Product JSON: [`test/dali/customers/test/products/ice.json`](../../test/dali/customers/test/products/ice.json) |

Renders Baltic Sea ice chart polygons from the `icemap` PostGIS database using `"layer_type": "postgis"`.  The PostGIS layer can read any geometry type (Polygon, MultiPolygon, LineString) and apply CSS fill/stroke styling.

**Output:**

![ice](../images/dali/ice.png)

---

#### wkt — Well-Known Text geometry

**Input:** [`test/input/wkt.get`](../../test/input/wkt.get)

```
GET /dali?customer=test&product=wkt&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `wkt` | Product JSON: [`test/dali/customers/test/products/wkt.json`](../../test/dali/customers/test/products/wkt.json) |
| `time` | `201503131200` | Valid time: 2015-03-13 12:00 UTC |

The `wkt` layer type renders arbitrary WKT (Well-Known Text) geometry strings (e.g. polygons, lines) stored in the product definition.  Geometries are projected to the map CRS and styled with CSS.

**Output:**

![wkt](../images/dali/wkt.png)

---

### Graticule

#### graticule — Basic lat/lon grid

**Input:** [`test/input/graticule.get`](../../test/input/graticule.get)

```
GET /dali?customer=test&product=graticule HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `graticule` | Product JSON: [`test/dali/customers/test/products/graticule.json`](../../test/dali/customers/test/products/graticule.json) |

Two overlapping grids: a fine 1° grid (light, 0.2 px) skipping 10° multiples, and a coarse 10° grid (dark, 0.5 px).  Projection is inferred from the `kap` producer's native CRS.

**Output:**

![graticule](../images/dali/graticule.png)

---

#### graticule_goode — Graticule in Goode projection

**Input:** [`test/input/graticule_goode.get`](../../test/input/graticule_goode.get)

```
GET /dali?customer=test&product=graticule_goode HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `graticule_goode` | Product JSON: [`test/dali/customers/test/products/graticule_goode.json`](../../test/dali/customers/test/products/graticule_goode.json) |

A 10° graticule in the [Goode Interrupted Homolosine](https://proj.org/en/stable/operations/projections/igh.html) projection (`+proj=igh`).  Tests correct handling across the projection's interior discontinuities.

**Output:**

![graticule_goode](../images/dali/graticule_goode.png)

---

#### graticule_num_center — Centred labels

**Input:** [`test/input/graticule_num_center.get`](../../test/input/graticule_num_center.get)

```
GET /dali?customer=test&product=graticule_num_center HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `graticule_num_center` | Product JSON: [`test/dali/customers/test/products/graticule_num_center.json`](../../test/dali/customers/test/products/graticule_num_center.json) |

Graticule with `"labels": {"layout": "center"}` — degree values placed at the centres of grid lines with a rectangle background.

**Output:**

![graticule_num_center](../images/dali/graticule_num_center.png)

---

#### graticule_num_center_edge — Edge-centred labels

**Input:** [`test/input/graticule_num_center_edge.get`](../../test/input/graticule_num_center_edge.get)

```
GET /dali?customer=test&product=graticule_num_edge_center HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `graticule_num_edge_center` | Product JSON: [`test/dali/customers/test/products/graticule_num_edge_center.json`](../../test/dali/customers/test/products/graticule_num_edge_center.json) |

Graticule with `"layout": "edge_center"` — each grid line is labelled at the outermost segment mid-points that are inside the map, i.e. next to the map edges, with a bordered rectangle background.

**Output:**

![graticule_num_center_edge](../images/dali/graticule_num_center_edge.png)

---

#### graticule_num_cross — Crossing-point labels

**Input:** [`test/input/graticule_num_cross.get`](../../test/input/graticule_num_cross.get)

```
GET /dali?customer=test&product=graticule_num_cross HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `graticule_num_cross` | Product JSON: [`test/dali/customers/test/products/graticule_num_cross.json`](../../test/dali/customers/test/products/graticule_num_cross.json) |

Graticule with `"layout": "cross"` — labels placed at every intersection of latitude and longitude grid lines.

**Output:**

![graticule_num_cross](../images/dali/graticule_num_cross.png)

---

#### graticule_ticks — Tick marks at frame

**Input:** [`test/input/graticule_ticks.get`](../../test/input/graticule_ticks.get)

```
GET /dali?customer=test&product=graticule_ticks HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `graticule_ticks` | Product JSON: [`test/dali/customers/test/products/graticule_ticks.json`](../../test/dali/customers/test/products/graticule_ticks.json) |

Uses `"layout": "ticks"` to draw only short tick marks at the map border where grid lines intersect, without drawing the full grid lines across the map.

**Output:**

![graticule_ticks](../images/dali/graticule_ticks.png)

---

### Circles

The `circle` layer type draws SVG circles at named geographic locations.

#### circles — Concentric circles at cities

**Input:** [`test/input/circles.get`](../../test/input/circles.get)

```
GET /dali?customer=test&product=circles&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `circles` | Product JSON: [`test/dali/customers/test/products/circles.json`](../../test/dali/customers/test/products/circles.json) |
| `time` | `201503131200` | Valid time: 2015-03-13 12:00 UTC |

Draws concentric rings around named cities (Helsinki, Tampere, Turku) over a Natural Earth map in EPSG:3035 (ETRS-LAEA).  Each `circle` layer entry specifies a `name` (resolved to coordinates via a geocoder) and a radius.

**Output:**

![circles](../images/dali/circles.png)

---

#### circles_labels_sw — Circle labels (SW anchor)

**Input:** [`test/input/circles_labels_sw.get`](../../test/input/circles_labels_sw.get)

```
GET /dali?customer=test&product=circles_labels_sw&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `circles_labels_sw` | Product JSON: [`test/dali/customers/test/products/circles_labels_sw.json`](../../test/dali/customers/test/products/circles_labels_sw.json) |

Adds city name labels to the circles, anchored at the south-west corner of each station.

**Output:**

![circles_labels_sw](../images/dali/circles_labels_sw.png)

---

#### circles_labels_tr — Circle labels (TR anchor)

**Input:** [`test/input/circles_labels_tr.get`](../../test/input/circles_labels_tr.get)

```
GET /dali?customer=test&product=circles_labels_tr&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `circles_labels_tr` | Product JSON: [`test/dali/customers/test/products/circles_labels_tr.json`](../../test/dali/customers/test/products/circles_labels_tr.json) |

Same as `circles_labels_sw` but labels are anchored at the top-right corner.

**Output:**

![circles_labels_tr](../images/dali/circles_labels_tr.png)

---

### Location Label Placement

The `LocationLayer` places labels next to city markers using one of several algorithms.  The full algorithm reference is in [`docs/labeling_algorithms.md`](../labeling_algorithms.md); the tests below exercise each placement strategy and the cross-cutting options (free-space bias, population bucketing, pan invariance).

#### location_labels_fixed — Fixed NE position

**Input:** [`test/input/location_labels_fixed.get`](../../test/input/location_labels_fixed.get)

```
GET /dali?customer=test&product=location_labels_fixed&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `location_labels_fixed` | Product JSON: [`test/dali/customers/test/products/location_labels_fixed.json`](../../test/dali/customers/test/products/location_labels_fixed.json) |

Every label is placed at the NE corner with no conflict avoidance.  Labels that would cover a higher-priority marker are dropped (and so is their own marker), but labels are allowed to overlap each other.

**Output:**

![location_labels_fixed](../images/dali/location_labels_fixed.png)

---

#### location_labels_greedy — Greedy placement

**Input:** [`test/input/location_labels_greedy.get`](../../test/input/location_labels_greedy.get)

```
GET /dali?customer=test&product=location_labels_greedy&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `location_labels_greedy` | Product JSON: [`test/dali/customers/test/products/location_labels_greedy.json`](../../test/dali/customers/test/products/location_labels_greedy.json) |

For each candidate (in geonames priority order) the algorithm tries the eight Imhof positions in priority order and keeps the first one that fits without overlapping a previously placed label or another candidate's marker.  Recommended default for most weather maps.

**Output:**

![location_labels_greedy](../images/dali/location_labels_greedy.png)

---

#### location_labels_priority_greedy — Population-sorted greedy

**Input:** [`test/input/location_labels_priority_greedy.get`](../../test/input/location_labels_priority_greedy.get)

```
GET /dali?customer=test&product=location_labels_priority_greedy&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `location_labels_priority_greedy` | Product JSON: [`test/dali/customers/test/products/location_labels_priority_greedy.json`](../../test/dali/customers/test/products/location_labels_priority_greedy.json) |

Same as greedy, but candidates are pre-sorted by population descending before placement.  Use this when geonames autocomplete order does not already match the population ranking you want.

**Output:**

![location_labels_priority_greedy](../images/dali/location_labels_priority_greedy.png)

---

#### location_labels_priority_greedy_bucketed — Population buckets + shorter-name tiebreak

**Input:** [`test/input/location_labels_priority_greedy_bucketed.get`](../../test/input/location_labels_priority_greedy_bucketed.get)

```
GET /dali?customer=test&product=location_labels_priority_greedy_bucketed&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `location_labels_priority_greedy_bucketed` | Product JSON: [`test/dali/customers/test/products/location_labels_priority_greedy_bucketed.json`](../../test/dali/customers/test/products/location_labels_priority_greedy_bucketed.json) |

Adds `priority_bucket_ratio: 2.0` so cities with similar populations land in the same log-bucket and the shorter label wins ties.  On dense maps this typically places more labels overall — short names slot into prime NE positions and free up room for neighbours.

**Output:**

![location_labels_priority_greedy_bucketed](../images/dali/location_labels_priority_greedy_bucketed.png)

---

#### location_labels_sa — Simulated annealing

**Input:** [`test/input/location_labels_sa.get`](../../test/input/location_labels_sa.get)

```
GET /dali?customer=test&product=location_labels_sa&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `location_labels_sa` | Product JSON: [`test/dali/customers/test/products/location_labels_sa.json`](../../test/dali/customers/test/products/location_labels_sa.json) |

Uses Christensen-Marks-Shieber simulated annealing to minimise total label-overlap energy.  Converges toward a near-global optimum that pure greedy can miss in dense urban areas where several labels need to coordinate to fit.  The random seed is fixed so results are deterministic.

**Output:**

![location_labels_sa](../images/dali/location_labels_sa.png)

---

#### location_labels_freespace — Greedy with free-space bias

**Input:** [`test/input/location_labels_freespace.get`](../../test/input/location_labels_freespace.get)

```
GET /dali?customer=test&product=location_labels_freespace&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `location_labels_freespace` | Product JSON: [`test/dali/customers/test/products/location_labels_freespace.json`](../../test/dali/customers/test/products/location_labels_freespace.json) |

Adds `free_space_weight: 1.5, free_space_radius: 120` to the greedy run.  Each candidate scores positions by alignment with the direction away from neighbouring markers and labels, so coastal cities push their labels out into the empty water without needing a sea mask.

**Output:**

![location_labels_freespace](../images/dali/location_labels_freespace.png)

---

#### location_labels_sa_freespace — Simulated annealing with free-space bias

**Input:** [`test/input/location_labels_sa_freespace.get`](../../test/input/location_labels_sa_freespace.get)

```
GET /dali?customer=test&product=location_labels_sa_freespace&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `location_labels_sa_freespace` | Product JSON: [`test/dali/customers/test/products/location_labels_sa_freespace.json`](../../test/dali/customers/test/products/location_labels_sa_freespace.json) |

The same free-space bias on top of SA's overlap optimisation: the bias term is added to the position penalty and recomputed on every move so the bias reflects the current assignment.

**Output:**

![location_labels_sa_freespace](../images/dali/location_labels_sa_freespace.png)

---

#### location_labels_pan_invariant — Pan-invariant greedy

**Input:** [`test/input/location_labels_pan_invariant.get`](../../test/input/location_labels_pan_invariant.get)

```
GET /dali?customer=test&product=location_labels_pan_invariant&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `location_labels_pan_invariant` | Product JSON: [`test/dali/customers/test/products/location_labels_pan_invariant.json`](../../test/dali/customers/test/products/location_labels_pan_invariant.json) |

Sets `pan_invariant: true` and centres on Jyväskylä.  Candidates are filtered to a margin-buffered bbox so cities just beyond the visible edge still influence the placement of visible cities; anchors outside the original bbox are skipped at render time.

**Output:**

![location_labels_pan_invariant](../images/dali/location_labels_pan_invariant.png)

---

#### location_labels_pan_invariant_shifted — Same view, panned 0.5° east

**Input:** [`test/input/location_labels_pan_invariant_shifted.get`](../../test/input/location_labels_pan_invariant_shifted.get)

```
GET /dali?customer=test&product=location_labels_pan_invariant_shifted&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `location_labels_pan_invariant_shifted` | Product JSON: [`test/dali/customers/test/products/location_labels_pan_invariant_shifted.json`](../../test/dali/customers/test/products/location_labels_pan_invariant_shifted.json) |

Same projection as `location_labels_pan_invariant` but with `cx` shifted by +0.5°.  Cities visible in both panned views land at *identical* offsets from their markers — pan invariance verified per-city by the test harness.

**Output:**

![location_labels_pan_invariant_shifted](../images/dali/location_labels_pan_invariant_shifted.png)

---

#### location_labels_country_off / _on — Country constraint

This pair demonstrates the `country_constraint` option, zoomed to the
Finland–Russia border around Lappeenranta / Imatra (Finland) and Viipuri /
Vyborg (Russia).  Finland is tinted blue and Russia red so it is obvious which
side of the border each label lands on.  The keyword `ajax_fi_all` is a
worldwide place set, so non-Finnish names (e.g. Viipuri) appear alongside the
Finnish towns.  Both products are identical except for the single
`"country_constraint": true` flag.

**Input:** [`test/input/location_labels_country_off.get`](../../test/input/location_labels_country_off.get) · [`test/input/location_labels_country_on.get`](../../test/input/location_labels_country_on.get)

```
GET /dali?customer=test&product=location_labels_country_off&type=svg HTTP/1.0
GET /dali?customer=test&product=location_labels_country_on&type=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `location_labels_country_off` | Product JSON: [`test/dali/customers/test/products/location_labels_country_off.json`](../../test/dali/customers/test/products/location_labels_country_off.json) — greedy placement, no constraint |
| `product` | `location_labels_country_on` | Product JSON: [`test/dali/customers/test/products/location_labels_country_on.json`](../../test/dali/customers/test/products/location_labels_country_on.json) — same, with `"country_constraint": true` |

Watch the border-hugging towns **Nuijamaa**, **Vainikkala**, **Hiivaniemi** and
**Ahola**.  Without the constraint their labels lean east, across the border
into Russia (red).  With the constraint enabled every label is forced to stay
within its own country's polygon, so those labels flip west into Finland
(blue).  Towns far from the border — Viipuri (RU), Lappeenranta and Imatra (FI)
— are unaffected: the constraint only intervenes where a label would otherwise
cross a border.

**Output — without `country_constraint` (left) vs with it (right):**

<table>
<tr>
  <td align="center"><b>country_constraint: off</b><br><img src="../images/dali/location_labels_country_off.png" width="340"></td>
  <td align="center"><b>country_constraint: on</b><br><img src="../images/dali/location_labels_country_on.png" width="340"></td>
</tr>
</table>

---

## Point Data: Numbers and Symbols

### Station Selection

#### latlon_positions — Lat/lon coordinate list

**Input:** [`test/input/latlon_positions.get`](../../test/input/latlon_positions.get)

```
GET /dali?customer=test&product=latlon_positions&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `latlon_positions` | Product JSON: [`test/dali/customers/test/products/latlon_positions.json`](../../test/dali/customers/test/products/latlon_positions.json) |

Plots observation values at positions specified as explicit latitude/longitude coordinate pairs in the product JSON.

**Output:**

![latlon_positions](../images/dali/latlon_positions.png)

---

#### latlon_positions_shifted — Positions with per-station label offset

**Input:** [`test/input/latlon_positions_shifted.get`](../../test/input/latlon_positions_shifted.get)

```
GET /dali?customer=test&product=latlon_positions_shifted&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `latlon_positions_shifted` | Product JSON: [`test/dali/customers/test/products/latlon_positions_shifted.json`](../../test/dali/customers/test/products/latlon_positions_shifted.json) |

Each coordinate entry includes an individual `dx`/`dy` offset for its label, allowing crowded stations to be legible without overlapping.

**Output:**

![latlon_positions_shifted](../images/dali/latlon_positions_shifted.png)

---

#### keyword — Keyword-based station selection

**Input:** [`test/input/keyword.get`](../../test/input/keyword.get)

```
GET /dali?customer=test&product=keyword&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `keyword` | Product JSON: [`test/dali/customers/test/products/keyword.json`](../../test/dali/customers/test/products/keyword.json) |

Selects stations using a `keyword` field (e.g. a municipality or region name) instead of numeric IDs.  The server resolves the keyword to matching stations.

**Output:**

![keyword](../images/dali/keyword.png)

---

#### keyword_shifted — Keyword stations with shifted labels

**Input:** [`test/input/keyword_shifted.get`](../../test/input/keyword_shifted.get)

```
GET /dali?customer=test&product=keyword_shifted&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `keyword_shifted` | Product JSON: [`test/dali/customers/test/products/keyword_shifted.json`](../../test/dali/customers/test/products/keyword_shifted.json) |

Same as `keyword` but with per-station label offsets (`dx`, `dy`) defined for each keyword entry.

**Output:**

![keyword_shifted](../images/dali/keyword_shifted.png)

---

### Observation Numbers

#### temperature_fmisid — Station temperatures by FMI ID

**Input:** [`test/input/temperature_fmisid.get`](../../test/input/temperature_fmisid.get)

```
GET /dali?customer=test&product=temperature_fmisid&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `temperature_fmisid` | Product JSON: [`test/dali/customers/test/products/temperature_fmisid.json`](../../test/dali/customers/test/products/temperature_fmisid.json) |
| `time` | `200808050300` | Valid time: 2008-08-05 03:00 UTC |

Plots temperature observations at a hand-picked list of FMI station IDs (`fmisid`).  Individual stations may override the default label offset (`dx`, `dy`).  Background: white fill + Natural Earth country borders.

**Output:**

![temperature_fmisid](../images/dali/temperature_fmisid.png)

---

#### opendata_temperature_fmisid — Opendata station temperatures

**Input:** [`test/input/opendata_temperature_fmisid.get`](../../test/input/opendata_temperature_fmisid.get)

```
GET /dali?customer=test&product=opendata_temperature_fmisid&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `opendata_temperature_fmisid` | Product JSON: [`test/dali/customers/test/products/opendata_temperature_fmisid.json`](../../test/dali/customers/test/products/opendata_temperature_fmisid.json) |
| `time` | `20130805T1500` | Valid time: 2013-08-05 15:00 UTC (ISO 8601 compact format) |

Same concept as `temperature_fmisid` but using the `opendata` producer from the Finnish Meteorological Institute.

**Output:**

![opendata_temperature_fmisid](../images/dali/opendata_temperature_fmisid.png)

---

#### opendata_temperature_fmisid_shift — Station numbers with label offset

**Input:** [`test/input/opendata_temperature_fmisid_shift.get`](../../test/input/opendata_temperature_fmisid_shift.get)

```
GET /dali?customer=test&product=opendata_temperature_fmisid_shift&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `opendata_temperature_fmisid_shift` | Product JSON: [`test/dali/customers/test/products/opendata_temperature_fmisid_shift.json`](../../test/dali/customers/test/products/opendata_temperature_fmisid_shift.json) |

Station labels are systematically shifted (`dx`, `dy`) to reduce overlap with symbols.

**Output:**

![opendata_temperature_fmisid_shift](../images/dali/opendata_temperature_fmisid_shift.png)

---

#### opendata_temperature_grid — Grid-spaced observation numbers

**Input:** [`test/input/opendata_temperature_grid.get`](../../test/input/opendata_temperature_grid.get)

```
GET /dali?customer=test&product=opendata_temperature_grid&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `opendata_temperature_grid` | Product JSON: [`test/dali/customers/test/products/opendata_temperature_grid.json`](../../test/dali/customers/test/products/opendata_temperature_grid.json) |

Uses `"positions": {"layout": "grid", "dx": 30, "dy": 30}` to place observation values at regular pixel intervals, thinning dense station networks.

**Output:**

![opendata_temperature_grid](../images/dali/opendata_temperature_grid.png)

---

#### opendata_temperature_keyword — Keyword-selected stations

**Input:** [`test/input/opendata_temperature_keyword.get`](../../test/input/opendata_temperature_keyword.get)

```
GET /dali?customer=test&product=opendata_temperature_keyword&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `opendata_temperature_keyword` | Product JSON: [`test/dali/customers/test/products/opendata_temperature_keyword.json`](../../test/dali/customers/test/products/opendata_temperature_keyword.json) |

Selects stations by keyword (administrative classification such as county or municipality) rather than by explicit FMI station IDs.

**Output:**

![opendata_temperature_keyword](../images/dali/opendata_temperature_keyword.png)

---

#### synop_numbers — SYNOP observation values

**Input:** [`test/input/synop_numbers.get`](../../test/input/synop_numbers.get)

```
GET /dali?customer=test&product=synop_numbers&time=20081201T1200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `synop_numbers` | Product JSON: [`test/dali/customers/test/products/synop_numbers.json`](../../test/dali/customers/test/products/synop_numbers.json) |
| `time` | `20081201T1200` | Valid time: 2008-12-01 12:00 UTC |

Plots SYNOP observation values from the `pal_skandinavia` producer at station locations.

**Output:**

![synop_numbers](../images/dali/synop_numbers.png)

---

### Model Values as Numbers

#### ecmwf_data_numbers — ECMWF grid point values

**Input:** [`test/input/ecmwf_data_numbers.get`](../../test/input/ecmwf_data_numbers.get)

```
GET /dali?customer=test&product=ecmwf_data_numbers&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `ecmwf_data_numbers` | Product JSON: [`test/dali/customers/test/products/ecmwf_data_numbers.json`](../../test/dali/customers/test/products/ecmwf_data_numbers.json) |
| `time` | `201503131200` | Valid time: 2015-03-13 12:00 UTC |

Plots temperature values at regular grid intervals from the ECMWF surface analysis (`ecmwf_maailma_pinta`) over Europe.

**Output:**

![ecmwf_data_numbers](../images/dali/ecmwf_data_numbers.png)

---

#### ecmwfpoint_data_numbers — ECMWF point values

**Input:** [`test/input/ecmwfpoint_data_numbers.get`](../../test/input/ecmwfpoint_data_numbers.get)

```
GET /dali?customer=test&product=ecmwfpoint_data_numbers&time=200808051200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `ecmwfpoint_data_numbers` | Product JSON: [`test/dali/customers/test/products/ecmwfpoint_data_numbers.json`](../../test/dali/customers/test/products/ecmwfpoint_data_numbers.json) |
| `time` | `200808051200` | Valid time: 2008-08-05 12:00 UTC |

Plots ECMWF model values at specific geographic point locations rather than a regular grid.

**Output:**

![ecmwfpoint_data_numbers](../images/dali/ecmwfpoint_data_numbers.png)

---

#### ecmwf_world_numbers — ECMWF global grid values

**Input:** [`test/input/ecmwf_world_numbers.get`](../../test/input/ecmwf_world_numbers.get)

```
GET /dali?customer=test&product=ecmwf_world_numbers&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `ecmwf_world_numbers` | Product JSON: [`test/dali/customers/test/products/ecmwf_world_numbers.json`](../../test/dali/customers/test/products/ecmwf_world_numbers.json) |

Plots ECMWF global surface temperature values at grid intervals on a world map.

**Output:**

![ecmwf_world_numbers](../images/dali/ecmwf_world_numbers.png)

---

### Weather Symbols

#### opendata_temperature_symbols — SmartMet symbols

**Input:** [`test/input/opendata_temperature_symbols.get`](../../test/input/opendata_temperature_symbols.get)

```
GET /dali?customer=test&product=opendata_temperature_symbols&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `opendata_temperature_symbols` | Product JSON: [`test/dali/customers/test/products/opendata_temperature_symbols.json`](../../test/dali/customers/test/products/opendata_temperature_symbols.json) |
| `time` | `20130805T1500` | Valid time: 2013-08-05 15:00 UTC |

Plots SmartMet weather symbols at station locations combined with temperature numbers.

**Output:**

![opendata_temperature_symbols](../images/dali/opendata_temperature_symbols.png)

---

#### opendata_temperature_symbols_oddmitime — Odd-minute valid time

**Input:** [`test/input/opendata_temperature_symbols_oddmitime.get`](../../test/input/opendata_temperature_symbols_oddmitime.get)

```
GET /dali?customer=test&product=opendata_temperature_symbols&time=20130805T1502 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `time` | `20130805T1502` | Valid time: 15:02 UTC — not on the hour; tests nearest-time matching |

Tests that the system correctly snaps to the nearest available observation when the requested time is between observation steps.

**Output:**

![opendata_temperature_symbols_oddmitime](../images/dali/opendata_temperature_symbols_oddmitime.png)

---

#### opendata_temperature_symbols_oddmitime_interval_back — Time interval backward

**Input:** [`test/input/opendata_temperature_symbols_oddmitime_interval_back.get`](../../test/input/opendata_temperature_symbols_oddmitime_interval_back.get)

```
GET /dali?customer=test&product=opendata_temperature_symbols&time=20130805T1502&interval_start=2 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `time` | `20130805T1502` | Non-round valid time |
| `interval_start` | `2` | Accept data up to 2 minutes before the requested time |

The `interval_start` parameter widens the time-matching window backward, useful for observations that arrive with a slight delay.

**Output:**

![opendata_temperature_symbols_oddmitime_interval_back](../images/dali/opendata_temperature_symbols_oddmitime_interval_back.png)

---

#### opendata_temperature_symbols_oddmitime_interval_forward — Time interval forward

**Input:** [`test/input/opendata_temperature_symbols_oddmitime_interval_forward.get`](../../test/input/opendata_temperature_symbols_oddmitime_interval_forward.get)

```
GET /dali?customer=test&product=opendata_temperature_symbols&time=20130805T1455&interval_end=5 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `time` | `20130805T1455` | Non-round valid time: 5 minutes before 15:00 |
| `interval_end` | `5` | Accept data up to 5 minutes after the requested time |

The `interval_end` parameter widens the window forward, allowing a request before the hour to still display the on-the-hour data.

**Output:**

![opendata_temperature_symbols_oddmitime_interval_forward](../images/dali/opendata_temperature_symbols_oddmitime_interval_forward.png)

---

#### smartsymbol — SmartMet numeric symbol codes

**Input:** [`test/input/smartsymbol.get`](../../test/input/smartsymbol.get)

```
GET /dali?customer=test&product=smartsymbol&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `smartsymbol` | Product JSON: [`test/dali/customers/test/products/smartsymbol.json`](../../test/dali/customers/test/products/smartsymbol.json) |

Renders the `SmartSymbol` parameter (integer code) as SVG symbol graphics at station locations.  Each code maps to an SVG symbol ID loaded from the symbol set.

**Output:**

![smartsymbol](../images/dali/smartsymbol.png)

---

#### smartsymbolnumber — Symbol codes as numbers

**Input:** [`test/input/smartsymbolnumber.get`](../../test/input/smartsymbolnumber.get)

```
GET /dali?customer=test&product=smartsymbolnumber&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `smartsymbolnumber` | Product JSON: [`test/dali/customers/test/products/smartsymbolnumber.json`](../../test/dali/customers/test/products/smartsymbolnumber.json) |

Plots the numeric `SmartSymbol` code as a text label (for debugging).

**Output:**

![smartsymbolnumber](../images/dali/smartsymbolnumber.png)

---

#### weather — Standard weather symbols

**Input:** [`test/input/weather.get`](../../test/input/weather.get)

```
GET /dali?customer=test&product=weather&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `weather` | Product JSON: [`test/dali/customers/test/products/weather.json`](../../test/dali/customers/test/products/weather.json) |

Renders a set of weather symbols loaded from SVG symbol files.  The product combines a map background with symbol layer.

**Output:**

![weather](../images/dali/weather.png)

---

### Overriding Symbols at Request Time

#### weather-cssdef — Inline CSS override via URL

**Input:** [`test/input/weather-cssdef.get`](../../test/input/weather-cssdef.get)

```
GET /dali?customer=test&product=weather&time=200808050300
    &defs.css.test%2Fsymbols%2Fdot=data:,.Dot%20%7B%20fill%3A%20yellow%3B%20stroke%3A%20none%20%7D%0A HTTP/1.0
```

| Parameter | Value (URL-decoded) | Description |
|-----------|---------------------|-------------|
| `defs.css.test/symbols/dot` | `data:,.Dot { fill: yellow; stroke: none }` | Inlines a CSS rule for the `dot` symbol class via a data-URL; overrides the file-based CSS |

The `defs.css.{name}=data:,...` pattern allows injecting arbitrary CSS rules through the URL without modifying product files.

**Output:**

![weather-cssdef](../images/dali/weather-cssdef.png)

---

#### weather-symbol-dataurl-get — Inline SVG symbol override

**Input:** [`test/input/weather-symbol-dataurl-get.get`](../../test/input/weather-symbol-dataurl-get.get)

```
GET /dali?customer=test&product=weather-base64-symbol&time=200808050300
    &defs.symbols.weather%2F1_II%2F1="data:;base64,PHN5bWJvbC..." HTTP/1.0
```

| Parameter | Value (URL-decoded) | Description |
|-----------|---------------------|-------------|
| `defs.symbols.weather/1_II/1` | `data:;base64,<base64-SVG>` | Replaces the SVG symbol `weather/1_II/1` with an inline base64-encoded SVG symbol (an orange circle) |

Allows runtime replacement of individual symbols through the URL, e.g. for A/B testing or custom client-specific iconography.

**Output:**

![weather-symbol-dataurl-get](../images/dali/weather-symbol-dataurl-get.png)

---

#### weather-base64json-symbol — Base64 symbol from JSON

**Input:** [`test/input/weather-base64json-symbol.get`](../../test/input/weather-base64json-symbol.get)

```
GET /dali?customer=test&product=weather-base64-symbol&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `weather-base64-symbol` | Product JSON: [`test/dali/customers/test/products/weather-base64-symbol.json`](../../test/dali/customers/test/products/weather-base64-symbol.json) |

The product JSON itself specifies symbols using `data:;base64,…` data URLs (base64-encoded SVG), bypassing the filesystem symbol store.  Tests that the server can decode and embed inline symbols from the product definition.

**Output:**

![weather-base64json-symbol](../images/dali/weather-base64json-symbol.png)

---

### Lightning and Flash Density

#### flash_symbols — Combined flash symbols

**Input:** [`test/input/flash_symbols.get`](../../test/input/flash_symbols.get)

```
GET /dali?customer=test&product=flash_symbols&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `flash_symbols` | Product JSON: [`test/dali/customers/test/products/flash_symbols.json`](../../test/dali/customers/test/products/flash_symbols.json) |
| `time` | `20130805T1500` | Valid time: 2013-08-05 15:00 UTC |

Plots all flash (lightning) strike locations (cloud-to-ground and cloud-to-cloud) as symbols from the `flash` producer.

**Output:**

![flash_symbols](../images/dali/flash_symbols.png)

---

#### flash_cloud_symbols — Cloud flash only

**Input:** [`test/input/flash_cloud_symbols.get`](../../test/input/flash_cloud_symbols.get)

```
GET /dali?customer=test&product=flash_cloud_symbols&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `flash_cloud_symbols` | Product JSON: [`test/dali/customers/test/products/flash_cloud_symbols.json`](../../test/dali/customers/test/products/flash_cloud_symbols.json) |

Plots only intra-cloud (IC) lightning flashes, filtering out cloud-to-ground (CG) strikes.

**Output:**

![flash_cloud_symbols](../images/dali/flash_cloud_symbols.png)

---

#### flash_ground_symbols — Ground flash only

**Input:** [`test/input/flash_ground_symbols.get`](../../test/input/flash_ground_symbols.get)

```
GET /dali?customer=test&product=flash_ground_symbols&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `flash_ground_symbols` | Product JSON: [`test/dali/customers/test/products/flash_ground_symbols.json`](../../test/dali/customers/test/products/flash_ground_symbols.json) |

Plots only cloud-to-ground (CG) lightning strikes.

**Output:**

![flash_ground_symbols](../images/dali/flash_ground_symbols.png)

---

#### flash_cloud_and_ground_symbols — Separate symbol types

**Input:** [`test/input/flash_cloud_and_ground_symbols.get`](../../test/input/flash_cloud_and_ground_symbols.get)

```
GET /dali?customer=test&product=flash_cloud_and_ground_symbols&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `flash_cloud_and_ground_symbols` | Product JSON: [`test/dali/customers/test/products/flash_cloud_and_ground_symbols.json`](../../test/dali/customers/test/products/flash_cloud_and_ground_symbols.json) |

Uses two symbol layers (one for IC, one for CG) with distinct symbol shapes and colours in a single product.

**Output:**

![flash_cloud_and_ground_symbols](../images/dali/flash_cloud_and_ground_symbols.png)

---

#### heatmap — Kernel-density heatmap

**Input:** [`test/input/heatmap.get`](../../test/input/heatmap.get)

```
GET /dali?customer=test&product=heatmap&time=20130805T1500&l.heatmap.kernel=exp&l.heatmap.radius=40&l.heatmap.deviation=4 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `heatmap` | Product JSON: [`test/dali/customers/test/products/heatmap.json`](../../test/dali/customers/test/products/heatmap.json) |
| `time` | `20130805T1500` | Valid time: 2013-08-05 15:00 UTC |
| `l.heatmap.kernel` | `exp` | Kernel function for density estimation (`exp` = exponential decay) |
| `l.heatmap.radius` | `40` | Override: kernel radius in pixels (product default is 20) |
| `l.heatmap.deviation` | `4` | Override: kernel deviation parameter (product default is 10.0) |

The heatmap is generated by an `isoband` layer with a `"heatmap"` sub-block specifying `resolution`, `radius`, `kernel`, and `deviation`.  A kernel-density surface is computed from the observation point locations and then rendered as isobands.

**Output:**

![heatmap](../images/dali/heatmap.png)

---

## Wind

### Wind Arrows

#### wind — Basic wind arrows

**Input:** [`test/input/wind.get`](../../test/input/wind.get)

```
GET /dali?customer=test&product=wind&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `wind` | Product JSON: [`test/dali/customers/test/products/wind.json`](../../test/dali/customers/test/products/wind.json) |

Renders wind direction arrows from `pal_skandinavia` using `"direction"` and `"speed"` parameters.  Arrow length scales with wind speed.

**Output:**

![wind](../images/dali/wind.png)

---

#### wind_margin — Wind arrows with map margin

**Input:** [`test/input/wind_margin.get`](../../test/input/wind_margin.get)

```
GET /dali?customer=test&product=wind_margin&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `wind_margin` | Product JSON: [`test/dali/customers/test/products/wind_margin.json`](../../test/dali/customers/test/products/wind_margin.json) |

Same wind arrows but with a map area `margin` setting that extends the data area outside the nominal bounding box.

**Output:**

![wind_margin](../images/dali/wind_margin.png)

---

#### wind_minrotationspeed — Arrow rotation threshold

**Input:** [`test/input/wind_minrotationspeed.get`](../../test/input/wind_minrotationspeed.get)

```
GET /dali?customer=test&product=wind&time=200808050300&l3.minrotationspeed=10 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `l3.minrotationspeed` | `10` | Arrows for layer `l3` are only rotated (to point in the wind direction) when wind speed exceeds 10 m/s; calmer arrows remain pointing north |

The `minrotationspeed` threshold prevents cluttered arrow directions at very low wind speeds.

**Output:**

![wind_minrotationspeed](../images/dali/wind_minrotationspeed.png)

---

#### wind_scaled — Scaled wind arrows

**Input:** [`test/input/wind_scaled.get`](../../test/input/wind_scaled.get)

```
GET /dali?customer=test&product=wind_scaled&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `wind_scaled` | Product JSON: [`test/dali/customers/test/products/wind_scaled.json`](../../test/dali/customers/test/products/wind_scaled.json) |

Uses an explicit `"scale"` factor to map wind speed to arrow length.

**Output:**

![wind_scaled](../images/dali/wind_scaled.png)

---

#### wind_without_speed — Direction-only arrows

**Input:** [`test/input/wind_without_speed.get`](../../test/input/wind_without_speed.get)

```
GET /dali?customer=test&product=wind_without_speed&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `wind_without_speed` | Product JSON: [`test/dali/customers/test/products/wind_without_speed.json`](../../test/dali/customers/test/products/wind_without_speed.json) |

Arrows show direction only; all arrows are rendered at the same fixed length since no speed parameter is provided.

**Output:**

![wind_without_speed](../images/dali/wind_without_speed.png)

---

### Speed and Direction vs U/V Components

#### hirlam_wind — HIRLAM wind (direction + speed)

**Input:** [`test/input/hirlam_wind.get`](../../test/input/hirlam_wind.get)

```
GET /dali?customer=test&product=hirlam_wind&time=201804060600 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `hirlam_wind` | Product JSON: [`test/dali/customers/test/products/hirlam_wind.json`](../../test/dali/customers/test/products/hirlam_wind.json) |
| `time` | `201804060600` | Valid time: 2018-04-06 06:00 UTC |

Arrow layer using meteorological `"direction": "WindDirection"` and `"speed": "WindSpeedMS"` parameters from the HIRLAM NWP model.

**Output:**

![hirlam_wind](../images/dali/hirlam_wind.png)

---

#### hirlam_uv — HIRLAM wind (U/V components)

**Input:** [`test/input/hirlam_uv.get`](../../test/input/hirlam_uv.get)

```
GET /dali?customer=test&product=hirlam_uv&time=201804060600 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `hirlam_uv` | Product JSON: [`test/dali/customers/test/products/hirlam_uv.json`](../../test/dali/customers/test/products/hirlam_uv.json) |

Arrow layer using Cartesian wind components `"u": "WindUMS"` and `"v": "WindVMS"` instead of direction/speed.  The server converts U/V to direction and magnitude internally.

**Output:**

![hirlam_uv](../images/dali/hirlam_uv.png)

---

### Wind Barbs and Wind Roses

#### windbarb — Classic wind barbs

**Input:** [`test/input/windbarb.get`](../../test/input/windbarb.get)

```
GET /dali?customer=test&product=windbarb&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `windbarb` | Product JSON: [`test/dali/customers/test/products/windbarb.json`](../../test/dali/customers/test/products/windbarb.json) |

Renders standard meteorological wind barbs (staff + barbs/pennants encoding speed in knots).

**Output:**

![windbarb](../images/dali/windbarb.png)

---

#### windrose — Wind roses at stations

**Input:** [`test/input/windrose.get`](../../test/input/windrose.get)

```
GET /dali?customer=test&product=windrose&time=2013-08-05 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `windrose` | Product JSON: [`test/dali/customers/test/products/windrose.json`](../../test/dali/customers/test/products/windrose.json) |
| `time` | `2013-08-05` | Valid date: 2013-08-05 (ISO 8601 date-only format) |

Renders wind roses at named coastal stations showing frequency distribution of wind direction and speed classes.  Each rose uses `starttimeoffset`/`endtimeoffset` to aggregate over a 24-hour window.  Station titles and connectors are customisable via CSS classes.

**Output:**

![windrose](../images/dali/windrose.png)

---

### Observed Wind with Temperature

#### opendata_meteorological_wind_keyword — Wind by keyword

**Input:** [`test/input/opendata_meteorological_wind_keyword.get`](../../test/input/opendata_meteorological_wind_keyword.get)

```
GET /dali?customer=test&product=opendata_meteorological_wind_keyword&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `opendata_meteorological_wind_keyword` | Product JSON: [`test/dali/customers/test/products/opendata_meteorological_wind_keyword.json`](../../test/dali/customers/test/products/opendata_meteorological_wind_keyword.json) |

Wind arrows at keyword-selected stations from the `opendata` producer.

**Output:**

![opendata_meteorological_wind_keyword](../images/dali/opendata_meteorological_wind_keyword.png)

---

#### opendata_meteorological_wind_keyword_plustemperatures — Wind + temperature

**Input:** [`test/input/opendata_meteorological_wind_keyword_plustemperatures.get`](../../test/input/opendata_meteorological_wind_keyword_plustemperatures.get)

```
GET /dali?customer=test&product=opendata_meteorological_wind_keyword_plustemperatures&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `opendata_meteorological_wind_keyword_plustemperatures` | Product JSON: [`test/dali/customers/test/products/opendata_meteorological_wind_keyword_plustemperatures.json`](../../test/dali/customers/test/products/opendata_meteorological_wind_keyword_plustemperatures.json) |

Combines wind arrows and temperature numbers at keyword-selected stations.

**Output:**

![opendata_meteorological_wind_keyword_plustemperatures](../images/dali/opendata_meteorological_wind_keyword_plustemperatures.png)

---

#### opendata_meteorological_wind_grid — Wind on grid

**Input:** [`test/input/opendata_meteorological_wind_grid.get`](../../test/input/opendata_meteorological_wind_grid.get)

```
GET /dali?customer=test&product=opendata_meteorological_wind_grid&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `opendata_meteorological_wind_grid` | Product JSON: [`test/dali/customers/test/products/opendata_meteorological_wind_grid.json`](../../test/dali/customers/test/products/opendata_meteorological_wind_grid.json) |

Wind arrows placed at regular pixel-grid intervals (`layout: "grid"`), thinning the station network for legibility.

**Output:**

![opendata_meteorological_wind_grid](../images/dali/opendata_meteorological_wind_grid.png)

---

#### opendata_meteorological_wind_data_plustemperatures — Wind + temperature data

**Input:** [`test/input/opendata_meteorological_wind_data_plustemperatures.get`](../../test/input/opendata_meteorological_wind_data_plustemperatures.get)

```
GET /dali?customer=test&product=opendata_meteorological_wind_data_plustemperatures&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `opendata_meteorological_wind_data_plustemperatures` | Product JSON: [`test/dali/customers/test/products/opendata_meteorological_wind_data_plustemperatures.json`](../../test/dali/customers/test/products/opendata_meteorological_wind_data_plustemperatures.json) |

Combines wind arrows and temperature numbers sourced from the same OpenData observation query.

**Output:**

![opendata_meteorological_wind_data_plustemperatures](../images/dali/opendata_meteorological_wind_data_plustemperatures.png)

---

#### opendata_meteorological_wind_data_plustemperatures_aggregate_max — Time-aggregated max wind

**Input:** [`test/input/opendata_meteorological_wind_data_plustemperatures_aggregate_max.get`](../../test/input/opendata_meteorological_wind_data_plustemperatures_aggregate_max.get)

```
GET /dali?customer=test&product=opendata_meteorological_wind_data_plustemperatures_aggregate_max&time=20130805T1500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `opendata_meteorological_wind_data_plustemperatures_aggregate_max` | Product JSON: [`test/dali/customers/test/products/opendata_meteorological_wind_data_plustemperatures_aggregate_max.json`](../../test/dali/customers/test/products/opendata_meteorological_wind_data_plustemperatures_aggregate_max.json) |

Uses SmartMet time-aggregation function syntax to compute maximum wind speed over a trailing 12-hour window: `"speed": "nanmax_t(WindSpeedMS:12h:0h)"`.  The `nanmax_t` function aggregates over the time range ignoring NaN values.

**Output:**

![opendata_meteorological_wind_data_plustemperatures_aggregate_max](../images/dali/opendata_meteorological_wind_data_plustemperatures_aggregate_max.png)

---

### Pictorial Waves and Wind

The `pictorial` layer draws wave trains and wind marks as engraved pictures generated from the data, see [PictorialLayer](../reference.md#pictoriallayer).  The examples use one forecast time of the ECMWF open data, described in [`test/data/pictorial/README.md`](../../test/data/pictorial/README.md): a storm west of Norway with gale force winds and waves of up to ten metres.

#### pictorial_waves — Wave trains on a rough sea

**Input:** [`test/input/pictorial_waves.get`](../../test/input/pictorial_waves.get)

```
GET /dali?customer=test&product=pictorial_waves&time=202612250000&type=png HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `pictorial_waves` | Product JSON: [`test/dali/customers/test/products/pictorial_waves.json`](../../test/dali/customers/test/products/pictorial_waves.json) |
| `time` | `202612250000` | Valid time: 2026-12-25 00:00 UTC |
| `type` | `png` | PNG output |

A layer with `"subject": "waves"` draws a train of breaking waves where the significant wave height (`"parameter": "SigWaveHeight"`) is at least three metres: two crests from 3 m, three from 4 m and four from 5 m.  The trains face the way the waves travel (`"direction": "WaveDirection"`).  There is at most one train in a cell of 112 pixels and only every other cell is used, so the sea stays readable.  A train which would run ashore is moved, drawn with fewer crests or left out.

**Output:**

![pictorial_waves](../images/dali/pictorial_waves.png)

---

#### pictorial_waves_skew — Wave trains leaning to their direction

**Input:** [`test/input/pictorial_waves_skew.get`](../../test/input/pictorial_waves_skew.get)

```
GET /dali?customer=test&product=pictorial_waves_skew&time=202612250000&type=png HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `pictorial_waves_skew` | Product JSON: [`test/dali/customers/test/products/pictorial_waves_skew.json`](../../test/dali/customers/test/products/pictorial_waves_skew.json) |

The same layer with `"skew": 30`.  The water line of a train climbs or falls towards the direction of travel by at most 30 degrees, which shows the direction better than the two facings alone.  The train is sheared and not turned, so the crests stay upright.

**Output:**

![pictorial_waves_skew](../images/dali/pictorial_waves_skew.png)

---

#### pictorial_wind — Curling wind marks

**Input:** [`test/input/pictorial_wind.get`](../../test/input/pictorial_wind.get)

```
GET /dali?customer=test&product=pictorial_wind&time=202612250000&type=png HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `pictorial_wind` | Product JSON: [`test/dali/customers/test/products/pictorial_wind.json`](../../test/dali/customers/test/products/pictorial_wind.json) |

A layer with `"subject": "wind"` draws a mark where the wind speed is at least 10.8 m/s.  The lines of a mark follow the wind and curl over at the end towards which the wind blows, and their number is the class of the speed: one line from 10.8 m/s, two from 13.9 m/s, three from 17.2 m/s and four from 20.8 m/s (6 to 9 on the Beaufort scale).  The wind is read from the components `"u": "WindUMS"` and `"v": "WindVMS"`.

**Output:**

![pictorial_wind](../images/dali/pictorial_wind.png)

---

#### pictorial_wind_land — Small wind marks on land

**Input:** [`test/input/pictorial_wind_land.get`](../../test/input/pictorial_wind_land.get)

```
GET /dali?customer=test&product=pictorial_wind_land&time=202612250000&type=png HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `pictorial_wind_land` | Product JSON: [`test/dali/customers/test/products/pictorial_wind_land.json`](../../test/dali/customers/test/products/pictorial_wind_land.json) |

The wind is seldom strong enough on land for a mark.  With `"land": {"parameter": "LandSeaMask"}` a wind of at least 3.4 m/s gets the mark of one line at three quarters of its size where the land-sea mask of the data says land, to show where the wind blows.  The settings `limit` and `scale` of the group change the lowest speed and the size.

**Output:**

![pictorial_wind_land](../images/dali/pictorial_wind_land.png)

---

#### pictorial_wind_direction — Wind marks from speed and direction

**Input:** [`test/input/pictorial_wind_direction.get`](../../test/input/pictorial_wind_direction.get)

```
GET /dali?customer=test&product=pictorial_wind_direction&time=200808050900&type=png HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `pictorial_wind_direction` | Product JSON: [`test/dali/customers/test/products/pictorial_wind_direction.json`](../../test/dali/customers/test/products/pictorial_wind_direction.json) |
| `time` | `200808050900` | Valid time: 2008-08-05 09:00 UTC |

The wind given as `"speed": "WindSpeedMS"` and `"direction": "WindDirection"` instead of its components.  The arrows of an arrow layer which reads the same two parameters are drawn below the marks for comparison: the lines of a mark run the way the arrows around it point. The arrows grow with the wind speed, since the `arrows` setting of the arrow layer gives each class of one metre per second a `scale` of its own, from 0.35 in a calm to 1.34 above nine metres per second.  The winds of the summer day are light, so the class limits are lowered with `"classes": [2, 4, 6, 8]`, and without a `land` group the marks are the same on land and at sea.  The grid engine version of the test is `pictorial_wind_direction_grid`.

**Output:**

![pictorial_wind_direction](../images/dali/pictorial_wind_direction.png)

---

#### pictorial_map — Waves and wind over temperature

**Input:** [`test/input/pictorial_map.get`](../../test/input/pictorial_map.get)

```
GET /dali?customer=test&product=pictorial_map&time=202612250000&type=png HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `pictorial_map` | Product JSON: [`test/dali/customers/test/products/pictorial_map.json`](../../test/dali/customers/test/products/pictorial_map.json) |

Both subjects over temperature isobands, each as a layer of its own.  The default lattices interleave: the wind marks stand in the cells which the wave trains leave free, so the two never meet.

**Output:**

![pictorial_map](../images/dali/pictorial_map.png)

---

#### pictorial_tiles — Pictures which continue over tile edges

**Input:** [`test/input/pictorial_tiles.get`](../../test/input/pictorial_tiles.get)

```
GET /dali?customer=test&product=pictorial_tiles&time=202612250000 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `pictorial_tiles` | Product JSON: [`test/dali/customers/test/products/pictorial_tiles.json`](../../test/dali/customers/test/products/pictorial_tiles.json) |

Two adjoining Web Mercator tiles of zoom level 5 drawn as two views, one above the other.  The lattice of the pictures is fixed to the pixel grid of the tiles continued to the origin of the coordinate system, so both tiles draw the same picture for a cell which they share and the wave train at the shared edge is whole.  The check [`test/checks/pictorial_tiles.sh`](../../test/checks/pictorial_tiles.sh) verifies that the two views print the same numbers for every line which reaches over the edge.  Two more tests do the same for tiles side by side: `pictorial_tiles_tm35` for two tiles of the ETRS-TM35FIN tile matrix on both sides of the origin of the coordinates, whose edges are half a pixel from the lattice, and `pictorial_spacing` for a lattice of 50 pixels, whose cells do not begin at the points where the data is read.

**Output:**

![pictorial_tiles](../images/dali/pictorial_tiles.png)

---

#### pictorial_jitter — Pictures moved by the offsets of their cells

**Input:** [`test/input/pictorial_jitter.get`](../../test/input/pictorial_jitter.get)

```
GET /dali?customer=test&product=pictorial_jitter&time=202612250000 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `pictorial_jitter` | Product JSON: [`test/dali/customers/test/products/pictorial_jitter.json`](../../test/dali/customers/test/products/pictorial_jitter.json) |

The middle of the storm at 1.2 kilometres per pixel, drawn twice as two views side by side.  On the left `"jitter": 0` keeps every picture at the place of its cell, and the lattice shows as rows of wave trains and repeating groups of wind marks.  On the right the default `jitter` of 0.25 lets every cell move its picture by an offset of its own.  A picture moves only in the room which its cell leaves it, so a train of four crests, which is nearly as wide as its cell, moves mostly up and down.  The check [`test/checks/pictorial_jitter.sh`](../../test/checks/pictorial_jitter.sh) verifies that both views draw the pictures and that those on the right stand elsewhere.  A `jitter` above 0.25 is an error, which the test `pictorial_bad_jitter` covers.

**Output:**

![pictorial_jitter](../images/dali/pictorial_jitter.png)

---

#### pictorial_wind_grid — Wind marks from grid data

**Input:** [`test/input/pictorial_wind_grid.get`](../../test/input/pictorial_wind_grid.get)

```
GET /dali?customer=grid&product=pictorial_wind_grid&time=200808050900 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `customer` | `grid` | Grid engine products |
| `product` | `pictorial_wind_grid` | Product JSON: [`test/dali/customers/grid/products/pictorial_wind_grid.json`](../../test/dali/customers/grid/products/pictorial_wind_grid.json) |

The same layer with `"source": "grid"`: the wind components `U-MS` and `V-MS` are read from the grid engine.  The winds of the summer day of the test data are light, so the class limits are lowered with `"classes": [2, 4, 6, 8]`.  With grid data the projection of the product must be given.  The test `pictorial_wind_grid_names` draws the same picture from the names `U-MS:pal_skandinavia:5900` and `V-MS:pal_skandinavia:5900`, which carry the producer and the geometry.

**Output:**

![pictorial_wind_grid](../images/dali/pictorial_wind_grid.png)

---

## Annotations and SVG Styling

### Time and Timezone

#### timelayer — Time annotation

**Input:** [`test/input/timelayer.get`](../../test/input/timelayer.get)

```
GET /dali?customer=test&product=timelayer&time=200808051200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `timelayer` | Product JSON: [`test/dali/customers/test/products/timelayer.json`](../../test/dali/customers/test/products/timelayer.json) |
| `time` | `200808051200` | Valid time: 2008-08-05 12:00 UTC |

The `time` layer renders the product's valid time as formatted text (e.g. `"%Y-%m-%d %H:%M"`) at a specified position in the SVG.  The product uses `"timestamp": "validtime"` and `"timezone": "UTC"`.

**Output:**

![timelayer](../images/dali/timelayer.png)

---

#### timezone — Time in local timezone

**Input:** [`test/input/timezone.get`](../../test/input/timezone.get)

```
GET /dali?customer=test&product=timelayer&time=200808051500&tz=Europe/Helsinki HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `time` | `200808051500` | Valid time: 2008-08-05 15:00 UTC |
| `tz` | `Europe/Helsinki` | Overrides the display timezone for the time layer; 15:00 UTC → 18:00 EEST |

The `tz` URL parameter overrides the product's timezone for all `time` layer annotations in the response.

**Output:**

![timezone](../images/dali/timezone.png)

---

### Text Output

#### text — SVG text layer

**Input:** [`test/input/text.get`](../../test/input/text.get)

```
GET /dali?customer=test&product=text&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `text` | Product JSON: [`test/dali/customers/test/products/text.json`](../../test/dali/customers/test/products/text.json) |

The `text` layer type renders static or parameterised text strings as SVG `<text>` elements.  The product also demonstrates how `tag: "clipPath"` and `tag: "g"` layers are used to create inline clip regions.

**Output:**

![text](../images/dali/text.png)

---

#### monitoring — Health monitoring text

**Input:** [`test/input/monitoring.get`](../../test/input/monitoring.get)

```
GET /dali?customer=test&product=monitoring HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `monitoring` | Product JSON: [`test/dali/customers/test/products/monitoring.json`](../../test/dali/customers/test/products/monitoring.json) |

A minimal product that outputs a plain-text "OK" health-check response without requiring any weather data.  Used for liveness/readiness probes.

**Output:**

![monitoring](../images/dali/monitoring.png)

---

### SVG Effects and Reusable Definitions

#### t2m_p_shadow — SVG drop shadow

**Input:** [`test/input/t2m_p_shadow.get`](../../test/input/t2m_p_shadow.get)

```
GET /dali?customer=test&product=t2m_p_shadow&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_p_shadow` | Product JSON: [`test/dali/customers/test/products/t2m_p_shadow.json`](../../test/dali/customers/test/products/t2m_p_shadow.json) |

Adds an SVG `<filter>` drop-shadow (`feDropShadow`) to the product's root element via the top-level `"attributes": {"filter": "url(#shadow)"}` setting.

**Output:**

![t2m_p_shadow](../images/dali/t2m_p_shadow.png)

---

#### t2m_pattern — SVG pattern fill

**Input:** [`test/input/t2m_pattern.get`](../../test/input/t2m_pattern.get)

```
GET /dali?customer=test&product=t2m_pattern&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `t2m_pattern` | Product JSON: [`test/dali/customers/test/products/t2m_pattern.json`](../../test/dali/customers/test/products/t2m_pattern.json) |

Uses SVG `<pattern>` elements defined in the `defs` section to fill isoband polygons with a hatching or repeat pattern rather than a solid colour.

**Output:**

![t2m_pattern](../images/dali/t2m_pattern.png)

---

#### defs_circle — SVG defs with reusable shapes

**Input:** [`test/input/defs_circle.get`](../../test/input/defs_circle.get)

```
GET /dali?customer=test&product=defs_circle&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `defs_circle` | Product JSON: [`test/dali/customers/test/products/defs_circle.json`](../../test/dali/customers/test/products/defs_circle.json) |

Shows how `defs.layers` can define reusable SVG elements (filters, named circles, clip paths, text nodes) that are referenced later via `xlink:href`.

**Output:**

![defs_circle](../images/dali/defs_circle.png)

---

### SVG Clip Paths

#### clip — Explicit clipPath layer

**Input:** [`test/input/clip.get`](../../test/input/clip.get)

```
GET /dali?customer=test&product=clip&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `clip` | Product JSON: [`test/dali/customers/test/products/clip.json`](../../test/dali/customers/test/products/clip.json) |

Uses a `tag: "clipPath"` layer containing a `tag: "circle"` to create an SVG `<clipPath>` element inline.  A `tag: "g"` wrapper layer with `clip-path: url(#mycircle)` then applies it to the isoband layers, while the product-level `filter: url(#shadow)` adds a drop shadow.

**Output:**

![clip](../images/dali/clip.png)

---

#### circle — Circular clip with isobands

**Input:** [`test/input/circle.get`](../../test/input/circle.get)

```
GET /dali?customer=test&product=circle&time=200808050300 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `circle` | Product JSON: [`test/dali/customers/test/products/circle.json`](../../test/dali/customers/test/products/circle.json) |
| `time` | `200808050300` | Valid time: 2008-08-05 03:00 UTC |

Projects Scandinavian temperature data using the data's own native CRS, renders temperature isobands and isolines, and clips the output with an SVG `<circle>` element centred at (250, 250) with radius 250.

**Output:**

![circle](../images/dali/circle.png)

---

## Application Products

### Aviation Numbers and METAR

#### aviation_numbers — Aviation temperature numbers

**Input:** [`test/input/aviation_numbers.get`](../../test/input/aviation_numbers.get)

```
GET /dali?customer=test&product=aviation_numbers&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `aviation_numbers` | Product JSON: [`test/dali/customers/test/products/aviation_numbers.json`](../../test/dali/customers/test/products/aviation_numbers.json) |
| `time` | `201503131200` | Valid time: 2015-03-13 12:00 UTC |

Renders ECMWF temperature isobands over the North Atlantic aviation area (EPSG:4326, 62.5–75°N, 15°W–37.5°E) and overlays integer temperature values at a 20×20 px grid with alternating 10-pixel row offsets (`ddx`).

**Output:**

![aviation_numbers](../images/dali/aviation_numbers.png)

---

#### aviation_numbers_multiple5 — Rounded-to-5 numbers

**Input:** [`test/input/aviation_numbers_multiple5.get`](../../test/input/aviation_numbers_multiple5.get)

```
GET /dali?customer=test&product=aviation_numbers_multiple5&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `aviation_numbers_multiple5` | Product JSON: [`test/dali/customers/test/products/aviation_numbers_multiple5.json`](../../test/dali/customers/test/products/aviation_numbers_multiple5.json) |

Like `aviation_numbers` but values are rounded to the nearest 5 (ICAO convention: temperatures reported in multiples of 5°C on SIGWX charts).

**Output:**

![aviation_numbers_multiple5](../images/dali/aviation_numbers_multiple5.png)

---

#### metar_basic — Aviation METAR observations

**Input:** [`test/input/metar_basic.get`](../../test/input/metar_basic.get)

```
GET /dali?customer=test&product=metar_basic&time=201511170020&format=svg HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `metar_basic` | Product JSON: [`test/dali/customers/test/products/metar_basic.json`](../../test/dali/customers/test/products/metar_basic.json) |
| `time` | `201511170020` | Valid time: 2015-11-17 00:20 UTC |
| `format` | `svg` | SVG output format |

Uses `"layer_type": "metar"` with `"message_type": "METAR"` and `"message_format": "TAC"` to decode raw METAR reports stored as TAC (Traditional Alphanumeric Code) weather tokens.  Controls which elements to display: `show_station`, `show_wind`, `show_visibility`, `show_present_weather`, `show_sky_condition`, `show_temperature`.

*No reference output image available (no test output file generated in CI).*

---

### WAFS Aviation Charts

WAFS (World Area Forecast System) products use ICAO aviation weather data at pressure levels.

#### wafs_temperature — Upper-level temperature

**Input:** [`test/input/wafs_temperature.get`](../../test/input/wafs_temperature.get)

```
GET /dali?customer=test&product=wafs_temperature&time=201601191800 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `wafs_temperature` | Product JSON: [`test/dali/customers/test/products/wafs_temperature.json`](../../test/dali/customers/test/products/wafs_temperature.json) |
| `time` | `201601191800` | Valid time: 2016-01-19 18:00 UTC |

Temperature isobands at a WAFS pressure level (flight level) over the North Atlantic aviation area.

**Output:**

![wafs_temperature](../images/dali/wafs_temperature.png)

---

#### wafs_wind — Upper-level wind arrows

**Input:** [`test/input/wafs_wind.get`](../../test/input/wafs_wind.get)

```
GET /dali?customer=test&product=wafs_wind&time=201601191800 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `wafs_wind` | Product JSON: [`test/dali/customers/test/products/wafs_wind.json`](../../test/dali/customers/test/products/wafs_wind.json) |

Wind arrows at WAFS pressure level overlaid on a base map.

**Output:**

![wafs_wind](../images/dali/wafs_wind.png)

---

#### wafs_leveldata — Level data display

**Input:** [`test/input/wafs_leveldata.get`](../../test/input/wafs_leveldata.get)

```
GET /dali?customer=test&product=wafs_leveldata&time=201601191800 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `wafs_leveldata` | Product JSON: [`test/dali/customers/test/products/wafs_leveldata.json`](../../test/dali/customers/test/products/wafs_leveldata.json) |

Displays numeric values at grid points for WAFS level data.

**Output:**

![wafs_leveldata](../images/dali/wafs_leveldata.png)

---

#### wafs_windbarb — WAFS wind barbs

**Input:** [`test/input/wafs_windbarb.get`](../../test/input/wafs_windbarb.get)

```
GET /dali?customer=test&product=wafs_windbarb&time=201601191800 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `wafs_windbarb` | Product JSON: [`test/dali/customers/test/products/wafs_windbarb.json`](../../test/dali/customers/test/products/wafs_windbarb.json) |

Standard wind barbs at a WAFS flight level.

**Output:**

![wafs_windbarb](../images/dali/wafs_windbarb.png)

---

#### wafs_windbarb_shifted — Wind barbs with label offset

**Input:** [`test/input/wafs_windbarb_shifted.get`](../../test/input/wafs_windbarb_shifted.get)

```
GET /dali?customer=test&product=wafs_windbarb_shifted&time=201601191800 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `wafs_windbarb_shifted` | Product JSON: [`test/dali/customers/test/products/wafs_windbarb_shifted.json`](../../test/dali/customers/test/products/wafs_windbarb_shifted.json) |

WAFS wind barbs with a global label offset (`dx`, `dy`) applied to all barb positions.

**Output:**

![wafs_windbarb_shifted](../images/dali/wafs_windbarb_shifted.png)

---

#### wafs_windbarb_graticulefill — Wind barbs with graticule fill

**Input:** [`test/input/wafs_windbarb_graticulefill.get`](../../test/input/wafs_windbarb_graticulefill.get)

```
GET /dali?customer=test&product=wafs_windbarb_graticulefill&time=201601191800 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `wafs_windbarb_graticulefill` | Product JSON: [`test/dali/customers/test/products/wafs_windbarb_graticulefill.json`](../../test/dali/customers/test/products/wafs_windbarb_graticulefill.json) |

Adds temperature-coloured filled rectangles in the graticule grid cells behind the wind barbs — a compact SIGWX-style layout.

**Output:**

![wafs_windbarb_graticulefill](../images/dali/wafs_windbarb_graticulefill.png)

---

### Fire Weather

#### forestfire — Forest Fire Index isobands

**Input:** [`test/input/forestfire.get`](../../test/input/forestfire.get)

```
GET /dali?product=forestfire&time=20190207T0600 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `forestfire` | No `customer` specified — uses the default customer directory |
| `time` | `20190207T0600` | Valid time: 2019-02-07 06:00 UTC |

Renders `ForestFireIndex` isobands using `"extrapolation": 2` to fill in missing data near the domain boundaries.  The product uses the `forestfire` producer (separate from general synoptic producers).

**Output:**

![forestfire](../images/dali/forestfire.png)

---

#### grassfire — Grassfire risk by named region

**Input:** [`test/input/grassfire.get`](../../test/input/grassfire.get)

```
GET /dali?product=grassfire&time=20181212T0600 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `grassfire` | Uses default customer |
| `time` | `20181212T0600` | Valid time: 2018-12-12 06:00 UTC |

Renders grassfire risk levels using the `grassfire` layer type.  Regions are matched by named feature attributes (e.g. `"value": "Uusimaa"` matches the Uusimaa administrative area).

**Output:**

![grassfire](../images/dali/grassfire.png)

---

#### grassfire_automatic — Grassfire risk by attribute range

**Input:** [`test/input/grassfire_automatic.get`](../../test/input/grassfire_automatic.get)

```
GET /dali?product=grassfire_automatic&time=20181212T0600 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `grassfire_automatic` | Uses default customer |

Like `grassfire` but regions are matched by numeric attribute ranges instead of named values — more flexible for data with numeric risk-class codes.

*No reference output image available.*

---

### Fronts

#### fronts — Weather fronts

**Input:** [`test/input/fronts.get`](../../test/input/fronts.get)

```
GET /dali?customer=test&product=fronts&type=png&time=201503131200 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `fronts` | Product JSON: [`test/dali/customers/test/products/fronts.json`](../../test/dali/customers/test/products/fronts.json) |
| `type` | `png` | Rasterised PNG output (700×500 px, 8-bit palette) |

Renders weather fronts (cold, warm, occluded, stationary) in EPSG:3857 over a background map.  Uses the `fronts` layer type with CSS styling.

**Output:**

![fronts](../images/dali/fronts.png)

---

### Hovmoeller Diagrams

Hovmoeller diagrams show a meteorological parameter plotted over two axes, one of which is time.

#### hovmoeller_geoph500 — Geopotential: time × longitude

**Input:** [`test/input/hovmoeller_geoph500.get`](../../test/input/hovmoeller_geoph500.get)

```
GET /dali?customer=test&product=hovmoeller_geoph500 HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `hovmoeller_geoph500` | Product JSON: [`test/dali/customers/test/products/hovmoeller_geoph500.json`](../../test/dali/customers/test/products/hovmoeller_geoph500.json) |

`"direction": "time_lon"` — time on Y-axis, longitude on X-axis at fixed `"latitude": 60.0`.  Plots 500 hPa geopotential height isobands over `lon_min`/`lon_max` = 5°–35°E.

**Output:**

![hovmoeller_geoph500](../images/dali/hovmoeller_geoph500.png)

---

#### hovmoeller_geoph500_time_lat — Geopotential: time × latitude

**Input:** [`test/input/hovmoeller_geoph500_time_lat.get`](../../test/input/hovmoeller_geoph500_time_lat.get)

```
GET /dali?customer=test&product=hovmoeller_geoph500_time_lat HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `hovmoeller_geoph500_time_lat` | Product JSON: [`test/dali/customers/test/products/hovmoeller_geoph500_time_lat.json`](../../test/dali/customers/test/products/hovmoeller_geoph500_time_lat.json) |

`"direction": "time_lat"` — time on Y-axis, latitude on X-axis at fixed `"longitude": 20.0`.

**Output:**

![hovmoeller_geoph500_time_lat](../images/dali/hovmoeller_geoph500_time_lat.png)

---

#### hovmoeller_temperature_time_level — Temperature: time × pressure level

**Input:** [`test/input/hovmoeller_temperature_time_level.get`](../../test/input/hovmoeller_temperature_time_level.get)

```
GET /dali?customer=test&product=hovmoeller_temperature_time_level HTTP/1.0
```

| Parameter | Value | Description |
|-----------|-------|-------------|
| `product` | `hovmoeller_temperature_time_level` | Product JSON: [`test/dali/customers/test/products/hovmoeller_temperature_time_level.json`](../../test/dali/customers/test/products/hovmoeller_temperature_time_level.json) |

`"direction": "time_level"` — time on X-axis, pressure level on Y-axis at a fixed geographic point.  Shows the vertical temperature structure over time (a time-height cross-section).

**Output:**

![hovmoeller_temperature_time_level](../images/dali/hovmoeller_temperature_time_level.png)

---
