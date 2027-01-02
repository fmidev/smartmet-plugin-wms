%bcond_without authentication
%bcond_without observation
%define DIRNAME wms
%define SPECNAME smartmet-plugin-%{DIRNAME}
Summary: SmartMet WMS/Dali plugin
Name: %{SPECNAME}
Version: 27.1.2
Release: 1%{?dist}.fmi
License: MIT
Group: SmartMet/Plugins
URL: https://github.com/fmidev/smartmet-plugin-wms
Source0: %{name}.tar.gz
BuildRoot: %{_tmppath}/%{name}-%{version}-%{release}-root-%(%{__id_u} -n)
%if 0%{?rhel} && 0%{rhel} < 9
%define smartmet_boost boost169
%else
%define smartmet_boost boost
%endif

%define smartmet_fmt_min 12.0.0
%define smartmet_fmt_max 13.0.0
%define smartmet_fmt fmt-libs >= %{smartmet_fmt_min}, fmt-libs < %{smartmet_fmt_max}
%define smartmet_fmt_devel fmt-devel >= %{smartmet_fmt_min}, fmt-devel < %{smartmet_fmt_max}

BuildRequires: rpm-build
BuildRequires: gcc-c++
BuildRequires: make
BuildRequires: %{smartmet_boost}-devel
BuildRequires: rpm-build
BuildRequires: smartmet-library-dynlib-devel >= 26.12.3-2
BuildRequires: smartmet-library-giza-devel >= 26.12.3-2
BuildRequires: smartmet-library-grid-content-devel >= 26.12.21
BuildRequires: smartmet-library-grid-files-devel >= 26.12.21
BuildRequires: smartmet-library-macgyver-devel >= 27.1.2
BuildRequires: smartmet-library-spine-devel >= 26.12.3
BuildRequires: smartmet-library-timeseries-devel >= 26.12.3
%if %{with authentication}
BuildRequires: smartmet-engine-authentication-devel >= 26.12.3
%endif
%if %{with observation}
BuildRequires: smartmet-engine-observation-devel >= 26.12.3-2
%endif
BuildRequires: smartmet-engine-avi-devel >= 26.12.3
BuildRequires: smartmet-engine-gis-devel >= 26.12.26
BuildRequires: smartmet-engine-grid-devel >= 26.12.21-1
BuildRequires: smartmet-engine-geonames-devel >= 26.12.3-2
BuildRequires: smartmet-engine-querydata-devel >= 26.12.21-3
BuildRequires: smartmet-engine-satellite-devel >= 26.12.3
BuildRequires: smartmet-engine-osm-devel >= 26.12.6
BuildRequires: smartmet-engine-contour-devel >= 26.12.26
BuildRequires: smartmet-engine-satellite-devel >= 26.12.3
BuildRequires: smartmet-library-gis-devel >= 26.12.21-4
BuildRequires: smartmet-library-trax-devel >= 26.12.3-3
BuildRequires: %{smartmet_fmt_devel}
BuildRequires: jsoncpp-devel
BuildRequires: lcms2-devel
BuildRequires: libicu-devel
%if 0%{?rhel} && 0%{rhel} >= 9
# CMYK PDF output of press products needs qpdf >= 10.3 (RHEL 9: 10.3 from CRB, RHEL 10: 11.x).
# RHEL 8 has no usable qpdf: there the plugin is built without it (see press-cmyk.mk, keep the
# minimum version in sync) and CMYK PDF requests fail with an error.
BuildRequires: qpdf-devel >= 10.3
%endif
# BuildRequires: flex-devel
BuildRequires: cairo-devel
# Measures the text of the unicode layout of press textblocks
BuildRequires: pango-devel
BuildRequires: bzip2-devel
BuildRequires: libconfig17-devel
BuildRequires: libwebp13-devel
%if %{defined el7}
BuildRequires: librsvg2-devel = 2.40.6
#TestRequires: librsvg2-devel = 2.40.6
#TestRequires: librsvg2-tools = 2.40.6
%else
BuildRequires: librsvg2-devel
#TestRequires: librsvg2-devel
#TestRequires: librsvg2-tools
%endif
Requires: cairo
Requires: pango
Requires: %{smartmet_fmt}
Requires: jsoncpp
Requires: lcms2
Requires: libicu
# The default CMYK ICC profile /usr/share/ghostscript/iccprofiles/default_cmyk.icc
Requires: libgs
%if 0%{?rhel} && 0%{rhel} >= 9
Requires: qpdf-libs >= 10.3
%endif
Requires: libconfig17
Requires: libwebp13
%if 0%{?rhel} && 0%{rhel} < 9
# RHEL 8: protobuf 3.21 (protobuf21), the same runtime OpenTelemetry in spine uses
BuildRequires: protobuf-compiler >= 3.21
BuildRequires: protobuf-devel >= 3.21
Requires: protobuf21
%else
BuildRequires: protobuf-compiler
BuildRequires: protobuf-devel
Requires: protobuf
%endif
# Default font for some layers:
Requires: google-roboto-fonts
# Scripts of the press unicode text layout need fonts on the server (measuring) and in the renderer;
# the tests use Droid Arabic Kufi, Droid Sans Thai and Noto Sans CJK SC:
#TestRequires: google-droid-sans-fonts
%if 0%{?rhel} && 0%{rhel} < 10
#TestRequires: google-noto-sans-cjk-ttc-fonts
%else
#TestRequires: google-noto-sans-cjk-fonts
%endif
Requires: smartmet-library-dynlib >= 26.12.3-2
Requires: smartmet-library-grid-content >= 26.12.21
Requires: smartmet-library-grid-files >= 26.12.21
Requires: smartmet-library-gis >= 26.12.21-4
Requires: smartmet-library-trax >= 26.12.3-3
Requires: smartmet-library-macgyver >= 27.1.2
Requires: smartmet-library-spine >= 26.12.3
Requires: smartmet-swagger-ui
Requires: smartmet-library-timeseries >= 26.12.3
Requires: smartmet-library-giza >= 26.12.3-2
%if %{with authentication}
Requires: smartmet-engine-authentication >= 26.12.3
%endif
%if %{with observation}
Requires: smartmet-engine-observation >= 26.12.3-2
%endif
Requires: smartmet-engine-avi >= 26.12.3
Requires: smartmet-engine-querydata >= 26.12.21-3
Requires: smartmet-engine-satellite >= 26.12.3
Requires: smartmet-engine-contour >= 26.12.26
Requires: smartmet-engine-gis >= 26.12.26
Requires: smartmet-engine-grid >= 26.12.21-1
Requires: smartmet-engine-geonames >= 26.12.3-2
Requires: smartmet-engine-satellite >= 26.12.3
Requires: smartmet-server >= 26.12.3
Requires: smartmet-library-spine >= 26.12.3
Requires: smartmet-fonts
Requires: %{smartmet_boost}-filesystem
Requires: %{smartmet_boost}-iostreams
Requires: %{smartmet_boost}-regex
Requires: %{smartmet_boost}-system
Requires: %{smartmet_boost}-thread
Obsoletes: smartmet-brainstorm-dali < 16.11.1
Obsoletes: smartmet-brainstorm-dali-debuginfo < 16.11.1
#TestRequires: %{smartmet_boost}-devel
#TestRequires: bzip2-devel
#TestRequires: fmt-devel
#TestRequires: gcc-c++
#TestRequires: jsoncpp-devel
#TestRequires: libconfig17-devel
#TestRequires: libxml2
#TestRequires: jq
#TestRequires: python3-jsonschema
#TestRequires: python3-pyyaml
#TestRequires: smartmet-engine-osm-devel >= 26.12.6
#TestRequires: ImageMagick
#TestRequires: ImageMagick-perl
#TestRequires: bc
#TestRequires: smartmet-engine-avi-devel >= 26.12.3
#TestRequires: smartmet-engine-contour-devel >= 26.12.26
#TestRequires: smartmet-engine-geonames-devel >= 26.12.3-2
#TestRequires: smartmet-engine-gis-devel >= 26.12.26
#TestRequires: smartmet-engine-satellite >= 26.12.3
#TestRequires: smartmet-engine-querydata-devel >= 26.12.21-3
#TestRequires: smartmet-engine-authentication-devel >= 26.12.3
#TestRequires: smartmet-engine-satellite-devel >= 26.12.3
#TestRequires: smartmet-library-giza-devel >= 26.12.3-2
#TestRequires: smartmet-library-trax-devel >= 26.12.3-3
#TestRequires: smartmet-library-newbase-devel >= 26.12.3
#TestRequires: smartmet-library-macgyver-devel >= 27.1.2
#TestRequires: smartmet-library-spine-devel >= 26.12.3
#TestRequires: smartmet-library-timeseries-devel >= 26.12.3
#TestRequires: smartmet-engine-grid-devel >= 26.12.21-1
#TestRequires: smartmet-library-grid-files-test >= 26.10.26
#TestRequires: smartmet-test-data >= 26.10.26
#TestRequires: smartmet-utils-devel >= 26.9.3
#TestRequires: smartmet-test-db >= 26.5.8
#TestRequires: smartmet-fonts
#TestRequires: smartmet-library-regression >= 26.10.24
#TestRequires: libconfig17-devel
#TestRequires: google-roboto-fonts
#TestRequires: protobuf-compiler
#TestRequires: zlib-devel
#TestRequires: libcurl-devel
#TestRequires: cairo-devel
#TestRequires: valkey
#TestRequires: lcms2-devel
#TestRequires: libgs
%if 0%{?rhel} && 0%{rhel} >= 9
#TestRequires: qpdf-devel >= 10.3
%endif
%if %{with observation}
#TestRequires: smartmet-engine-observation-devel >= 26.12.3-2
%endif

%description
SmartMet WMS/Dali plugin

%prep
rm -rf $RPM_BUILD_ROOT

%setup -q -n %{SPECNAME}

%build -q -n %{SPECNAME}
# On RHEL >= 9 CMYK PDF support is required, not auto-detected, so that it cannot silently drop out
make %{_smp_mflags} \
%if 0%{?rhel} && 0%{rhel} >= 9
     WMS_PRESS_CMYK=1 \
%endif
     %{?!with_authentication:CFLAGS=-DWITHOUT_AUTHENTICATION} \
     %{?!with_observation:CFLAGS=-DWITHOUT_OBSERVATION}

%install
%makeinstall

%clean
rm -rf $RPM_BUILD_ROOT

%Files
%defattr(0775,root,root,0775)
%{_datadir}/smartmet/plugins/wms.so
%defattr(0664,root,root,0775)
%{_datadir}/smartmet/wms/*.tmpl
%dir %attr(0755,root,root) %{_datadir}/smartmet/config-schema
%{_datadir}/smartmet/config-schema/plugins.wms.json

%changelog
* Sat Jan  2 2027 Mika Heiskanen <mika.heiskanen@fmi.fi> - 27.1.2-1.fmi
- Replaced the external heatmap library with our own code
- Use the new template engine of macgyver: Fmi::CDT and Fmi::TemplateFormatter
- The templates are installed as source files (*.tmpl) to /usr/share/smartmet/wms and are no longer compiled. Customized templates must be installed as .tmpl files with the files they include
- Real numbers in the output may have more digits than before
- Requires smartmet-library-macgyver >= 27.1.2

* Wed Dec 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.30-1.fmi
- Fixed GetLegendGraphic with an explicit TIME for layers drawing observations as symbols: the time did not reach the layers, and the request failed with "Time has not been set for all layers"
- Fixed GetLegendGraphic without WIDTH and HEIGHT for legends whose sample layers need a projection size
- Titles and abstracts escaped in advance in the configuration (T&lt;0) are no longer escaped twice in the capabilities

* Mon Dec 28 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.28-3.fmi
- Tiles conformance declares the published OGC API - Common Part 2 classes

* Mon Dec 28 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.28-2.fmi
- Fixed listing the parameters of a gridding definition while its file is being changed

* Mon Dec 28 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.28-1.fmi
- minresolution, maxresolution, enable and disable are applied to all layer types
- Vector tiles: heatmaps are supported, the level of number and symbol layers is selected, multiplier and offset are applied to the wind speed
- WMTS and Tiles: fixed the ETag of tiles without a product hash and refreshing of the cached dimension names
- WMS exceptions no longer have an ETag of zero
- Fixed the hash values of OSM and weather front layers and weather objects, the CSS contents were missing
- Layer styles no longer inherit the title and abstract of the previous style, and a missing title does not break GetCapabilities
- Map products followed by other layers are recognized as map layers
- Products without views are reported in the legend preparation
- Fixed data races in the capabilities modification time and the warned URLs
- Observation layers, weather objects and individual legend symbols use their css and attribute settings
- Fixed the positions of ice map texts, graticule label angles and negative coordinates in point geometries
- METAR layers and cloud ceilings find all stations in projected coordinate systems
- Intersections: unit conversion works for observations too
- Aggregation: the first data time after the valid time is kept and backwards intervals are accepted
- TFP: missing values are given to the contour engine as NaN
- Text tables without rows or with rows of different lengths are accepted
- Stream painter: fixed line colours with an alpha component; shadow painter: the bottom rows have shadows too
- GetLegendGraphic requests with time=current use the latest time of the layer

* Sat Dec 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.26-3.fmi
- The coordinate analysis of the grids in the projectedCoordinates.preload setting of the grid engine is prepared at startup
- Map layers copy and clip only the features which may touch the tile
- Requires smartmet-engine-contour >= 26.12.26 and smartmet-engine-gis >= 26.12.26
- The background is filled with BGCOLOR if TRANSPARENT=FALSE is given in the request
- Fixed GetMap requests without TIME when the last layer has no times, each layer now uses its own current time
- TIME lists and intervals are InvalidDimensionValue errors, earlier the first time was used
- The time dimension in the capabilities has a default value, and the use of default dimension values is told in Warning headers
- GetFeatureInfo uses only the QUERY_LAYERS, and requires I, J and a supported INFO_FORMAT
- WMS exceptions use only the codes in the standard
- EXCEPTIONS=application/json is accepted, and decimals are accepted in ELEVATION
- The capabilities do not advertise larger limits for layers and image size than the actual ones
- Fixed XML escaping of contact information and style abstracts in the capabilities
- OGC API Tiles: corrected cell sizes of geographic tile matrix sets, link relations and conformance classes
- OGC API Tiles: invalid times and formats are answered with 400, and unavailable Accept formats with 406
- WMTS: invalid times are InvalidParameterValue errors, and the default time is the most current one

* Sat Dec 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.26-1.fmi
- Added a limit for the total number of noise octaves in a product
- Added limits for wind rose sectors, stream steps, frame tic steps, smoothing passes, legend label formats and noise octaves
- SVG event attributes are not accepted
- Projections are given as definitions only, not as files or URLs

* Fri Dec 25 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.25-1.fmi
- Fixed multi-layer GetMap requests (LAYERS=a,b) to rename references to the ids made unique
  when merging the layers, masks such as isolabel masks broke and hid the masked isolines
- Fixed multi-layer GetMap requests to use the default interval of each layer instead of the
  default of the last layer for all of them

* Wed Dec 23 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.23-2.fmi
- New layer type "pictorial": engraved wave trains where the waves are high and curled wind marks where the wind is strong, drawn from the data

* Wed Dec 23 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.23-1.fmi
- The request option printparams=1 lists the grid parameters of the product again

* Tue Dec 22 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.22-3.fmi
- The internal requests of forced precontoured layers no longer queue request triggered jobs

* Tue Dec 22 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.22-2.fmi
- Parameters of url(#name?key=value) references to SVG resources may contain only letters, digits, '_' and '-', and their values also the characters '#.,%+'

* Tue Dec 22 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.22-1.fmi
- Precontouring and request triggered contouring share the grid job keys
- Evicted grid contours are precontoured again
- Requested contouring jobs are no longer blocked by precontouring jobs waiting for a low load
- Grid jobs of replaced generations are cancelled
- Request triggered contouring works without the usage statistics

* Mon Dec 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.21-6.fmi
- Request triggered contouring (precontour.triggered): a request finding no stored contours queues the full grid contours of its field for later requests
- Layers with a smoothing or Bezier filter no longer use full grid contours
- Native grid coordinates are projected once for concurrent cold tiles

* Mon Dec 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.21-5.fmi
- Contour grid data in its native grid by default; "native_grid" layer setting and precontour.native_grid restore interpolation
- Precontouring: usage statistics, contouring heavily used fields as data arrives, forced layers, disk store, see docs/precontouring.md
- Requests use precontoured contours clipped to their bounding box
- Requires gis 26.12.21-4, querydata 26.12.21-3, grid engine 26.12.21-1, grid-content and grid-files 26.12.21

* Mon Dec 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.21-4.fmi
- Geographic lengths and areas of the product JSON accept units: "5000m", "5km", "0.01deg"; "2km2", "5000m2", "0.001deg2". A plain number keeps its old meaning. Covers Map mindistance, minarea, amalgamation_length, amalgamation_area and amalgamation_mainland_area, OSM feature set minarea and mindistance, Projection resolution, layer maxdistance, minresolution and maxresolution, Sampling resolution, minresolution and maxresolution, Heatmap resolution and radius, circle radius, WKT resolution and isoband and isoline minarea ("10px2" sets areaunit px^2). The amalgamation limits with a unit no longer depend on the coordinate system of the map data. Requires smartmet-library-gis >= 26.12.21-4 and smartmet-engine-gis >= 26.12.21-2 (ABI change)
* Mon Dec 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.21-3.fmi
- Answer with 503 Service Unavailable instead of 400 Bad Request when a database or another service the request depends on is unavailable, with a generic message instead of the connection error

* Mon Dec 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.21-2.fmi
- Register the GDAL drivers through Fmi::gdalRegisterAll(): concurrent GDALAllRegister() calls from parallel engine and plugin threads corrupted the heap
- The plugin tests register the GDAL drivers before the engines initialize, as smartmetd does

* Mon Dec 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.21-1.fmi
- Limit settings which the query string can set and which multiply the memory or the work of a request: positions margins to 1000 pixels, label padding_length to 100, label and press number format precision to 20, interval_start and interval_end to 31 days, the heatmap stamp to 1000 times the resolution, and stream max_length, line_length and trace_length_max to 10000
- Requires smartmet-engine-querydata >= 26.12.21-3 (sampling at most 50 million cells) and smartmet-library-gis >= 26.12.21-2 (amalgamation at most 10 million vertices)

* Fri Dec 18 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.18-1.fmi
- GetCapabilities gives the EPSG:4326 and EPSG:4258 bounding boxes of the layers latitude first as WMS 1.3.0 and GetMap do, not longitude first
- WMS 1.3.0 GetMap, GetFeatureInfo and GetCapabilities give the boxes of systems which EPSG defines northing first, such as EPSG:3035, EPSG:3047 and EPSG:2393, northing first as the standard requires, not easting first
- The WMTS TopLeftCorner and the OGC API Tiles pointOfOrigin of tile matrix sets are in the axis order of their CRS, for example latitude first in EPSG:4326 and northing first in EPSG:3035
- Fixed the OGC API Tiles tile matrix sets to give pointOfOrigin as an array and the CRS as crs as Tile Matrix Set 2.0 requires, not as a GeoJSON point and supportedCRS
- Requires contour engine 26.12.18, which draws the grid cell cut by the edges of a world map of global data at both edges of the map
- Fixed the tile matrix sets of WMTS and OGC API Tiles derived for EPSG codes without a standard set to cover the whole area of use: the tiles at the top level were sized by the width of the area only, which left for example the southernmost 51 km of EPSG:3047 without tiles. Requires gis 26.12.17-1 for the bounds of the areas of use
- Fixed the metadata of grid layers whose producer is an alias of the grid engine, such as pal: GetCapabilities listed them with an empty bounding box and without time dimensions, and the times and reference times requested for them were not validated. The producers of the alias are now searched in order for the parameter as in GetMap
- Fixed maps which reach beyond the antimeridian, such as the Pacific view (longitudes 0...360) in WebMercator, to draw the shapes of map, PostGIS and OSM layers and to apply the inside and outside masks of isoband, isoline and symbol layers around the globe like the data: they were placed at longitudes -180...180 only, which left for example Alaska and the eastern tip of Russia out of the Pacific view. The intersections with global data are turned around the globe like the isobands they limit
- Fixed grid layers to leave out the cells folded over their neighbours as contouring does, for example next to the antipode of the center of EPSG:3035, and to free the clipped grid after drawing it
- Animation effects of raster and satellite layers honour their "enabled" setting, which was ignored: an effect with "enabled": false is not applied. Effects are enabled by default as before, and an unknown effect is an error instead of doing nothing
- The tile matrix set of EPSG:4326 no longer claims to be WorldCRS84Quad in OGC API Tiles nor to have the well-known scale set urn:ogc:def:wkss:OGC:1.0:CRS84 in WMTS and OGC API Tiles: WorldCRS84Quad is in CRS84 whose axes are longitude first, and the scale set does not exist. The tiles are unchanged. The tilesets of OGC API Tiles link to the definitions of their tile matrix sets as the standard requires
- Fixed the origintime of grid data in /dali products, data tiles and GeoTIFFs to be validated as in GetMap: an origintime the producer does not have drew the map of another model run. The request now fails as it does for querydata

* Thu Dec 17 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.17-1.fmi
- Fixed the bounding boxes of the layers in projected coordinate systems, which were spanned by two corners of the area only: for example the box in EPSG:3067 did not reach the easternmost part of Finland, and the boxes in polar systems such as EPSG:3413 were not boxes at all
- Fixed the bounding box of grid data layers to be counted from the edges of the grid and the pole in it instead of the corners only (requires grid-files 26.12.17)
- Fixed the bounding boxes of querydata layers in the Pacific view (longitudes 0...360), which were counted for the eastern hemisphere only
- Fixed ETags and image cache keys to cover the features of circle layers, the pattern of frame layers, the text attributes of ice map filters and the animation settings of layers
- Fixed the ETag and image cache key of weather objects layers to change when their data changes, and to cover the css_class, css_file and max_lines settings
- Requires contour engine 26.12.17, which fixes the maps of polar coordinate systems such as EPSG:3413 and the maps of global data which reach beyond the antimeridian

* Sat Dec 12 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.12-2.fmi
- Fixed cache keys of fractional painter settings (opacities, value limits, stream speeds) which were truncated to integers
- Fixed stream and rain rasters of non-animated products
- Validate precision, data opacity and projection bounding box settings
- Fixed TopoJSON quantization of negative coordinates

* Sat Dec 12 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.12-1.fmi
- Rebuilt against grid-files 26.12.12 (ABI change)

* Fri Dec 11 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.11-1.fmi
- Stream and rain painters use vectors instead of variable length arrays sized by line_length
- Removed redundant destructor declarations

* Thu Dec 10 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.10-1.fmi
- Do not cache products lacking grid data because a data server request failed (missing grid files): no image cache insert, no ETag, Cache-Control: no-cache
- Observation layers (heatmaps, symbols, wind roses, METAR plots) are no longer cached under a fixed hash while late data may still arrive: the hash follows the latest data update time or flash generation, or the layer is not cached. New settings observation_data_latency_seconds and observation_expiration_seconds

* Wed Dec 9 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.9-2.fmi
- Layer margins are limited to 1000 pixels
- Tag layers accept only the element names listed in the new optional setting allowed_tags, by default the graphical SVG elements
- Style sheet names must end with .css, and inline styles must not contain markup
- Uncacheable products are no longer stored in the image cache
- Limited the size of the resource path cache

* Wed Dec 9 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.9-1.fmi
- Improved limits for creating animations

* Tue Dec 8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.8-3.fmi
- The WMTS GetCapabilities document and the OGC API - Tiles /collections and /styles listings accept the NAMESPACE parameter of WMS GetCapabilities (a layer name, a namespace or a /regex/), so that clients can refresh the capabilities of only the layers they show
- Filtered capabilities listings expire when the listed layers are expected to change, and observation layers expire at their next time step

* Tue Dec 8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.8-2.fmi
- Bezier fitted SVG path coordinates are formatted with fmt instead of std::to_string and snprintf: faster, and independent of the global locale

* Tue Dec 8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.8-1.fmi
- The time dimension of an observation layer ends at the last time step before the wall clock time, not at the current minute. The default time is now always a time of the layer, and the GetCapabilities response changes once per time step instead of every minute

* Mon Dec 7 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.7-3.fmi
- Fixed the JSON GetCapabilities response: Capability is now inside WMS_Capabilities and the layers inside Capability, as in the XML response
- The JSON GetCapabilities response lists the sublayers of a layout=recursive (or other non-flat) layer hierarchy, it used to list only the top layers
- Fixed a JSON GetCapabilities failure when a layer of a layer hierarchy has an elevation dimension: the elevation dimension of a flat layer list is now a list too, like in a hierarchy
- Fixed the JSON and XML GetCapabilities templates for settings not used by FMI: resy was written as resx, MaxScaleDenominator had the minimum value, the master layer abstract had no Abstract element, and the JSON Attribution, Identifier and StyleSheetURL were not valid JSON

* Mon Dec 7 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.7-2.fmi
- Fixed the RHEL8 build: pango_context_set_round_glyph_positions requires pango 1.44, language tag conversions of icu::Locale require ICU 63, and std::from_chars for double requires GCC 11
- Fixed the test dependencies on RHEL8 and RHEL9, where the Noto Sans CJK fonts are in google-noto-sans-cjk-ttc-fonts
- Removed the redundant unversioned Provides of the package name: it matched the versioned Conflicts of smartmet-engine-osm, which could then not be installed with any version of the plugin

* Mon Dec 7 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.7-1.fmi
- The shared directory /usr/share/smartmet/config-schema is always packaged with mode 0755: the packages disagreed on the mode and could not be installed together

* Sun Dec 6 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.6-1.fmi
- New osm layer setting sources gives the datasets of the style sources, for example
  {"nls": "nls@20261106"} to pin a version of the NLS tiles
- The data timestamp of an osm layer covers all datasets of its style
- Tests for the meteo-light-nls style (Protomaps + NLS tiles of fmidev/fmi-nls-tiles,
  test data nls-20261106 CC BY 4.0), a pinned version and disputed borders
- Rebuilt for the OSM engine MapOptions ABI change

* Fri Dec 04 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.4-5.fmi
- Added a schema of the configuration settings, installed as /usr/share/smartmet/config-schema/plugins.wms.json

* Fri Dec 04 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.4-4.fmi
- Press products for print (Dali, enabled by press.enabled): CMYK PDF output, page size, bleed and crop marks
- Press layers table, timetext, textblock, image, pointgrid, extreme, centres, chart, repeat and group,
  the blocks weathermap and superblock, area presets and symbol-set mappings
- qdpress-compatible aggregation, number and time formatting, conditions, switches and dayshift
- Languages through ICU and Unicode text layout for all scripts, with qdpress hyphenation
- Press customer files fall back to the shared resources
- Map "coverage": a region's polygons are simplified together (needs smartmet-engine-gis 26.12.4)
- Opt-in data-qid attributes (qidattributes=1) for editor previews, also on WMS GetMap
- isoband time_aggregate sum over interval_start; the tag layer accepts an array of tags
- Fictional press showcase test products, documented in docs/press-layers.md section 18

* Fri Dec 04 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.4-3.fmi
- Color maps are parsed without a line buffer of fixed size

* Fri Dec 4 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.4-2.fmi
- Rebuilt for the grid-content and grid engine ABI changes

* Fri Dec 4 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.4-1.fmi
- Repackaged due to grid-files and grid-content ABI changes

* Thu Dec 3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.3-6.fmi
- Rebuilt for the land-sea mask fix of grid-files 26.12.3-2

* Thu Dec 3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.3-5.fmi
- Weather objects layer fixes for the new dynlib
- TopoJSON and MVT encoding fixes
- Capabilities fixes: origintime sublayers, hidden layers, named containers, dimensions of groups, OpenAPI producer parameter
- GetFeatureInfo errors and missing values, satellite layers, legends, heatmaps, antimeridian, GeoTIFF geotransforms, product time zones
- Handle the 64-bit integer alternative of Fmi::Attribute

* Thu Dec 3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.3-4.fmi
- Product and layer hashes include the fronts and their styles, inline style sheets, translations, the lines setting of circle and PostGIS layers and the latest observation update time
- Rebuilt for the engine-querydata API change

* Thu Dec 3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.3-3.fmi
- Limit the number of positions of a Hovmoeller diagram, the front glyph spacing and the simulated annealing iterations of a location layer

* Thu Dec 3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.3-2.fmi
- Reject an unknown time zone name in tz=
- Repackaged due to the ABI change of the date library in macgyver

* Thu Dec 3 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.3-1.fmi
- Fixed the cache key of location layer label classes to distinguish a lower limit from an equal upper limit
- Isobands and conditional point value priorities hash a missing limit as -inf or +inf

* Wed Dec 2 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.12.2-1.fmi
- Fixed a style sheet cache shared between customers using CSS files with the same name
- Declared the producer query parameter of tile requests in the OpenAPI definitions
- WMS GetCapabilities accepts FORMAT=text/xml, GetFeatureInfo of OGC API tiles and WMTS accepts
  TIME, observation symbol layers report the station coordinates in GetFeatureInfo
- Refuse invalid settings instead of crashing or looping: zero or negative wind rose sectors,
  line lengths, tic steps and border steps, tile sizes beyond 32 bits, grid layers without
  gridded data, arrow layers without direction or U and V
- Fixed isoband labels and legends: string labels, the missing value isoband, fallback language
  labels and numeric label widths
- Fixed the circle radius label positions, extrema priority sorting, the last row and column
  of the grid layer, small grid rasters drawn upside down and styles applied after a layer
  without a type
- Fixed PostGIS filters reusing the previous where clause and comparing truncated times
- Fixed rounding to a negative zero, the last line of colour maps without a newline, escaping
  of front style classes, the GeoTIFF CRS of PROJ strings, observation stations given only by
  coordinates, pole locations in the pan-invariant prefilter and the SVG size of projections
  with only xsize or ysize
- Copy the querydata producer configuration in Dali capabilities

* Mon Nov 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.30-4.fmi
- GetLegendGraphic, WMTS GetTile and the OGC Tiles tile route now take the default and current
  time from the layer after query string substitutions such as producer=..., invalid layer
  settings are reported as InvalidParameterValue
- Fixed the OGC Tiles route to replace a client TIME parameter instead of adding a duplicate
- Fixed the geographic bounding box of global grids stored as 0...360 (e.g. west 0, east -0.1)
  and of layers whose east edge was wrapped from 180 to -180, both now report -180...180

* Mon Nov 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.30-3.fmi
- Location label placement with simulated annealing is 2-5 times faster, the placements do not
  change
- GDAL error messages are now included in the exceptions thrown when a GDAL call fails

* Mon Nov 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.30-2.fmi
- Isolabel selection is 7-40 times faster for large numbers of candidates
- Isolabels are placed also next to already accepted labels and on isolated candidates such as
  the only isoline of a map, the labels are now as dense as the min_distance settings allow

* Mon Nov 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.30-1.fmi
- Validate the WMS time, reference time and elevation after query string substitutions,
  for example a producer given in the URL is now validated using its own times
- Querydata layers accept producer aliases
- WMS exceptions keep the requested exception format and image size after request parsing

* Fri Nov 27 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.11.27-1.fmi
- Add cancelation check in possibly long operations

* Sat Nov 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.21-1.fmi
- Layer settings behave the same for querydata and grid engine data in many more cases,
  see docs/grid-support.md for the differences that remain. With grid engine data:
  an isoband or intersect without limits is the area of missing values; intersect works
  on isoline and isolabel layers and in positions, with its own producer; U/V arrows are
  not drawn outside the data; an arrow layer without speed uses speed 0; points outside
  the image and its margins are skipped; a .raw parameter is read from the producers of
  the layer; a symbol layer without a parameter draws its symbols; a time layer works
  alone; a grid engine layer need not be the first layer of a view
- With querydata: streamlines ignore interval_start; isolabels with a unit conversion are
  oriented correctly; the level of an intersect is used. Isobands and isolines with both
  a multiplier and an offset are fixed in the contour engine 26.11.21
- Added settings missing from the ETag: isoline areaunit, intersect smoother and producer,
  stream u/v, raster direction/speed, border and rain painter steps, symbol minvalues,
  label locale, and all settings of the Hovmoeller layer
- An unknown areaunit of an isoline layer is now an error

* Fri Nov 20 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.20-3.fmi
- Gridded producers can be defined in JSON files of a directory (gridding.directory), read
  again when they change, with named variants selected as producer@variant, areas defined in
  the configuration (gridding.areas), and limits gridding.max_parameters and allowed_sources

* Fri Nov 20 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.20-2.fmi
- Fixed smoother method savitzky-golay never smoothing: the degree was not passed to the smoother
- Fixed intersect unit_conversion, multiplier and offset being ignored with grid engine data
- Fixed raster multiplier, offset and unit_conversion being ignored with querydata
- closed_range, strict, validate and desliver are sent to the grid engine (requires grid-files
  and grid-content 26.11.20); values at the upper limit of the last isoband are now drawn
- The TFP metaparameter fails clearly with grid engine data instead of drawing an empty map
- A grid parameter without a producer mapping with a unit conversion, multiplier or offset is
  searched in the layer's producers only, not in all producers
- Multipliers and offsets are sent to the grid engine with full precision: a small multiplier
  such as 1e-7 was rounded to 0
- Documented the settings that grid engine data does not use (docs/grid-support.md)

* Fri Nov 20 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.20-1.fmi
- The AVI engine is now optional: if it is not loaded (e.g. disabled in smartmet.conf) the plugin starts normally and only METAR layers report that the AVI engine is not available
- Layers using observations (cloud ceiling, observation isobands, flashes, stations) no longer crash the server when the Observation engine is disabled with observation_disabled; they report that the engine is not available

* Wed Nov 18 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.18-1.fmi
- Fixed the default elevation in GetCapabilities to use the level set in the layers or views of the product, not only in the product itself
- WMS GetCapabilities and WMTS GetCapabilities now always list the default elevation
- Fixed a crash in GeoTIFF output of querydata when the requested time is not available

* Sun Nov 15 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.15-1.fmi
- Fixed icemap GeoJSON output to name the geometry type from the clipped geometry: features were labeled MultiPolygon while the coordinates were those of a Polygon

* Fri Nov 13 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.13-1.fmi
- Include cleanup: files include what they use, unnecessary includes removed. No functional changes

* Wed Nov 11 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.11-1.fmi
- Fixed typos in messages and comments

* Tue Nov 10 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.10-1.fmi
- Use protobuf 3.21 on RHEL 8, the same runtime OpenTelemetry in spine uses, since two protobuf runtimes in one process abort smartmetd at startup

* Mon Nov 9 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.9-1.fmi
- Dali GetCapabilities lists all times of multifile producers such as radar, not just the latest file
- Dali GetCapabilities uses the header-only catalogue for lazy radar producers
- Missing times split time dimensions into several intervals instead of listing all times

* Sat Nov 7 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.7-2.fmi
- Limit the number of steps in a TIME interval
- Apply max_image_size to all image sizes including WMTS, tiles, legends and crs=data
- Limit the size of error images

* Sat Nov 7 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.7-1.fmi
- Initialize member variables that some constructors left uninitialized

* Fri Nov 6 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.6-2.fmi
- Fixed GetCapabilities cache to replace stale entries (insert kept them, rendering every request)

* Fri Nov 6 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.6-1.fmi
- Include the headers used directly instead of relying on transitive includes

* Thu Nov 5 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.5-4.fmi
- Reject query-string overrides whose JSON value carries database-selection keys
- Decode quoted json: include values before the path check
- Bound isoline range iterations, format pattern width and precision, and the smoother radius and passes

* Thu Nov  5 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.5-3.fmi
- Capabilities type responses (WMS and WMTS GetCapabilities, OGC API Tiles collection and style metadata) expire when the next data is expected, i.e. newest data + update_interval of the querydata producers they list, ignoring minimum_expires. Overdue producers and non-querydata layers use wms.get_capabilities.expiration_time. Tiles and WMTS metadata used to expire after the default one hour
- Tiles and WMTS GetTile requests with dimension parameters (datetime etc) no longer lose the expiration and modification times estimated from the data

* Thu Nov  5 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.11.5-1.fmi
- Memory use optimization (avoid unnecessarily copying TimeSeries objects)

* Sun Nov  1 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.11.1-1.fmi
- Gridded observations: optional sea_fraction raster per producer, averaged onto the grid and smoothed with sea_sigma (10 km), used as an additional trend predictor by the terrain method (gis 26.11.1); use_sea_fraction disables it per parameter. Reduces the cross-validation RMSE by 1.3-3.1 % overall and 5-9 % on the coast

* Fri Oct 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.30-1.fmi
- Gridded observations: the terrain method interpolates the residuals with optimal interpolation (gis 26.10.30), slightly more accurate than the Barnes passes at about the same cost; new parameter settings residuals ("oi" or "barnes"), oi_scales, oi_sigma_h and oi_error_ratio. The barnes method keeps the Barnes passes
- Gridding settings residual_sigmas and oi_scales must be positive

* Tue Oct 27 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.27-1.fmi
- Ensemble member dimension: grid layers of perturbed members (forecastType 3) without a fixed forecastNumber list their members as the WMS dimension "member", selected with DIM_MEMBER, the WMTS Member path segment or the member parameter of WMTS and OGC API Tiles
- JSON GetCapabilities lists all dimensions in a single Dimension array, the time dimension was lost behind a duplicate key and the elevation dimension was missing
- Grid layer forecastType, forecastNumber and levelId settings are found in any layer of the product, not only the first one
- Member dimension tests on the pal_ensemble producer of the grid test fixture

* Mon Oct 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.26-2.fmi
- OSM layer: no captured structured bindings, which are a C++20 extension
- OSM layer and the OSM collection styles of OGC API Tiles split into smaller functions
- Location layer: features setting limits the geonames feature codes, and the countries setting now takes effect
- Label placement: marker_eviction setting of the greedy algorithm lets a label displace the markers of lower priority locations

* Mon Oct 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.26-1.fmi
- Gridded observations: lolimit and hilimit settings limit the values of a parameter to its physical range, for example 0...100 for relative humidity or 0 upwards for wind speed
- Gridded observations: prior_lapse_rate setting of the terrain method, whose default -6.5 K/km is meant for temperatures
- Gridded observations: decimal settings such as qc_threshold may also be written as integers; integers used to be silently ignored

* Sun Oct 25 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.25-2.fmi
- Layer and sampling minresolution/maxresolution now work as documented: the layer is used only if minresolution <= resolution < maxresolution (km/pixel). The comparisons were inverted, configurations using them must swap the two settings
- Layer minresolution/maxresolution work with a rectangular bounding box such as in WMS GetMap requests; previously only a projection given with cx, cy and resolution worked, others failed with an error

* Sun Oct 25 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.25-1.fmi
- The quiet=1 option silences the error log of all failed requests, and WMS errors are logged once instead of twice
- The MapLibre style documents of OGC API - Styles (/tiles/collections/{id}/styles/{styleId}?f=mapbox) give the tile URL as {z}/{y}/{x}: the style specification does not know the OGC {tileMatrix}/{tileRow}/{tileCol} placeholders, so MapLibre clients could not use the vector source

* Sat Oct 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.24-5.fmi
- Gridded observations: a recent observation read is shared by requests for the same time (gridding.observation_cache_seconds, default 10)
- Coastline test products draw a white background

* Sat Oct 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.24-4.fmi
- New osm layer setting override replaces the stroke and fill attributes of the rendered lines and polygons, for example the colour and width of the coastline-* styles of the OSM engine

* Sat Oct 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.24-3.fmi
- Escape the font family of the OSM layer attribution and the colour of the METAR layer in SVG output
- Database selection settings of the products (where, pgname, schema, table, time_column, fieldnames, geometry_column) can no longer be changed with query string parameters
- New setting max_animation_frames (default 400) limits the frames of animations
- New setting gridding.max_concurrent (default 10) limits the number of observation griddings running at the same time

* Sat Oct 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.24-2.fmi
- GetLegendGraphic uses the defs.styles of the legend templates too, only their defs.layers were used
- Image tests are decided by smartimagediff, which tolerates displacements of 1-2 pixels; the legend tests use Roboto

* Sat Oct 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.24-1.fmi
- A missing value no longer matches a value range of symbol, number and other attribute selections: 32700 fell into the open top class, f.ex. stations without a temperature were drawn as >= 38 C
- Gridded observation tests draw the observations as small circles coloured like the isobands, at 1024 pixels
- Gridded observations can correct a background such as the latest forecast (gridding parameter setting 'background')

* Fri Oct 23 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.23-3.fmi
- Removed the GTiff creation option WRITE_DATETIME_METADATA which GDAL does not know and warned about on every GeoTIFF request
- Test for gridded pressure with the plain Barnes method
- OSM layer text halos are drawn as separate elements, older librsvg (RHEL8) ignored paint-order and drew the halo over the text
- OSM tests use a small OpenStreetMap extract (Helsinki and the world) instead of fictional data
- GetFeatureInfo JSON quotes the string features (StationName, URL), the station of wind arrows is looked up by fmisid

* Fri Oct 23 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.23-2.fmi
- GeoTIFF output (OGC Tiles f=tiff) works for querydata layers too, not only for the grid engine
- Gridded observations: producers of the new gridding settings grid point observations (observation engine or point querydata) with the terrain, and the isoline, isoband and isolabel layers draw them like querydata in WMS, WMTS and OGC Tiles
- OSM layer: render vector tile datasets of the OSM engine with MapLibre styles
  ("dataset", "style", "labels", "icons", "include", "exclude", "zoom",
  "zoom_offset", "font_family", "attribution"); OSM support is no longer
  compiled out, and the OSM engine stays optional at runtime
- OGC API Tiles and WMTS return the vector tiles of OSM datasets directly only
  for the WebMercatorQuad tiling, tiles beyond the available zoom levels are cut
  from their ancestors
- OSM layers are non-temporal WMS layers
- OGC API Styles returns the MapLibre style of OSM dataset collections with the
  vector source pointing at the collection's tiles
- Tests with a synthetic OSM dataset, and with real OpenStreetMap data when
  it is installed (OSM_DATA_DIR, default /smartmet/data/osm)

* Fri Oct 23 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.23-1.fmi
- GetCapabilities with layout=recursive no longer declares interval_start/interval_end
  on a group node unless all its members share them, layers without intervals
  inherited them and clients got InvalidDimensionValue from GetMap

* Tue Oct 20 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.10.20-1.fmi
- Use UNIX socket with Valkey/Redis db for tests

* Sat Oct 17 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.17-1.fmi
- GraticuleLayer: list the accepted label layouts in the error message
- HovmoellerLayer: remove the unused time_ascending and level_ascending settings from the class
- CloudCeilingLayer: the parameter setting is no longer required
- WeatherFrontsLayer: "side": "right" draws the glyphs on the right side of the front by reversing the path
- Grid isoband and isoline layers: forward the Trax smoother method to the grid engine like Intersection does
- FrameLayer: no labels without label_step, label_position defaults to outside, labels also at negative coordinates
- Tiles and WMTS: list the APIs in the API catalog with the kinds tiles and wmts
- OGC API - Tiles and WMTS are listed in the API catalog of the server (/api)
- ColorPainter_stream::initStream: assign line_color_land to the land color
- add_contour_value_attributes: do not dereference an unset multiplier
- Grid layers: use GridQueryTools helpers for the repeated grid query blocks
- OGC get_styles: construct the default style title before initializing it
- NonTemporalLayer: default geographic bounding box starts at longitude -180, not -90
- Positions: add the north pole when it can be projected
- Graticule edge_center labels: consider the first label position too
- ColorPainter_shadow: a shadow without an offset no longer stops painting the remaining shadows
- RasterLayer: paint the sea shading also below the data
- MetarLayer: skip the wind direction variability group after the wind group
- FrameLayer: intermediate and small tics without long tics, and at negative coordinates
- WMS animation: one frame delay per frame, fail on frames that cannot be rendered, unique temporary
  file
- Debug: fix the EXCEPTIONS label
- Tests: expected outputs for the global default bounding box and the METAR variable wind fix
- Split functions with a cognitive complexity above 25 into smaller helpers, no functional changes

* Fri Oct 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.16-1.fmi
- Fixed compiler warnings and clang-tidy findings (unused code, unreachable code, empty statements, member initialization, parameter passing, noexcept), no functional changes

* Thu Oct 15 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.15-1.fmi
- Declare member functions and parameters const where nothing is modified (const correctness), no functional changes
- Requires 26.10.15 versions of newbase, spine, grid-files, grid-content, engine-observation, engine-grid due to their ABI changes
- Fixed mechanical clang-tidy findings (internal linkage, unused parameters, initialization, redundant code), no functional changes
- Fixed clang-tidy style findings (loops, nested conditionals, dead code)
- Fixed clang-tidy correctness findings (member initialization, rule of five, printf formats, dead stores)

* Sun Oct 11 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.11-1.fmi
- Generated OpenAPI 3.1 definitions of OGC API - Tiles (/tiles/api) and the WMTS RESTful
  interface (/wmts/api), with Swagger UI documentation pages at .../api/docs served from
  smartmet-swagger-ui. Like the capabilities, the definitions list the layers, styles,
  levels and dimensions the apikey of the client has access to, and follow capability
  changes. Definitions with an apikey are sent with Cache-Control: private
- The Tiles landing page links the definition and the documentation, /tiles/conformance
  declares the mvt and geotiff tile formats instead of the unsupported jpeg
- WMS, WMTS and Tiles requests are routed by the configured wms.url, wmts.url and
  tiles.url instead of hard-coded prefixes
- Requires smartmet-library-spine >= 26.10.11 for Spine::OpenAPI
- Symbol and number layers accept a list of observation parameters with optional producer, keyword, multiplier and offset for each (BRAINSTORM-2722)
- Symbol and number layer priorities may depend on the value of another observation parameter, for example temperature (BRAINSTORM-2786)
- Validate the Host header (hostname[:port]), X-Forwarded-Proto (http/https) and the apikey
  (URL-safe characters) before writing them into the self-referential URLs of WMS and WMTS
  GetCapabilities and OGC API Tiles responses; invalid values fall back to the defaults
- Use auto and return {} where clang-tidy suggests it, no functional changes
- Mark overriding methods override and use nullptr, no functional changes
- Use = default and using declarations where clang-tidy suggests it, no functional changes
- Use emplace and C++ standard library headers where clang-tidy suggests it, no functional changes
- Use raw string literals and std::make_shared where clang-tidy suggests it, no functional changes
- Use range-based for loops where clang-tidy suggests it, no functional changes

* Fri Oct 09 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.9-3.fmi
- Icemap layers report missing PostGIS columns and settings by name instead of map::at (BRAINSTORM-3371)

* Fri Oct 09 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.9-1.fmi
- Flash symbol layers get their ETag from the flash memory cache fingerprint instead of being uncacheable for 5 minutes (BRAINSTORM-3501)
- A flash layer without strokes in its time window and area does not affect the ETag, so the product shares cached images with the same product without the flash layer (BRAINSTORM-3501)
- New settings flash_expiration_seconds and flash_data_latency_seconds
- Requires smartmet-engine-observation >= 26.10.9-2 for Engine::getFlashGeneration

* Thu Oct 08 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.8-1.fmi
- New setting wms.report_metadata_updates to disable the layer metadata update reports (BRAINSTORM-3511)

* Wed Oct 07 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.7-2.fmi
- Round OGC API Tiles collection extents outwards to 0.00001 degrees so that they do not depend on the GDAL/PROJ version

* Wed Oct 07 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.7-1.fmi
- Embed raster and satellite images with xlink:href, librsvg on RHEL8 ignores plain href
- Fixed invalid self-closing rect and path tags in metar layer SVG output

* Sun Oct 04 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.4-1.fmi
- Raster layers now support querydata sources: RasterLayer::generate_qEngine samples the querydata onto the output projection grid and paints it through the same pipeline as the grid path, so radar served by the querydata engine (GeoTIFF/ODIM) can drive raster layers. Supports a single "parameter" or a "direction"+"speed" pair.

* Sat Oct 03 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.3-1.fmi
- Do not prune the engine's shared valid time list when applying layer timesteps
- Move WMTS capabilities, exception, WebP and style bodies into responses
- Parse grid parameter strings without fixed size buffers
- Fix OGC timestep filtering for steps longer than an hour

* Fri Oct 02 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.2-2.fmi
- Fixed GetMap BBOX axis order for CRS:84, CRS:83 and CRS:27, which use longitude,latitude order
  even when configured as EPSG:4326

* Fri Oct 02 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.2-1.fmi
- Rebuilt against macgyver 26.10.2 where Fmi::Cache::Cache uses CLOCK eviction instead of LRU.
  CLOCK is faster than LRU since a cache hit only takes a shared lock (ABI change)

* Thu Oct  1 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.10.1-1.fmi
- Layer "timestep" settings no longer prune the querydata engine's shared valid time list: a 15-minute layer could make every other layer of the same producer advertise 15-minute steps in GetCapabilities

* Wed Sep 30 2026 Petteri Hintsanen <petteri.hintsanen@fmi.fi> - 26.9.30-1.fmi
- Security: Optionally hide fmi-apikey from responses.

* Mon Sep 28 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.28-1.fmi
- GetCapabilities NAMESPACE=/regex/ values are no longer limited to 100 characters: by default the regex may be long enough to list every available layer, and the new setting wms.get_capabilities.max_namespace_length sets a fixed limit

* Sat Sep 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.26-3.fmi
- Datatile PNGs are encoded with Giza::topng_argb (libdeflate) instead of libpng: a 1024x1024 wind tile 192 ms -> 39 ms and 10% smaller; pixel values are unchanged

* Sat Sep 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.26-2.fmi
- WMTS and OGC API Tiles now accept the datatile format; it was handled but missing from the format whitelists
- WMTS capabilities publish a .datatile ResourceURL
- Dual-band datatiles carry datatile:components (uv or dirspeed) so clients can tell direction+speed from U+V
- Single-band datatiles carry datatile:parameter, the queried parameter name

* Sat Sep 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.26-1.fmi
- Repackaged due to grid-files ABI changes
- Require the 26.9.26 releases of the SmartMet dependencies

* Thu Sep 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.24-2.fmi
- Security: reject qid/id values containing XML markup characters; a query string lN.qid override was emitted unescaped into SVG id attributes (reflected XSS)
- Security: namespace=/regex/ in GetCapabilities is limited to 100 characters and compiled once per request instead of once per layer
- Security: customer names containing '..' are rejected (Dali and WMS), INIMAGE exception text is JSON quoted

* Thu Sep 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.24-1.fmi
- Security: escape the WMS XML exception template (reflected XSS), escape product
  title/attribute/cdata SVG sinks (SVG injection), run customer/product through
  check_attack and forbid ".." in json:/ref: includes (path traversal / LFI),
  cap projection.xsize/ysize (image-size DoS), reject heatmap resolution<=0 and
  compute the heatmap point count overflow-safely (DoS), and redact the apikey
  from the debug=1 error content.
* Wed Sep 23 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.9.23-1.fmi
- Repackaged due to base library ABI changes
* Tue Sep 22 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.22-1.fmi
- Fixed RHEL8 (Boost 1.69) build: boost::algorithm::split cannot take a temporary string
* Mon Sep 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.21-7.fmi
o- WMTS dimensions list one Value element per value instead of a WMS-style comma list; ISO 8601 start/end/period ranges stay one value
- WMTS Time dimensions advertise Current, and GetTile/GetFeatureInfo resolve TIME=current (KVP or path) to the layer's default time instead of passing the keyword to the renderer
* Mon Sep 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.21-6.fmi
- Added make update-schemas to refresh the vendored OGC schemas (JSON schemas pinned to a commit) and make check-schemas, run by the test targets, which warns when upstream schemas have changed
* Mon Sep 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.21-5.fmi
- WMTS GetCapabilities now validates against the WMTS 1.0 schema: WGS84BoundingBox before Identifier, Style Title before Identifier, Dimension before TileMatrixSetLink
- WMTS Time dimensions carry a Default: the latest time for observations (observation, satellite and PostGIS layers, querydata producers with forecast = false), the time nearest the wall clock for forecasts, and the first time for a forecast entirely in the past; WMS GetMap, WMTS and OGC Tiles use the same rule when a request names no time
- Surface-level layers no longer advertise a single-level elevation dimension in WMS, WMTS or OGC Tiles, nor an {Elevation} segment in WMTS ResourceURL templates
- Fixed IntervalTimeDimension::mostCurrentTime, which never found the interval containing the wall clock
- The test suite validates WMS and WMTS GetCapabilities offline against vendored OGC XML schemas (test/schemas/xsd) and fails on violations
* Mon Sep 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.21-4.fmi
- The OGC API Tiles collection tests validate against the OGC API Common Part 2 (OGC 20-024) draft schemas from the OGC GitHub repository instead of the copies shipped with OGC API Tiles 1.0; the local patch to extent-uad.yaml is no longer needed
* Mon Sep 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.21-3.fmi
- OGC API Tiles collection responses are validated against the OGC API Common Part 2 schemas in the test suite (test/schemas/ogcapi, ValidateJsonSchema.py; needs python3-jsonschema and python3-pyyaml)
- The spatial extent bbox of OGC API Tiles collections is now numeric as the schema requires, not strings
- A vertical extent whose levels have no unit symbol (e.g. hybrid level indices) names the level type as vrs, which the schema requires
* Mon Sep 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.21-2.fmi
- OGC API Tiles collections no longer report a vertical extent for surface-level data (a single level 0), nor an empty vrs
* Mon Sep 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.21-1.fmi
- OGC API Tiles /collections now lists the spatial, temporal and vertical extent of each collection, identical to /collections/{id}, as OGC API Common Part 2 requires
* Wed Sep 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.16-4.fmi
- GetCapabilities metadata of lazy radar producers (querydata engine lazy = true) is built from the engine's header-only catalogue (getRadarLayerMetaData) instead of Engine::get(), which decoded the servable window of every radar producer into the scratch cache at plugin init and on every metadata pass

* Wed Sep 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.16-3.fmi
- WMS layer variants are applied in two phases like query string options: json:/ref: valued variant settings are substituted before include expansion, so a variant can select e.g. a different isobands file (l1.isobands), the rest after it. Applies to WMS, WMTS, OGC API Tiles and GetCapabilities. Requires spine >= 26.9.16-2

* Wed Sep 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.16-2.fmi
- Repackaged due to QEngine ABI changes (smartmet-engine-querydata >= 26.9.16)

* Wed Sep 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.16-1.fmi
- Repackaged due to Fmi::Cache::Cache locking changes

* Tue Sep 15 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.15-3.fmi
- Satellite responses expire after 24 hours, or when the next image is due if the newest image was served, instead of the default hour

* Tue Sep 15 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.15-2.fmi
- Products with a satellite layer are true colour by default, png.truecolor = false enables the colour reduction
- Satellite and raster layers embed their PNG through Giza::topng_argb (libdeflate) and a table based base64 encoder instead of libpng and Boost archive iterators

* Tue Sep 15 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.9.15-1.fmi
- WMTS and OGC API Tiles apply the product variants like WMS GetMap does, so a variant layer no longer renders with the defaults of its file
- The capabilities update reports its duration and, when slow, the ten slowest product files
- Satellite layers are recreated only when the engine has a newer image or a different number of them
- The WGS84 reference of the projected bounding boxes is built once per layer, not once per CRS

* Tue Sep  1 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.9.1-1.fmi
- Repackage due to smartmet-engine-satellite ABI changes

* Thu Aug 27 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.27-1.fmi
- Added a satellite layer for serving precoloured satellite imagery via the new satellite engine
- Satellite layers can colour products which hold values instead of colours
- Satellite layers now select the image with a producer and a parameter
- Satellite layer ETags now follow the contents of the colormap
* Wed Aug 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.26-4.fmi
- Added FeatureInfo support for OGC Tiles even though it is not standard. However, you can get a 0...2 isoband, or by clicking say a city a temperature of 0.3 degrees. Information in the vector data is too crude for click information.
* Wed Aug 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.26-3.fmi
- Added WMTS GetFeatureInfo support
- Added location names to GetFeatureInfo responses
* Wed Aug 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.26-2.fmi
- Improved OGC Styles support
* Wed Aug 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.26-1.fmi
- QEngine ABI changed
* Mon Aug 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.24-1.fmi
- Style sheets are now hashed by name, modification time and size instead of reading and hashing their contents, so ETag values of products using CSS change once
- Resolved resource paths are cached, which removes up to four filesystem::exists calls per style sheet and up to ten per symbol from every hash value calculation
- Model hash values are obtained without constructing a Q, and observation producers are recognized without rebuilding the set of station types
* Sun Aug 23 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.23-1.fmi
- GetMap no longer serves and caches a blank image when product generation fails; the
  failure is reported as a WMS exception instead
- Projection now publishes its spatial reference and bounding box together, so a failure
  while building them can no longer leave a half-initialized projection behind that later
  dereferences a null bounding box
- Aggregated observation results keep one column per requested parameter. An empty column
  used to be dropped, which shifted every later column and returned a different parameter's
  values to the caller, and a surplus parameter function could produce more columns than
  were allocated
- Observation layers keep the parameter function list aligned with the requested
  parameters, removing a latent column mismatch on the aggregation path
* Fri Aug 21 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.21-1.fmi
- The cache sizes are now read with Spine::lookupSizeSetting(), so cache.memory_bytes
  and cache.filesystem_bytes accept readable values such as "32G" or "512MB" in
  addition to plain integers
* Wed Aug 19 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.19-2.fmi
- Flash layers now pass the tile bounding box to the observation engine, which previously fetched every stroke of the requested interval from the whole cache for every tile and discarded the ones outside the tile here
* Wed Aug 19 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.19-1.fmi
- WMTS GetCapabilities now publishes real style identifiers instead of empty ones
- OGC API - Tiles collection metadata reports a usable temporal extent for interval dimensions, plus resolution and discrete values
- Fixed WMTS/OGC-Tiles dimension requests resolving CSS and other resources from the Dali root instead of the WMS root
* Mon Aug 10 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.8.10-1.fmi
- Stopped blaming minarea for every empty map fetch. The four 'Requested map data is empty' sites appended 'Is the minarea limit too large?' whenever minarea was set, regardless of why the geometry was missing, which sent people to inspect a product configuration that was fine. The message now names the filters actually in effect and states the alternative -- that the query matched no rows -- and the four copies are one shared emptyMapMessage().
* Tue Jul 21 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.7.21-1.fmi
- Repackage due to ABI changes
* Thu Jul 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.7.16-2.fmi
- Updated RPM dependencies, Spine must be the latest one
* Thu Jul 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.7.16-1.fmi
- WMTS and OGC API - Tiles now expose time, reference time and elevation dimensions in GetCapabilities/collection metadata and honour them in tile requests
* Tue Jul 14 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.7.14-2.fmi
- Repackaged since FileCache ABI changed
* Mon Jul 14 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.7.14-1.fmi
- OGC API - Styles: serve Mapbox GL styles for MVT tiles in the real wms-conf colours
* Wed Jul  8 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.7.8-1.fmi
- Support If-None-Match and If-Match on all ETag paths via ETagFilter
* Tue Jun 30 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.30-1.fmi
- MVT bug fixes
* Mon Jun 29 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.6.29-1.fmi
- LocationLayer: optional country_constraint keeps city labels inside their own country
* Fri Jun 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.6.26-1.fmi
- Thread naming: Renamed the capabilities update task
* Thu Jun 25 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.25-1.fmi
- Repackaged with the latest GIS library/engine
* Wed Jun 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.24-3.fmi
- Added animated WebP output replaying flash strokes by actual stroke time
* Wed Jun 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.24-2.fmi
- Expose the Trax grid smoother in layer config and forward it to the grid-engine contouring path
* Wed Jun 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.24-1.fmi
- Added contour.worker_threads configuration and a contour_threads layer override for band-parallel contouring
* Mon Jun 15 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.15-1.fmi
- Repackaged due to ABI changes
* Thu Jun 11 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.11-1.fmi
- Default WebP lossless compression level is now 1, the fastest setting that still compresses well; override per product with webp.level (requires smartmet-library-giza 26.6.11 for fast PNG encoding as well)
* Mon Jun  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.8-1.fmi
- Added an isoline/isoband filter "validate" setting (enabled by default, set to false to disable) that re-smooths at a halved radius until the geometry is valid, avoiding self-intersecting isobands that are invalid for clipping
- Added a "taubin" isoline/isoband filter type (with "lambda"/"mu" settings) that preserves feature sizes instead of shrinking them, reducing smoothing-induced self-intersections (requires smartmet-library-gis 26.6.8)
* Sat Jun  6 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.6-1.fmi
- Added a "webp" product setting with a "level" (0...9) to control WebP lossless compression speed
* Thu Jun  4 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.6.4-1.fmi
- Fixed reference time handling for Finnish VIRENWC + VIRE combination
* Thu May 28 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.28-1.fmi
- GetCapabilities: advertise reference_time dimension in flat layout mode (previously only recursive/recursivetimes emitted it). Also fix a latent stray-comma bug in the JSON capabilities template that this exposed.
* Wed May 27 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.27-2.fmi
- GetCapabilities: fix interval dimensions collapsing to a single value when sibling layers sharing a time period are grouped (track and emit the interval dimension independently of the time dimension)
* Wed May 27 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.27-1.fmi
- Reject invalid reference times for grid producers instead of silently using the latest available analysis time
* Sun May 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.24-1.fmi
- Dependency fixes
- Improved tests
* Wed May 13 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.5.14-1.fmi
- Expose GetCapabilities response cache statistics to admin queries (Wms::capabilities_cache)
* Wed May 13 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.5.13-1.fmi
- GetCapabilities: emit ETag, honour If-None-Match (304) and X-Request-ETag (204), and memoize the rendered response in a per-Handler LRU (25 entries, 30 s TTL) keyed on an allowlist of body-affecting request inputs
* Tue May 12 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.5.12-1.fmi
- GetCapabilities bug fix
* Mon May 11 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.5.11-1.fmi
- Repackage to avoid date in version to be in futur3
* Fri May  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.8-18.fmi
- Map regression suite: add map_amalgamate_pathological.json — same as map_amalgamate but with amalgamation_length=0.1 (about 6 km gap at 60 N), 10x the recommended default and well past the source data's natural island spacing. Demonstrates outright algorithm breakdown: mainland coastlines reduce to cartoonish silhouettes, the Stockholm archipelago is fully fused with the Swedish mainland, and the gap-triangle pass produces scattered "ghost" white spots in the Bothnian Sea and Gulf of Finland (narrow interior holes inside the merged region that survive the boundary walk). Included to show that the algorithm degrades gracefully rather than failing — it still produces valid topology, just nonsensical output. Reference output, gallery PNG, dali.md gallery section, reference.md gallery row added; gallery intros updated to describe the now-four-step calibration sequence (0.01 -> 0.02 -> 0.05 -> 0.1).
* Fri May  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.18-17.fmi
- Map regression suite: add map_amalgamate_extreme.json — same as map_amalgamate but with amalgamation_length raised to 0.05 (about 3 km gap at 60 N), 5x the recommended default. Included as a deliberate "do not exceed" reference: the Stockholm archipelago dissolves into the Swedish mainland, Åland becomes a single solid blob no longer recognisable as an archipelago, the Estonian and Latvian coasts lose most of their detail, and shallow Finnish bays fill in. Useful for calibrating an upper limit when picking amalgamation_length for a new view or zoom level. Reference output, gallery PNG, dali.md gallery section and reference.md gallery row added.
* Fri May  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.8-16.fmi
- Map regression suite: add map_amalgamate_wide.json — same as map_amalgamate but with amalgamation_length doubled from 0.01 to 0.02 (about 1.2 km gap at 60 N). Acts as a calibration reference for how aggressive the gap distance should be at a given rendering pixel scale: at this view the silhouette still reads cleanly along the Finnish coast, but the Stockholm and Åland archipelagos dissolve further into solid blobs and clusters of small skerries start to merge into single landmasses. Reference output, gallery PNG, dali.md gallery section and reference.md gallery row added.
* Fri May  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.8-15.fmi
- Map regression suite: enable amalgamation_mainland_amalgamate=true in both map_amalgamate.json and map_amalgamate_simplified.json so the gallery shows the recommended pipeline (mainland bays close along with the inter-island merges). The standalone map_amalgamate_mainland comparison test introduced in 26.5.14 is dropped now that its output matches map_amalgamate; reference output, gallery PNG, product JSON and dali.md section removed. Reference docs ("Choosing an algorithm" + Map amalgamation gallery) and the Dali example descriptions updated to describe the bay-closing default. No code changes — the gis-library flag was already in place.
* Fri May  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.8-14.fmi
- MapLayer: expose the new amalgamation_mainland_amalgamate Map JSON boolean. When true (and amalgamation_mainland_area is also set), each above-threshold mainland polygon is run through the CDT by itself instead of being emitted unchanged. The bay-closing effect of the gap-triangle pass thus applies to the coastline too, producing a visibly more solid shoreline that recognisably matches what residents would expect. Costs about 220 ms extra on the gshhg.gshhs_h_l1 Northern-Baltic regression test (1.28 s -> 1.50 s) — much cheaper than putting the mainland into the global cluster CDT. Default false preserves the bypass-unchanged behaviour shipped in 26.5.13. New regression test map_amalgamate_mainland with reference output and gallery PNG; reference docs updated to describe both variants. Requires smartmet-library-gis >= 26.12.21-2
* Fri May  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.8-13.fmi
- MapLayer: expose the new amalgamation_mainland_area Map JSON setting (km^2) that bypasses the amalgamation triangulation for huge polygons (typically continental landmasses). On dense archipelago datasets where the mainland holds most of the input vertices but cannot benefit from amalgamation anyway, dropping it from the CDT input speeds amalgamation up by another ~4.7x on the gshhg.gshhs_h_l1 Northern-Baltic regression test (1.58 s -> 0.34 s). Reference docs ("Map amalgamation and simplification") and the map_amalgamate / map_amalgamate_simplified gallery entries updated; both regression tests now use amalgamation_mainland_area=1000 km^2 with regenerated reference outputs and PNGs. Caveat: amalgamated island outlines may slightly cross into the mainland near the coastline — visually they abut at the coastline anyway. Requires smartmet-library-gis >= 26.12.21-2
* Fri May  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.8-12.fmi
- MapLayer: drop Douglas-Peucker support from the Map.simplifier JSON setting. Only "visvalingam_whyatt" and "none" are accepted now; "douglas_peucker" raises an error. DP was unfit for production map rendering — visibly spiky output on natural coastlines and an O(n^2) per-ring synthetic-anchor selection that took 30+ seconds on the gshhg.gshhs_h_l1 Northern-Baltic test. The map_simplifier_dp regression test, its product JSON, saved output and reference PNG are removed; reference docs ("Choosing an algorithm" + Dali examples gallery) updated to mention VW only with a note about why DP was dropped. Requires smartmet-library-gis >= 26.12.21-2
* Fri May  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.8-4.fmi
- Map simplification regression tests now use the new gshhg.gshhs_h_l1 GSHHG-h coastline polygons (~200 m vertex spacing) instead of natural_earth.admin_0_countries (~1850 m / vertex). The previous source was already pre-generalised to roughly the rendering pixel size at this view, which prevented the simplifier from showing visible thinning at conservative tolerances. Requires smartmet-test-db >= 26.5.8 for the new schema.
* Fri May  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.8-3.fmi
- MapLayer: support polygon amalgamation (amalgamation_length / amalgamation_area, merges nearby polygons such as archipelago islands via constrained Delaunay triangulation) and topology-aware Douglas-Peucker / Visvalingam-Whyatt simplifiers (simplifier + tolerance in pixels, with cross-feature topology preservation so shared boundaries between adjacent polygons are simplified consistently). New Map JSON keys: amalgamation_length, amalgamation_area, simplifier ("douglas_peucker" / "visvalingam_whyatt"), tolerance (pixels, bbox-converted to CRS units per request). Pipeline order in the GIS engine is amalgamator -> minarea -> mindistance -> simplifier. Reference docs include a "Choosing an algorithm" comparison of all four operations and four new Dali integration tests with reference outputs that double as documentation examples. Requires the matching gis-engine 26.5.8.
* Fri May  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.8-2.fmi
- BezierFit: appendBezierSvg nudges control points whose SVG-rounded coordinates collapse onto the anchor (p1==p0 or p2==p3) by one quantization step in the curve's emerging direction; without the nudge the rasterizer falls back to the chord direction at the affected endpoint and adjacent collapsed segments produce mismatched-tangent kinks visible as hairline gaps in the stroke
- BezierFit: fit_to_cubic rejects moment-fit candidates whose control points have x outside [0, 1] in normalized chord coords; such overshoots indicate a near-cusp or self-overlap and produced visible breaks at joins, recursive subdivision now picks shorter ranges instead
* Fri May  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.8-1.fmi
- IsolineFilter: fix isoline jaggedness — the isoline filter's per-layer VertexCounter gives count==1 for every vertex of a non-self-intersecting isoline, which the break-detection misread as a corner and reduced fitPolylineWithBreaks to one degenerate cubic per source segment; isoline LineStrings now go through fitPolyline directly with no breaks
- IsolineFilter: reject Bezier accuracy values in (0, 2) — below ~2 px the moment-matching fitter returns extreme control points (d0/d1 in unit-chord coords blow up) that project thousands of pixels outside the view and produce visible diagonal artifacts
- BezierFit: closed-polyline support — fitPolyline gains a closed flag that forces the start and end tangents to the centered difference at the closure point, eliminating the kink at the start/end junction of a closed contour loop
- IsolineFilter: detect closed isoline LineStrings (first==last) and fit them as rings; same for the LinearRing no-breaks case
- BezierCache: per-request fitted-cubics cache stored on State so adjacent isobands' shared rings produce bit-identical SVG; the cache is also used by isoline layers drawn over isobands
- BezierCache: closed rings canonicalize via rotation to the lex-smallest vertex plus direction normalization, so the same loop produces the same key regardless of OGR ring start or traversal; cubics are stored canonical and reverseCubics restores the caller's winding (CCW exterior, CW hole) on hit
- IsolineFilter: vertices on the view boundary are forced break points so the contour-meets-grid-edge endpoint of a shared sub-segment lines up across neighbours despite divergent ghostline tails (heuristic; full fix needs ghost-edge propagation from the contour engine)
- New pressure_europe_bezier_compare test renders the same field at no-bezier / 2 / 3 / 5 px in a 2×2 grid for direct visual comparison
- Updated pressure_europe_bezier and pressure_europe_gaussian_bezier products from 0.5 px to 5.0 px accuracy and refreshed the documentation gallery accordingly
* Thu May  7 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.5.7-2.fmi
- Fix MetarLayer (use boost::regex, not std::regex)
* Thu May  7 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.7-1.fmi
- LocationLayer: pan-invariant placement (margin-buffered candidate query) for stable labels under panning at the same zoom + projection; new pan_invariant and placement_margin layer fields, with a WGS84 prefilter for large keyword sets
- LocationLayer: free-space placement bias pushes coastal labels into open water without a sea mask; new free_space_weight and free_space_radius config; greedy and SA both use placed labels (not just markers) as occupied space
- LocationLayer: per-population symbol_size / symbol_width / symbol_height in classes so different city tiers get the correct marker obstacle
- LocationLayer: population bucketing for priority-greedy with shorter-name within-bucket tiebreak; new priority_bucket_ratio config eliminates 100k vs 100,010 census jitter
- LocationLayer: rectangle-ray placement geometry with position-aware text baseline (above/below/side) so descender characters no longer drift relative to the marker
- LocationLayer: corner-vs-cardinal preference reordered to right-then-above (NE > SE > NW > SW > E > W > N > S)
- LocationLayer: marker rendered on top of label so halo cannot smudge the marker; markers without successfully placed labels are suppressed and removed from the obstacle set used by lower-priority candidates
- LocationLayer: bbox_padding and bbox_quantum knobs absorb font-metric drift between distros (Rocky10 vs RHEL9 fontconfig)
- LocationLayer: priorityGreedyPlacement returns results in input order so callers can correlate result[i] with input[i]
- TagLayer: skip the negative-coords-as-canvas-edge-relative rewrite when inside <defs>, allowing symbols to centre their geometry on (0, 0)
- IsolabelLayer: fix latent placement bugs; size labels per isovalue; detect oriented overlaps; deduplicate candidates from multi-angle scan
- Documentation: new docs/labeling_algorithms.md, refreshed docs/reference.md LocationLayer section with comparison gallery
- Tests: new location_labels_freespace, _sa_freespace, _priority_greedy_bucketed, _pan_invariant, _pan_invariant_shifted
* Wed May  6 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.6-1.fmi
- Fixed broken <text> output in LocationLayer cartographic labels
* Tue May  5 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.5.5-1.fmi
- Added avi-engine requirements
* Tue Apr 28 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.4.28-1.fmi
- Link explicitly against smartmet-library-grid-files and -trax (was relying on transitive linking)
* Fri Apr 24 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.4.24-1.fmi
- Added a GetCapabilities query for Dali to enable web browsing of Dali products
* Wed Apr 22 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.4.22-1.fmi
- Added bilinear interpolation support for contours
* Sat Apr 18 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.4.18-1.fmi
- Added dynlib features
* Fri Apr 17 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.4.17-1.fmi
- Repackaged due to API changes
* Tue Apr 14 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.4.14-1.fmi
- Added datatile support for particle animations
- Added optional Bezier curve fitting to IsolineFIlter
- Added cartographic label placement to LocationLayer
* Wed Apr  1 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.4.1-1.fmi
- Fixed test input symbols to use overflow=visible
- Fixed merging of defs section when querying multiple WMS layers simultaneously
- Add symbol/isoband legend texts to GetFeatureInfo queries if available
- Added Canvas weather animations
- Added Mapbox Vector Tile support
- Added GeoTiff output support
- Implemented WMTS support
- Implemented OGC Tiles supported
- Improved thread safety when calculating text extents using Cairo/Freetype
* Thu Mar 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.3.26-2.fmi
- Add ETag to all WMS responses
* Thu Mar 26 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.3.26-1.fmi
- Use new GeometryProjector to handle difficult projections
* Wed Mar 18 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.3.18-3.fmi
- Added support for multiple content sources
* Tue Mar 17 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.3.18-1.fmi
- Improved recursive GetCapablities response to group shared information better
* Tue Mar 17 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.3.17-2.fmi
- Added GetFeatureInfo support for grid-data arrow layers
* Tue Mar 17 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.3.17-1.fmi
- Fixed unit conversions in NumberLayer and RasterLayer
- Added GetFeatureInfo support for querydata and observations (grid-support still missing)
* Mon Mar 16 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.3.16-1.fmi
- Added GetFeatureInfo support (arrow data not supported yet)
* Tue Mar 10 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.3.10-2.fmi
- Improved error handling in IceMapLayer
* Tue Mar 10 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> - 26.3.10-1.fmi
- Enabled more parameter specific settings to be inherited from product/view levels to layers (BRAINSTORM-3348)
* Tue Feb 17 2026 Mika Heiskanen <heiskanenm@rhel8.dev.fmi.fi> - 26.2.17-1.fmi
- Apply timestep to gridded data too, not just point observations
* Wed Feb  4 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.2.4-1.fmi
- Update to proj-9.7, gdal-3.12, fmt-12
* Thu Jan 29 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.1.29-2.fmi
- Fixed prioritizing to ignore NaN values (BRAINSTORM-2936)
* Thu Jan 29 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.1.29-1.fmi
- Added sourcelayer information to legend URLs for handling variable substitutions (BRAINSTORM-3208)
* Tue Jan 27 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.1.27-1.fmi
- New animation effects
* Tue Jan 13 2026 Andris Pavēnis <andris.pavenis@fmi.fi> 26.1.13-1.fmi
- Repackage due to smartmet-engine-observation changes
* Thu Jan  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.1.8-2.fmi
- Fixed hash value calculation of legends
* Thu Jan  8 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.1.8-1.fmi
- Added minarea support for GRID data
* Mon Jan  5 2026 Mika Heiskanen <mika.heiskanen@fmi.fi> 26.1.5-1.fmi
- Fixed potential memory leaks
- Fixed typing errors in a list of tokens to check
- Silenced several compiler warnings
* Mon Dec 29 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> 25.12.29-1.fmi
- Improved raster layer support including animations
* Thu Nov 27 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.11.27-1.fmi
- Update according to grid-files changes
* Mon Oct 27 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.10.27-1.fmi
- Update due to smartmet-library-spine ABI changes
* Wed Oct 15 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.10.15-1.fmi
- Repackaged due to grid-files API changes
* Wed Oct  8 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.10.8-2.fmi
- Fix missing includes
* Mon Oct  6 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.10.6-1.fmi
- Added RasterLayer
* Mon Sep  1 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.9.1-1.fmi
- Update according to smartmet-library-spine ABI changes
* Mon Aug 25 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.8.25-1.fmi
- Repackage due to smartmet-library-grid-files changes
* Fri Aug 22 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.8.22-1.fmi
- Repackaged due to smartmet-engine-observation changes
* Sun Aug 17 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.8.17-1.fmi
- Repackaged due to ObsEngine ABI changes
* Thu Aug  7 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.8.7-2.fmi
- Improved capabilities_start and _end handling
* Thu Aug  7 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.8.7-1.fmi
- Added capabilities_start and _end settings to enable limiting the size of GetCapabilities responses
* Mon Aug  4 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.8.4-1.fmi
- Enabled shifting stations observations to another latlon (BRAINSTORM-3221)
* Thu Jul 24 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.7.24-1.fmi
- Small improvement to handling global data views
* Wed Jul  2 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.7.2-1.fmi
- Update according to smartmet-engine-authentication ABI changes
* Wed Jun 18 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.6.18-3.fmi
- Added a safety check for the number of requested layers
* Wed Jun 18 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.6.18-2.fmi
- Fixed typo
* Wed Jun 18 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.6.18-1.fmi
- Added more sanity checks for requested image size
* Thu Jun 12 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.6.12-1.fmi
- Ignore GRID generations that do not contain timesteps for the requested parameter in GetCapabilities responses
* Wed Jun 11 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.6.11-1.fmi
- Automatically detect constant step in GetCapabilities elevation dimension output
* Sat May 31 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.5.31-1.fmi
- Fixed WMSElevationDimension to initialize the default elevation in both constructors
* Fri May 30 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.5.30-1.fmi
- Define WMS default elevation from the JSON configuration if set
* Tue May 13 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.5.13-2.fmi
- Improved hash counting for parameters that contain producer definition
* Tue May 13 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.5.13-1.fmi
- Fixed CircleLayer keyword setting
- Added CircleLayer geoids setting
* Wed May  7 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.5.7-1.fmi
- Do not stop producing variant WMS layers if one of them for example lacks required data
* Fri Apr 25 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.4.25-1.fmi
- Added optional labels for CircleLayer
- Fixed icemap fontsize_column handling, it was assigned incorrectly to fontname_column
- Fixed areaunits to work for minarea settings in GRID queries
- Silenced some compiler warnings
* Thu Apr 24 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.4.24-2.fmi
- Removed 'upright' setting and added 'orientation' setting for GraticuleLayer
* Thu Apr 24 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.4.24-1.fmi
- Added 'textattributes' setting for IsolabelLayer
* Thu Apr 10 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.4.10-1.fmi
- Added GraticuleLayer
* Wed Apr  9 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.4.9-1.fmi
- Improved GRID geometry selection algorithm
* Tue Apr  8 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.4.8-1.fmi
- Using geometry groups for generating time steps for producers that have multiple geometries
* Fri Mar 28 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.3.28-1.fmi
- Fixed CircleLayer styles to work
* Fri Mar 21 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.3.21-1.fmi
- Better support for symbol/isoline layer label conversions
* Wed Mar 19 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.3.19-1.fmi
- Improved producer's name search inside a function parameter
* Thu Feb 27 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.2.27-1.fmi
- Added "features" and "lines" settings to CircleLayer
- Remove duplicate locations from CircleLayer name searches
* Tue Feb 18 2025 Andris Pavēnis <andris.pavenis@fmi.fi> 25.2.18-1.fmi
- Update to gdal-3.10, geos-3.13 and proj-9.5
* Wed Jan 29 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.1.29-1.fmi
- Repackaged due to ABI changes
* Thu Jan  9 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.1.9-1.fmi
- Repackaged due to GRID library changes
* Thu Jan  2 2025 Mika Heiskanen <mika.heiskanen@fmi.fi> - 25.1.2-1.fmi
- Added CircleLayer for drawing circles around airports etc
* Tue Dec 17 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.12.17-1.fmi
- Fixed variant title translations
* Thu Dec  5 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.12.5-1.fmi
- Enable debug prints for SQL generated by observation requests
* Wed Dec  4 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.12.4-1.fmi
- Make it easier to overlay layers by automatically moving producer settings to the view level
* Thu Nov 28 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.11.28-1.fmi
- Separate GRID-engine area and contour interpolation methods
* Fri Nov 22 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.11.22-1.fmi
- Update TimeSeries aggregation according smartmet-library-timeseries ABI changes
* Thu Nov 21 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.11.21-1.fmi
- Fixed GetCapabilities to use default language when needed
* Tue Nov 12 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.11.12-1.fmi
- Use new SpatialReference::WKT() accessor for better speed
* Fri Nov  8 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.11.8-1.fmi
- Repackage due to smartmet-library-spine ABI changes
* Thu Oct 31 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.10.31-1.fmi
- Improved contouring speed for GRIB files
* Wed Oct 23 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.10.23-2.fmi
- Fixed GetCapabilities not to print a reference_time for multifiles
- Enable printhash option for GetCapabilities requests
* Wed Oct 23 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.10.23-1.fmi
- Repackaged due to ABI changes
* Wed Oct 16 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.10.16-1.fmi
- Repackaged due to grid library ABI changes
* Tue Oct 15 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.10.15-1.fmi
- Removed landscaping as obsolete
* Fri Oct  4 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.10.4-1.fmi
- Fixed GetCapabilities to handle levelId, forecastType and geometryId settings properly
- Fixed GetCapabilities to handle arrow layer parameters
* Fri Sep 20 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.9.20-2.fmi
- Added a "margin" setting for Positions
* Fri Sep 20 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.9.20-1.fmi
- Fix to levelId handling
- Fixes to location generation for symbol/number/arrow layers
* Tue Sep  3 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.9.3-1.fmi
- Repackage due smartmlibrary-grid-data and smartmet-engine-querydata changes
* Thu Aug 29 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.8.29-1.fmi
- Warn only once on duplicate qids per URL to remove repeated error messages
* Wed Aug  7 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.8.7-1.fmi
- Update to gdal-3.8, geos-3.12, proj-94 and fmt-11
* Thu Aug  1 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.8.1-1.fmi
- Changed to use new QEngine API for resampling data
* Tue Jul 30 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.7.30-2.fmi
- IsoBandLayer: update according Engine::Querydata::Model ABI change
* Tue Jul 30 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.7.30-1.fmi
- Warn if some qid is used several times to aid JSON developers
* Mon Jul 29 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.7.29-2.fmi
- Fixed GRIB contours to apply the fiter settings
- Fixed location of minarea code
* Mon Jul 29 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.7.29-1.fmi
- Fixed margin to define a closed range instead of a half open one
* Mon Jul 22 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.7.22-1.fmi
- Rebuild dues to smartmet-library-macgyver changes
* Wed Jul 17 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.7.17-1.fmi
- Do not link with libboost_filesystem
* Fri Jul 12 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.7.12-1.fmi
- Replace many boost library types with C++ standard library ones
* Thu Jun  6 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.6.6-1.fmi
- Fixes to elevation dimension handling
* Tue Jun  4 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.6.4-1.fmi
- Enable caching of SymbolLayers if the requested time is more than 5 minutes old
- Restored level querystring parameter to work
* Mon Jun  3 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.6.3-1.fmi
- Repackaged due to ABI changes
* Fri May 31 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.5.31-1.fmi
- NullLayer will no longer generate warnings on unused settings
* Thu May 30 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.5.30-1.fmi
- Fixed parameter name comparison when picking query results
- Added elevation dimension information to GetCapabilities
* Tue May 28 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.5.28-1.fmi
- Remove uses of LocalTimePool
* Thu May 16 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.5.16-1.fmi
- Clean up boost date-time uses
* Mon May 13 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.5.13-1.fmi
- Fixed conflict in using height parameter in two different ways (not released)
* Wed May  8 2024 Andris Pavēnis <andris.pavenis@fmi.fi> 24.5.8-1.fmi
- Use Date library (https://github.com/HowardHinnant/date) instead of boost date_time
* Fri May  3 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.5.3-1.fmi
- Repackaged due to GRID library changes
* Wed Apr 24 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.4.24-1.fmi
- Refactored code: use GeometrySmoother from GIS-library
* Mon Apr 22 2024 Mika Heiskanen <mheiskan@rhel8.dev.fmi.fi> - 24.4.22-1.fmi
- Fixed boost::optional comparisons to use std::string instead of char *
* Wed Apr 17 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.4.17-2.fmi
- Do not show apikey in GetCapabilities if omit-fmi-apikey header is provided
* Wed Apr 17 2024 Mika Heiskanen <mheiskan@rhel8.dev.fmi.fi> - 24.4.17-1.fmi
- Work around bug in PROJ projection cloning
* Wed Apr 10 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.4.10-1.fmi
- Avoid reprojecting sampled data
* Mon Apr  8 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.4.8-1.fmi
- Repackaged since Spine::Station ABI changed
* Tue Mar  5 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.3.5-1.fmi
- Added max_image_size setting with default value of 20M
* Thu Feb 29 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.2.29-1.fmi
- Selecting a style for a null layer no longer deletes the old settings since they are intentional defaults
* Tue Feb 27 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.2.27-1.fmi
- Improved error checking and error reports
* Fri Feb 23 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> 24.2.23-1.fmi
- Full repackaging
* Tue Feb 20 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> 24.2.20-2.fmi
- Repackaged due to grid-files ABI changes
* Tue Feb 20 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> 24.2.20-1.fmi
- Repackaged due to grid-files ABI changes
* Mon Feb  5 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> 24.2.5-1.fmi
- Repackaged due to grid-files ABI changes
* Tue Jan 30 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> 24.1.30-1.fmi
- Repackaged due to newbase ABI changes
* Thu Jan  4 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.1.4-1.fmi
- Repackaged due to TimeSeriesGeneratorOptions ABI changes
* Wed Jan  3 2024 Mika Heiskanen <mika.heiskanen@fmi.fi> - 24.1.3-1.fmi
- Added 'areaunit' setting for isoband/isoline 'minarea' setting with possible values km^2 and px^2
* Fri Dec 22 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.12.22-1.fmi
- Repackaged due to ThreadLock ABI changes
* Fri Dec  8 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.12.8-1.fmi
- Optimized observation reading for speed
* Tue Dec  5 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.12.5-1.fmi
- Repackaged due to an ABI change in SmartMetPlugin
* Mon Dec  4 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.12.4-1.fmi
- Repackaged due to QEngine ABI changes
* Thu Nov 23 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.11.23-1.fmi
- Fixed GetCapabilities isValidTime test to handle data with broken intervals
* Tue Nov 21 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.11.21-1.fmi
- Added a cache for calculated latlon bounding boxes corresponding to WMS input BBOX parameter (BRAINSTORM-2790)
* Fri Nov 17 2023 Pertti Kinnia <pertti.kinnia@fmi.fi> - 23.11.17-1.fmi
- Repackaged due to API changes in grid-files and grid-content
* Thu Nov 16 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.11.16-1.fmi
- Improved isolabel rectangle distance calculations by taking the center point into account
* Fri Nov 10 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.11.10-1.fmi
- Repackaged due to API changes in grid-content
* Thu Nov  9 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.11.9-1.fmi
- Improved isolabel placement for appearance and optimized for speed
* Mon Oct 30 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.10.30-1.fmi
- Added show_hidden option to GetCapabilities request, hidden layers can also be requested with GetMap request (BRAINSTORM-2768)
- Improved add_sublayers algorithm in WMSLayerHierarchy.cpp file (BRAINSTORM-2766)
- Fixed GetCapabilities endtime of observation layers (BRAINSTORM-2452)
* Sat Oct 21 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.10.21-1.fmi
- Fixed default templatedir value to /usr/share/smartmet/wms
* Fri Oct 20 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.10.20-1.fmi
- Added min_isoline_length setting for IsolabelLayer with default value 150 (~ radius of 24 pixels)
* Thu Oct 19 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.10.19-2.fmi
- Move templates from /etc to /usr/share
* Thu Oct 19 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.10.19-1.fmi
- Optimized IsolabelLayer for speed
* Wed Oct 18 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.10.18-1.fmi
- Fixed parsing of observation parameters (BRAINSTORM-2763)
* Thu Oct 12 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.10.12-1.fmi
- Repackage due to smartmet-library-grid-files and smartmet-library-grid-files changes
* Wed Oct 11 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.10.11-1.fmi
- Aggregation support added (BRAINSTORM-2457)
- Fixed GetCapabilities to ignore incomplete GRIB generations
* Thu Oct 5 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.10.5-1.fmi
- Fixed layout=recursive bug when namespace-option and layer name are identical (BRAINSTORM-2742)
* Fri Sep 29 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.9.29-1.fmi
- Repackaged due to changes in grid libraries
* Fri Sep 15 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.9.15-1.fmi
- Fixed producer, source and geometryId extraction (BRAINSTORM-2703)
* Mon Sep 11 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.9.11-1.fmi
- Repackaged due to ABI changes in grid-files
* Wed Sep  6 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.9.4-2.fmi
- Allow gaps between time-intervals in GetCapabilities response document (BRAINSTORM-2713)
* Wed Sep  6 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.9.6-1.fmi
- Fixed typo in config setting: primarytForecastSource --> primaryForecastSource
* Mon Sep 4 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.9.4-1.fmi
- Allow gaps between time-intervals in GetCapabilities response document (BRAINSTORM-2713)
* Thu Aug 31 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.8.31-2.fmi
- Cache sizes in bytes can now be defined with strings of form "10G"
* Thu Aug 31 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.8.31-1.fmi
- A WMS style no longer needs to set layer_type
- Symbol priority list now specifies the rendering order of the symbols, unlisted symbols have lowest priority
- Better support for symbols in legend layer (BRAINSTORM-2585)
- Read producer from views,layers if not found on root level in layer file (BRAINSTORM-2703)
- Added "rendering_order = normal|reverse" for symbol, number and arrow  layers
* Mon Aug 28 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.8.28-1.fmi
- Added BBOX to Contour::Options to handle Pacific WebMercator views
* Thu Aug 24 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.8.24-1.fmi
- Enable WMS styles to disable settings with null values (BRAINSTORM-2697)
* Thu Aug 3 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.8.3-1.fmi
- Fixed handling of styles of external legends in product file's alternative styles section (BRAINSTORM-2585, BRAINSTORM-2496)
* Wed Aug 2 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.8.2-1.fmi
- Enabling alternative styles for external legends (BRAINSTORM-2585)
* Fri Jul 28 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.7.28-1.fmi
- Repackage due to bulk ABI changes in macgyver/newbase/spine
* Tue Jul 25 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.7.25-1.fmi
- Added desliver option for sliver removal
* Fri Jul 14 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.7.14-1.fmi
- Enabled modifying closed_range/validate/strict settings for contouring
* Wed Jul 12 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.7.12-1.fmi
- Use postgresql 15, gdal 3.5, geos 3.11 and proj-9.0
* Tue Jul 11 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.7.11-1.fmi
- Improved error handling
- Fixed JSON substitutions not to require JSON toString()
- Enable generating symbols for missing values
- Fixed handling of TIME=current requests
* Thu Jun 15 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.6.15-1.fmi
- Optimized Locations class for speed
* Tue Jun 13 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.6.13-1.fmi
- Support internal and environment variables in configuration files
* Wed Jun  7 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.6.7-1.fmi
- Fixed bounding box calculations to sample the full grid since the poles may be inside the image area
* Tue Jun  6 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.6.6-3.fmi
- Fixed querydata geographic bounding box to be based on all edge points instead of just the corner points (BRAINSTORM-2639)
* Tue Jun  6 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.6.6-2.fmi
- Added xmlescape calls where necessary to handle CDATA segments properly
* Tue Jun  6 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.6.6-1.fmi
- Repackaged due to GRID ABI changes
* Thu Jun  1 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.6.1-2.fmi
- Recompiled to use to ObsEngine API with stationgroups options
* Thu Jun  1 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.6.1-1.fmi
- More accurate error reports on WMS layers (full paths)
* Tue May 30 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.5.30-1.fmi
- Fixed potential segfault
* Mon May 29 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.5.29-1.fmi
- Added support for layer variants
* Mon May 22 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.5.22-1.fmi
- Handle legend_url_layer removal properly
- Added timestamps to JSON configuration error messages
* Wed May 17 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.5.17-3.fmi
- Added "autoqid" and "autoclass" settings for isobands and isolines to avoid repetitive typing
* Wed May 17 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.5.17-2.fmi
- Fixed PresentWeatherObservationLayer to use parameter WAWA_PT1M_RANK in order to get foreign WMS layers to work
* Wed May 17 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.5.17-1.fmi
- Improved ObservationLayer code to handle position/label/maxdistance etc settings
- Rewrote observation reading for speed
* Thu May 11 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.5.11-1.fmi
- Added ObservationReader to simplify number, symbol and arrow layer code
* Wed May 10 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.5.10-1.fmi
- Use the latest obs engine API for looking for the desired time given a time interval
* Tue May  9 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.5.9-1.fmi
- Improved language support for GetCapabilities and GetLegendGraphic requests
* Thu Apr 27 2023 Andris Pavēnis <andris.pavenis@fmi.fi> 23.4.27-1.fmi
- Repackage due to macgyver ABI changes (AsyncTask, AsyncTaskGroup)
* Thu Apr 20 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.4.20-1.fmi
- Fixed observation layer keyword handling
* Mon Apr 17 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.4.17-2.fmi
- Fixed Properties to handle "level" setting even when elevation is given in the query string
* Mon Apr 17 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.4.17-1.fmi
- Repackaged due to GRID ABI changes
* Tue Apr 11 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.4.11-2.fmi
- Both isoband limits can now be set simultaneously with value instead of using lolimit and hilimit
* Tue Apr 11 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.4.11-1.fmi
- Improved JSON validation
- Added NullLayer with layer_type=null to enable styles to add new layers in a clean manner
- If the WMS STYLES option changes the type of a layer, the old settings will be completely erased instead of just overwritten
- Minor fixes
* Wed Mar 29 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.3.29-1.fmi
- Fixed ymargin parsing
* Thu Mar 16 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.3.16-1.fmi
- Disable full GetMap stack traces on user input errors
- Disable logging GetMap errors on user input errors in quiet mode (release servers)
* Wed Mar 8 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.3.8-1.fmi
- Fixed variable name from CLHB5_PT1M_INSTANT to CLH5_PT1M_INSTANT
* Mon Mar  6 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.3.6-1.fmi
- Avoid using boost::lexical_cast to avoid GNU global locale locks
- Silenced several CodeChecker warnings
* Thu Mar 2 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.3.2-1.fmi
- Improved CloudCeilingLayer: If no keyword or fmisid configured bbox+producer is used to get stations
* Fri Feb 24 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.2.24-1.fmi
- Fixed WMS queries to report the host name
* Thu Feb 23 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.2.23-3.fmi
- Added CloudCeilingLayer (BRAINSTORM-2428)
* Thu Feb 23 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.2.23-2.fmi
- Enable default settings for replaceable variables in SVG elements
* Thu Feb 23 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.2.23-1.fmi
- Added support for U/V components in the streamline layer
* Mon Feb 20 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.2.20-2.fmi
- Unified streamline layer parameter naming style
* Mon Feb 20 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.2.20-1.fmi
- Added streamline layer
* Mon Feb 13 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.2.13-1.fmi
- Prefer a .svg suffix for SVG markers etc
* Wed Feb  8 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.2.8-1.fmi
- Add host name to stack traces
* Tue Jan 31 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.1.31-2.fmi
- Fixed IceMapLayer to omit empty geometries
* Tue Jan 31 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.1.31-1.fmi
- Added error checking to GeoJSON conversion
* Thu Jan 26 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.1.26-3.fmi
- Repackaged due to engine API changes
* Thu Jan 26 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.1.26-2.fmi
- Fixed CSS parser
- Fixed geojson generation for ice maps
* Thu Jan 26 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.1.26-1.fmi
- Repackaged due to contour-engine API changes
* Wed Jan 25 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.1.25-1.fmi
- Fixed styles option to work when the styles are an array of JSON includes
* Tue Jan 24 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.1.24-1.fmi
- Interim beta release, refactored code and silenced many CodeChecker warnings
* Thu Jan 19 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.1.19-1.fmi
- Repackaged due to ABI changes in grid libraries
* Mon Jan 16 2023 Mika Heiskanen <mika.heiskanen@fmi.fi> - 23.1.16-1.fmi
- Enabled possibility to fix speed and direction for ArrowLayer for querydata input
* Thu Jan 12 2023 Anssi Reponen <anssi.reponen@fmi.fi> - 23.1.12-1.fmi
- Enable alternative styles for all relevant layer types (BRAINSTORM-2507)
* Thu Dec 22 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.12.22-1.fmi
- Fixed several issues found by CodeChecker
* Wed Dec 21 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.12.21-1.fmi
- Repackaged since GIS library ABI changed
* Tue Dec 13 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.12.13-1.fmi
- Fixed GetCapabilities Interval Dimension bug (BRAINSTORM-2499)
- Enable configuring the missing symbol for observation layers, zero disables the symbol
* Mon Dec 12 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.12.12-1.fmi
- Repackaged due to ABI changes
* Fri Dec  2 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.12.2-3.fmi
- Check HTTP request method checking and support OPTIONS method
* Fri Dec  2 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.12.2-2.fmi
- Fixed all code to use the time_offset setting properly
* Thu Dec  1 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.12.1-1.fmi
- Added support for styling isolabels
* Tue Nov 29 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.11.29-1.fmi
- Repackaged since hash_value method for Q objects changed
* Tue Nov 22 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.11.22-1.fmi
- Added support for logarithmic interpolation
* Fri Nov 18 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.11.18-1.fmi
- Do not use exceptions for normal control flow in the WMS GetCapabilities update loop
* Tue Nov  8 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.11.8-3.fmi
- Repackaged due to base library ABI changes
* Tue Nov  8 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.11.8-2.fmi
- Disable logging stack traces if the requested WMS version is not supported
* Tue Nov  8 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.11.8-1.fmi
- Disable logging stack traces for common user input errors
* Wed Nov  2 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.11.2-1.fmi
- Fixed FrameLayer spatial reference transformation bug (BRAINSTORM-2439)
* Tue Nov  1 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.11.1-1.fmi
- Allow using WMS 1.1 SRS option if CRS option is not given
* Mon Oct 31 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.10.31-1.fmi
- Add apikey to error messages
* Fri Oct 21 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.10.21-1.fmi
- Fixes to icemap layer rendering
* Thu Oct 20 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.10.20-2.fmi
- Improved error message for JSON configuration errors
* Thu Oct 20 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.10.20-1.fmi
- Repackaged due to base library ABI changes
* Tue Oct 11 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.10.11-1.fmi
- Fixed observation layers to fetch station registry coordinates instead of geonames coordinates
* Mon Oct 10 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.10.10-2.fmi
- Improved error handling
* Mon Oct 10 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.10.10-1.fmi
- Repackaged due to base library ABI changes
* Wed Oct  5 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.10.5-1.fmi
- Do not use boost::noncopyable
* Mon Oct  3 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.10.3-1.fmi
- Added rounding modes for labels
* Thu Sep 29 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.9.29-1.fmi
- Fixes to missing value contouring
* Wed Sep 21 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.9.21-1.fmi
- Added TopoJSON support with temporary mime type application/topo+json
* Mon Sep 12 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.9.12-1.fmi
- Silenced several compiler warnings
* Fri Sep  9 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.9.9-1.fmi
- Report cache statistic units as bytes when necessary
* Mon Sep  5 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.9.5-1.fmi
- Fixed an incorrect test on shape emptyness detected by RHEL9 compiler
* Fri Sep  2 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.9.2-1.fmi
- Silenced several compiler warnings
* Thu Sep  1 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.9.1-1.fmi
- Added webp support
* Thu Aug 25 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.8.25-2.fmi
- Use a generic configuration exception handler
* Thu Aug 25 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.8.25-1.fmi
- GeoJSON precision is now configurable
- Added precision querystring option
* Wed Aug 24 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.8.24-1.fmi
- Support geojson and kml in WMS queries
* Fri Aug 19 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.8.19-1.fmi
- Repackaged to make sure smartmet-fonts will be installed
* Wed Aug 17 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.8.17-1.fmi
- Added support for AUTO2 spatial references
* Mon Aug  8 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.8.8-1.fmi
- Fixed WaWa to WW conversion for PresentWeatherObservationLayer
* Thu Jul 28 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.7.28-1.fmi
- Fixed ETag generation for layers using multifiles
* Wed Jul 27 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.7.27-2.fmi
- Added CSS cache statistics to admin report
* Wed Jul 27 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.7.27-1.fmi
- Repackaged since macgyver CacheStats API changed
* Wed Jun 29 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.6.29-1.fmi
- Repackage after merging hotfix
* Wed Jun 22 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.6.22-1.fmi
- Check that the WMS layers option is non empty
* Tue Jun 21 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.6.21-1.fmi
- Add support for RHEL9, upgrade libpqxx to 7.7.0 (rhel8+) and fmt to 8.1.1
* Tue Jun  7 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.6.6-1.fmi
- Fixed heatmap calculations to use std::abs to enforce positive sizes
* Mon Jun  6 2022 Andris Pavenis <andris.pavenis@fmi.fi> 22.6.6-1.fmi
- Repackage due to smartmet-engine-observation ABI changes
* Wed Jun  1 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.6.1-1.fmi
- Improved ETag calculation support
* Tue May 31 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.5.31-1.fmi
- Repackage due to smartmet-engine-querydata and smartmet-engine-observation ABI changes
* Tue May 24 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.5.24-2.fmi
- Fixed bug in default interval dimension (BRAINSTORM-2299)
* Tue May 24 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.5.24-1.fmi
- Repackaged due to NFmiArea ABI changes
* Fri May 20 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.5.20-1.fmi
- Repackaged due to ABi changes to newbase LatLon methods
* Thu May 12 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.5.12-1.fmi
- Added StyleSheet cache (BRAINSTORM-2317)
* Mon May 9 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.5.9-1.fmi
- Interval dimension added (BRAINSTORM-2299)
- Fixed bug in custom legends with alternative styles (BRAINSTORM-2314)
- Added missing error message when parsing alternative styles (BRAINSTORM-2316)
- GetCapabilities namespace must allow layer name in namespace-string (BRAINSTORM-2313)
* Thu May  5 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.5.5-1.fmi
- Repackaged since Trax ABI switch from using doubles to floats
* Wed May  4 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.5.4-1.fmi
- Use Trax for contouring
* Thu Apr 28 2022 Andris Pavenis <andris.pavenis@fmi.fi> 22.4.28-1.fmi
- Repackage due to SmartMet::Spine::Reactor ABI changes
* Thu Apr 14 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.4.14-1.fmi
- Fixed tag-layer (mask) bug in alternative styles (BRAINSTORM-2301)
* Tue Apr 5 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.4.5-2.fmi
- Fixed capabilitiesUpdateLoop-function bug (BRAINSTORM-2296)
* Tue Apr  5 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.4.5-1.fmi
- Repackaged
* Thu Mar 31 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.3.31-1.fmi
- Fix uninitialized variable
* Mon Mar 28 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.3.28-1.fmi
- Repackaged due to ABI changes in grid-content library
* Thu Mar 24 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.3.24-1.fmi
- Fix broken WMSConfig::shutdown()
* Mon Mar 21 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.3.21-3.fmi
- Disable stack traces for trivial user errors such as missing obligatory query parameters
* Mon Mar 21 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.3.21-2.fmi
- Possible to have custom legends for alternative styles (BRAINSTORM-2275)
- Fix default language bug of legends, config file->product file->url parameter (BRAINSTORM-2266)
* Mon Mar 21 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.3.21-1.fmi
- Update due to changes in smartmet-library-spine and smartnet-library-timeseries
* Thu Mar 10 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.3.10-1.fmi
- Repackaged due to base library ABI changes
* Tue Mar 8 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.3.8-1.fmi
- Started using timeseries-library (BRAINSTORM-2259)
* Mon Mar  7 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.3.7-1.fmi
- Repackaged due to base library API changes
* Tue Mar 1 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.3.1-1.fmi
- Fixed handling of symbol groups in legends (BRAINSTORM-2266)
* Mon Feb 28 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.2.28-1.fmi
- Repackaged due to base library/engine ABI changes
* Wed Feb 16 2022 Anssi Reponen <anssi.reponen@fmi.fi> - 22.2.16-1.fmi
- Support for present weather observations (BRAINSTORM-2231)
- Check for empty vector when processing result set  (BRAINSTORM-2264)
* Wed Feb  9 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.2.9-1.fmi
- Repackaged due to ABI changes in grid libraries
* Mon Feb  7 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.2.7-1.fmi
- Added "multiple" setting for labels
* Tue Jan 25 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.1.25-1.fmi
- Minor fix to unfinished generation handling
* Mon Jan 24 2022 Andris Pavēnis <andris.pavenis@fmi.fi> 22.1.24-1.fmi
- Rebuild due to package upgrade from PGDG (gdal 3.4 etc)
* Tue Jan 18 2022 Mika Heiskanen <mika.heiskanen@fmi.fi> - 22.1.18-1.fmi
- Added support for type=cnf with stage=N for different phases of configuration file preprocessing
* Thu Dec 16 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.12.16-1.fmi
- Fixed style selection so that any elment, except qid, can be redefined in styles-section
* Wed Dec 15 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.12.15-1.fmi
- Fixed NumberLayer style selection bug (BRAINSTORM-2220)
* Wed Dec  8 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.12.8-1.fmi
- Added unit conversion support for SymbolLayer
* Tue Dec  7 2021 Andris Pavēnis <andris.pavenis@fmi.fi> 21.12.7-1.fmi
- Update to postgresql 13 and gdal 3.3
* Mon Nov 15 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.11.15-2.fmi
- Repackaged due to ABI changes in base grid libraries
* Mon Nov 15 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.11.15-1.fmi
- Map-layer must not show time-dimension in GetCapabilities response (BRAINSTORM-2197)
* Tue Nov 2 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.11.3-1.fmi
- Set valid value in GetCapabilities Last-Modified field (BRAINSTORM-2174)
- Fixed search order of file-path starting with '/' (BRAINSTORM-2193)
* Fri Oct 29 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.10.29-1.fmi
- Repackaged due to ABI changes in base grid libraries
* Wed Oct 27 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.10.27-1.fmi
- GetCapabilities expiration time may be defined in configuration file, default value 60s (BRAINSTORM-2172)
* Mon Oct 25 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.10.25-1.fmi
- Minimum distance and priority for Symbol-,Arrow-,NumberLayer (BRAINSTORM-2182)
* Tue Oct 19 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.10.19-1.fmi
- Use resources directory for common resources (BRAINSTORM-2164)
* Wed Oct 13 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.10.13-1.fmi
- Fixed missing keyword in GetCapabilities response when layout is not flat (BRAINSTORM-2165)
* Mon Oct 11 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.10.11-1.fmi
- Simplified grid storage structures
- Support for finnish road observations (BRAINSTORM-2155)
* Mon Oct  4 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.10.4-1.fmi
- Repackaged due to grid-files ABI changes
* Thu Sep 23 2021 Andris Pavēnis <andris.pavenis@fmi.fi> 21.9.23-1.fmi
- Repackage to prepare for moving libconfig to different directory
* Wed Sep 22 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.9.22-1.fmi
- Must be possible for IsolineLayer to define isolines by defining startvalue, endvalue, interval (BRAINSTORM-2157)
* Wed Sep 15 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.9.15-1.fmi
- Repackaged due to NetCDF related ABI changes in base libraries
* Tue Sep  7 2021 Andris Pavēnis <andris.pavenis@fmi.fi> - 21.9.7-1.fmi
- Repackaged due to dependency changes (libconfig -> libconfig17)
* Wed Sep  1 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.9.1-1.fmi
- Fixed image caching to work again
* Mon Aug 30 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.8.30-1.fmi
- Cache counters added (BRAINSTORM-1005)
* Sat Aug 21 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.8.21-1.fmi
- Repackaged due to LocalTimePool ABI changes
* Thu Aug 19 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.8.19-1.fmi
- Start using local time pool to avoid unnecessary allocations of local_date_time objects (BRAINSTORM-2122)
* Tue Aug 17 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.8.17-1.fmi
- Use the new shutdown API
* Tue Aug  3 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.8.3-1.fmi
- Use boost::atomic_shared_ptr instead of atomic_store/load
* Mon Aug  2 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.8.2-1.fmi
- Repackaged since GeoEngine ABI changed by switching to boost::atomic_shared_ptr
* Tue Jul 27 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.7.27-1.fmi
- Repackaged due to GIS-library changes
* Mon Jul  5 2021 Andris Pavēnis <andris.pavenis@fmi.fi> 21.7.5-1.fmi
- Rebuild after moving DataFilter from obsengine to spine
* Tue Jun 29 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.6.29-2.fmi
- Repackaged since Observation::Engine::Settings ABI changed
* Thu Jun 17 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.6.17-2.fmi
- Fixed GetCapabilities not to return a layer which contains no valid times in the given starttime/endtime interval
* Thu Jun 17 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.6.17-1.fmi
- Fixed endtime handling in GetCapabilities for data with fixed timesteps
* Mon Jun 14 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.6.14-2.fmi
- Fixed GetCapabilities LegendURL to have width and height attributes
* Mon Jun 14 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.6.14-1.fmi
- Fixed LegendGraphic related bugs (BRAINSTORM-2083)
- Added width,height parameters to GetLegendGraphic URL
* Tue Jun  8 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.6.8-2.fmi
- Repackaged due to memory saving ABI changes in base libraries
* Tue Jun 8 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.6.8-1.fmi
- List of intervals in GetCapabilities reponse is made optional (BRAINSTORM-2090)
* Thu Jun  3 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.6.3-1.fmi
- Improved mindistance handling in graticulefill layouts
* Wed Jun 2 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.6.2-1.fmi
- Added support for list of multiple intervals (BRAINSTORM-2079)
* Tue Jun  1 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.6.1-1.fmi
- Repackaged due to grid library ABI changes
* Mon May 31 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.5.31-1.fmi
- Added layout configuration parameter (BRAINSTORM-2076)
* Fri May 28 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.28-2.fmi
- Fixed WMS parameter name to be dim_reference_time instead of plain reference_time in query strings
* Tue May 25 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.25-1.fmi
- Repackaged due to grid-files ABI changes
* Mon May 24 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.24-1.fmi
- Use Roboto as default font for some layers
* Fri May 21 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.21-1.fmi
- Repackaged due to a QEngine API change
* Wed May 19 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.19-1.fmi
- Use FMI hash functions, boost::hash_combine produces too many collisions
* Mon May 17 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.17-2.fmi
- Fixed ArrowLayer exception handling not to dereference uninitialized optional values
* Mon May 17 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.17-1.fmi
- Fixed SymbolLayer to handle lightning coordinates correctly for non geographic CRS queries
* Wed May 12 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.5.12-1.fmi
- Implemented styles-option for symbol,arrow,number,isolabel layers (BRAINSTORM-2057)
* Thu May  6 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.5.6-1.fmi
- Repackaged due to ABI changes in NFmiAzimuthalArea
* Wed May 5 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.5.5-1.fmi
- Fixed manual setting of legend width (BRAINSTORM-1522)
- Now it is also possible to configure fixed width per language
* Tue Apr 27 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.4.27-1.fmi
- Set unique name for reference time layers (BRAINSTORM-1836)
* Thu Apr 15 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.4.15-1.fmi
- Fixed bounding box generation for latlon projections
* Tue Apr 13 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.4.13-1.fmi
- Fixed inheritance of "level" setting in the Properties class
* Thu Apr  1 2021 Pertti Kinnia <pertti.kinnia@fmi.fi> - 21.4.1-1.fmi
- Repackaged due to grid-files API changes
* Mon Mar 22 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.3.22-1.fmi
- Handle invalid coordinates for ice map components, times, tags etc
* Fri Mar 12 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.3.12-1.fmi
- Print apikey on for errorneous requests
* Fri Mar  5 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.3.5-1.fmi
- Small fix to layer handling
* Thu Mar  4 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.3.4-1.fmi
- Merged grid and querydata code and tests
* Wed Mar  3 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.3.3-2.fmi
- Grid-engine may now be disabled
* Wed Mar  3 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.3.3-1.fmi
- Clip IceMapLayer polygons to the image size to prevent problems in high zoom levels
* Fri Feb 26 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.2.26-1.fmi
- Fmi::CoordinateTransformation API changed
* Thu Feb 25 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.2.25-1.fmi
- Added lon_wrap support for data using 0...360 longitudes
* Wed Feb 24 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.2.24-1.fmi
- Fixed to handle missing size settings
* Sat Feb 20 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.2.20-1.fmi
- Fixed undefined behaviour in FrameLayer
* Fri Feb 19 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.2.19-1.fmi
- Enabled GridLayer
* Thu Feb 18 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.2.18-1.fmi
- Repackaged due to newbase ABI changes
* Tue Feb 16 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.2.16-1.fmi
- Fixed GRIB mode GetCapabilities response to handle all analysis times
* Thu Feb 11 2021 Anssi Reponen <anssi.reponen@fmi.fi> - 21.2.11-1.fmi
- Support for layer hierarchy, reference_time, elevation in 
GetCapabilities response (BRAINSTORM-1836,BRAINSTORM-1413,BRAINSTORM-1414),
to see this feature 'newfeature=1' or 'newfearure=2' option must be used in GetCapabilities request
- Fixed attribute name nearestValues to nearestValue in GetCapbilities response
* Wed Jan 27 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.1.27-1.fmi
- Repackaged due to base library ABI changes
* Tue Jan 19 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.1.19-1.fmi
- Repackaged due to base library ABI changes
* Thu Jan 14 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.1.14-1.fmi
- Repackaged smartmet to resolve debuginfo issues
* Tue Jan 12 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.1.12-1.fmi
- Upgraded jsoncpp
* Mon Jan 11 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.1.11-1.fmi
- Repackaged due to grid-files API changes
* Tue Jan  5 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.1.5-1.fmi
- GDAL32 and FMT 7.1.3 upgrades
* Mon Jan  4 2021 Mika Heiskanen <mika.heiskanen@fmi.fi> - 21.1.4-1.fmi
- Upgrade to GDAL 3.2
* Tue Dec 15 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.12.15-1.fmi
- Upgrade to pgdg12
* Thu Dec  3 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.12.3-1.fmi
- Repackaged due to library ABI changes
* Tue Dec  1 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.12.1-1.fmi
- Fixed observation layers not to abort if there are no nearby layers
* Mon Nov 30 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.11.30-1.fmi
- Repackaged due to grid-content library API changes
* Tue Nov 24 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.11.24-1.fmi
- Repackaged due to library ABI changes
* Fri Oct 30 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.30-1.fmi
- Upgrade to FMT 7.1
* Wed Oct 28 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.10.28-1.fmi
- Rebuild due to fmt upgrade
* Fri Oct 23 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.23-1.fmi
- Use new TemplateFormatter API
* Thu Oct 22 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.22-1.fmi
- Updated libconfig requirement
* Thu Oct 15 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.15-1.fmi
- Fixed LocationLayer coordinate clipping to work for metric spatial references
* Fri Oct  9 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.9-1.fmi
- Use a cache for reading all JSON files
* Tue Oct  6 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.6-1.fmi
- Enable sensible relative libconfig include paths
* Thu Oct  1 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.10.1-1.fmi
- Repackaged due to library ABI changes
* Wed Sep 23 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.23-1.fmi
- Use Fmi::Exception instead of Spine::Exception
* Fri Sep 18 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.18-1.fmi
- Repackaged due to library ABI changes
* Tue Sep 15 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.15-1.fmi
- Repackaged due to library ABI changes
* Mon Sep 14 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.14-1.fmi
- Repackaged due to library ABI changes
* Mon Sep  7 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.7-1.fmi
- Repackaged due to library ABI changes
* Wed Sep  2 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.9.1-1.fmi
- Repackaged since Observation::Settings size changed
* Mon Aug 31 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.8.31-1.fmi
- Repackaged due to library ABI changes
* Fri Aug 21 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.8.21-1.fmi
- Upgrade to fmt 6.2
* Tue Aug 18 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.8.18-1.fmi
- Repackaged due to grid library ABI changes
* Fri Aug 14 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.8.14-1.fmi
- Repackaged due to grid library ABI changes
* Tue Aug 11 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.8.11-1.fmi
- Speed improvements
* Fri Jul 24 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.7.24-1.fmi
- System wide known spatial references can now be disabled by default
- Layers can now disable or enable spatial references listed in the main configuration file
* Thu Jul 23 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.7.23-1.fmi
- Precalculate WMS layer projected bboxes for GetCapabilities speedup
* Wed Jul 22 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.7.22-2.fmi
- Avoid unnecessary OGRCoordinateTransformation creation for speed
* Wed Jul 22 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.7.22-1.fmi
- Use GIS-engine for creating coordinate transformations faster
* Tue Jul 21 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.7.21-2.fmi
- Use GIS-engine for creating spatial references faster
* Tue Jul 21 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.7.21-1.fmi
- GetCapabilities speed improvements
- Repackaged due to ObsEngine ABI changes for station searches
* Thu Jul  2 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.7.2-2.fmi
- Fixed PNG settings quality and errorfactor to be of type double instead of int
* Thu Jul  2 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.7.2-1.fmi
- Fixed GetCapabilities to list times with "," separator without a space after the comma
* Mon Jun 29 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.6.29-1.fmi
- Do not draw SymbolLayer symbols if the data value is missing
* Mon Jun 22 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.6.22-1.fmi
- Removed debugging code
* Mon Jun 15 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.6.15-1.fmi
- Renamed .so to enable simultaneous installation of wms and gribwms
* Wed Jun 10 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.6.10-1.fmi
- Rebuilt due to obsengine API change
* Mon Jun  8 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.6.8-1.fmi
- Fixed ArrowLayer not to fetch clipping bbox observations when wanted stations are listed
- Repackaged due to base library changes
* Fri May 15 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.5.15-1.fmi
- Repackaged due to base library changes
* Tue May 12 2020 Anssi Reponen <anssi.reponen@fmi.fi> - 20.5.12-1.fmi
- Observation-engine API changed (BRAINSTORM-1678)
* Thu Apr 30 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.4.30-1.fmi
- Repackaged due to base library API changes
* Sat Apr 18 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.4.18-1.fmi
- Upgraded to Boost 1.69
* Fri Apr  3 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.4.3-1.fmi
- Repackaged due to library API changes
- Avoid recursion in WMS exception handling
* Fri Mar 20 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.3.20-1.fmi
- Do not return 200 OK except for error responses in image format
* Thu Mar  5 2020 Andris Pavenis <andris.pavenis@fmi.fi> - 20.3.5-1.fmi
- Use SmartMet::Spine::makeParameter
* Wed Feb 26 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.2.26-1.fmi
- Fixed IsolabelLayer type to be a querydata-layer for WMS requests
* Tue Feb 25 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.2.25-1.fmi
- Repackaged due to base library API changes
- Fixed level-setting to work for isoline/isoband layers
* Fri Feb 21 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.2.21-1.fmi
- Upgrade to GDAL 3.0
* Thu Feb 20 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.2.20-1.fmi
- GRIB GetCapabilities response now depends on the used parameters
- Added print_params query option
* Wed Feb 19 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.2.19-1.fmi
- Improved GetCapabilities responses in GRIB mode
* Sun Feb  9 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.2.9-1.fmi
- Repackaged due to delfoi/obsengine changes
* Fri Feb  7 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.2.7-1.fmi
- Repackaged since Spine::Station API changed due to POD member initializations
* Tue Feb  4 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.2.4-1.fmi
- Added IsolabelLayer
* Wed Jan 29 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.1.29-1.fmi
- Repackaged due to base library API changes
* Tue Jan 21 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.1.21-1.fmi
- Repackaged due to grid-content and grid-engine API changes
* Thu Jan 16 2020 Mika Heiskanen <mika.heiskanen@fmi.fi> - 20.1.16-1.fmi
- Repackaged due to base library API changes
* Tue Jan 14 2020 Anssi Reponen <anssi.reponen@fmi.fi> - 20.01.14-1.fmi
- Support added for starttime/endtime parameters in GetCapabilities-request 
in order to restrict valid time period in output document (BRAINSTORM-1744)
* Fri Dec 27 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.12.27-1.fmi
- Prevent crashes if sampling is requested for observations in isoband/isoline layers
* Fri Dec 13 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.12.13-1.fmi
- Upgrade to GDAL 3.0
* Wed Dec 11 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.12.11-1.fmi
- Fixed handling of "{name}.raw" parameters
* Wed Dec  4 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.12.4-1.fmi
- Added more error checks
* Fri Nov 22 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.11.22-1.fmi
- Repackaged due to API changes in grid-content library
* Wed Nov 20 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.11.20-1.fmi
- Repackaged due to newbase/spine ABI changes
* Thu Nov  7 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.11.7-1.fmi
- Minor fixes
* Thu Oct 31 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.10.31-1.fmi
- Rebuilt due to newbase API/ABI changes
* Wed Oct 30 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.10.30-1.fmi
- Full recompile of GRIB server components
* Wed Oct 23 2019 Anssi Reponen <anssi.reponen@fmi.fi> - 19.10.23-1.fmi
- If multiple layers is given in WMS LAYERS-option they are combined together (BRAINSTORM-1059)
* Tue Oct  8 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.10.8-1.fmi
- Fixed arrow layer not to correct U/V components anymore, qengine handles it
* Tue Oct  1 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.10.1-1.fmi
- Repackaged due to SmartMet library ABI changes
* Thu Sep 26 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.9.26-1.fmi
- Repackaged due to ABI changes
* Tue Sep 17 2019  Anssi Reponen <anssi.reponen@fmi.fi> - 19.9.17-1.fmi
- NetAtmo and RoadCloud test cases updated because mid-parameter is no more supported,
but parameter name must be used instead (Related to BRAINSTORM-1673)
* Thu Sep 12 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.9.12-1.fmi
- Fixed WMSLayer destructor to be virtual to avoid memory problems
* Wed Aug 28 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.8.28-1.fmi
- Repackaged since Spine::Location ABI changed
* Fri Jun 14 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.6.14-1.fmi
- Fixed intersection code to check for empty output
* Wed Jun  5 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.6.5-1.fmi
- Do not print a stack trace for invalid time requests to reduce log sizes
* Tue Jun  4 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.6.4-1.fmi
- Added minvalues setting to symbol, number and arrow layers to require a sufficient number of valid values
* Wed May 29 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.5.29-1.fmi
- Changed to handle altered MetaData class from Gis-engine
* Mon May 6 2019 Anssi Reponen <anssi.reponen@fmi.fi> - 19.5.6-1.fmi
- Added a proper error message for missing legend template files (BRAINSTORM-1526)
* Tue Apr 30 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.4.30-2.fmi
- Remove display=none views and layers from SVG output if optimizesize=1 is set
* Tue Apr 30 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.4.30-1.fmi
- Option quiet=1|true disables stack trace printing
- Modified illegal input tests to use quiet=1 to keep test output simple
* Tue Apr 23 2019 Anssi Reponen <anssi.reponen@fmi.fi> - 19.4.23-1.fmi
- Language support for automatically generated legends (BRAINSTORM-1523)
- Support for mobile and external observations (BRAINSTORM-1420)
* Fri Apr 12 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.4.12-1.fmi
- Fixed MapLayer hash calculation to include querydata hash value if styles are used
* Fri Mar 29 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.3.29-1.fmi
- Fixed WMS exceptions not to return 304/200 responses which might be cached
* Thu Feb 21 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.2.22-1.fmi
- Fixed ArrowLayer southflop setting to work
- Added ArrowLayer flip and northflop settings
- Added unit_conversion settings
* Thu Feb 21 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.2.21-1.fmi
- Added minarea setting for IsobandLayer and IsolineLayer
* Wed Feb 20 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.2.20-1.fmi
- Added direct translation support for isoband labels
* Tue Feb 19 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.2.19-1.fmi
- Always return ETag unless it is invalid
* Mon Feb 18 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.2.18-1.fmi
- Print URI and client IP on WMS exceptions to the console
* Fri Feb 15 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.2.15-1.fmi
- Print stack trace to console for WMS exceptions too
* Thu Feb 14 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.2.14-1.fmi
- Added client IP to exception reports
* Tue Feb 12 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.2.12-1.fmi
- Added extrapolation-setting for IsoLineLayer and IsoBandLayer
* Thu Feb  7 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.2.7-1.fmi
- Fixed etag-based caching
* Thu Jan 31 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.1.31-1.fmi
- Added possibility to style map layers based on forecast values
* Mon Jan 14 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.1.14-1.fmi
- Fixed ArrowLayer to handle missing values properly
* Thu Jan 10 2019 Mika Heiskanen <mika.heiskanen@fmi.fi> - 19.1.10-1.fmi
- Fixed GetLegendGraphic not to crash if the style option is not given
* Thu Dec 13 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.12.13-1.fmi
- Continue GetCapabilities generation even if bbox info is not available for some configured EPSG
* Fri Nov 23 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.11.23-1.fmi
- Fixed handling of observations
* Wed Nov 21 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.11.21-1.fmi
- Minor const correctness fix
* Fri Nov 16 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.11.16-1.fmi
- Fixed intersections to inherit the producer name instead of the data so that landscaped parameters can be handled too
* Mon Nov 12 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.11.12-2.fmi
- Added tz setting for all layers, which affects how "time" (not origintime) is parsed
* Mon Nov 12 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.11.12-1.fmi
- Refactored TemplateFactory into macgyver library
* Fri Nov  9 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.11.9-1.fmi
- GetCapabilities update loop will now warn only once per file to avoid flooding the logs
* Sat Sep 29 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.9.29-1.fmi
- Upgrade to latest fmt
* Thu Sep 27 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.9.27-1.fmi
- WIDTH- and HEIGHT-parameters, when present, determine the size of 
Exception-picture (when EXCEPTIONS=INIMAGE)
* Wed Sep 26 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.9.26-1.fmi
- Handling of WMS's optional EXCEPTIONS-parameter added (BRAINSTORM-1344)
- In addition to xml-, and json-formats, it is now possible to get all exceptions also in picture formats (svg,png,pdf)
* Thu Sep 20 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.9.20-1.fmi
- Added handling of new optional product attribute 'disable_wms_time_dimension'
* Tue Sep 11 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.9.11-1.fmi
- Fixed IceMapLayer hash_value calculations
- Silenced some CodeChecker warnings
* Mon Sep 10 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.9.10-1.fmi
- Enabled JSON output for GetCapabilities and exceptions
* Sun Sep  9 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.9.9-1.fmi
- Fixed derived class destructors to be virtual
* Thu Aug 30 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.30-1.fmi
- Silenced CodeChecker warnings
* Tue Aug 28 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.8.28-1.fmi
- Oracle parameter names in test/cnf/observation.conf file made uppercase (BRAINSTORM-1156)
* Wed Aug 22 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.8.22-2.fmi
- Fixed handling of symbols and symbol groups in GetLegendGraphic response (BRAINSTORM-1279)
- New symbols taken in use for precipitation form
* Thu Aug 16 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.8.16-1.fmi
- Improved iceegg creation algorithm (BRAINSTORM-1266)
- Fixed (potential) memory leak in FrameLayer
* Wed Aug 15 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.15-2.fmi
- Use only one TemplateFactory object, WMSGetCapabilities is now plain namespace instead of an object
* Wed Aug 15 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.15-1.fmi
- Refactored code
* Wed Aug  8 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.8-1.fmi
- Silenced several CodeChecker warnings
- Fixed CTTP2 template cache, it did not cache anything
* Fri Aug  3 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.3-1.fmi
- The SVG precision of isoband, map etc layers is now configurable
* Thu Aug  2 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.2-2.fmi
- Changed default resolution to 0.3 decimals (was 1)
* Thu Aug  2 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.2-1.fmi
- Fixed a potential crash if authentication engine is not available
* Wed Aug  1 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.8.1-1.fmi
- Use C++11 for-loops instead of BOOST_FOREACH
* Thu Jul 26 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.7.26-1.fmi
- Use Spine::JsonCache to avoid parsing WMS layer files repeatedly
* Wed Jul 18 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.7.18-1.fmi
- Fixed observation layers not to be cached
* Wed Jul  4 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.7.4-1.fmi
- Fixed a memory leak in WMS legend generation
* Wed Jun 13 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.6.13-1.fmi
- Support for WMS STYLES added
* Mon Jun 11 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.6.11-1.fmi
- Added a safety check against requests with sub minute intervals, which are not supported yet
* Wed Jun  6 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.6.6-2.fmi
- Added a safety check to layer namespace generation
* Wed Jun  6 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.6.6-1.fmi
- Reduced size of GetCapabilities by placing xlink schema in the document namespace
* Sun Jun  3 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.6.3-1.fmi
- Fixed GetCapabilities not to abort if POST online_resource is undefined and a protocol change is required
* Thu May 31 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.31-3.fmi
- Added origintime option
* Thu May 31 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.31-2.fmi
- Absolute CSS paths are now relative to WMS root directory
* Thu May 31 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.31-1.fmi
- Added setting wms.disable_updates to disable capability updates
- Added setting wms.update_interval with default value 5 seconds
* Mon May 28 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.28-1.fmi
- XMLESCAPE cannot handle undefined strings, added if's to the GetCapabilities template
* Mon May 14 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.14-2.fmi
- Added a default margin setting for WMS layers
* Mon May 14 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.14-1.fmi
- Added Layer margins to Positions to fix clipping of arrows, symbols and layers
* Fri May 11 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.11-1.fmi
- Isolines and isobands will now be assigned qid:s automatically if not set
* Wed May  9 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.9-1.fmi
- Fixed heatmaps to generate, the point querydata test added earlier broke them
* Thu May  3 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.3-2.fmi
- Error if isobands or isolines are attempted from point querydata
- Added X-WMS-Exception and X-WMS-Error headers to WMS error responses
* Thu May  3 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.3-1.fmi
- Fixed WMS reponse codes for errors not to be 200 OK to prevent caching
* Thu May  3 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.5.3-1.fmi
- Moved common legend template-directory to wms-root directory (from <customer>-directory)
- Fixed LegendGraphics bugs: BRAINSTORM-1129, BRAINSTORM-1134
* Wed May  2 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.5.2-1.fmi
- Added png settings for controlling color reduction
* Wed Apr 25 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.25-1.fmi
- Added possibility to pass CSS via query string
* Wed Apr 18 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.18-1.fmi
- Added XMLESCAPE calls for GetCapabilities titles, abstracts etc
* Fri Apr 13 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.13-1.fmi
- New query string overrides for filters, patterns, markers and gradients
* Wed Apr 11 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.11-1.fmi
- Added handling of WindUMS and WindVMS as meta parameters
* Tue Apr 10 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.10-1.fmi
- Check whether LAYERS is set before authenticating to prevent crashes
* Mon Apr  9 2018 Pertti Kinnia <pertti.kinnia@fmi.fi> - 18.4.9-1.fmi
- Fixed crash with heatmap when no flashes were found
* Sat Apr  7 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.7-2.fmi
- Upgrade to boost 1.66
* Sat Apr  7 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.7-1.fmi
- Added possibility to define symbols to be used via the query string
* Fri Apr  6 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.6-1.fmi
- Fixed wind direction handling in ArrowLayer to use output CRS instead of data CRS
- ArrowLayer now supports relative_uv setting if drawn from U/V components
* Tue Apr  3 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.4.3-1.fmi
- Added ArrowLayer setting minrotationspeed to disable rotation of variable wind symbols
* Wed Mar 21 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.21-1.fmi
- SmartMetCache ABI changed
* Tue Mar 20 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.20-1.fmi
- Full recompile of all server plugins
* Mon Mar 19 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.19-1.fmi
- Removed obsolete call to Observation::Engine::setGeonames
* Sat Mar 17 2018 Anssi Reponen <anssi.reponen@fmi.fi> - 18.3.17-1.fmi
- Fixed text layout inside iceegg
- Fixed LegendGraphics parsing when there is no reference to external json/css files in product file
- Added heatmap support for lightning data
* Sat Mar 10 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.10-1.fmi
- Added support for formatting times in TimeLayer by libfmt
* Fri Mar  9 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.9-1.fmi
- Use macgyver time to string conversions to avoid locale locks
* Thu Mar  1 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.1-3.fmi
- TimeLayer formatter can now be either boost or strftime
* Thu Mar  1 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.1-2.fmi
- Fixed station layout to work for forecasts too by setting feature_code to SYNOP
* Thu Mar  1 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.3.1-1.fmi
- GetLegend expiration time is now configurable
* Wed Feb 28 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.28-1.fmi
- Added station layout
- Modified Positions to return dx,dy adjustments to objects attached to individual coordinates
- Support station layout for numbers, symbols and arrows
* Tue Feb 27 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.27-2.fmi
- Individual latlon locations can now be shifted with dx/dy attributes
* Tue Feb 27 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.27-1.fmi
- Added support for meta parameters in isoband, isoline, symbol and number layers
* Mon Feb 26 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.26-1.fmi
- Fixed fill attribute IRIs to work
* Mon Feb 19 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.19-1.fmi
- shutdown is now much faster
* Mon Feb 12 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.12-1.fmi
- Restored validtime as the default value for TimeLayer timestamp
* Fri Feb  9 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.2.9-1.fmi
- Repackaged due to TimeZones API change
* Wed Jan 31 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.1.31-1.fmi
- Fixed wms.quiet option to work
* Tue Jan 23 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.1.23-1.fmi
- Added new time layer formatting options
* Thu Jan 18 2018 Mika Heiskanen <mika.heiskanen@fmi.fi> - 18.1.18-1.fmi
- Allow plain map layers in WMS requests
* Wed Dec 13 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.12.13-1.fmi
- Removed forgotten debugging code from NumberLayer
* Tue Dec 12 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.12.12-1.fmi
- Fixed code to allow both double and string fmisids
* Fri Dec  1 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.12.1-1.fmi
- Return updated expiration times for etag responses (BRAINSTORM-1000)
* Wed Nov 29 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.11.29-1.fmi
- Improved expiration time estimates for layers using querydata
* Mon Nov 27 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.11.27-1.fmi
- Ice egg layer functionality added
- Symbol layer for 'strips and patches' added into product files
- Typos corrected, legend layout fine-tuned
* Wed Nov 22 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.11.22-1.fmi
- Fixed GeoJSON winding rule to be CCW for shells and CW for holes
* Fri Nov 17 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.11.17-1.fmi
- New 'wms.get_legend_graphic.symbols_to_ignore' parameter added to configuration file: you can define 
list of symbols that are not shown in GetLegendGraphic-response (e.g. fmi_logo)
- New and modified product files, legend layers, patterns, symbols. Some product and layer files renamed
* Tue Nov 14 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.11.14-1.fmi
- BRAINSTORM-959: GetLegendGraphic doesnt use ctpp2-templates any more
- BRAINSTORM-980: WMS-plugin reports to standard output when it notices that product-file has been modified
- Product files, symbols, filters, patterns updated
- PostGIS metadata query interval can now be schema-specific: 'postgis-layer' entry in configuration file can be a list
- Handling of text-field added to IceMapLayer
- Added map number to icemap
* Thu Nov 9 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.11.9-1.fmi
- Fixed metadata update interval bug
* Wed Nov  1 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.11.1-1.fmi
- Rebuilt due to dependency updates
* Tue Oct 31 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.10.31-1.fmi
- icemap product files updated
- traffic restrictions table implemented
- BRAINSTORM-976: metadata query interval made configurable. Additionally 
if PostGISLayer is of type icemap, the existence of new icemaps can be checked 
from database before metadata is updated
* Mon Oct 23 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.10.23-1.fmi
- Allow placing more layer data into the defs-section to enable more sharing
* Thu Oct 19 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.10.19-1.fmi
- Added checks against duplicate qid-values.
* Tue Oct 17 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.10.16-2.fmi
- Allow application/pdf requests
* Mon Oct 16 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.10.16-1.fmi
- product files updated
- handling of sublayers of PostGISLayer corrected
- GetCapabilities geographic bounding box longitudes are now forced to range -180...180
* Thu Oct 12 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.10.12-1.fmi
- Icemap-related changes:
- changes are based on two Agile Jira-issues: VANADIS-376,COICESERV-36 
- new layer, FrameLayer, added for a frame (and scale) around the map
- WMS now supports application/pdf-documents
- longitude, latitude attribute added to TagLayer, TimeLayer to express location on map
- new icemap-products, patterns, symbols, filters added
* Wed Sep 27 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.9.27-2.fmi
- Fixed GetLegendGraphic to use unique IDs in case there are two or more isoband layers
* Wed Sep 27 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.9.27-1.fmi
- Changed variable name obsengine_disable to observation_disabled as in Timeseries-plugin
* Mon Sep 25 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.9.25-2.fmi
- Allow any time in WMS requests inside the range of times listed in GetCapabilities
* Mon Sep 25 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.9.25-1.fmi
- Encode lolimit and hilimit with null in GeoJSON, infinities are not valid in JSON
- Added configurability for GetLegendGraphic-response: Parameter name, unit and layout of output document can be configured (BRAINSTORM-922)
* Wed Sep 20 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.9.20-1.fmi
- Output lolimit and hilimit to geojson even if +-inf
* Thu Sep 14 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.9.14-1.fmi
- Added configurability for GetLegendGraphic-response:
Parameter name, unit and layout of output document can be configured (see. BRAINSTORM-922)
* Tue Sep 12 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.9.12-1.fmi
- Using new contouring API which does not care if crs=data is used.
* Fri Sep  8 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.9.8-1.fmi
- Allow projection settings to be missing in WMS product configuration files
- Improved query string handling via fixes to Spine
* Thu Sep  7 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.9.7-1.fmi
- Fixed polygon intersections to use the requested spatial references
* Mon Sep  4 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.9.4-1.fmi
- Using request's host and apikey when generating online resource urls for GetCapabilities response
* Thu Aug 31 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.31-1.fmi
- Fixed handling of invalid CRS requests to return the correct WMS exception report
* Tue Aug 29 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.8.29-1.fmi
- Size of returned map for GetLegendGraphic request is calculated automatically (fixed size was used before).
  When WIDTH, HEIGHT request parameters are present they override automatically calculated values. 
* Mon Aug 28 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.28-1.fmi
- Upgrade to boost 1.65
* Mon Aug 21 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.21-1.fmi
- Fixed observation arrows and symbols to work for non geographic references
* Fri Aug 18 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.18-1.fmi
- Plain ETag response code to frontend is now 204 no content
- Supported spatial references are now listed in the configuration file
- Added CRS:84, CRS:27, CRS:83 support
- Added local references CRS::SmartMetScandinavia and CRS:SmartMetEurope
* Mon Aug  7 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.7-1.fmi
- WMS exceptions are now more detailed if the debug option is set
- Rewrote WMS error messages to be more detailed
* Thu Aug  3 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.3-2.fmi
- urlencode layer names. In particular ':' should be encoded.
* Thu Aug  3 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.3-1.fmi
- Do not cache CTPP::CDT objects at all, it is not thread safe
* Wed Aug  2 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.1-2.fmi
- Fixed hostname generation to include the http protocol
* Tue Aug  1 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.8.1-1.fmi
- CTPP2 downgrade forced recompile
- Changed to using a shared pointer instead of optional for CTPP::CDT objects
* Mon Jul 31 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.7.31-1.fmi
- Rewrote GetCapabilities template and respective code to cover the full XML schema with matching names
- Added namespace attribute to WMS GetCapabilities queries
* Mon Jul 17 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.7.17-2.fmi
- Fixed error messages for partial projection descriptions
* Mon Jul 17 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.7.17-1.fmi
- Added electronic_mail_address GetCapabilities configuration variable
- Fixed GetCapabilities Style section to validate - name and title are obligatory
* Tue Jun 20 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.6.20-1.fmi
- Use layer customer instead of default customer in wms-query
* Mon Jun 19 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.6.19-2.fmi
- Fixed GetCapabilities-response
* Mon Jun 19 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.6.19-1.fmi
- Handling of GetLegendGraphic message added (BRAINSTORM-895)
- testcases updated
* Wed May 31 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.5.31-1.fmi
- JSON references and includes can now be replaced from query strings
* Mon May  29 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.5.29-1.fmi
- LegendURL support added to GetCapabilities response (BRAINSTORM-895)
- GetCapabilities response message made more configurable (BRAINSTORM-870)
* Fri May  5 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.5.5-1.fmi
- http/https scheme selection based on X-Forwarded-Proto header; STU-5084
- GetMap and GetCapabilities keywords are now case insensitive
* Fri Apr 28 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.28-1.fmi
- Avoid reprojections once sampling has been done
- Prevent crash if TimeLayer origintime is desired when no querydata has been specified
* Mon Apr 24 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.24-1.fmi
- Fixed GeoJSON templates to omit quotes around the coordinates
* Thu Apr 20 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.4.20-1.fmi
- WMS acceps now observation-queries (BRAINSTORM-865)
- Some fields in GetCapabilities-response is made optional (BRAINSTORM-869)
* Wed Apr 12 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.12-1.fmi
- Bug fix: if crs=data, use geographic bounding box for latlon projections
* Tue Apr 11 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.4.11-1.fmi
- Variable name in template file corrected
* Mon Apr 10 2017 Anssi Reponen <anssi.reponen@fmi.fi> - 17.4.10-3.fmi
- Hardcoded values in GetCapabilities-response template file removed and moved into configuration file
* Mon Apr 10 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.10-2.fmi
- Added rawkml and rawgeojson templates which omit presentation attributes
* Mon Apr 10 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.10-1.fmi
- Added detection of global data that needs wraparound when contouring
* Sat Apr  8 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.8-1.fmi
- Simplified error handling
* Fri Apr  7 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.7-1.fmi
- Bug fix to symbol layer, required obs. parameter names was counted incorrectly
* Mon Apr  3 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.4.3-1.fmi
- Added CORS headers to all responses
- Modifications due to observation engine API changes:
  redundant parameter in values-function removed,
  redundant Engine's Interface base class removed
* Wed Mar 29 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.29-3.fmi
- Added a lines-setting to PostGISLayer to enable polyline-type clipping
* Wed Mar 29 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.29-2.fmi
- scale attribute is now appended into transform attributes in number, symbol and arrow layers
* Wed Mar 29 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.29-1.fmi
- KML and GeoJSON output now includes presentation attributes
* Thu Mar 16 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.16-1.fmi
- Added WKTLayer
* Wed Mar 15 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.15-3.fmi
- Fixed ArrowLayer not to require a speed parameter
* Wed Mar 15 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.15-2.fmi
- Recompiled since Spine::Exception changed
* Wed Mar 15 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.15-1.fmi
- Crash fix: added anonymous namespaces to protect similarly named structs
* Tue Mar 14 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.14-1.fmi
- Switched to using macgyver StringConversion tools
* Mon Mar 13 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.13-1.fmi
- Added GeoJSON support
- Added KML support
* Thu Mar  9 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.3.9-1.fmi
- Added support for observations
- Added support for margins
- Added support for adding a clipping path to layers
- Fixed isoline clipping by shapes
- Added support for filtering observations by other observations
* Sun Feb 12 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.2.12-1.fmi
- Added obsengine_disabled option with default = false
- Added possibility to package the plugin without the observation engine
* Sat Feb 11 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.2.11-1.fmi
- Repackaged due to newbase API change
* Sat Feb  4 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.2.4-1.fmi
- root and wms.root are now required settings
* Wed Feb  1 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.2.1-1.fmi
- Updated apikey handling
* Sat Jan 28 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.1.28-1.fmi
- Switched to using the new type of NFmiQueryData lonlon-cache
* Wed Jan 18 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.1.18-1.fmi
- Upgrade from cppformat-library to fmt
* Thu Jan  5 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.1.5-1.fmi
- Fixed WMS plugin to report that STYLES parameter is missing, not STYLE
* Wed Jan  4 2017 Mika Heiskanen <mika.heiskanen@fmi.fi> - 17.1.4-1.fmi
- Changed to use renamed SmartMet base libraries
* Wed Nov 30 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.11.30-1.fmi
- Using test databases in test configuration
- No installation for configuration
* Tue Nov 29 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.11.29-1.fmi
- Recompiled due to spine API changes
* Tue Nov  1 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.11.1-1.fmi
- Namespace changed
- Authentication can now be disabled by setting authenticate=false
* Wed Sep 28 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.9.28-1.fmi
- Disabled the Inspire extension until the XML validates
- Initialize WMSLayer coordinates properly in the constructor
* Tue Sep 27 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.9.27-1.fmi
- Fixed handling of supported WMS versions
* Fri Sep 23 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.9.23-1.fmi
- Setting a zero or negative resolution now disables sampling, this enables disabling sampling via a query string
* Wed Sep 21 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.9.21-1.fmi
- IceMapLayer refactored: IceMapLayerHandler class removed and functionality moved to IceMapLayer class. Layer properties modified/unified and configuration files updated accordingly (JSON Reference document updated as well).
* Tue Sep 13 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.9.13-1.fmi
- Code modified bacause of Contour-engine API changes: vector of isolines/isobands queried at once instead of only one isoline/isoband
* Tue Sep 13 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.9.13-1.fmi
- Added parameter value checkings for "type","width" and "height".
* Tue Sep  6 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.9.6-1.fmi
- New exception handler
- dali configuration file in test directory corrected dali/test/dali.conf
- 'true' replaced with 1 when assigning into CTPP::CDT map
- Support for Inspire extended capabilities added (BRAINSTORM-700)
- Refactoring: wms-related stuff in Config.cpp moved to WMSConfig.cpp, naming and structure of wms-parameters in configuration file changed
* Tue Aug 30 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.8.30-1.fmi
- Base class API change
- Use response code 400 instead of 503
* Mon Aug 15 2016 Markku Koskela <markku.koskela@fmi.fi> - 16.8.15-1.fmi
- The init(),shutdown() and requestHandler() methods are now protected methods
- The requestHandler() method is called from the callRequestHandler() method
* Wed Jun 29 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.6.29-1.fmi
- QEngine API changed
* Tue Jun 14 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.6.14-1.fmi
- Full recompile
* Thu Jun  2 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.6.2-1.fmi
- Full recompile
* Wed Jun  1 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.6.1-1.fmi
- Added graceful shutdown
* Tue May 17 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.5.17-1.fmi
- Fixed unhelpful accessors
- No longer doing double GetCapabilities - update
* Mon May 16 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.5.16-1.fmi
- Replaced TimeZoneFactory with TimeZones
* Wed May 11 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.5.11-1.fmi
- Avoid string streams for speed
- TagLayer cdata now supports translations
* Wed Apr 20 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.4.20-1.fmi
- Added "quiet" konfiguration option to be able to silence warnings during tests. Default = false.
- Built against new Contour-Engine
- AuthEngine support
* Tue Apr 19 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.4.19-1.fmi
- Allow a missing time setting if time is not needed in the result
* Mon Apr 18 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.4.18-3.fmi
- Added catch-guard to GIS engine metadata retrieval
* Mon Apr 18 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.4.18-2.fmi
- Upgraded to the latest jsoncpp with UInt64 changes
* Mon Apr 18 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.4.18-1.fmi
- Upgraded to cppformat 2.0
* Thu Mar 31 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.3.31-1.fmi
- Fixed segfault issue in shape handling
* Mon Mar  7 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.3.7-2.fmi
- Permit negative dx,dy offsets for most layout algorithms
* Mon Mar  7 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.3.7-1.fmi
- Added dx,dy offsetting support for all label/symbol layout algorithms
* Fri Mar  4 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.3.4-1.fmi
- Added cppformat dependencies
- Added layout=keyword option to position generation
- Added layout=latlon option to position generation
* Thu Feb 11 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.2.11-1.fmi
- Fixed WindRoseLayer not to crash if a station has no observations, the station is silently skipped
* Tue Feb  9 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.2.9-1.fmi
- Rebuilt against the new TimeSeries::Value definition
* Mon Feb  8 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.2.8-2.fmi
- Better fix for segfault issue
* Mon Feb  8 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.2.8-1.fmi
- Fixed segfault issue in WindRoseLayer
* Thu Feb  4 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.2.4-1.fmi
- Fixed parameter setting in NumberLayer to be done after the positions are generated
* Tue Feb  2 2016 Tuomo Lauri <tuomo.lauri@fmi.fi> - 16.2.2-1.fmi
- Missingvalue is now deprecated in Q-Engine calls
* Fri Jan 29 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.1.29-1.fmi
- Added possibility to move numbers and symbols based on a direction parameter
- Added graticulefill layout for positions
* Tue Jan 26 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.1.26-1.fmi
- Fixed pixel to latlon conversion in Positions calculations
* Sat Jan 23 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.1.23-1.fmi
- Fmi::TimeZoneFactory API changed
* Wed Jan 20 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.1.20-1.fmi
- Added graticule support for position generation, mostly indended for symbols
* Tue Jan 19 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.1.19-1.fmi
- Added support for U- and V-components to ArrowLayer
- Explicit infinity checking no longer required, it is done by macgyver parsers
* Mon Jan 18 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.1.18-2.fmi
- Throw if bbox contains infinities
* Mon Jan 18 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.1.18-1.fmi
- newbase API changed, full recompile
* Thu Jan 14 2016 Mika Heiskanen <mika.heiskanen@fmi.fi> - 16.1.14-1.fmi
- Draw coordinate grid fully without clipping it, clip it using SVG for better speed
* Mon Dec 21 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.12.21-1.fmi
- WMS GetCapablities update loop was missing exception handling
* Mon Dec 14 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.12.14-1.fmi
- Added multiplier and offset to ArrowLayer to enable knots in speed selection
- Added southflop option to enable flopping wind barbs in the southern hemisphere
- Enabled aviation chart numbers by adding plusprefix and minusprefix attributes for labels
- Symbol, filter, marker etc modification time is now included in the ETag.
- Symbols, numbers and arrows can now be placed at querydata points
- WMS refactoring: time_column no longer required in PostGIS - layers
- Icemap is now its own dedicated layer
* Thu Dec  3 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.12.3-1.fmi
- New Icemap functionality in PostGisLayer
* Wed Nov 18 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.11.18-1.fmi
- SmartMetPlugin now receives a const HTTP Request
* Tue Nov 10 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.11.10-2.fmi
- Avoid timezone locks by avoiding unnecessary conversions from ptime to NFmiMetTime in loops
* Tue Nov 10 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.11.10-1.fmi
- Avoid string streams to avoid global std::locale locks
* Fri Nov  6 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.11.6-1.fmi
- Removed IceLayer, same functionality can now be achieved using PostGISLayer
- Added optional time truncation to PostGISLayer
* Wed Nov  4 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.11.4-1.fmi
- Using Fmi::to_string instead of WMS::to_string to avoid std::locale locks
* Wed Oct 28 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.10.28-1.fmi
- Added safety checks against deleted files/dirs when scanning WMS directories
* Mon Oct 26 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.10.26-1.fmi
- Added proper debuginfo packaging
- Removed printouts when WMS layer is not available in certain projections
* Mon Oct 12 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.10.12-1.fmi
- Now setting CORS headers to succesful responses
- Fix segfault by checking symbol is defined before dereferencing it
* Tue Sep 29 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.9.29-1.fmi
- Samping improvements
- Fixed WMS GetCapabilities times
* Mon Sep 28 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.9.28-1.fmi
- Resampling now uses the projection bounding box instead of corner coordinates
* Thu Sep 24 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.9.24-1.fmi
- Improved WMS bounding box calculations
* Fri Aug 28 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.28-1.fmi
- Allow parameter not to be set in intersections, and just do nothing
* Mon Aug 24 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.24-1.fmi
- Recompiled due to Convenience.h API changes
* Fri Aug 21 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.8.21-1.fmi
- Fixed segfault issue in WMSGetMap
* Thu Aug 20 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.8.20-1.fmi
- Implemented PostGIS WMS layer
* Tue Aug 18 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.18-1.fmi
- Use time formatters from macgyver to avoid global locks from sstreams
* Mon Aug 17 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.17-1.fmi
- Use -fno-omit-frame-pointer to improve perf use
* Fri Aug 14 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.8.14-1.fmi
- Recompiled due to string formatting changes
* Thu Jul 23 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.7.23-1.fmi
- Improved handling of arrows, symbols and numbers for geographic references
* Wed Jul 22 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.7.22-1.fmi
- Added intersections with isobands for arrows, symbols and numbers
* Tue Jul 21 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.7.21-1.fmi
- Fixed ArrowLayer, SymbolLayer and NumberLayer to work for geographic projections
* Fri Jun 26 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.6.26-1.fmi
- Recompiled to get case insensitive JSON expansion from query strings
- SymbolLayer now supports symbol scaling
- SymbolLayer now supports metaparameters such as weathersymbol
* Tue Jun 23 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.6.23-1.fmi
- Location API changed and forced a recompile
* Tue May 12 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.5.12-1.fmi
- Updated to use shared dem & land cover data from geoengine
* Wed Apr 29 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.4.29-1.fmi
- Added server thread pool deduction
- Fixed WindRoseLayer data validity checks
- Added lake corrections to landscape interpolation
* Fri Apr 24 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.4.24-1.fmi
- Pass the set timezone from WindRoseLayer to obsengine
* Tue Apr 14 2015 Santeri Oksman <santeri.oksman@fmi.fi> - 15.4.14-1.fmi
- Rebuild
* Mon Apr 13 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.4.13-1.fmi
- No supporting frontend cache also in dali queries
* Thu Apr  9 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.4.9-1.fmi
- newbase API changed
* Wed Apr  8 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.4.8-1.fmi
- Implemented frontend cache support for WMS queries
* Fri Mar  6 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.3.6-2.fmi
- Reverted getCapabilities axis ordering
* Fri Mar  6 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.3.6-1.fmi
- Fixed getCapabilities Content-Type and simplified MIME handling
* Tue Mar  3 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.3.3-2.fmi
- Fixed bug in GetCapabilities coordinates generation
* Tue Mar  3 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.3.3-1.fmi
- Now automatically updating GetCapabilities info from WMS directory
* Thu Feb 26 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.2.26-1.fmi
- Fixed GetCapabilities schema
* Wed Feb 25 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.2.25-1.fmi
- Fixed WMS GetCapabilities GetMap-URI
- WMS product definition directory structure is now recursive (BRAINSTORM-426)
- Added intersect property for isolines and isobands to enable clipping them by isobands of other parameters
- Added isoband.inside, isoband.outside, isoline.inside and isoline.outside to clip contours by maps
* Tue Feb 24 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.2.24-1.fmi
- Recompiled due to changes in newbase linkage
* Mon Feb 23 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.2.23-1.fmi
- Fixed bug in projection axis ordering
- Fixed GetCapabilities BoundingBox attributes
- Added development configuration file
- Added more supported EPSGs for WMS
* Fri Feb 20 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.2.20-1.fmi
- WMS::GetCapabilities response corrected
* Mon Feb 16 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.2.16-1.fmi
- Now using memory-filesystem cache
- allow overriding everything in the product JSON from query string
- disable_format and enable_format are now named disable and enable
- image format is now selected with "type" instead of format (except for WMS)
- changed how crs, bboxcrs, xsize, ysize and bbox are passed from WMS to Dali
* Wed Jan 28 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.1.28-1.fmi
- Fixed error in GetCapabilities message generation
* Mon Jan 26 2015 Mika Heiskanen <mika.heiskanen@fmi.fi> - 15.1.26-1.fmi
- Round symbol coordinates in LocationLayer to integers, full precision is unnecessary
- Added caching of rendered images
* Tue Jan 20 2015 Tuomo Lauri <tuomo.lauri@fmi.fi> - 15.1.20-1.fmi
- WMS file scanner now skips failed product definitions
* Thu Dec 18 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.12.18-2.fmi
- Fixed WMS filename validator
* Thu Dec 18 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.12.18-1.fmi
- WMS will no longer read backup files, files not ending with ".json" etc
* Wed Dec 17 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.12.17-1.fmi
- Added WindRoseLayer
* Wed Dec 10 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.12.10-1.fmi
- Disable SVG size limits in librsvg
* Mon Dec  8 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.12.8-1.fmi
- Added IceLayer for rendering ice maps
- Added support for PDF and PS image formats
- Added enable_format and disable_format variables
* Mon Nov 24 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.11.24-1.fmi
- RHEL7 no longed needs a global lock for rendering PNG images
* Fri Oct 24 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.10.24-1.fmi
- Prevent crashes if the given CRS is not valid
- WMS implementation modified: dali products handled as WMS-layers
* Wed Sep 17 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.9.17-1.fmi
- Added support for minresolution and maxresolution requirements
- WMS support
* Mon Sep  8 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.9.8-1.fmi
- Recompiled due to geoengine API changes
* Fri Sep  5 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.9.5-1.fmi
- Added LocationLayer
* Wed Sep  3 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.9.3-1.fmi
- Added settings for label: locale, precision, prefix, suffix
* Tue Sep  2 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.9.2-1.fmi
- Lock the SVG renderer until system libraries (fontconfig, pango, cairo) are thread safe
* Fri Aug 29 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.29-2.fmi
- Added multiplier and offset to NumberLayer
* Fri Aug 29 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.29-1.fmi
- Fixed behaviour of query string 'time' option for relative offsets
* Tue Aug 26 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.26-1.fmi
- Added 'marker' as a valid attribute
* Fri Aug 22 2014 Tuomo Lauri <tuomo.lauri@fmi.fi> - 14.8.22-1.fmi
- Fixed memory leaks in layer generation
* Fri Aug  8 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.8-3.fmi
- Relative times are now rounded up to the next hour
* Fri Aug  8 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.8-2.fmi
- Rewritten GisEngine API
* Fri Aug  8 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.8-1.fmi
- Changed map.simplification to map.mindistance for consistency
* Thu Aug  7 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.7-4.fmi
- Do not draw arrows when data is missing
* Thu Aug  7 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.7-3.fmi
- Added safety checks against empty maps and contours
* Thu Aug  7 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.7-2.fmi
- Added support for removing too small polygons from maps
* Thu Aug  7 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.7-1.fmi
- Added support for simplification of the map data
* Wed Aug  6 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.6-2.fmi
- Improved definition for the resolution setting for geographic coordinate systems
* Wed Aug  6 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.8.6-1.fmi
- WKT for latlon and rotated latlon is fixed not to include PROJCS
* Fri Jul 25 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.7.25-1.fmi
- Rebuilt with the latest GDAL
* Wed Jul  2 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.7.2-1.fmi
- JSON files must now give an explicit .css suffix to style files (consistency)
- inside/outside requirements for arrows, numbers etc can now use where-clauses
- overriding SQL related variables is no longer allowed for safety reasons
- isobands now allow specifying the interpolation method, previously "linear" was assumed
* Mon Jun 30 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.6.30-1.fmi
- New release with layers for arrows, numbers, legends, symbols, background
* Wed Jun 11 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.6.11-1.fmi
- New release with refactored style features. Added option style=name.
* Wed Jun  4 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.6.4-1.fmi
- Beta version
* Wed Feb 26 2014 Mika Heiskanen <mika.heiskanen@fmi.fi> - 14.2.26-1.fmi
- Alpha version
