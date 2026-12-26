Table of Contents
=================

- [Table of Contents](#table-of-contents)
- [Product definition](#product-definition)
  - [Product configuration](#product-configuration)
    - [Lengths and areas](#lengths-and-areas)
    - [Shared attributes](#shared-attributes)
      - [Time intervals](#time-intervals)
      - [Clipping and margins](#clipping-and-margins)
      - [Output formatting](#output-formatting)
    - [Product level attributes](#product-level-attributes)
    - [Views](#views)
    - [Layers](#layers)
      - [BackgroundLayer](#backgroundlayer)
      - [MapLayer](#maplayer)
      - [LocationLayer](#locationlayer)
        - [LabelConfig settings](#labelconfig-settings)
      - [IsobandLayer](#isobandlayer)
      - [IsolineLayer](#isolinelayer)
        - [isolines-attribute](#isolines-attribute)
      - [IsolabelLayer](#isolabellayer)
      - [SymbolLayer](#symbollayer)
        - [mindistance and priority](#mindistance-and-priority)
      - [ArrowLayer](#arrowlayer)
      - [NumberLayer](#numberlayer)
      - [NullLayer](#nulllayer)
      - [CloudCeilingLayer](#cloudceilinglayer)
      - [StreamLayer](#streamlayer)
      - [PictorialLayer](#pictoriallayer)
      - [RasterLayer](#rasterlayer)
      - [LegendLayer](#legendlayer)
      - [TimeLayer](#timelayer)
      - [TagLayer](#taglayer)
      - [WKTLayer](#wktlayer)
      - [HovmoellerLayer](#hovmoellerlayer)
      - [GraticuleLayer](#graticulelayer)
        - [GraticuleLayer settings](#graticulelayer-settings)
        - [Graticule settings](#graticule-settings)
        - [GraticuleLabels](#graticulelabels)
      - [CircleLayer](#circlelayer)
        - [CircleLayer settings](#circlelayer-settings)
        - [Circle settings](#circle-settings)
        - [CircleLabels settings](#circlelabels-settings)
      - [TranslationLayer](#translationlayer)
      - [WindRoseLayer](#windroselayer)
      - [OSMLayer](#osmlayer)
      - [PostGISLayer](#postgislayer)
      - [IceMapLayer](#icemaplayer)
      - [FinnishRoadObservationLayer](#finnishroadobservationlayer)
        - [Algorithm to deduce weather condition symbol](#algorithm-to-deduce-weather-condition-symbol)
      - [PresentWeatherObservationLayer](#presentweatherobservationlayer)
        - [Algorithm to deduce present weather symbol](#algorithm-to-deduce-present-weather-symbol)
      - [MetarLayer](#metarlayer)
      - [FrameLayer](#framelayer)
      - [SatelliteLayer](#satellitelayer)
      - [GeoTiffLayer](#geotifflayer)
      - [GroupLayer](#grouplayer)
      - [GridLayer](#gridlayer)
      - [WeatherObjectsLayer](#weatherobjectslayer)
    - [Structure definitions](#structure-definitions)
      - [Attribute structure](#attribute-structure)
      - [AttributeSelection structure](#attributeselection-structure)
      - [Projection structure](#projection-structure)
      - [Defs structure](#defs-structure)
      - [Smoother structure](#smoother-structure)
    - [Sampling structure](#sampling-structure)
      - [Heatmap structure](#heatmap-structure)
      - [Isoband structure](#isoband-structure)
      - [Intersection structure](#intersection-structure)
      - [Isoline structure](#isoline-structure)
      - [Isofilter structure](#isofilter-structure)
      - [LegendLabels structure](#legendlabels-structure)
      - [LegendSymbols structure](#legendsymbols-structure)
      - [Text structure](#text-structure)
      - [Map structure](#map-structure)
      - [MapStyles structure](#mapstyles-structure)
      - [MapFeature structure](#mapfeature-structure)
      - [Positions structure](#positions-structure)
      - [Label structure](#label-structure)
      - [LabelConfig structure](#labelconfig-structure)
      - [Location structure](#location-structure)
      - [Observation structure](#observation-structure)
      - [Station structure](#station-structure)
      - [WindRose structure](#windrose-structure)
      - [Connector structure](#connector-structure)
      - [Filters structure](#filters-structure)
- [Using dynamically created grids](#using-dynamically-created-grids)
    - [Introduction](#introduction)
    - [Grids with the same timestamp](#grids-with-the-same-timestamp)
    - [Grids calculated over multiple timesteps](#grids-calculated-over-multiple-timesteps)
    - [Functions](#functions)
- [JSON references and includes](#json-references-and-includes)
- [Symbol substitutions via URI](#symbol-substitutions-via-uri)
- [Dali querystring parameters](#dali-querystring-parameters)
  - [Product modification via querystring](#product-modification-via-querystring)
  - [Template selection](#template-selection)
  - [DataTile output](#datatile-output)
  - [GetCapabilities](#getcapabilities)
  - [Debugging parameters](#debugging-parameters)
- [WMS querystring parameters](#wms-querystring-parameters)
- [WMS GetMap and GetCapabilities configuration](#wms-getmap-and-getcapabilities-configuration)
  - [WMS layer variants](#wms-layer-variants)
- [Configuration](#configuration)
  - [Main configuration file](#main-configuration-file)
  - [Plugin configuration file](#plugin-configuration-file)
    - [Sample configuration file](#sample-configuration-file)
- [Examples](#examples)
  - [Map Projections](examples/maps.md)
  - [Dali Examples](examples/dali.md)
  - [WMS Examples](examples/wms.md)
  - [WMTS Examples](examples/wmts.md)
  - [OGC Tiles Examples](examples/tiles.md)


# Product definition

## Product configuration

There can be thousands of different products defined for the Dali plugin. Each product has its own configuration file, which is used in order to define values for the attributes needed when constructing the final image. 
The table below shows an example of a product configuration file and the image that is returned when this product is requested. 

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image </th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
  "title": "MyRedMap",
  "projection":
   {
     "xsize": 300,
      "ysize": 550,
      "crs": "EPSG:2393",
      "bboxcrs": "EPSG:4326",
      "cy": 64.8,
      "cx": 25.4,
      "resolution": 2.5
   },
   "views": [
       {  // *** View 1
       "layers": [
        { // **** Layer 1 : Light blue background
           "layer_type": "background",
           "attributes":
           {
               "stroke": "none",
               "fill": "rgb(190,230,255)"
           }
        },
        { // ***  Layer 2 : Red map with black borders
           "layer_type": "map",
           "map":
          {
            "schema": "natural_earth",
            "table": "europe_country_wgs84"
           },
           "attributes":
           {
            "class": "Europe",
            "stroke": "black",
            "stroke-width": "0.5",
            "fill": "rgb(255,0,0)"
           }
        }
       ]
     }
    ]
}</sub></code></pre></td><td>f</td></tr>
</table>


The product configuration files are written in Java Script Object Notation (JSON). In order to create your own product configuration files you just need to know what attributes are used on different configuration levels, i.e.,  what attributes can be given on the product level, on the view level and on the layer level. These attributes are described flater in this chapter. 

	
The attribute description for each attribute  consists of the attribute name, the attribute type, the default value and a short description of the attribute usage. In the attribute description the attribute type can be defined in the following ways:


| Type                   | Description                                                                                                                                                                                                                                                                                                            |
| ---------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| (string)               | A string with no default value. Not giving a value to the string may be considered as an error if the  title for the SVG is not defined, or if no default symbol name is given for a legend.                                                                                                                           |
| string                 | A string. Usually this variable needs to be defined, for example, qid to give an ID to isobands. The string may also have a default value, for example, the default separator for the  LegendLabels is an "en dash" (Unicode 2013).                                                                                    |
| _Structure_            | When the type is a structure name then the attribute value is defined as a structure, or the value is a reference to a such structure. For example "projection" -attribute is defined to be the type of  Projection structure, which means that it contains a list of attributes defined for the Projection structure. |
| [_Structure_]          | An array of structures. The type of the structure is defined inside the brackets. For example an attribute which type is [Layer] contains an array of Layer structures.                                                                                                                                                |
| {string:string}        | A map from names to values.                                                                                                                                                                                                                                                                                            |
| {string:string:string} | A map from principal names to a map of name-value pairs.                                                                                                                                                                                                                                                               |
| length                 | A geographic length: a number in the unit the description gives, or a string with a unit, see [Lengths and areas](#lengths-and-areas). (length) has no default value.                                                                                                                                                  |
| area                   | A geographic area: a number in the unit the description gives, or a string with a unit, see [Lengths and areas](#lengths-and-areas).                                                                                                                                                                                  |

#### Lengths and areas

Settings of type length or area accept a unit, which makes the value independent of the spatial reference and of the default unit of the setting:

| Unit             | Lengths              | Areas                                  |
| ---------------- | -------------------- | -------------------------------------- |
| metres           | `"5000m"`            | `"5000m2"` or `"5000m^2"`              |
| kilometres       | `"5km"`              | `"2km2"` or `"2km^2"`                  |
| degrees          | `"0.01deg"`, `"0.01°"` | `"0.0001deg2"` or `"0.0001deg^2"`  |

A degree is 111.195 km, one degree of latitude on the mean Earth radius, and a square degree that squared. Spaces between the number and the unit are allowed. A plain number, also in a string such as `"5"`, keeps the default unit of the setting given in its description: usually kilometres or square kilometres, but for `amalgamation_length` and `amalgamation_area` of the [Map structure](#map-structure) the units of the coordinate system of the map data, degrees for `EPSG:4326` and metres for most projected systems. Give a unit whenever the default unit is not obvious; the configuration editor warns of plain numbers.

Pixel distances (for example `mindistance` of symbols) are not lengths in this sense and are given as plain numbers. The `minarea` of isobands and isolines may be given in pixels too: `"10px2"` sets `areaunit` to `px^2`.
   


### Shared attributes 


There are some upper level attributes that can be used also on the lower level in the hierarchy. For example, some attributes defined on the product level are visible also on the view and layer levels. These levels can directly use these upper level attribute values or override the values with their own values. These attributes can be overridden also by the request parameters. For example, the "language" attribute can be overridden by using the "language" parameter in the request.

The table below contains a list of attributes that are shared from the top level to the lower levels. 

<pre><b>Shared attributes </b></pre>
| Name           | Type         | Default value   | Description                                                                                                                                                                                                    |
| -------------- | ------------ | --------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| language       | (string)     | config:language | Language code. The code does not need to follow ISO 639-1 or other similar standards, it is merely a code name.                                                                                                |
| customer       | (string)     | config:customer | The customer name. The customer setting defines the subdirectory in the Dali configuration directory from which the JSON, CSS and SVG includes are taken, unless an absolute path is given for a JSON include. |
| producer       | (string)     | config:model    | The producer name to be used when querying data from QEngine. For grid data the name may also be a producer alias of the grid engine for several producers, which are searched in order for the parameter. GetCapabilities then lists the area and the times of the first producer which has the parameter. |
| tz             | (string)     | UTC             | The timezone used for parsing time (but not origintime)                                                                                                                                                        |
| time           | (string)     |                 | The time in any string format recognized by the MacGyver time parser (ISO-format, SQL, timestamps, epoch times, offsets from current time).                                                                    |
| time_offset    | (int)        |                 | The time offset in minutes to be added to the time. The principal time is usually set at the top most level (Product), and a time_offset is then used to modify it for different views of data.                |
| interval_start | (int)        |                 | Time in minutes backward from time+time_offset. Used for selecting an interval of observations.                                                                                                                |
| interval_end   | (int)        |                 | Time in minutes forward from time+time_offset. Used for selecting an interval of observations.                                                                                                                 |
| origintime     | (string)     |                 | The querydata origintime in any string format recognized by the MacGyver time parser (ISO-format, SQL, timestamps, epoch times, offsets from current time).                                                    |
| projection     | _Projection_ |                 | The Projection structure.                                                                                                                                                                                      |
| xmargin        | int          | 0               | X-margin in pixels for clipping out features.                                                                                                                                                                  |
| ymargin        | int          | 0               | Y-margin in pixels for clipping out features.                                                                                                                                                                  |
| clip           | bool         | false           | Whether each layer should be placed into a rectangular clipPath.                                                                                                                                               |
| margin         | int          | 0               | Sets both xmargin and ymargin.                                                                                                                                                                                 |
| timestep       | (int)        |                 | The time step of the data in minutes. Required by the observation layers (FinnishRoadObservationLayer, PresentWeatherObservationLayer).                                                                        |
| contour_threads | (int)       |                 | The number of threads the contouring of isoband and isoline layers may use.                                                                                                                                   |
| source         | (string)     | config          | The data source: "querydata" or "grid". By default the primaryForecastSource configuration setting is used; if it is set to an empty string, "grid" is used for producers known to the grid engine.                       |
| parameter      | (string)     |                 | The parameter name, used by the layers which read data.                                                                                                                                                        |
| level          | (double)     |                 | The level value. "elevation" is an alias. The request parameters "elevation" and "level" override the value.                                                                                                   |
| elevation_unit | (string)     |                 | The unit of the elevation value. The "elevation_unit" request parameter overrides the value.                                                                                                                   |
| pressure       | (double)     |                 | The pressure level.                                                                                                                                                                                            |
| levelId        | (int)        |                 | The grid engine level type.                                                                                                                                                                                    |
| forecastType   | (int)        |                 | The grid engine forecast type.                                                                                                                                                                                 |
| forecastNumber | (int)        |                 | The grid engine forecast number.                                                                                                                                                                               |
| geometryId     | (int)        |                 | The grid engine geometry. May also be given as a "producer:geometryId" producer name or as the "geometryId" request parameter.                                                                                   |

#### Time intervals

Normally the "valid time" for the data is time + time_offset. If a time interval is defined, it is producer dependent how the settings are interpreted. Most layers ignore the settings, and the settings are ignored for all forecasts. For lightning data the interval is true, all flashes in the interval are picked. For other observations only the latest one in the time interval will be selected. For this reason interval_end is usually not needed for observations either.

#### Gridded observations

Producers defined in the `gridding` group of the plugin configuration are point observations
gridded over a fixed area with the help of the terrain, see [gridding.md](gridding.md). The
isoline, isoband and isolabel layers draw them like any gridded querydata, OGC Tiles can deliver
them as GeoTIFF, and the layers get their time dimension and bounding box from the gridding
configuration. The time is an observation time: an exact time is gridded as requested, within a
time interval the latest offered time is used, and without a time the latest offered time. Every
map tile cuts its isolines from the same full-area field, so tiles join seamlessly.

```json
{
    "producer": "obs_europe",
    "views": [ { "layers": [ {
        "layer_type": "isoband",
        "isobands": "json:isobands/temperature.json",
        "parameter": "Temperature"
    } ] } ]
}
```

#### Clipping and margins

Normally any point strictly outside the layer rectangle will be omitted. However, if the image will be tiled, this may produce images where symbols or text appear only in one tile, and the rest of the symbol is cut off from the adjacent tile. The layer effective bounding box may be expanded using the setting "margin", which sets both the x-margin and y-margin, or directly by setting "xmargin" and/or "ymargin".

For observations any point inside the expanded area will be included. Typically one would expand the layer by half the size of any symbol needed in the image, be it a symbol, a number or whatever. The marging has an effect also on geometries. For example if one wishes to draw isolines with a line a few pixels wide, the margins should be expanded accordingly.

For tiled images expanding the area has no discernible effect, since the clipping will be automatic since the rendered image is still the expected size and does not include the margins. However, if one has multiple views in a single image, one should set "clip" to true to make sure none of the layers leak outside their respective areas. Using a clipPath slows rendering down a little, hence it is not on by default.

#### Output formatting

Most output types (`svg`, `png`, `pdf`, `ps`, `geojson`, `topojson`, `kml`) are rendered
through the CTPP/SVG pipeline.  Three output types bypass this pipeline entirely: `geotiff`
returns raw float data via GDAL, `mvt` returns protobuf-encoded Mapbox Vector Tiles, and
`datatile` returns RGBA-encoded float data as standard PNG (see [DataTile output](#datatile-output)).

PNG output formatting can be tuned using the following settings inside a top level "png" tag:

| Name        | Type     | Default value | Description                                                                                                          |
| ----------- | -------- | ------------- | -------------------------------------------------------------------------------------------------------------------- |
| quality     | (double) | 10            | The PNG compression level. 10=good, 20=poor                                                                          |
| errorfactor | (double) | 2.0           | Tuning parameter for color reduction. Must be greater than 1.0                                                       |
| maxcolors   | (int)    | 0             | Desired maximum number of colors in the palette. Zero implies no maximum, and palette fitting will be fully adaptive |
| truecolor   | (bool)   | false         | Set to avoid color reduction completely. A product with a satellite layer defaults to true, since its imagery is already coloured; set false to reduce anyway |

WebP output uses the same color reduction settings from the "png" tag, and adds its
own compression speed and animation controls in a top level "webp" tag:

| Name           | Type   | Default value | Description                                                                                                                                                          |
| -------------- | ------ | ------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| level          | (int)  | 1             | The WebP lossless compression preset level, 0...9. 0 = fastest encoding with the largest file, 9 = slowest encoding with the smallest file. The default 1 is roughly 2.5 times faster to encode than the libwebp default settings at the cost of a slightly larger file. |
| frames         | (int)  | -             | Setting this enables animated WebP output with the given number of frames, 1...`max_animation_frames` (400 by default). See [WebP time animation](#webp-time-animation) below.                          |
| frame_duration | (int)  | 100           | The display duration of each animation frame in milliseconds.                                                                                                        |
| loop           | (int)  | 0             | The animation loop count. Zero loops forever.                                                                                                                        |
| accumulate     | (bool) | false         | If true, the animated elements accumulate over the loop instead of each frame showing only its own time bucket.                                                      |

#### WebP time animation

When "frames" is set and the output type is `webp`, layers supporting time animation
divide the layer time interval (see [Time intervals](#time-intervals)) into the given
number of frames, and each rendered element is assigned to a frame based on its actual
observation time. The frames are then encoded into a single looping animated WebP image.
All other layers (backgrounds, maps etc.) render identically into every frame.

Currently the symbol-layer observation rendering supports time animation, the main use
case being lightning data: with for example `"interval_start": 30, "interval_end": 30`
and `"frames": 6`, each frame replays ten minutes of flash strokes in stroke time order.
Setting `"accumulate": true` makes the strokes pile up during the loop instead, which
shows where lightning activity has moved during the interval. A typical flash layer
interval is 5, 15, 30 or 60 minutes to match the available radar data time period.

The SVG content is generated only once; each frame is rasterized from the same SVG with
a different visibility selection, so rendering cost grows only with rasterization and
encoding, not with data queries. Note that this product-level setting is separate from
the WMS GetMap "animation" block, which animates over consecutive valid times.

#### WMS animation

A product level "animation" block makes WMS GetMap render an animated WebP image over
consecutive valid times:

| Name              | Type   | Default value | Description                                                                         |
| ----------------- | ------ | ------------- | ----------------------------------------------------------------------------------- |
| enabled           | (bool) | false         | Enables the animation.                                                              |
| timesteps         | (int)  | 1             | The number of animation time steps.                                                 |
| data_timestep     | (int)  | 60            | The time step of the data in minutes.                                               |
| loopsteps         | (int)  | 1             | The number of animation frames within one time step (used by animating painters).  |
| timestep_interval | (int)  | 50            | The display duration in milliseconds of the last frame of each time step.           |
| loopstep_interval | (int)  | 50            | The display duration in milliseconds of the other frames within a time step.        |

The animation has timesteps × loopsteps frames, and each frame has exactly one display
duration. The request fails if any frame cannot be rendered.

### Product level attributes

The product level is the highest structural level used in the product configuration file. The product attributes are used in order to define product level properties for the current product. On the other hand, the product attributes define the substructures related to the current product. 

The table below contains a list of attributes that can be defined for the product. 

<pre><b>Product </b></pre>
| Name       | Type         | Default value    | Description                                                                                                                                                                              |
| ---------- | ------------ | ---------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| svg_tmpl   | (string)     | config:templates | The <a href="http://ctpp.havoc.ru/en/">CTPP2</a> template to be used for generating the SVG image. The default template is selected automatically based on the selected image format.    |
| type       | (string)     | svg              | The output format, usually given with the "type" request parameter.                                                                                                                      |
| qid        | (string)     | -                | An identifier for the product. Usually this can be left empty.                                                                                                                           |
| width      | (int)        | projection.xsize | The width of the SVG image. If the product contains only one view with no transformations, the default value will be taken from the Product projection xsize variable.                   |
| height     | (int)        | projection.ysize | The height of the SVG image. If the product contains only one view with no transformations, the default value will be taken from the Product projection ysize variable.                  |
| title      | (string)     | -                | The title of the generated SVG image.                                                                                                                                                    |
| attributes | _Attributes_ | -                | The SVG image attributes for the product level &lt;g&gt;...&lt;/g&gt; group.                                                                                                             |
| defs       | _Defs_       | -                | The SVG image header definitions such as styles, symbols, paths not to be drawn directly etc. This information is defined as the Defs structure, which is described in the next section. |
| views      | _[View]_     | -                | An array of the View structures used in the SVG image. Usually a product has only one View structure which shares the projection defined on the product level.                           |
| png        | (object)     | -                | PNG output settings, see [Output formatting](#output-formatting).                                                                                                                        |
| webp       | (object)     | -                | WebP output settings, see [Output formatting](#output-formatting).                                                                                                                       |
| animation  | (object)     | -                | WMS animation settings, see [WMS animation](#wms-animation).                                                                                                                             |


### Views

A product can contain several views that are merged together into single image / product. The product level attribute "views" are used in order to define an array of the _View_ structures for the product. Each view must have its own _View_ structure in this array. The _View_ structure is used in order to define the view level attributes and the lower level structures (i.e. layers).

The table below contains a list of attributes that can be defined in the _View_ structure. 

<pre><b>View</b></pre>
| Name       | Type         | Default value | Description                                                                    |
| ---------- | ------------ | ------------- | ------------------------------------------------------------------------------ |
| qid        | (string)     | -             | An identifier for the view. Normally something simple such as "view1" or "v1". |
| attributes | _Attributes_ | -             | The SVG attributes for the View level <g>...</g> group.                        |
| layers     | _[Layer]_    | -             | An array of the _Layer_ structures needed in order to construct the view.      |


### Layers

A view can contain several layers that are merged together into single view. The view level attribute "layers" are used in order to define an array of the Layer structures for the view. Each layer must have its own Layer structure in this array. 
The Layer structure is used in order to define layer level properties. The most important attribute on the layer level is the "layer_type" attribute, which defines the type of the current layer. At the same time it defines indirectly which layer module the Dali plugin should use  to create an image for the current layer. 
On the other hand, the layer type tells us which other attributes we should define for the current layer. In other words, if the layer type is for example "isoband" then we should define on this level also all isoband layer related attributes.
All the layers share some common attributes. In addition, each layer type has its own attributes. The table below contains a list of attributes that are common in all layers.  

<pre><b>Layer</b></pre>
<table>
<tr>
<th>Name </th>
<th>Type </th>
<th>Default Value </th>
<th colspan="2"> Description </th></tr>
<tr><td>qid</td><td>(string)</td><td>-</td><td colspan="2">An identified for the layer. Normally something simple such as "layer1" or "t2mlayer" or just "l1".</td></tr>
<tr><td>css</td><td>(string)</td><td>-</td><td colspan="2">An external CSS file to be included into the style section. E.g.,  "isobands/temperature.css".</td></tr>
<tr><td>attributes</td><td><i>Attributes</i></td><td>-</td><td colspan="2">The SVG attributes for the Layer level top SVG tag. Often the tag is &lt;g&gt;, but may be any other tag too for example when layer_type=tag is used.</td></tr>
<tr><td rowspan="38">layer_type</td><td rowspan="38">(string)</td><td rowspan="38">"tag"</td><td colspan="2">The type of the layer. The observation layers (windrose, finnish_road_observation, present_weather_observation, cloud_ceiling) require the observation engine and metar requires the AVI engine.</td></tr>
<tr><td><b>Value</b></td><td><b>Layer</b></td></tr>
<tr><td>arrow</td><td>ArrowLayer</td></tr>
<tr><td>background</td><td>BackgroundLayer</td></tr>
<tr><td>circle</td><td>CircleLayer</td></tr>
<tr><td>cloud_ceiling</td><td>CloudCeilingLayer</td></tr>
<tr><td>finnish_road_observation</td><td>FinnishRoadObservationLayer</td></tr>
<tr><td>frame</td><td>FrameLayer</td></tr>
<tr><td>fronts</td><td>WeatherFrontsLayer</td></tr>
<tr><td>geotiff</td><td>GeoTiffLayer</td></tr>
<tr><td>graticule</td><td>GraticuleLayer</td></tr>
<tr><td>grid</td><td>GridLayer</td></tr>
<tr><td>group</td><td>GroupLayer</td></tr>
<tr><td>hovmoeller</td><td>HovmoellerLayer</td></tr>
<tr><td>icemap</td><td>IceMapLayer</td></tr>
<tr><td>isoband</td><td>IsobandLayer</td></tr>
<tr><td>isolabel</td><td>IsolabelLayer</td></tr>
<tr><td>isoline</td><td>IsolineLayer</td></tr>
<tr><td>legend</td><td>LegendLayer</td></tr>
<tr><td>location</td><td>LocationLayer</td></tr>
<tr><td>map</td><td>MapLayer</td></tr>
<tr><td>metar</td><td>MetarLayer</td></tr>
<tr><td>null</td><td>NullLayer</td></tr>
<tr><td>number</td><td>NumberLayer</td></tr>
<tr><td>osm</td><td>OSMLayer</td></tr>
<tr><td>pictorial</td><td>PictorialLayer</td></tr>
<tr><td>postgis</td><td>PostGISLayer</td></tr>
<tr><td>present_weather_observation</td><td>PresentWeatherObservationLayer</td></tr>
<tr><td>raster</td><td>RasterLayer</td></tr>
<tr><td>satellite</td><td>SatelliteLayer</td></tr>
<tr><td>stream</td><td>StreamLayer</td></tr>
<tr><td>symbol</td><td>SymbolLayer</td></tr>
<tr><td>tag</td><td>TagLayer</td></tr>
<tr><td>time</td><td>TimeLayer</td></tr>
<tr><td>translation</td><td>TranslationLayer</td></tr>
<tr><td>weather_objects</td><td>WeatherObjectsLayer</td></tr>
<tr><td>windrose</td><td>WindRoseLayer</td></tr>
<tr><td>wkt</td><td>WKTLayer</td></tr>
<tr><td>minresolution</td><td>(length)</td><td>-</td><td colspan="2">The layer is generated only if the projection resolution (km/pixel) is at least this, i.e. the map is at least this coarse.</td></tr>
<tr><td>maxresolution</td><td>(length)</td><td>-</td><td colspan="2">The layer is generated only if the projection resolution (km/pixel) is less than this, i.e. the map is finer than this.</td></tr>
<tr><td>enable</td><td>[string]</td><td>-</td><td colspan="2">The output formats (for example "png") for which the layer is generated. Setting both enable and disable is an error.</td></tr>
<tr><td>disable</td><td>[string]</td><td>-</td><td colspan="2">The output formats for which the layer is not generated.</td></tr>
<tr><td>visible</td><td>(bool)</td><td>true</td><td colspan="2">If false, the layer is not generated.</td></tr>
<tr><td>layers</td><td><i>[Layer]</i></td><td>-</td><td colspan="2">Sublayers of the layer.</td></tr>
<tr><td>multiplier</td><td>(double)</td><td>-</td><td colspan="2">A multiplier for the data values, used by layers that read data.</td></tr>
<tr><td>offset</td><td>(double)</td><td>-</td><td colspan="2">An offset for the data values, used by layers that read data.</td></tr>
<tr><td>unit_conversion</td><td>(string)</td><td>-</td><td colspan="2">Name of a unit conversion defined in the configuration file. Overrides multiplier and offset.</td></tr>
<tr><td>maxdistance</td><td>(length)</td><td>5</td><td colspan="2">Maximum distance (plain numbers in kilometres) for a station to be accepted close enough to a position.</td></tr>
<tr><td>legend_url_layer</td><td>(string)</td><td>-</td><td colspan="2">A legend product ("customer:path:to:product", or a product path of the current customer) whose label conversions are used to add a text label for the value in GetFeatureInfo responses.</td></tr>
<tr><td>native_grid</td><td>(bool)</td><td>-</td><td colspan="2">How isoband and isoline layers contour grid engine data. true: contour the original values in the native grid of the data, and fail if that is not possible, for example with an origin time, a heatmap or time aggregation. false: contour values the query server has interpolated to a grid fitted to the request; each interpolation smooths away local extrema. Unset: the <code>precontour.native_grid</code> setting of the plugin (default true), falling back to interpolation when the native grid cannot be used.</td></tr>
<tr><td>animation_enabled</td><td>(bool)</td><td>true</td><td colspan="2">If false, a raster layer renders the same image in all animation loop steps.</td></tr>
<tr><td>animation_effects</td><td>[object]</td><td>-</td><td colspan="2">Animation effects of raster and satellite layers in animated WebP images, each an object with "effect" (only "hide"), "enabled" (default true), "start_step" (default 0) and "end_step" (default 10000). A "hide" effect hides the layer during the given animation loop steps. An effect with "enabled" false is not applied, and an unknown effect is an error.</td></tr>
</table>

Notice that the term "resolution" used above might be a little bit misleading in this case, since it refers to the number of kilometers represented by one pixel. Hence the higher the resolution the worse the accuracy of the image actually is. The actual condition to be satisfied is minresolution <= resolution < maxresolution, where one or both of the limits may be missing. The resolution is the one given in the projection, or computed from the bounding box and the image size.

#### BackgroundLayer

The background layer is used to create a background for the current view. So it  is usually the lowest layer in the view. 

The table below shows  a simple example on the usage of  the background layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer </th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
  "title": "MyLightBlueBackground",
  "projection":
   {
     "xsize": 300,
      "ysize": 550,
      "crs": "EPSG:2393",
      "bboxcrs": "EPSG:4326",
      "cy": 64.8,
      "cx": 25.4,
      "resolution": 2.5
   },
   "views": [
       {  // *** View 1
       "layers": [
        { // **** Layer 1 : Light blue background
           "layer_type": "background",
           "attributes":
           {
               "stroke": "none",
               "fill": "rgb(190,230,255)"
           }
        }
       ]
     }
    ]
}</sub></code></pre></td><td><img src="images/light_blue_background.png"></td></tr>
</table>

The background layer has no attributes than the generic Layer or Properties attributes. The layer exists merely to obtain the "xsize" and "ysize" attribute values for a rectangle element so that the background can be filled with a value.

#### MapLayer

The table below shows  a simple example on the usage of  the  map layer.


<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
   "title": "MyMap",
   "projection":
   {
      "xsize": 300,
      "ysize": 550,
      "crs": "EPSG:2393",
      "bboxcrs": "EPSG:4326",
      "cy": 64.8,
      "cx": 25.4,
      "resolution": 2.5
   },
   "views": [
    {
     "layers": [
    {
       "layer_type": "map",
       "map":
       {
        "schema": "natural_earth",
        "table": "europe_country_wgs84"
       },
       "attributes":
       {
        "class": "Europe"
       }
    } ]
  }]
 }</sub></code></pre></td><td><img src="images/map_layer_ex.png"></td></tr>
</table>


The table below contains a list of attributes that can be defined for the map layer in addition to the common layer attributes.

<pre><b>MapLayer</b></pre>
| Name      | Type        | Default value | Description                                        |
| --------- | ----------- | ------------- | -------------------------------------------------- |
| map       | Map         | -             | The Map structure                                  |
| precision | double      | 1.0           | Precision of SVG coordinates                       |
| styles    | [MapStyles] | -             | Optional regional styling based on forecast values |

#### LocationLayer

The location layer renders point symbols at geographic positions retrieved from the geonames database. Typical use: city dots on a weather map so the viewer can locate the weather data. Location names are **context** for the weather information — weather symbols always take visual priority.

Symbols are selected by population and geonames feature code using the [`AttributeSelection`](#attributeselection-structure) mechanism. An optional `label` block renders the location name as an SVG text element next to the symbol using one of several cartographic label-placement algorithms.

**Layer ordering and weather priority.** Because location labels are context rather than primary data, place the location layer *before* weather layers in the `views.layers` array so that weather symbols render on top. The label halo (white stroke) keeps text legible even when a weather symbol overlaps it.

The table below shows a simple example of the location layer with greedy label placement.

<table>
<tr>
<th>Product configuration file</th>
<th>Produced image layer</th>
<tr><td rowspan="60">
<pre><code><sub>
{ // *** Product
  "title": "MyCities",
  "projection": {
    "xsize": 300, "ysize": 550, "crs": "EPSG:2393",
    "bboxcrs": "EPSG:4326", "cy": 64.8, "cx": 25.4,
    "resolution": 2.5
  },
  "views": [ { "layers": [
    { // *** Layer 1: Map background
      "layer_type": "map",
      "map": {
        "schema": "natural_earth",
        "table": "europe_country_wgs84"
      },
      "attributes": { "class": "Europe" }
    },
    { // *** Layer 2: Cities with labels
      "qid": "cities",
      "layer_type": "location",
      "keyword": "ely_cities",
      "css": "maps/map.css",
      "mindistance": 20,
      "symbols": {
        "default": [
          { "hilimit": 1000000, "symbol": "city" },
          { "lolimit": 1000000, "symbol": "bigcity" }
        ],
        "PPLC": [ { "symbol": "capital" } ]
      },
      "label": {
        "algorithm": "greedy",
        "candidates": 8,
        "offset": 4,
        "font_family": "sans-serif",
        "font_size": 10,
        "fill": "#333333",
        "stroke": "white",
        "stroke_width": 2,
        "stroke_opacity": 0.8,
        "classes": [
          { "lolimit": 500000,
            "font_size": 13, "font_weight": "bold" }
        ]
      }
    }
  ] } ]
}</sub></code></pre></td><td><img src="images/location_layer_ex.png"></td></tr>
</table>

The table below lists the attributes that can be defined for the location layer in addition to the common layer attributes.

<pre><b>LocationLayer</b></pre>
| Name             | Type                                                  | Default value | Description                                                                            |
| ---------------- | ----------------------------------------------------- | ------------- | -------------------------------------------------------------------------------------- |
| keyword          | string                                                | -             | The geonames keyword identifying the set of locations to render.                       |
| mindistance      | double                                                | 30            | Minimum pixel distance between symbol anchor points. Locations closer than this to an already-placed symbol are skipped (in geonames priority order). |
| countries        | (string) or string                                    | -             | One or more ISO 3166-1 alpha-2 country codes to restrict the result set.               |
| features         | (string) or string                                    | -             | One or more geonames feature codes (e.g. `PPLC`, `PPL`, `PPLX`) to restrict the result set. For example populated places only drop localities (`LCTY`), industrial areas, islands and golf courses which keywords such as `ajax_fi_all` also contain. |
| symbol           | (string)                                              | -             | Default symbol IRI used when `symbols` is absent.                                      |
| symbols          | [AttributeSelection] or {string:[AttributeSelection]} | -             | Symbol selection by population, or a map from geonames feature codes (e.g. `PPLC`, `ADM2`) to per-code selections. |
| label            | [LabelConfig](#labelconfig-settings)                  | -             | Optional text label placement. Omitting this key disables labels entirely (backward-compatible). |
| pan_invariant    | bool                                                  | `false`       | When `true`, the candidate set used for placement is computed from a *margin-extended* version of the request bbox so cities just outside the visible area still influence visible cities' placement decisions. The result: label-direction decisions are stable when the request bbox is shifted (panning) at the same zoom + projection. **Required for tile rendering and for WMS viewer software that pans by issuing successive overlapping GetMap requests.** Default `false` for backward compatibility. |
| placement_margin | double                                                | -             | Optional explicit buffer in image pixels for `pan_invariant` mode. When unset the margin is auto-computed from `mindistance`, `free_space_radius`, label width, and a safety buffer (≈ 250 px for typical settings). Increase for tighter invariance at the visible edges; decrease if the auto value is too generous and you'd rather save the projection cost. |

**SVG symbols requirements.** All `<symbol>` definitions referenced from the location layer must (1) place their geometry around the origin (e.g. `cx="0" cy="0"` for a circle, or `x="-N" y="-N"` for a rect) and (2) declare `overflow="visible"`. The plugin renders `<use x="..." y="..."/>` at each location's projected anchor; symbols with non-origin geometry shift off-anchor, and symbols without `overflow="visible"` get clipped by the implicit symbol viewport. See the test products under `test/dali/customers/test/products/location_labels_*.json` for the required pattern.

**Render order.** Within the location layer, labels are emitted *first* (halo + fill) and markers *last*, so the marker stays visually clean even when the label halo would otherwise bleed onto it. Labels and markers for the same candidate render in reverse-priority order (highest-priority last) so on overlap the more important label stays on top. A marker is suppressed when its label is dropped — an isolated marker on a dense map is unreadable.

##### LabelConfig settings

The `label` object configures how location names are placed as SVG text next to their symbols. All label rendering happens inside the same SVG group as the symbols, so labels appear above symbols within the group but below layers placed after the location layer in the product.

The placement algorithms come from the cartographic literature. For most weather map use cases `greedy` (k=8) gives the best quality-to-cost ratio. Use `simulated-annealing` when label density is high and overlap quality matters more than rendering time.

<pre><b>LabelConfig — common settings</b></pre>
| Name            | Type     | Default       | Description                                                                                                     |
| --------------- | -------- | ------------- | --------------------------------------------------------------------------------------------------------------- |
| algorithm       | string   | `"none"`      | Placement algorithm. One of `none`, `fixed`, `greedy`, `priority-greedy`, `simulated-annealing`.                |
| candidates      | int      | 8             | Number of candidate positions tried per label: 4, 8, or 16. Positions are tried in priority order. The order applies *right beats above* on ties: `NE > SE > NW > SW > E > W > N > S`. (Imhof 1975 published this exact priority but with `NW > SE`; we follow the modern dynamic-visualisation convention used in arxiv:1209.5765 where the right-versus-left preference dominates.) |
| offset          | double   | 5.0           | Pixel gap between the marker rectangle and the label bounding box edge.                                         |
| symbol_size     | double   | -             | Alias that sets both `symbol_width` and `symbol_height` to the same value. Convenient for symmetric markers (dots, circles). Not stored as a separate field; explicit width/height parsed afterwards override it. |
| symbol_width    | double   | 8.0           | Marker bounding-box width in pixels. The marker is assumed centered on the anchor with `overflow=visible`. The placement keeps labels off this rectangle; it acts as a hard obstacle in `greedy` and as an energy term in `simulated-annealing`. Set to `0` (together with `symbol_height`) to disable the obstacle entirely. |
| symbol_height   | double   | 8.0           | Marker bounding-box height in pixels. See `symbol_width`.                                                       |
| symbol_margin   | double   | 0.0           | Extra margin added on every side of the marker rectangle before obstacle testing.                              |
| bbox_padding    | double   | 0.0           | Pixels of padding applied to each label bbox during overlap testing only (visual position is unchanged). Absorbs sub-pixel font-metric drift between platforms (e.g. Rocky10 vs RHEL9 fontconfig). Applied symmetrically on all four edges. |
| bbox_quantum    | int      | 0             | If > 1, measured label width and height are rounded up to the next multiple of this many pixels before placement. Same purpose as `bbox_padding`: stabilises placement against tiny font-measurement variation. `0` disables quantisation. |
| font_family     | string   | `"sans-serif"`| SVG `font-family` attribute.                                                                                    |
| font_size       | double   | 11            | Default font size in pixels.                                                                                    |
| font_weight     | string   | `"normal"`    | Default font weight (`"normal"` or `"bold"`).                                                                   |
| fill            | string   | `"#333333"`   | Default label text colour.                                                                                      |
| stroke          | string   | `"white"`     | Halo colour rendered as a thick stroke behind the text. Set to `""` to disable the halo.                       |
| stroke_width    | double   | 2.0           | Halo stroke width in pixels.                                                                                    |
| stroke_opacity  | double   | 0.75          | Halo stroke opacity (0 = transparent, 1 = opaque).                                                             |
| max_labels      | int      | 200           | Hard cap on the number of labels processed. Applied before placement; the highest-priority (geonames sort order) locations are kept. |
| marker_eviction | bool     | `false`       | Used by `greedy` and `priority-greedy`. When a label fits nowhere, retry ignoring the markers of lower-priority locations, and drop the locations whose markers the label then covers. Without it a dense cluster of minor places can prevent the most important label in it (e.g. the capital) from being placed at all. See [algorithms documentation](labeling_algorithms.md#greedy). |
| free_space_weight  | double   | 0.0        | When `> 0`, each candidate's positions are reordered (greedy) or its position-penalty is reduced (SA) to prefer directions pointing into local empty space. Coastal cities push their labels into the sea instead of covering inland features. The "occupied" set includes both other markers and labels already placed earlier in the run. See [algorithms documentation](labeling_algorithms.md). |
| free_space_radius  | double   | 0.0        | When `free_space_weight > 0`, neighbours beyond this image-pixel distance are ignored when computing each candidate's free direction. `0.0` means use all candidates regardless of distance. A value of `~3 × mindistance` (e.g. `120`) keeps the calculation local to each city's cluster. |
| priority_bucket_ratio | double | 1.0       | Used only by `priority-greedy`. When `> 1`, populations falling within the same log-bucket compare as equal and the within-bucket tiebreak prefers shorter labels (smaller `label_w`). Eliminates strict-population sensitivity (e.g. 100,000 vs 100,010 census difference flipping placement). `1.5` ≈ 10 % buckets, `2.0` = power-of-two buckets, `100` = decade buckets. |
| country_constraint | bool   | `false`    | When `true`, a candidate label position is rejected if it would render the label inside a *different* country than the location's own. Sea, no-man's-land, and the home country all stay allowed (a deliberately permissive "negative" rule, so coastal and small-country labels are not dropped). Prevents a label from appearing to belong to a neighbouring country across a border. Works with `greedy`, `priority-greedy` and `simulated-annealing`; `fixed` simply drops a label whose one position is foreign. Default `false` = no change. See [algorithms documentation](labeling_algorithms.md#country-constraint). |
| country_schema  | string   | `"natural_earth"`     | PostGIS schema holding the country polygons used by `country_constraint`. |
| country_table   | string   | `"admin_0_countries"` | PostGIS table of country polygons. Each row is one country. |
| country_field   | string   | `"iso_a2"`            | Column holding the country code that is matched against each location's ISO-3166 alpha-2 code. |
| country_pgname  | string   | -                     | PostGIS connection name for the country query. Empty uses the GIS engine default connection. |
| classes         | array    | `[]`          | Population-based style overrides; see table below. First matching class wins.                                   |

**`classes` array entries** (population-range style overrides):

| Name          | Type   | Default | Description                                                  |
| ------------- | ------ | ------- | ------------------------------------------------------------ |
| lolimit       | double | -       | Inclusive lower population bound for this class to apply.    |
| hilimit       | double | -       | Exclusive upper population bound for this class to apply.    |
| font_size     | double | 0       | Font size override (0 = inherit LabelConfig default).        |
| font_weight   | string | `""`    | Font weight override (`""` = inherit).                       |
| fill          | string | `""`    | Text colour override (`""` = inherit).                       |
| symbol_size   | double | -       | Per-class shorthand to override `symbol_width` and `symbol_height` together (matches the rendered marker for this population class). Useful when small cities use a small dot and large cities use a larger dot. |
| symbol_width  | double | 0       | Per-class marker bounding-box width override (0 = inherit). Combined with the per-class `symbol` selection in `LocationLayer.symbols` so each population tier's marker has the right obstacle. |
| symbol_height | double | 0       | Per-class marker bounding-box height override (0 = inherit). |

**Algorithm comparison gallery** — same dataset (Finnish municipalities), same projection, different placement settings. See [labeling_algorithms.md](labeling_algorithms.md) for the underlying theory.

<table>
<tr>
  <td align="center"><b>fixed</b><br><small>NE position for everyone, no conflict avoidance.<br>Drops labels that would cover another marker.</small><br><img src="images/location_labels_fixed.png" width="200"></td>
  <td align="center"><b>greedy</b><br><small>Imhof preference order, first non-overlap wins.<br>Geonames priority order.</small><br><img src="images/location_labels_greedy.png" width="200"></td>
  <td align="center"><b>priority-greedy</b><br><small>Same as greedy but candidates pre-sorted by population descending.</small><br><img src="images/location_labels_priority_greedy.png" width="200"></td>
</tr>
<tr>
  <td align="center"><b>simulated-annealing</b><br><small>Global label-overlap minimisation.<br>Best results for dense urban areas.</small><br><img src="images/location_labels_sa.png" width="200"></td>
  <td align="center"><b>greedy + free-space bias</b><br><small><code>free_space_weight: 1.5, free_space_radius: 120</code><br>Coastal cities push labels into the sea.</small><br><img src="images/location_labels_freespace.png" width="200"></td>
  <td align="center"><b>SA + free-space bias</b><br><small>Same bias on top of SA's overlap optimisation.</small><br><img src="images/location_labels_sa_freespace.png" width="200"></td>
</tr>
<tr>
  <td align="center"><b>priority-greedy + bucketing</b><br><small><code>priority_bucket_ratio: 2.0</code><br>Close-population cities tied; shorter label wins.</small><br><img src="images/location_labels_priority_greedy_bucketed.png" width="200"></td>
  <td align="center"><b>greedy + pan-invariant</b><br><small><code>pan_invariant: true</code><br>Centred on Jyväskylä.</small><br><img src="images/location_labels_pan_invariant.png" width="200"></td>
  <td align="center"><b>same, bbox shifted +0.5°</b><br><small>Cities visible in both panned views land at <i>identical</i> offsets from their markers (verified per-city).</small><br><img src="images/location_labels_pan_invariant_shifted.png" width="200"></td>
</tr>
</table>

**`country_constraint`** — zoomed to the Finland (blue) – Russia (red) border. Same product, constraint off vs on. Without it, the border-hugging labels (Nuijamaa, Vainikkala, Hiivaniemi, Ahola) lean east across the border into Russia; with it they flip west to stay inside Finland. See [labeling_algorithms.md](labeling_algorithms.md#country-constraint).

<table>
<tr>
  <td align="center"><b>country_constraint: off</b><br><small>Labels free to cross the border.</small><br><img src="images/location_labels_country_off.png" width="220"></td>
  <td align="center"><b>country_constraint: on</b><br><small>Every label kept inside its own country.</small><br><img src="images/location_labels_country_on.png" width="220"></td>
</tr>
</table>

**Algorithm-specific settings:**

`fixed` — Places every label at a single predetermined position relative to its symbol. No label-vs-label conflict detection (labels may overlap each other), but a label that would cover *another* marker is dropped — and that candidate's marker is dropped with it. Processes candidates in priority order so the highest-priority kept entry always wins.

| Name           | Type   | Default | Description                                                                              |
| -------------- | ------ | ------- | ---------------------------------------------------------------------------------------- |
| fixed_position | string | `"ne"`  | One of `n`, `ne`, `e`, `se`, `s`, `sw`, `w`, `nw`. Follows Imhof preference naming.    |

`greedy` — For each location in geonames priority order (highest-priority city first), tries up to `candidates` positions and places the label at the first position that does not overlap any already-placed label and fits within the map bounds. Dropped labels have no text rendered. This is the recommended algorithm for most weather map use cases.

`priority-greedy` — Identical to `greedy` but the input is re-sorted by population descending before placement. Use this when you need to guarantee that the largest cities get labels regardless of their geonames autocomplete rank.

`simulated-annealing` — Global near-optimum placement based on Christensen, Marks & Shieber (1995). Minimises total label-overlap area across all labels simultaneously. Slower than greedy (configurable number of iterations) but produces noticeably better results for dense urban areas. The RNG seed is fixed, so output is deterministic and the HTTP response cache works correctly.

<pre><b>LabelConfig — simulated-annealing sub-object</b></pre>
| Name                | Type   | Default | Description                                                                                |
| ------------------- | ------ | ------- | ------------------------------------------------------------------------------------------ |
| iterations          | int    | 2000    | Number of SA steps. 2000 is sufficient for maps with up to ~150 labels.                   |
| initial_temperature | double | 1.0     | Starting temperature T₀. Higher values allow more uphill moves early in the search.       |
| cooling_rate        | double | 0.99    | Geometric cooling factor applied each iteration: T ← T × cooling_rate.                   |
| overlap_weight      | double | 1.0     | Energy weight for label–label overlap area (in pixels²).                                  |
| position_weight     | double | 0.2     | Energy weight for position preference (index in Imhof order). Keeps labels near NE.       |

**Example — simulated annealing with population-scaled labels:**

```json
"label": {
  "algorithm": "simulated-annealing",
  "candidates": 8,
  "offset": 4,
  "font_family": "sans-serif",
  "font_size": 10,
  "fill": "#222222",
  "stroke": "white",
  "stroke_width": 2.5,
  "stroke_opacity": 0.75,
  "max_labels": 150,
  "simulated_annealing": {
    "iterations": 2000,
    "initial_temperature": 1.0,
    "cooling_rate": 0.99,
    "overlap_weight": 1.0,
    "position_weight": 0.2
  },
  "classes": [
    { "lolimit": 500000, "font_size": 13, "font_weight": "bold", "fill": "#111111" },
    { "lolimit":  50000, "font_size": 11 }
  ]
}
```

#### IsobandLayer

The isoband layer can be used  to add filled contours (= isobands) to the view. Isobands can be used for presenting several kinds of data such as  temperatures, rain amounts, cloudiness, ice cover, flash heatmap etc.


The tables below show simple examples  on the usage of   the isoband layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
  "title": "MyCloudiness",
  "projection":
   {
     "xsize": 300,
      "ysize": 550,
      "crs": "EPSG:2393",
      "bboxcrs": "EPSG:4326",
      "cy": 64.8,
      "cx": 25.4,
      "resolution": 2.5
   },
   "views": [
       {  // *** View 1
       "layers": [
        { // ***  Layer 1 : Cloudiness
           "layer_type": "isoband",
           "isobands": "json:isobands/cloudiness.json",
           "css": "isobands/cloudiness.css",
           "parameter": "TotalCloudCover",
           "multiplier": 0.0898,
           "offset" : -0.49,
           "attributes":
           {
            "shape-rendering": "crispEdges"
           }
        }
       ]
     }
    ]
}</sub></code></pre></td><td><img src="images/isoband_ex.png">/td></tr>
</table>

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
    "title" : "Lightning heatmap for 15 minute period",
    "abstract" :  "Lightning heatmap for 15 minute period",
    "interval_start": 15,
    "interval_end": 15,
    "projection":
    {
        "crs": "EPSG:4326",
        "cx" : 25,
        "cy" : 65,
        "resolution" : 5,
        "xsize": 500,
        "ysize": 500
    },
    "producer": "flash",
    "views": [{
        "layers": [
            {
                "qid": "l",
                "layer_type": "isoband",
                "parameter": "peak_current",
                "isobands": "json:isobands/heatmap.json",
                "css": "isobands/heatmap.css",
                "attributes": {
                    "shape-rendering": "crispEdges"
                },
                "heatmap" : {
                    "resolution" : 10,
                    "radius" : 10,
                    "kernel" : "exp",
                    "deviation" : 10.0
                }
            },
            {
                "qid": "l1",
                "layer_type": "map",
                "map":
                {
                    "schema": "natural_earth",
                    "table": "admin_0_countries",
                    "minarea": 100
                },
                "attributes":
                {
                    "id": "europe_country_lines",
                    "fill": "none",
                    "stroke": "#222",
                    "stroke-width": "0.3px"
                }
            }
        ]
    }]
}</sub></code></pre></td><td><img src="images/isoband_ex_hm.png"></td></tr>
</table>


The table below contains a list of attributes that can be defined for the isoband layer in addition to the common layer attributes.
<pre><b>IsobandLayer</b></pre>
<table>
<tr>
<th>Name </th>
<th>Type </th>
<th>Default Value </th>
<th colspan="2"> Description </th></tr>
<tr><td>parameter</td><td>(string)</td><td>-</td><td colspan="2">The parameter name for the isobands.</td></tr>
<tr><td>level</td><td>double</td><td>-</td><td colspan="2">The querydata level value. By default the first level is used.</td></tr>
<tr><td rowspan="6">interpolation</td><td rowspan="6">(string)</td><td rowspan="6">"linear"</td><td colspan="2">The interpolation method.</td></tr>
<tr><td><b>Value</b></td><td><b>Description</b></td></tr>
<tr><td>linear</td><td>Values are interpolated linearly.</td></tr>
<tr><td>midpoint|nearest|discrete</td><td>Nearest point value is used.</td></tr>
<tr><td>logarithmic</td><td>Logarithmic interpolation. Useful mostly for logarithmic parameters such as precipitation rate, which may have sharp peaks near strong showers.</td></tr>
<tr><td>isobands</td><td><i>[Isoband]</i></td><td>-</td><td colspan="2">An array if <i>Isoband</i> structures./td></tr>
<tr><td>autoqid</td><td>(string)</td><td>-</td><td>Pattern for generating a qid for each isoband, for example "temperature_{}_{}"|
<tr><td>autoclass</td><td>(string)</td><td>-</td><td>Pattern for generating a class for each isoband, for example "Temperature_{}_{}"|
<tr><td>precision</td><td>(double)</td><td>1.0</td><td colspan="2">Precision of SVG coordinates./td></tr>
<tr><td>unit_conversion</td><td>(string)</td><td>-</td><td colspan="2">Name of desired unit conversion defined in the configuration file.</td></tr>
<tr><td>multiplier</td><td>(double)</td><td>-</td><td colspan="2">A multiplier for valid data values for unit conversion purposes.</td></tr>
<tr><td>offset</td><td>(double)</td><td>0.0</td><td colspan="2">An offset for valid data values for unit conversion purposes.</td></tr>
<tr><td>smoother</td><td><i>Smoother</i></td><td>-</td><td colspan="2">Smoother settings for the 2D grid data.</tr>
<tr><td>sampling</td><td><i>Sampling<i></td><td>-</td><td colspan="2">Sampling settings for the 2D grid data.</tr>
<tr><td>extrapolation</td><td><i>int</i></td><td>0</td><td colspan="2">How many grid cells to extrapolate data into regions with unknown values</tr>
<tr><td>minarea</td><td><i>area</i></td><td>-</td><td colspan="2">Minimum area for polygons, including holes, in the unit of areaunit. A value with a unit such as "2km2" or "10px2" sets areaunit itself.</tr>
<tr><td>areaunit</td><td><i>(string)</i></td><td>km^2</td><td colspan="2">Units for minarea setting. km^2 or px^2</tr>
<tr><td>filter</td><td><i>Isofilter</i></td><td>-</td><td>Lowpass filter for isolines/isobands. Preferable to smoother settings when data resolution is high.</td></tr>
<tr><td>tfp</td><td><i>object</i></td><td>-</td><td colspan="2">Thermal Front Parameter settings, see <a href="#tfp-metaparameter-isoband-and-isoline-layers">TFP metaparameter</a>.</td></tr>
<tr><td>heatmap</td><td><i>Heatmap</i></td><td>-</td><td colspan="2">Heatmap settings.</tr>
<tr><td>time_aggregate</td><td>string</td><td>-</td><td colspan="2">"sum": contour the sum of the querydata time steps in (valid time - interval_start, valid time], e.g. a 72 hour precipitation sum of Precipitation1h with interval_start 4320. Needs a positive interval_start; not with tfp, heatmap or sampling. A grid point missing at any step is missing.</td></tr>
<tr><td>inside</td><td><i>Map</i></td><td>-</td><td colspan="2">Intersect isoband with the map</tr>
<tr><td>outside</td><td><i>Map</i></td><td>-</td><td colspan="2">Subtract map from isoband.</tr>
<tr><td>intersect</td><td><i>[Intersection]</i> or <i>Intersection</i></td><td>-</td><td colspan="2">Alternate isoband(s) with which to intersect.</td></tr>
<tr><td>closed_range</td><td>bool<td>true</td><td>True if the last isoband is a closed interval. For example for percentages one would want range 90 <= x <= 100 instead of 90 <= x < 100.</td></tr>
<tr><td>validate</td><td>bool</td><td>false</td><td>True if the geometries are to be validated (slow, for debugging purposes)</td></tr>
<tr><td>strict</td><td>bool</td><td>false</td><td>In strict mode invalid geometries cause an error. Extra information will be dumped to the journal and attached to the thrown exception</td></tr>
<tr><td>desliver</td><td>bool</td><td>false</td><td>True if sliver polygons are to be removed</td></tr>
<tr><td>subdivide</td><td>int</td><td>0</td><td>Bilinear cell subdivision for smoother isoband boundaries. 0 (default) keeps the classic linear marching-squares straight segment between each pair of cell edge intersections. N in [2..10] splits every interior level-curve segment into N chords with N-1 samples on the true bilinear level curve. N=1 is accepted as a no-op. Most visible when individual grid cells are large relative to screen pixels and have high corner-value contrast (e.g. a single high radar pixel surrounded by zeros turns from a sharp diamond into a rounded four-lobed blob). Forwarded to the contour engine and further to <a href="https://github.com/fmidev/smartmet-library-trax">trax</a>.</td></tr>
<tr><td>subdivide_min_cell_pixels</td><td>double</td><td>2.0</td><td>Automatic sub-pixel gate on <code>subdivide</code>. When &gt;0, the effective subdivision count is forced to 0 whenever the projected data cells are smaller than this many output pixels across their shorter dimension; interior bilinear samples would not be visible at that scale. Estimated from an approximate median of a 5x5 uniform sub-lattice of the projected coordinate matrix. Set to 0 to disable the gate entirely and always honour the <code>subdivide</code> value.</td></tr>
</table>

In automatic qid and class generation "." will be replaced by ",", since "." is reserved for JSON paths. If both the lower limit and upper limit are undefined, "nan" will be used to fill the pattern. If only the lower limit is missing, "-inf" will be used. If only the upper limit is missing, "inf" will be used.

#### IsolineLayer

The isoline layer can be used  to add isolines to the view. Isolines can be used  to present several  kinds of data like pressure variations, altitude variations, etc.

The table below shows a simple example  on the usage of   the isoline layer.


<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
  "title": "MyPressure",
  "projection":
   {
     "xsize": 300,
      "ysize": 550,
      "crs": "EPSG:2393",
      "bboxcrs": "EPSG:4326",
      "cy": 64.8,
      "cx": 25.4,
      "resolution": 2.5
   },
   "views": [
       {  // *** View 1
       "layers": [
      { // *** Layer 1 : Map
         "layer_type": "map",
         "map":
         {
          "schema": "natural_earth",
          "table": "europe_country_wgs84"
         },
         "attributes":
         {
          "class": "Europe"
         }
      },
      { // *** Layer 2 : Isoline
           "layer_type": "isoline",
           "isolines": "json:isolines/pressure.json",
           "css": "isolines/pressure.css",
           "parameter": "Pressure",
           "attributes" :
           {
            "class" : "Pressure"
           }
        }
       ]
     }
    ]
}
}</sub></code></pre></td><td><img src="images/isoline_ex.png"></td></tr>
</table>

The table below contains a list of attributes that can be defined for the isoline layer in addition to the common layer attributes.


<pre><b>IsolineLayer</b></pre>
| Name            | Type                         | Default value | Description                                                                                                                                    |
| --------------- | ---------------------------- | ------------- | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| parameter       | (string)                     | -             | The parameter name for the isolines.                                                                                                           |
| level           | (double)                     | -             | The querydata level value. By default the first level is used.                                                                                 |
| interpolation   | (string)                     | linear        | linear or logarithmic                                                                                                                          |
| isolines        | [Isoline]                    | -             | An array of Isoline structures or set of parameters which define how array of Isoline structures are generated (see. isolines-attribute below) |
| autoqid         | (string)                     | -             | Pattern for generating a qid for each isoline, for example "temperature_{}"                                                                    |
| autoclass       | (string)                     | -             | Pattern for generating a class for each isoline, for example "Temperature_{}"                                                                  |
| precision       | (double)                     | 1.0           | Precision of SVG coordinates.                                                                                                                  |
| unit_conversion | (string)                     | -             | Name of desired unit conversion. Unit conversions are listed in the configuration file.                                                        |
| multiplier      | (double)                     | 1.0           | A multiplier for valid data values for unit conversion purposes.                                                                               |
| offset          | (double)                     | 0.0           | An offset for valid data values for unit conversion purposes.                                                                                  |
| smoother        | _Smoother_                   | -             | Smoother settings for the 2D grid data.                                                                                                        |
| sampling        | _Sampling_                   | -             | Sampling settings for the 2D grid data.                                                                                                        |
| extrapolation   | int                          | 0             | How many grid cells to extrapolate data into regions with unknown values.                                                                      |
| minarea         | area                         | -             | Minimum area for closed linestrings in the unit of areaunit (km^2). "2km2" or "10px2" set the unit.                                                                                                   |
| areaunit        | (string)                     | km^2          | Units for minarea setting. km^2 or px^2|
| inside          | _Map_                        | -             | Intersect isoband with a map                                                                                                                   |
| outside         | _Map_                        | -             | Subtract map from isoband                                                                                                                     |
| intersect       | _[Intersect]_ or _Intersect_ | -             | Alternate isoband(s) with which to intersect.                                                                                                  |
| filter          | _Isofilter_                  | -             | Lowpass filter for the isolines.                                                                                                               |
| tfp             | object                       | -             | Thermal Front Parameter settings, see [TFP metaparameter](#tfp-metaparameter-isoband-and-isoline-layers).                                      |
| validate        | bool                         | false         | True if the geometries are to be validated (slow, for debugging purposes)                                                                      |
| strict          | bool                         | false         | In strict mode invalid geometries cause an error. Extra information will be dumped to the journal and attached to the thrown exception         |
| desliver        | bool                         | false         | True if sliver polygons are to be removed                                                                                                      |
| subdivide       | int                          | 0             | Bilinear cell subdivision for smoother isolines. 0 = off (classic linear marching squares). 2..10 inserts N-1 samples on the true bilinear level curve between consecutive cell edge intersections. See the isoband layer entry for details. |
| subdivide\_min\_cell\_pixels | double          | 2.0           | Automatic sub-pixel gate on `subdivide`. Effective subdivision is forced to 0 when projected data cells are smaller than this many output pixels. Set to 0 to disable.                                                                        |

In automatic qid/class generation "." will be replaced by ",", since "." is reserved for JSON path definitions.

##### isolines-attribute

Isolines are defined by using isolines-attribute. There are two alternative ways to define the attribute

1) Define explicitly array of Isoline structures

Example:

<pre><code>
"isolines":
{
[
    {
        "qid": "pressure_950",
        "value": 950,
	"attributes": {}
    },
    {
        "qid": "pressure_960",
        "value": 960,
	"attributes": {}
    },
    {
        "qid": "pressure_970",
        "value": 970,
	"attributes": {}
    },
    {
        "qid": "pressure_980",
        "value": 980,
	"attributes": {}
    },
    {
        "qid": "pressure_990",
        "value": 990,
	"attributes": {}
    },
    {
        "qid": "pressure_1000",
        "value": 1000,
	"attributes": {}
    },
    {
        "qid": "pressure_1010",
        "value": 1010,
	"attributes": {}
    },
    {
        "qid": "pressure_1020",
        "value": 1020,
	"attributes": {}
    },
    {
        "qid": "pressure_1030",
        "value": 1030,
	"attributes": {}
    },
    {
        "qid": "pressure_1040",
        "value": 1040,
	"attributes": {}
    },
    {
        "qid": "pressure_1050",
        "value": 1050,
	"attributes": {}
    },
]
}
</code></pre>

2) Define set of parameters which are used to generate Isoline structures. The following parameters must be defined:

| Name       | Type                                | Description                                                                       | Note                                  | Example                       |
| ---------- | ----------------------------------- | --------------------------------------------------------------------------------- | ------------------------------------- | ----------------------------- |
| qidprefix  | string                              | Prefix of the isoline ids, which become qidprefix_value. Ignored if autoqid is set. | optional, the default ids are 'isoline_value' | qidprefix="pressure_isoline" |
| startvalue | int/double                          | Value of first Isoline.                                                           |                                       | startvalue=900                |
| endvalue   | int/double                          | Value of last Isoline                                                             |                                       | endvalue=1100                 |
| interval   | int/double                          | The interval between two successive Isolines.                                     |                                       | interval=10                   |
| except     | int/double or array of ints/doubles | The interval is not shown if it is divisible by except value(s) (modulo-operator) | optional                              | except=5 or except=[3,5]      |

Example:

<pre><code>
                {
		    "qid": "l4",
                    "layer_type": "isoline",
                     "isolines": 
		    {  
			"qidprefix": "isoline_main", 
			"startvalue": 900, 
			"endvalue": 1100,
			"interval": 5
		    },
                    "css": "isolines/pressure.css",
                    "parameter": "Pressure",
		    "attributes":
		    {
			"fill": "none",
			"stroke": "#333",
			"stroke-width": "1.5px"
		    }
                },
                {
		    "qid": "l5",
                    "layer_type": "isoline",
                    "isolines": 
		    {  
			"qidprefix": "isoline_sub", 
			"startvalue": 900, 
			"endvalue": 1100,
			"interval": 2,
			"except": 5
		    },
                    "css": "isolines/pressure.css",
                    "parameter": "Pressure",
		    "attributes":
		    {
			"fill": "none",
			"stroke": "red",
			"stroke-dasharray": "10,5",
			"stroke-width": "1.0px"
		    }
		}
</code></pre>

##### TFP metaparameter (isoband and isoline layers)

Both `IsobandLayer` and `IsolineLayer` accept `"parameter": "TFP"` as a metaparameter
that causes the layer to compute Hewson's Thermal Front Parameter on the fly from an
underlying scalar field before contouring. This is intended as a *diagnostic*
display — a clean isoband plot of TFP is one of the standard forecaster tools for
spotting frontal zones, moisture boundaries, jet-stream edges, and so on. It makes no
binary "is there a front here" decisions.

The underlying scalar field is configured in a `"tfp"` block on the layer:

| Name              | Type   | Default                  | Description |
| ----------------- | ------ | ------------------------ | ----------- |
| field             | string | `"PotentialTemperature"` | The underlying scalar field to compute TFP on. Any scalar is admissible — θ, θw (`PseudoAdiabaticPotentialTemperature`), θe, humidity, wind speed, potential vorticity — and the choice determines what kind of feature the TFP highlights. |
| smoothing_passes  | int    | `3`                      | Number of separable 1-2-1 binomial smoother passes applied to the underlying field before TFP. TFP is a second derivative and strongly amplifies grid-scale noise; without smoothing the result is unreadable on typical NWP grids. At most 100. |
| min_gradient      | double | `0.0`                    | If non-zero, mask TFP to missing wherever `|∇field|` is below this threshold. Suppresses TFP noise in regions with no real gradient. |
| scale             | double | `1.0`                    | Multiplies the TFP result before contouring, for example to bring different underlying fields onto a shared colour scale (e.g. 1e10 for θ, 1e9 for humidity). |

TFP has units of `(units of field) / m²`. For potential temperature that's K/m²; Hewson
scales by `(100 km)²` so "1 unit" in his paper equals 10⁻¹⁰ K/m². The supplied test
CSS (`isobands/tfp.css`) uses that scale.

Which underlying field to use depends on what you want to see:

| Field                                      | Typical level | Highlights                                        |
| ------------------------------------------ | ------------- | ------------------------------------------------- |
| `PotentialTemperature` (θ)                 | 850 hPa       | Classical thermal fronts.                         |
| `PseudoAdiabaticPotentialTemperature` (θw) | 850 hPa       | Moisture-aware fronts; Hewson's preferred choice. |
| `Humidity` / specific humidity             | 850 hPa       | Dry lines, moisture boundaries.                   |
| `WindSpeedMS`                              | 300 hPa       | Jet-stream edges, jet streaks.                    |
| Potential vorticity                        | upper levels  | Dynamical tropopause, PV-stream features.         |

If you want *objective front detection* (not just a diagnostic display), the most
complete open implementation is Spensberger's `dynlib` (University of Bergen; Fortran
with Python bindings, includes Hewson-style routines tuned against ERA5 climatologies).
Schemm, Sprenger & Wernli 2018 is a simpler first-derivative alternative based on
|∇θe|. Neither is wrapped into this plugin; they would be the natural starting points
if automatic detection ever becomes a requirement.

Example (TFP of θ at 850 hPa):

```json
{
    "layer_type": "isoband",
    "parameter": "TFP",
    "level": 850,
    "tfp":
    {
        "field": "PotentialTemperature",
        "smoothing_passes": 3
    },
    "css": "isobands/tfp.css",
    "isobands": "json:isobands/tfp"
}
```

#### IsolabelLayer

The isolabel layer is derived from the isoline layer, and thus inherits all its settings. The settings below are then available for positioning isovalues on the isolines.
It is also possible to refer to the isolines that would be generated by an isoband layer, or to list to generate isovalues explicitly without referring to another layer.

<pre><b>IsolabelLayer</b></pre>
| Name               | Type      | Default value  | Description                                                                                              |
| ------------------ | --------- | -------------- | -------------------------------------------------------------------------------------------------------- |
| label              | Label     | -              | Label settings including the orientation                                                                 |
| angles             | [double]  | [0,-45,45,180] | Orientations in which local maxima are searched for suitable label positions.                            |
| upright            | bool      | false          | Optionally turn labels upright if their angle is outside -90...90                                        |
| max_angle          | double    | 60             | Allow label angles only in range -60...60                                                                |
| min_isoline_length | double    | 50             | Minimum length of the isoline in pixels for placing any labels                                           |
| min_distance_other | double    | 20             | Minimum distance to labels on isolines with another value                                                |
| min_distance_same  | double    | 50             | Minimum distance to labels on isolines with the same value                                               |
| min_distance_self  | double    | 200            | Minimum distance to labels on the same isoline segment                                                   |
| min_distance_edge  | double    | 10             | Minimum distance from the label centre to the image edge                                                 |
| max_distance_edge  | double    | 9999           | Maximum distance from the label centre to the image edge                                                 |
| max_curvature      | double    | 90             | Maximum integrated turn (degrees) along the polyline within `±stencil_size` of the candidate             |
| stencil_size       | int       | 5              | Search N adjacent points when looking for extrema and calculating the local curvature.                   |
| isovalues          | [double]  | -              | Array of isovalue to be used.                                                                            |
| isobands           | [Isoband] | -              | Array of isoband structures. All potential values will be extracted and inserted to the isovalues array. |
| isolines           | [Isoline] | -              | Array of isoline structures. All values will be extracted and inserted to the isovalues array.           |
| textattributes     | [Attributes] | -           | Attributes to be assigned separately for each label                                                      |

The isovalues parameter may also be a JSON object with start, stop and step (default=1) doubles.

The placement algorithm — multi-angle local-extremum scan, divisibility-weighted MST selection, data-probed orientation — is documented in [isolabel_algorithms.md](isolabel_algorithms.md), with a gallery of rendered tests showing each tunable in action.

#### SymbolLayer

The symbol layer can be used to add different kinds of symbols to the view. The symbols are added at  the given locations and the type of the symbol depends on the value of the field defined by the "parameter" attribute. The actual symbol figures are stored in the file systems s SVG images.

The table below shows a simple example  on the usage of   the symbol layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
    "title": "MyWeatherSymbols",
    "refs":
  {
      "myprojection": "json:maps/finlandprojection.json",
      "finland":  {
       "schema": "natural_earth",
       "table": "finland_country_wgs84",
       "minarea": 100,
       "mindistance": 1
      }
    },
    "projection": "ref:refs.myprojection",
    "views": [
   {
    "attributes":  { "id": "view1" },
       "layers": [
    {
         "layer_type": "map",
         "map": {
          "schema": "natural_earth",
           "table": "finland_country_wgs84",
          "minarea": 80,
           "mindistance": 5
         },
         "attributes": {
           "id": "europe_country_lines",
           "fill": "none",
           "stroke": "#666",
           "stroke-width": "0.5pt"
         }
       },
      {
        "layer_type": "symbol",
        "css": "symbols/weather.css",
        "symbols": "json:symbols/weather.json",
        "parameter": "weathersymbol",
        "scale": 1.25,
        "positions": {
         "layout": "latlon",
         "locations": [
             { "longitude": 24.93417, "latitude": 60.17556 },
             { "longitude": 28.27838, "latitude": 61.02292 },
             { "longitude": 21.85943, "latitude": 61.57477 },
             { "longitude": 25.60742, "latitude": 62.20806 },
             { "longitude": 27.89568, "latitude": 62.94718 },
             { "longitude": 23.13066, "latitude": 63.83847 },
             { "longitude": 27.40756, "latitude": 64.13355 },
             { "longitude": 24.56371, "latitude": 65.73641 },
             { "longitude": 28.15806, "latitude": 67.29250 },
             { "longitude": 24.15138, "latitude": 67.60517 },
             { "longitude": 27.02881, "latitude": 68.90596 }
         ],

         "dx": -20,
         "dy": -20
        }
      }]
  }]

}</sub></code></pre></td><td><img src="images/symbols_ex.png"></td></tr>
</table>

The table below contains a list of attributes that can be defined for the symbol layer in addition to the common layer attributes.

<pre><b>SymbolLayer </b></pre>
| Name            | Type                    | Default value | Description                                                                                   |
| --------------- | ----------------------- | ------------- | --------------------------------------------------------------------------------------------- |
| parameter       | (string) or array       | -             | The parameter for the symbols, or a list of observation sources, see [Parameter lists](#parameter-lists). |
| unit_conversion | (string)                | -             | Name of desired unit conversion. Unit conversions are listed in the configuration file.       |
| multiplier      | (double)                | 1.0           | A multiplier for valid data values for unit conversion purposes.                              |
| offset          | (double)                | 0.0           | An offset for valid data for unit conversion purposes.                                        |
| level           | (double)                | -             | The querydata level value. By default the first level is used.                                |
| positions       | _Positions_             | -             | The positions for the symbols.                                                                |
| minvalues       | int                     | 0             | Minimum required number of valid values (or return error response)                            |
| maxdistance     | length                  | 5             | Maximum distance for a station to be accepted close enough to the position (plain numbers in kilometres).                   |
| dx              | (int)                   | -             | Common positional adjustment for all symbols.                                                 |
| dy              | (int)                   | -             | Common positional adjustment for all symbols.                                                 |
| scale           | (double)                | -             | Scale factor for the symbols.                                                                 |
| symbol          | (string)                | -             | The default symbol. This is mostly useful for marking all the positions with a single symbol. |
| symbols         | _[AttributeSelection]_  | -             | The symbols for different data values.                                                        |
| mindistance     | int                     | -             | Minimum distance in pixels between symbols.                                                   |
| priority        | string or array         | -             | Priority order of symbols, see below.                                                         |
| rendering_order | string                  | "normal"      | Rendering order of the symbol is normal or reverse with respect to priority                   |

Note that assigning a proper scale for symbols with CSS or SVG attributes alone  is difficult. Using the scale-attribute eases the  scaling of the symbols.

Observation symbols (in particular lightning data) can be replayed in observation time
order as an animated WebP image by setting "frames" in the product level "webp" tag, see
[WebP time animation](#webp-time-animation).

##### mindistance and priority

<pre><b>Allowed priority values</b></pre>
| Value      | Description                                                                                       |
| ---------- | ------------------------------------------------------------------------------------------------- |
| min        | Symbols with smallest value are drawn first.                                                      |
| max        | Symbols with biggest value are drawn first.                                                       |
| extrema    | Symbols with biggest mean deviation drawn first.                                                  |
| none       | Symbols are treated equally, there is no priority order.                                          |
| [83,82,81] | Symbols with values 83,82,81 are drawn first in the order given, the rest have no priority order. |

Symbols are drawn on the map starting from the highest priority. If there already is a symbol nearby on the map (mindistance parameter), the symbol is not shown. Regarding mindistance and priority parameters the same logic is applied in Arrow-, Number- and CloudCeilingLayers.

For observations in symbol and number layers the priority list may depend on the value of another
parameter. The setting is then a list of conditional priority lists, and for each station the first
list whose limits accept the value of the parameter is used. The limits are inclusive, and a list
without a parameter is used unconditionally. If the value is missing, only unconditional lists apply.
For example, rain is prioritized over snow in winter and the other way around in summer:

```
"priority":
[
    { "parameter": "t2m", "hilimit": 0, "priority": [ 65, 63, 61, 75, 73, 71 ] },
    { "parameter": "t2m", "lolimit": 0, "hilimit": 10, "priority": [ 75, 65, 73, 63, 71, 61 ] },
    { "priority": [ 75, 73, 71, 65, 63, 61 ] }
]
```

Since all the stations are prioritized together, mindistance works normally across the
temperature limits.

##### Parameter lists

The parameter of an observation symbol or number layer may be a list of sources instead of a single
parameter name. Each element is either a parameter name or an object with the following settings:

| Name       | Type     | Default value      | Description                                                    |
| ---------- | -------- | ------------------ | -------------------------------------------------------------- |
| parameter  | string   | -                  | The parameter name.                                            |
| producer   | (string) | the layer producer | The producer to read the parameter from.                       |
| keyword    | (string) | -                  | Read the stations of the keyword instead of the layer positions. |
| multiplier | double   | 1.0                | A multiplier for valid values of this source.                  |
| offset     | double   | 0.0                | An offset for valid values of this source.                     |

The sources are read in the listed order, and for each station the first valid value wins.
The layer level multiplier and offset are applied after the source specific ones. For example,
the following combines ww codes of foreign stations with WaWa codes of Finnish stations, which
are shifted to the range 100-199 so that the same symbol table can be used for both:

```
"parameter":
[
    { "parameter": "WW", "producer": "foreign", "keyword": "synop_foreign" },
    { "parameter": "WaWa", "producer": "observations_fmi", "keyword": "synop_fi", "offset": 100 }
]
```

The time dimension of the layer is still defined by the producer of the layer.

#### ArrowLayer

The arrow layer is usually used for showing wind directions on the map. Technically it can be used for showing all kinds of directions. 

The table below shows a simple example  on the usage of   the arrow layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
  "title": "MyWindDirections",
  "projection":
   {
     "xsize": 300,
      "ysize": 550,
      "crs": "EPSG:2393",
      "bboxcrs": "EPSG:4326",
      "cy": 64.8,
      "cx": 25.4,
      "resolution": 2.5
   },
   "views": [
  {  // *** View 1
      "layers": [
    { // *** Layer 1 : Map
      "layer_type": "map",
      "map":
      {
        "schema": "natural_earth",
        "table": "europe_country_wgs84"
       },
       "attributes":
       {
        "class": "Europe"
       }
    },

    { // *** Layer 2 :Wind arrows
      "layer_type": "arrow",
      "css": "arrows/windarrow.css",
      "direction": "WindDirection",
      "speed": "WindSpeedMS",
      "attributes":
      {
        "id": "wind_arrows",
        "class": "WindArrow",
        "mask": "url(#windlegendmask)"
       },
       "arrows": "json:arrows/windarrow.json",
       "positions":
       {
        "x": 5,
        "y": 5,
        "dx": 30,
        "dy": 30,
        "ddx": 15
       }
    } ]
   } ]
}</sub></code></pre></td><td><img src="images/arrow_ex.png"></td></tr>
</table>


The table below contains a list of attributes that can be defined for the arrow layer in addition to the common layer attributes. 

<pre><b>ArrowLayer </b></pre>
| Name             | Type                    | Default value | Description                                                                                                                                |
| ---------------- | ----------------------- | ------------- | ------------------------------------------------------------------------------------------------------------------------------------------ |
| direction        | (string)                | -             | The parameter name for the arrow direction.                                                                                                |
| speed            | (string)                | -             | The parameter name for speed, if one is needed.                                                                                            |
| u                | (string)                | -             | The parameter name for the U-component of the speed vector.                                                                                |
| v                | (string)                | -             | The parameter name for the V-component of the speed vector.                                                                                |
| fixeddirection   | (double)                | -             | Fixed direction value for testing purposes.                                                                                                |
| fixedspeed       | (double)                | -             | Fixed speed value for testing purposes.                                                                                                    |
| level            | (double)                | -             | The querydata level value. By default the first level is used.                                                                             |
| symbol           | (string)                | -             | The default symbol for the arrows. May be overridden in the arrows-definitions. The special value "windbarb" has not yet been implemented. |
| scale            | (double)                | -             | Scale factor for the symbols                                                                                                               |
| unit_conversion  | (string)                | -             | Name of desired unit conversion. Unit conversions are listed in the configuration file.                                                    |
| multiplier       | (double)                | -             | Multiplier for the speed parameter                                                                                                         |
| offset           | (double)                | -             | Offset for the speed parameter                                                                                                             |
| minrotationspeed | (double)                | -             | Minimum required speed for the arrow to be rotated at all                                                                                  |
| dx               | (int)                   | -             | Common positional adjustment for all arrows.                                                                                               |
| dy               | (int)                   | -             | Common positional adjustment for all arrows.                                                                                               |
| southflop        | boolean                 | false         | Set to true if the arrow symbol should be flipped horizontally in the southern hemisphere (used for wind barbs).                           |
| northflop        | boolean                 | false         | Set to true if the arrow symbol should be flipped horizontally in the northern hemisphere.                                                 |
| flip             | boolean                 | false         | Set to true if the arrow symbol should always be flipped vertically.                                                                       |
| positions        | _Positions_             | -             | Arrow position generation definitions.                                                                                                     |
| minvalues        | int                     | 0             | Minimum required number of valid values (or return error response)                                                                         |
| maxdistance      | length                  | 5             | Maximum distance for a station to be accepted close enough to the position (plain numbers in kilometres).                                                                |
| arrows           | _[AttributeSelection]_  | -             | SVG attribute selection for speed dependent arrows.                                                                                        |
| mindistance      | int                     | -             | Minimum distance in pixels between arrows.                                                                                                 |
| rendering_order  | string                  | "normal"      | Rendering order of the symbol is normal or reverse with respect to priority                                                                |
| priority         | string or integer array | -             | Priority order of arrows.                                                                                                                  |

Note: A direction parameter is sufficient to draw arrows. An additional speed component may be defined to style the arrows depending on the speed. Both U- and V-components must be specified if used, but these cannot be used simultaneously with the direction and speed parameters.


#### NumberLayer

The number layers is used  to add numerical values for  temperatures, pressures, rain amounts, etc. in  the view. 


The table below shows a simple example  on the usage of   the number layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
   "title": "Temperature Overlay",
   "refs":
  {
    "myprojection": "json:maps/finlandprojection.json"
   },
   "projection": "ref:refs.myprojection",
   "views": [
     {  // *** View 1
     "layers": [
    { // *** Layer 1 : Map
      "layer_type": "map",
      "map":
      {
        "schema": "natural_earth",
        "table": "europe_country_wgs84"
       },
       "attributes":
       {
        "class": "Europe"
       }
    },
      { // *** Layer 2 : Numbers
       "layer_type": "number",
       "css": "numbers/numbers.css",
       "parameter": "Temperature",
       "attributes":
      {
         "class": "Number",
        "mask" : "url(#legendmask)"
        },
        "label": "json:numbers/integers.json",
        "positions":
      {
        "x": 20,
        "y": 18,
        "dx": 30,
        "dy": 30,
        "ddx": 15
       }
        } ]
  } ]
}</sub></code></pre></td><td><img src="images/numbers_ex.png"></td></tr>
</table>


The table below contains a list of attributes that can be defined for the number layer in addition to the common layer attributes.

<pre><b>NumberLayer </b></pre>
| Name            | Type                    | Default value | Description                                                                             |
| --------------- | ----------------------- | ------------- | --------------------------------------------------------------------------------------- |
| parameter       | (string) or array       | -             | The parameter name for the numbers, or a list of observation sources, see [Parameter lists](#parameter-lists). |
| level           | (double)                | -             | The querydata level value. By default the first level is used.                          |
| positions       | _Positions_             | -             | The positions for the numbers.                                                          |
| minvalues       | int                     | 0             | Minimum required number of valid values (or return error response)                      |
| maxdistance     | length                  | 5             | Maximum distance for a station to be accepted close enough to the position (plain numbers in kilometres).             |
| label           | _Label_                 | -             | Label definitions.                                                                      |
| numbers         | _[AttributeSelection]_  | -             | SVG attribute selection based on the value of the label.                                |
| symbol          | (string)                | -             | A symbol drawn below each number. The numbers selection may override it with its own symbol. |
| scale           | (double)                | -             | Scale factor for the symbols. Has no effect on the numbers.                             |
| unit_conversion | (string)                | -             | Name of desired unit conversion. Unit conversions are listed in the configuration file. |
| multiplier      | (double)                | 1.0           | A multiplier for valid data values for unit conversion purposes.                        |
| offset          | (double)                | 0.0           | An offset for valid data for unit conversion purposes.                                  |
| mindistance     | int                     | -             | Minimum distance in pixels between numbers.                                             |
| rendering_order | string                  | "normal"      | Rendering order of the symbol is normal or reverse with respect to priority             |
| priority        | string or integer array | -             | Priority order of numbers.                                                              |

#### NullLayer

Null layers are merely placeholders for definitions which will be inserted into the block if a suitable STYLES option is used and the qid settings match. Sample use cases for null layers include

 * enabling numbers over isobands
 * enabling symbols over the underlying image
 * enabling arrows over isobands
 * enabling isolabels over isobands

#### CloudCeilingLayer

The cloud_ceiling layer is used for cloud ceiling observations (ie. the height of the base of the lowest clouds when the cloud amount is more than falf of the sky: broken, overcast or obscured)

The table below shows a simple example on the usage of the cloud_ceiling layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{
    "title": "Cloud Ceiling",
    "abstract": "Cloud ceiling from FMI's AWS-stations",
    "producer": "observations_fmi",
    "interval_start": 15,
    "interval_end": 0,
    "language": "fi",
    "projection": {},
    "views": [{
	"qid": "v1",
	"attributes": {
	    "id": "view1"
	},
	"layers": [
	    {
		"qid": "finland",
		"layer_type": "map",
		"map":
		{
		    "schema": "natural_earth",
		    "table": "admin_0_countries",
		    "where": "iso_a2 IN ('FI','AX')"
		},
		"attributes": {
		    "id": "finland_country",
		    "fill": "rgb(255, 255, 204)"
		}
	    },
            {
                "qid": "finland-roads",
                "layer_type": "map",
                "map": {
                    "schema": "esri",
                    "table": "europe_roads_eureffin",
                    "where": "cntryname='Finland'",
                    "lines": true
                },
                "attributes": {
                    "class": "Road"
                }
            },
            {
		"qid": "borders",
		"layer_type": "map",
		"css": "maps/map.css",
		"map": {
                    "lines": true,
                    "schema": "esri",
                    "table": "europe_country_wgs84",
                    "mindistance": 2.5,
                    "minarea": 10
		},
		"attributes": {
                    "class": "Border",
                    "id": "BorderMap"
		}
            },
	    {
                "qid": "cities",
                "layer_type": "location",
                "keyword": "ely_cities",
                "css": "maps/map.css",
                "symbols": {
                    "default": [
                        {
                            "symbol": "city"
                        }
                    ]
                }
            },
	    {
		"qid": "cloud_ceiling_observations",
		"layer_type": "cloud_ceiling",
		"keyword": "synop_fi",
		"priority": "min",
		"mindistance": 35,
		"attributes": {
		    "fill": "rgba(0,0,255,1.00)", 
		    "font-family": "Verdana", 
		    "font-size": "16px", 
		    "text-anchor": "middle", 
		    "stroke": "#000000", 
		    "stroke-width": 0.5
		},		
		"label": {		    
		    "padding_char": "0",
		    "padding_length": 3,
		    "missing": "-",
		    "multiple": 100,
		    "dx": 6,
		    "dy": -10,
		    "rounding": "towardzero"
		}
	    }
        ]
    }]
}
</sub></code></pre></td><td><img src="images/cloud_ceiling.png"></td></tr>
</table>

The cloud_ceiling layer is inherited from number layer so the same attributes are available. Label object has two new attributes 'padding_char' and 'padding_length' to format numbers.
The layer reads the cloud amount and cloud base height observations itself, so unlike in the number layer no "parameter" setting is needed.

| Name    | Type               | Default value | Description                                                          |
| ------- | ------------------ | ------------- | -------------------------------------------------------------------- |
| keyword | (string)           | -             | The geonames keyword identifying the stations.                       |
| fmisid  | string or [string] | -             | The stations as fmisid numbers. Used only if keyword is not given.   |



#### StreamLayer

The streamline layer is used for visualizing directional parameters such as wind direction, wave direction, ice drift direction etc.

<img src="images/streamline.png">

The table below contains a list of attributes that can be defined for the streamline layer in addition to the common layer attributes.

<pre><b>StreamLayer </b></pre>
| Name        | Type     | Default value | Description                                          |
| ----------- | -------- | ------------- | ---------------------------------------------------- |
| parameter   | (string) | -             | The parameter name for the direction.                |
| u           | (string) | -             | Alternative U-component parameter for the direction. |
| v           | (string) | -             | Alternative V-component parameter for the direction. |
| min_length  | (int)    | 5             | Minimum generated stream line length in pixels.      |
| max_length  | (int)    | 2048          | Maximum generated stream line length in pixels.      |
| line_length | (int)    | 32            | Length of a stream line segment in pixels.           |
| xstep       | (int)    | 20            | Streamline start point step size in x-direction. The number of start points in the image is limited to 50000. |
| ystep       | (int)    | 20            | Streamline start point step size in y-direction. The number of start points in the image is limited to 50000. |
| precision   | (double) | 1.0           | Precision of the generated coordinates.              |


#### PictorialLayer

The pictorial layer draws the weather as small engraved pictures in the manner of old sea charts: trains of breaking waves where the sea is rough, and curling wind lines where the wind is strong. The pictures are generated from the data as SVG paths, so there are no symbols to define. The setting `subject` selects what is drawn. A product which shows both has one layer for the waves and another one for the wind.

<img src="images/dali/pictorial_map.png">

The strength is read from the build of a picture instead of a gradual change of its size:

* **Waves** (`"subject": "waves"`). A wave train has two, three or four crests according to the class of the wave height (`classes`, by default from 3, 4 and 5 metres). Nothing is drawn below the first limit. The height of the main crest in pixels is `scale` times the wave height, limited to the range from `minheight` to `maxheight`. If `direction` is given the train faces the way the waves travel, to the left or to the right. With `skew` the water line of the train also climbs or falls towards the direction of travel, by the given angle at most. The train is sheared and not turned, so the crests stay upright. A train is kept on the water: if a part of it would lie where there is no wave data it is moved sideways inside its cell, then drawn with fewer crests, and finally left out.
* **Wind** (`"subject": "wind"`). A wind mark is a small comb of one to four lines which follow the wind through the place of the mark and curl over at the end towards which the wind blows. The number of curled lines is the class of the wind speed (`classes`, by default from 10.8, 13.9, 17.2 and 20.8 m/s, which are 6 to 9 on the Beaufort scale). Nothing is drawn below the first limit. The exception is the land when the `land` group is given: there a wind of at least `land.limit` gets the mark of one line at `land.scale` of its size, to show where the wind blows. The wind is given as `speed` and `direction` or as the components `u` and `v`.

The pictures are few by design. They stand on a lattice of square cells of `spacing` pixels. A cell holds at most one picture, which is placed at the highest value in the middle half of the cell and always stays inside the cell, so the pictures of a layer never overlap. Every cell then moves its picture by an offset of its own, at most `jitter` times the spacing sideways and vertically and only in the room which the picture has in its cell, so that the pictures of a wide storm do not stand in rows. A picture which nearly fills its cell, such as a train of four crests, has little room to move. A wave train which would not be at sea after the move and a wind mark whose wind is not known there stay where they were, and with `"jitter": 0` every picture stands at its place. `pattern` selects the cells in use: it is a list of equally long strings which is repeated over the lattice, and a cell is left empty where the pattern has a dot. The defaults interleave the two subjects. The waves take every other cell of a lattice of 112 pixels like the dark squares of a chessboard, and the wind takes three quarters of each light square on a lattice of 56 pixels. A wind mark then never meets a wave train, and there are three places for a wind mark for each place of a wave train.

The lattice is fixed to the pixel grid of the image continued to the origin of the coordinate system, and the offsets of the cells and the small variations between the pictures depend only on the cell. Adjoining images on the same pixel grid, such as map tiles, therefore draw exactly the same picture in a cell which they share, and a picture which reaches over the edge of a tile continues in the next one. A picture of a cell on the edge of the image may reach outside the image area, so in a product of several views `clip` should be set to keep the pictures of a view from leaking into its neighbours. All sizes are in pixels: zooming in does not enlarge the pictures but shows more of them.

The layer reads gridded forecast data from the querydata engine or from the grid engine (`"source": "grid"`); observations and point data are errors. With grid data the projection must be given, `"crs": "data"` cannot be used, and the parameter names may carry the producer, the geometry and the level as in the other grid layers (`"U-MS:pal_skandinavia:5900"`). The common settings `producer`, `level`, `multiplier`, `offset` and `unit_conversion` work as in the other data layers, and the class limits are in the units of the converted values. The layer can also be used in WMS, WMTS and OGC API Tiles layers. It has no legend and no GetFeatureInfo output. It is drawn in the image formats only (SVG, PNG, WebP and PDF): the GeoJSON, KML, vector tile, GeoTIFF and data tile outputs do not include it.

Without a `css` setting and a `class` attribute the layer draws with the ink of the engraved maps: stroke `#382d24` and fill `#392a20`, unless the attributes of the layer set them. The outlines are 1.1 pixels and the details 0.76 pixels wide.

The layers of the image above (the test product `pictorial_map`):

<pre><code><sub>
{
    "qid": "waves",
    "layer_type": "pictorial",
    "subject": "waves",
    "parameter": "SigWaveHeight",
    "direction": "WaveDirection",
    "skew": 30,
    "attributes":
    {
        "opacity": 0.8
    }
},
{
    "qid": "wind",
    "layer_type": "pictorial",
    "subject": "wind",
    "u": "WindUMS",
    "v": "WindVMS",
    "land":
    {
        "parameter": "LandSeaMask"
    },
    "attributes":
    {
        "opacity": 0.8
    }
}
</sub></code></pre>

The table below contains a list of attributes that can be defined for the pictorial layer in addition to the common layer attributes. A setting of the other subject is an error.

<pre><b>PictorialLayer </b></pre>
| Name      | Type     | Default value | Description |
| --------- | -------- | ------------- | ----------- |
| subject   | (string) | -             | What is drawn: "waves" or "wind". Required. |
| parameter | (string) | -             | Waves: the parameter name for the wave height. Required for waves. |
| direction | (string) | -             | The parameter name for the direction the waves or the wind come from in degrees. Optional for waves, for wind used together with `speed`. |
| speed     | (string) | -             | Wind: the parameter name for the wind speed. |
| u         | (string) | -             | Wind: alternative U-component parameter for the wind. |
| v         | (string) | -             | Wind: alternative V-component parameter for the wind. |
| classes   | [double] | [3, 4, 5] for waves, [10.8, 13.9, 17.2, 20.8] for wind | Ascending class limits: one to three for waves, one to four for wind. A single limit may be given as a plain number. |
| scale     | (double) | 2.6           | Waves: the height of the main crest in pixels for a wave height of one unit. |
| minheight | (double) | 8.5           | Waves: the smallest height of the main crest in pixels. |
| maxheight | (double) | 16.5          | Waves: the largest height of the main crest in pixels, at most 200. |
| skew      | (double) | 0             | Waves: the largest angle in degrees by which the water line of a train climbs or falls towards the direction of travel, from 0 (level trains) to 45. A skew without `direction` is an error. |
| land      | <i>PictorialLand</i> | - | Wind: draws small marks for lighter winds on land. |
| spacing   | (int)    | 112 for waves, 56 for wind | The size of a lattice cell in pixels, from 24 to 1024. |
| pattern   | [string] | ["x.", ".x"] for waves, ["..xx", "..x.", "xx..", ".x.."] for wind | The cells in use: a dot leaves a cell empty, any other character allows a picture in it. At most 64 rows of at most 64 characters, all equally long. |
| jitter    | (double) | 0.25 | How far a cell may move its picture from its place, as a part of the spacing, from 0 to 0.25. Every cell has an offset of its own, which keeps the picture in the cell. Zero keeps every picture at its place. |

<pre><b>PictorialLand </b></pre>
| Name      | Type     | Default value | Description |
| --------- | -------- | ------------- | ----------- |
| parameter | (string) | -             | The parameter name for the fraction of land (the land-sea mask) of the same producer. A place is land when the value is at least 0.5. Required. |
| limit     | (double) | 3.4           | The lowest wind speed which gets a mark on land. Must be below the first class limit. |
| scale     | (double) | 0.75          | The size of the land mark compared to the mark of one line, from 0.5 to 1. |

#### RasterLayer

The core concept of a raster layer is to render an image from a set of grid-based values, where each grid cell corresponds to a pixel in the resulting raster image. The color of each pixel is determined by mapping its associated value to a position within a predefined color map. This color map is essentially a list of value-color pairs, allowing for the identification of lower and upper bounds for each input value, along with their associated colors. By default, the final color is computed via linear interpolation between these bounds on a per-channel basis (A, R, G, B), resulting in a smooth color gradient. This technique eliminates hard boundaries between value regions, yielding a more continuous and visually intuitive representation.

The value-to-color mapping is handled by so-called painter elements, which can vary in type. The current implementation supports the following painter types. 

1. Painter: "default"    
The "default" painter, utilizes a full value-to-color list to perform interpolation across multiple defined intervals. The relationships between values and the colors are defined in the colormap file. It is also possible to use colors without interpolation (smooth_colors=false), which makes them look like the vector based isobands.

2. Painter: "range"
The "range" painter functions almost similarly as the "default" painter. The difference is that the value ranges are part of the layer definition. Each range contains the minimum and maximum values of the dataset, along with their corresponding colors. In addition a range definition can contain colors that should be used above or below the given range. Usually this is the fastest way to define simple color ranges. For example, clouds can be painted so that only the opacity of the white color is changed according to the cloud coverage percent.

3. Painter: "stream"
The "stream" painter has the same idea as the Stream Layer, but the stream lines are drawn by using raster points. The direction of the stream lines are painted by using the variation of the alfa channel. Notice that the "stream" painter is capable for painting animation steps, which means that it can paint stream lines differently in each loop steps. This creates a moving effect when multiple images are put into the same animation file (WebP -file). It is also possible to make stream lines move faster in certain areas and this way simulate different stream speeds in different areas.

4. Painter: "border"
The "border" painter can be used for painting different kinds of border lines (like isolines). The current painter paints each border by using two colors: inside color and the outside color. This improves their visibility. For example, if the inside color is white and the outside color is black, then the border should be visible almost everywhere, because the background color cannot be dark and light at the same time. Notice that the "border" painter is also used as an additional painter for each layer. This means that in spite of that we have selected the "master painter" to be "default","range" or "stream", we can use the "border" painter with the same parameter. For example, if we use the "range" painter to paint clouds, we might want to make cloud borders more visible by using "data_borders" definition with the current painter. This definition contains the same attributes that would be given normally to the "border" painter.

5. Painter: "shadow"
The "shadow" painter can be used for painting shadows for the actual data. For example, we can paint shadows for clouds or raining areas. The basic idea is that we pick data ranges from the actual and paint this data with party transparent colors. In addition we shift these areas so that they are painter a little bit different location than the original data. This creates quite nice shadow effects. Notice that the "shadow" painter is also used as an additional painter for each layer. This means that in spite of that we have selected the "master painter" to be "default","range" or "stream", we can use the "shadow" painter with the same parameter. For example, if we use the "range" painter to paint clouds, we might want to create some shadows for these cloud by using "data_shadows" definition with the current painter. This definition contains the same attributes that would be given normally to the "shadow" painter.

   

<img src="images/raster.png">

<pre><b>Product configuration file</b></pre>
<pre><code><sub> {
  "title": "Temperature",
  "abstract": "Temperature",
  "source": "grid",
  "producer": "ec",
  "projection": {},
  "animation" :
  {
    "enabled"           : false,  // Enables/disables the animation
    "timesteps"         : 24,     // Number of animation timesteps
    "timestep_interval" : 90,     // Frame interval time (= milliseconds) between timesteps
    "data_timestep"     : 20,     // Timestep length (= minutes)in in the actual data
    "loopsteps"         : 1,      // Number of animation steps inside the same timestep
    "loopstep_interval" : 70      // Frame interval time (=milliseconds) between loopsteps
  },

  "views": 
  [
    {
      "layers":
      [
        {
          // ************************************************************
          //  Temperature
          // ************************************************************
          //  This demonstrates the usage of the "default" data painter,
          //  which paints data values according to color definitions
          //  specified in the "colormap" file.
          // ************************************************************

          "layer_type"            : "raster",
          "qid"                   : "temperature-1",
          "compression"           : 1,
          "visible"               : true,
          "parameter"             : "temperature",
          "interpolation"         : "linear",
          "data_painter"          : "default",
          "data_opacity_land"     : 1.0,
          "data_opacity_sea"      : 1.0,
          "colormap"              : "temperature",
          "smooth_colors"         : true,

          "land_position"         : "bottom",
          "land_color"            : "FFD0D0D0",

          "sea_position"          : "top",
          "sea_color"             : "FFCCE0F8",

          "land_border_position"  : "none",
          "land_border_color"     : "80000000",
          "sea_border_color"      : "80FFFFFF",

          "land_shading_position" : "top",
          "land_shading_light"    : 128,
          "land_shading_shadow"   : 384,

          "sea_shading_position"  : "top",
          "sea_shading_light"     : 128,
          "sea_shading_shadow"    : 384
        }
        ,
        {
          // ************************************************************
          //  High clouds 
          // ************************************************************
          //  This demonstrates the usage of the "range" data painter,
          //  which is almost the same as the "default" data painter. The
          //  main diffence is that it does not have colormaps, but it
          //  defines similar color ranges in the "ranges" array. In 
          //  addition it can define colors that are outside of the given
          //  range (color_low,color_high). This is a fast way to define
          //  colors for data that does not require many color ranges.
          //
          //  Notice that in this example we use interpolation method
          //  "transfer" that tries to calculate cloud transitions
          //  with a different algorithm (i.e. it does not use linear
          //  interpolation. The same algorithm can be used with rain.
          // ************************************************************

          "layer_type"            : "raster",
          "qid"                   : "high-clouds-1",
          "visible"               : true,
          "compression"           : 1,
          "parameter"             : "NH-PRCNT:ECGMTA:1008:6:0:1",
          "interpolation"         : "transfer",
          "data_painter"          : "range",
          "data_opacity_land"     : 1.0,
          "data_opacity_sea"      : 1.0,

          "ranges" : [
            {
              "value_min"         : 10,
              "value_max"         : 100,
              "color_min"         : "20FFFFFF",
              "color_max"         : "FFFFFFFF",
              "color_low"         : "00000000",
              "color_high"        : "00000000"
            }
          ]
          ,
          "data_shadows" : [
            {
              "value_min"         : 20,
              "value_max"         : 100,
              "color_min"         : "30000000",
              "color_max"         : "30000000",
              "dx"                : 5,
              "dy"                : 5
            }
          ]
          ,
          "land_position"         : "none",
          "land_color"            : "FF404040",

          "sea_position"          : "none",
          "sea_color"             : "FFCCE0F8",

          "land_border_position"  : "top",
          "land_border_color"     : "20000000",
          "sea_border_color"      : "20FFFFFF",

          "land_shading_position" : "none",
          "land_shading_light"    : 256,
          "land_shading_shadow"   : 384,

          "sea_shading_position"  : "none",
          "sea_shading_light"     : 128,
          "sea_shading_shadow"    : 384
        }
      ]
    }
  ]
} </sub></code></pre>


The table below contains a list of attributes that can be defined for the raster layer in addition to the common layer attributes.

<pre><b>RasterLayer </b></pre>
| Name               | Type     | Default value | Description                                                                    |
| ------------------ | -------- | ------------- | ------------------------------------------------------------------------------ |
| parameter          | (string) | -             | The parameter to be painted.                                                   |
| compression        | (int)    | 1             | Compression rate (1 = fast,low compression, 9 = slow, high compression).       |
| interpolation      | (string) | linear        | Interpolation method when fetching grid pixels (linear / nearest / transfer).  |
| data_painter       | (string) | default       | Painter element (default / range / stream / rain / border / shadow / null).    |
| data_opacity_land  | (double) | 1.0           | Opacity of the painted parameter over the land (0 .. 1).                       |
| data_opacity_sea   | (double) | 1.0           | Opacity of the painted parameter over the sea (0 .. 1).                        |

The raster layer can paint land and sea colors above or below of the painted parameter. This allows you to create some nice effects. For example, if you want to make sea areas darker than the land areas the you can paint sea areas above the parameter layer by using colors with some transparency (for example 20000000).

| Name                 | Type     | Default value | Description                                                                    |
| -------------------- | -------- | ------------- | ------------------------------------------------------------------------------ |
| land_position        | (string) | none          | Land layer position compared to the painted parameter (none,bottom,top).       |
| land_color           | (ARGB)   | 00000000      | Land layer color.                                                              |
| sea_position         | (string) | none          | Sea layer position compared to the painted parameter (none,bottom,top).        |
| sea_color            | (ARGB)   | 00000000      | Sea layer color.                                                               |
| land_border_position | (string) | none          | Land border position compared to the painted parameter (none,bottom,top).      |
| land_border_color    | (ARGB)   | FF000000      | Land border color.                                                             |
| sea_border_color     | (ARGB)   | FFFFFFFF      | Sea border color.                                                              |

The raster layer can paint topographical shadings above or below the painted parameter. 

| Name                  | Type     | Default value | Description                                                                      |
| --------------------- | -------- | ------------- | -------------------------------------------------------------------------------- |
| land_shading_position | (string) | none          | Land shading layer position compared to the painted parameter (none,bottom,top). |
| land_shading_light    | (int)    | 128           | Multiplier for light areas (0..1000).                                            |
| land_shading_shadow   | (int)    | 384           | Multiplier for shadow areas (0..1000).                                           |
| sea_shading_position  | (string) | none          | Sea shading layer position compared to the painted parameter (none,bottom,top).  |
| sea_shading_light     | (int)    | 128           | Multiplier for light areas (0..1000). Bigger value increases the lightness.       |
| sea_shading_shadow    | (int)    | 384           | Multiplier for shadow areas (0..1000). Bigger value increases the darkness.       | 

The layers are painted in this order: the sea, land, sea shading, land shading and land border
layers whose position is "bottom", then the data shadows, the data itself and the data borders,
and finally the sea, land, sea shading, land shading and land border layers whose position is "top".

The raster layer can create borders for the actual parameter. Technically this uses the "border" painter functionality, but in this case is more like an addition to the current painter.

| Name                  | Type     | Default value | Description                                                                      |
| --------------------- | -------- | ------------- | -------------------------------------------------------------------------------- |
| data_borders          | (array)  |               | An array of "border" structures, the same as the "borders" array of the "border" painter. |

The raster layer can create shadows for the actual parameter. Technically this uses the "shadow" painter functionality, but in this case is more like an addition to the current painter.

| Name                  | Type     | Default value | Description                                                                      |
| --------------------- | -------- | ------------- | -------------------------------------------------------------------------------- |
| data_shadows          | (array)  |               | An array of "shadow" structures, the same as the "shadows" array of the "shadow" painter. |


Attributes for the painter "default".

| Name          | Type     | Default value | Description                                                                     |
| ------------- | -------- | ------------- | ------------------------------------------------------------------------------- |
| colormap      | (string) |               | Name of the colormap for "default" painter. This refers to a colormap file.     |
| smooth_colors | (bool)   | true          | Should the painter use "smooth colors" i.e. linearly interpolate colors.         |

Attributes for the painter "range".

| Name          | Type     | Default value | Description                                                                     |
| ------------- | -------- | ------------- | ------------------------------------------------------------------------------- |
| ranges        | (array)  |               | Array of range structures.                                                      |

Attributes for the "range" structure.

| Name          | Type     | Default value | Description                                                                     |
| ------------- | -------- | ------------- | ------------------------------------------------------------------------------- |
| value_min     | (float)  |               | The minimum value of the value range.                                           |
| value_max     | (float)  |               | The maximum value of the value range.                                           |
| color_min     | (ARGB)   | 00000000      | The color used with the minimum value (min_value).                              |
| color_max     | (ARGB)   | 00000000      | The color used with the maximum value (max_value).                              |
| color_low     | (ARGB)   | 00000000      | The color used with values that are smaller than the minimum value (min_value). |
| color_high    | (ARGB)   | 00000000      | The color used with values that are bigger than the maximum value (max_value).  |

Attributes for the painter "stream". All of them except "direction" and "speed" are given inside a "stream" object of the layer.

| Name              | Type     | Default value | Description                                                                 |
| ----------------- | -------- | ------------- | --------------------------------------------------------------------------- |
| trace_length_min  | (int)    | 10            | Minimum trace length of the stream line.                                    |
| trace_length_max  | (int)    | 128           | Maximum trace length of the stream line.                                    |
| trace_step_x      | (int)    | 10            | Stream line trace start point step size in x-direction.                     |
| trace_step_y      | (int)    | 10            | Stream line trace start point step size in y-direction.                     |
| line_length       | (int)    | 16            | Length of the line segment.                     |
| speeds            | (array)  |               | Array of "speed" structures. The animation speed of the stream lines depends on the data value. |

Attributes for the "speed" structure.

| Name          | Type     | Default value | Description                                                                 |
| ------------- | -------- | ------------- | --------------------------------------------------------------------------- |
| speed         | (float)  | 1.0           | The animation speed of the stream lines whose value is in the value range.  |
| value_min     | (float)  | -1000000000   | The minimum value of the value range.                                       |
| value_max     | (float)  | 1000000000    | The maximum value of the value range.                                       |

Stream lines can use colors for indicating the speed of the stream. In this case the 'parameter' attribute is replaced with layer level 'speed' and 'direction' attributes. In addition, the 'colormap' attribute is used for selecting stream color according to the speed value.

| Name          | Type     | Default value | Description                                                                 |
| ------------- | -------- | ------------- | --------------------------------------------------------------------------- |
| direction     | (string) | -             | The parameter name for the direction (a layer level setting).               |
| speed         | (string) | -             | The parameter name for the speed (a layer level setting).                   |
| colormap      | (string) |               | Name of the colormap for "default" painter. This refers to a colormap file. |
| smooth_colors | (bool)   | true          | Should the painter use "smooth colors" i.e. linearly interpolate colors.     |

If the data is given as 'parameter' attribute (without speed information) then the painter needs line colors. 

| Name             | Type     | Default value | Description                                                              |
| ---------------- | -------- | ------------- | ------------------------------------------------------------------------ |
| line_color_land  | (ARGB)   | FF000000      | The stream line color on the land area.                                  |
| line_color_sea   | (ARGB)   | FF000000      | The stream line color on the sea area.                                   |

Attributes for the painter "rain", which animates falling rain. They are given inside a "stream" object of the layer, and the line colors come from the colormap.

| Name          | Type     | Default value | Description                                                                 |
| ------------- | -------- | ------------- | --------------------------------------------------------------------------- |
| line_length   | (int)    | 16            | Length of the line segment.                                                 |
| step_x        | (int)    | 2             | Step size of the rain lines in x-direction.                                 |
| speeds        | (array)  |               | Array of "speed" structures, as for the "stream" painter.                   |
| colormap      | (string) |               | Name of the colormap. This refers to a colormap file.                       |
| smooth_colors | (bool)   | true          | Should the painter use "smooth colors" i.e. linearly interpolate colors.     |

Attributes for the "border" painter.

| Name              | Type     | Default value | Description                                                             |
| ----------------- | -------- | ------------- | ----------------------------------------------------------------------- |
| borders           | (array)  |               | The array of "border" structures.                                       |

Attributes for the "border" structure.

| Name              | Type     | Default value | Description                                                             |
| ----------------- | -------- | ------------- | ----------------------------------------------------------------------- |
| inside_value_min  | (float)  |               | The values bigger than this are inside the given border.                |
| steps             | (int)    |               | The number of steps (we can paint multiple borders by using steps).     |
| step_increase     | (float)  |               | After each step the "inside_value_min" is increased with this number.   |
| inside_color      | (ARGB)   | 00000000      | The border color inside the current area.                                |
| outside_color     | (ARGB)   | 00000000      | The border color outside the current area.                              |

Attributes for the "shadow" painter.

| Name              | Type     | Default value | Description                                                             |
| ----------------- | -------- | ------------- | ----------------------------------------------------------------------- |
| shadows           | (array)  |               | The array of "shadow" structures.                                       |

Attributes for the "shadow" structure.

| Name          | Type     | Default value | Description                                                                 |
| --------------| -------- | ------------- | --------------------------------------------------------------------------- |
| value_min     | (float)  |               | The minimum value of the value range.                                       |
| value_max     | (float)  |               | The maximum value of the value range.                                       |
| color_min     | (ARGB)   | 00000000      | The color used with the minimum value (min_value).                          |
| color_max     | (ARGB)   | 40000000      | The color used with the maximum value (max_value).                          |
| dx            | (int)    | 10            | The number of pixels that the shadow painting is shifted in x-direction .   |
| dy            | (int)    | 10            | The number of pixels that the shadow painting is shifted in y-direction .   |

A shadow with zero "dx" and "dy" paints nothing, the remaining shadows are still painted.



#### LegendLayer


The legend layer can be used  to define legends for the colors or symbols used in the product. 

The table below shows a simple example  on the usage of   the legend layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
   "title": "MyLegendLayer",
   "refs": {
       "myprojection": {
        "xsize": 300, "ysize": 550, "crs": "EPSG:2393",
      "bboxcrs": "EPSG:4326",  "cy": 64.8, "cx": 25.4,
      "resolution": 2.5
       }
   },
      "defs": {
    "styles": {
       ".Label": { "font": "Arial", "font-size": 9 },
       ".Units": { "font": "Arial", "font-size": 11 }
    },
    "layers": [  {
      "tag": "symbol",
      "attributes": { "id": "rect" },
      "layers": [ {
        "tag": "rect",
        "attributes": { "width": "14", "height": "12"}
       } ]
     },
     {
        "tag": "symbol",
        "attributes": { "id": "uptriangle" },
        "layers": [ {
        "tag": "path",
        "attributes": {"d": "M0 12,7 0,14 12Z"}
       } ]
     } ]
   },
   "projection": "ref:refs.myprojection",
   "views": [ { // *** View 1
     "layers": [ {  // *** Layer 1 : Wind speed labels
       "layer_type": "legend",
       "x": 10, "y": 10, "dx": 0, "dy": 12,
       "isobands": "json:isobands/wind.json",
          "symbols": {
        "css": "isobands/wind.css",
        "symbol": "rect",
        "start": "uptriangle",
        "attributes": {"stroke": "black", "stroke-width": "0.5"}
       },
       "labels":  {
        "type": "lolimit",
        "dx": 18,
        "dy": 14,
        "conversions": { "32": "&#62; 32" }
       },
       "attributes": {
         "transform": "translate(-7 0)",
        "id": "windlegend",
         "class": "Label"
       },
       "layers": [ {
         "tag": "text",
            "cdata": "m/s",
         "attributes": { "x": 28, "y": 12, "class": "Units" }
      } ]
    } ]
     } ]
}</sub></code></pre></td><td><img src="images/legend_ex.png"></td></tr>
</table>

The table below contains a list of attributes that can be defined for the legend layer in addition to the common layer attributes.

<pre><b>LegendLayer </b></pre>
| Name     | Type            | Default value | Description                                                         |
| -------- | --------------- | ------------- | ------------------------------------------------------------------- |
| x        | int             | 10            | X-coordinate of the first legend symbol.                            |
| y        | int             | 10            | Y-coordinate of the first legend symbol.                            |
| dx       | int             | 0             | X-coordinate offset to the next legend symbol.                      |
| dy       | int             | 20            | Y-coordinate offset to the next legend symbol.                      |
| symbols  | _LegendSymbols_ | -             | Symbols to be used in the legend.                                   |
| labels   | _LegendLabels_  | -             | Label definitions for the legend.                                   |
| isobands | _[Isoband]_     | -             | An array if _Isobands_ structures from which to generate the legend |
| isolines | _[Isoline]_     | -             | An array if _Isoline_ structures from which to generate the legend  |


#### TimeLayer


The time layer can be used in order to add the date and time information into the view. 

The table below shows a simple example  on the usage of   the time layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
   "title": "MyTimeLayer",
   "projection" :
  {
    "crs": "EPSG:3067",
    "bboxcrs": "WGS84",
    "xsize": 320,
    "ysize": 384,
    "x1": 11.2,
    "x2": 31.5,
    "y1": 53.2,
    "y2": 66.5
   },
  "views": [
  { // *** View 1
       "layers": [
    { // *** Layer 1
       "layer_type" : "time",
         "timestamp" : "origintime",
       "timezone" : "UTC",
       "format" : "%d.%m.%Y/%H:%M:%S",
        "x" : 140,
         "y" : 120,
       "attributes": {
         "text-anchor": "middle",
          "font-size": 18
       }
     } ]
   } ]
}</sub></code></pre></td><td><img src="images/time_ex.png"></td></tr>
</table>

The table below contains a list of attributes that can be defined for the time layer in addition to the common layer attributes.

<pre><b>TimeLayer </b></pre>
| Name      | Type                 | Default value    | Description                                                                                                                                                                                                                                                                                                                                             |
| --------- | -------------------- | ---------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| timezone  | (string)             | UTC              | The time zone for the timestamp.                                                                                                                                                                                                                                                                                                                        |
| prefix    | (string)             | -                | Prefix for the full string to be printed.                                                                                                                                                                                                                                                                                                               |
| suffix    | (string)             | -                | Suffix for the full string to be printed.                                                                                                                                                                                                                                                                                                               |
| timestamp | (string) or [string] | validtime        | Type of the timestamp. Valid values are "validtime", "origintime", "starttime", "endtime" and "wallclock". "now" is an alias for "wallclock". A duration can be shown instead by selecting one of "time_offset", "interval_start", "interval_end", "leadtime", "leadhour", an ISO time duration string or a signed integer with a time indicator suffix |
| format    | (string) or [string] | "%Y-%m-%d %H:%M" | Format of the timestamp. See Boost time formatting flags.                                                                                                                                                                                                                                                                                               |
| formatter | (string)             | boost            | The formatter used with the format: "boost", "strftime" or "fmt".                                                                                                                                                                                                                                                                       |
| x         | (int)                | -                | X-position of the timestamp. If the value is negative then the position is counted from the right edge.                                                                                                                                                                                                                                                 |
| y         | (int)                | -                | Y-position of the timestamp. If the value is negative then the position is counted from the bottom edge.                                                                                                                                                                                                                                                |
| longitude | (double)             | -                | Longitude of the timestamp. If both longitude and latitude are given, they override x and y.                                                                                                                                                                                                                                                           |
| latitude  | (double)             | -                | Latitude of the timestamp.                                                                                                                                                                                                                                                                                                                              |

Both timestamp and format may be arrays, in which case their lengths should match. The formatted strings will be concatenated to the prefix and the suffix will be appended to the result. This feature can be used to print strings such as origintime + leadtime, starttime - endtime etc.

Times and time durations are formatted according to Boost.Date_time time formatter flag specifications.

#### TagLayer

The tag layer can be used  to add different kinds of SVG elements such as lines, rectangles, circles, text, etc. in  the view.


The table below shows a simple example  on the usage of   the tag layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="20">
<pre><code><sub>
{ // *** Product
   "title": "MyTagDemo",
   "width": 500,
   "height": 500,
   "views": [
    { // *** View 1
     "attributes":
     {
      "id": "view1"
     },
     "layers": [
     { // *** Layer 1: Yellow box with black borders
         "layer_type" : "tag",
         "tag" : "rect",
         "attributes" :
         {
        "x" : 150,
        "y" : 150,
        "width" : 200,
        "height" : 200,
        "fill" :  "yellow",
        "stroke" : "black"
         }
     },
     { // *** Layer 2 : Hello world text
         "layer_type" : "tag",
         "tag" : "text",
         "cdata" : "Hello world",
         "attributes" :
         {
        "x" : 250,
        "y" : 250,
        "font-size" :  18,
        "text-anchor" : "middle"
         }
     } ]
    } ]
}</sub></code></pre></td><td><img src="images/tag_ex.png"></td></tr>
<tr><td><b>Produced SVG file</b></td></tr>
<tr><td rowspan="10">
<pre><code><sub>
&lt;svg width="500" height="500" xmlns="http://www.w3.org/2000/svg"
&nbsp;&nbsp;&nbsp; xmlns:xlink="http://www.w3.org/1999/xlink"&gt;

&lt;title&gt;MyTagDemo&lt;/title&gt;

&lt;defs&gt;
&nbsp;&nbsp;&nbsp;&lt;style type="text/css"&lt;&gt;![CDATA[ ]]&gt;&lt;/style&gt;
&lt;/defs&gt;

&lt;g&gt;
&lt;g id="view1"&gt;

&lt;rect fill="yellow" height="200" style="stroke:black" width="200" x="150" y="150"/&gt;
&lt;text font-size="18" style="text-anchor:middle" x="250" y="250"&gt;Hello world&lt;/text&gt;

&lt;/g&gt;

&lt;/g&gt;


&lt;/svg&gt;
</sub></code></pre>
</td></tr>
</table>

The table below contains a list of attributes that can be defined for the tag layer in addition to the common layer attributes.

<pre><b>TagLayer </b></pre>
| Name  | Type     | Default value | Description                                                                       |
| ----- | -------- | ------------- | --------------------------------------------------------------------------------- |
| tag   | (string) | -             | The SVG tag to generate, for example "text" or "g".                               |
| cdata | (string) | -             | The CDATA section for the tag. This should not be used if the tag is stand-alone. |

Negative "x" and "y" attributes are counted from the right and bottom edges of the view (except inside defs).
If the attributes include "longitude" and "latitude", the tag is positioned at that location; for a
composite tag the "x" and "y" attributes of the sublayers are then offsets from the location.

#### WKTLayer

The WKT layer can be used insert an arbitrary geometry into the image in the Well Known Text format.

The table below shows a simple example  on the usage of the WKT layer.

<pre><code><sub>
{
    "title": "WKT data",

    "projection":
    {
        "xsize": 500,
        "ysize": 500,
        "crs": "EPSG:3035",
        "bboxcrs": "WGS84",
        "cx": 25,
        "cy": 60,
        "resolution": 10
    },
    "views": [
        {
            "qid": "v1",
            "layers": [
                {
                    "qid": "mymap",
                    "layer_type": "map",
                    "map":
                    {
                        "lines": true,
                        "schema": "natural_earth",
                        "minarea": 50,
                        "table": "admin_0_countries"
                    },
                    "attributes":
                    {
                        "id": "europe",
                        "stroke": "#333",
                        "stroke-width": "0.5px",
                        "fill": "none"
                    }
                },
                {
                    "layer_type": "wkt",
                    "qid": "test1",
                    // non segmented box around Finland
                    "wkt": "POLYGON((30 60, 30 70, 20 70, 20 60, 30 60))",
                    "attributes":
                    {
                        "fill": "none",
                        "stroke": "black",
                        "stroke-width": 1
                    }
                },
                {
                    "layer_type": "wkt",
                    "qid": "test2",
                    // a bit bigger box with segmentation to 100 km resolution
                    "wkt": "POLYGON((40 50, 40 75, 10 75, 10 50, 40 50))",
                    "resolution": 100,
                    "attributes":
                    {
                        "fill": "none",
                        "stroke": "red",
                        "stroke-width": 1
                    }
                },
                {
                    "layer_type": "wkt",
                    "qid": "test3",
                    // biggest box with segmentation to 20 pixel resolution
                    "wkt": "POLYGON((50 40, 50 80, 0 80, 0 40, 50 40))",
                    "relativeresolution": 20,
                    "attributes":
                    {
                        "fill": "none",
                        "stroke": "green",
                        "stroke-width": 1
                    }
                }
            ]
        }
    ]
}
</sub></code></pre>

<img src="images/wkt_ex.png">

The table below contains a list of attributes that can be defined for the WKT layer in addition to the common layer attributes.

<pre><b>WKTLayer </b></pre>
| Name               | Type     | Default value | Description                                |
| ------------------ | -------- | ------------- | ------------------------------------------ |
| wkt                | (string) | -             | The Well Known Text for the geometry.      |
| precision          | (double) | 1.0           | Precision of printed SVG coordinates.      |
| resolution         | (length) | -             | The segmentation resolution (plain numbers in kilometres). |
| relativeresolution | (double) | -             | The segmentation resolution in pixels.     |

By default the WKT is not segmented into smaller linesegments. However, if the CRS of the image is not geographic, long straight lines in the WKT will not curve as expected unless the WKT is segmented into multiple parts in a resolution suitable for the output image. In the example above the black WKT is not segmented at all, the red one is segmented to 100 km resolution, and the green one to 20 pixel resolution.

#### WeatherFrontsLayer

The `fronts` layer renders cold, warm, occluded, and stationary fronts as SVG paths decorated
with meteorological symbols (triangles and semi-circles) at even arc-length intervals.  The
symbols are drawn as inline SVG shapes selected by glyph characters.

The data source is selected with the `front_source` field. Currently only `"synthetic"` (the
default) is supported: the curves are defined inline in the product JSON, which is useful for
testing and for manually drawn analyses.

##### Front types

| Type          | JSON string    | Default line class | Default glyph class    | Default glyph characters | Default spacing |
| ------------- | -------------- | ------------------ | ---------------------- | ------------------------ | --------------- |
| Cold front    | `"cold"`       | `coldfront`        | `coldfrontglyph`       | `C` / `c`                | 60              |
| Warm front    | `"warm"`       | `warmfront`        | `warmfrontglyph`       | `W` / `w`                | 60              |
| Occluded      | `"occluded"`   | `occludedfront`    | `occludedfrontglyph`   | `CW` / `cw`              | 60              |
| Stationary    | `"stationary"` | `stationaryfront`  | `stationaryfrontglyph` | `Cw` / `Cw`              | 60              |
| Trough        | `"trough"`     | `trough`           | `troughglyph`          | `t` / `T`                | 0 (no symbols)  |
| Ridge         | `"ridge"`      | `ridge`            | `ridgeglyph`           | `r` / `R`                | 0 (no symbols)  |

Symbols are rendered as inline SVG shapes (filled triangles and semicircles) — no external
font is required.  Uppercase glyph characters produce symbols on the **left** side of the
directed path; lowercase on the **right** side. The direction of the path is the order of the
points, reversed for fronts with `"side": "right"`.  The layer places alternating symbols at
even arc-length intervals using the spacing parameters below.

| Glyph char | Shape |
| ---------- | ----- |
| `C` | Filled triangle pointing left of path (cold front active side) |
| `c` | Filled triangle pointing right of path (cold front passive side) |
| `W` | Filled semicircle bulging left of path (warm front active side) |
| `w` | Filled semicircle bulging right of path (warm front passive side) |

Compound glyphs (`"CW"`, `"Cw"`, etc.) place multiple shapes at the same position, used for
occluded and stationary fronts. Other characters draw nothing.

##### WeatherFrontsLayer settings

| Name     | Type   | Default      | Description |
| -------- | ------ | ------------ | ----------- |
| front_source | string | `"synthetic"` | Data source. Currently only `"synthetic"` is implemented; the field is retained as an extensibility point for future sources such as WOML. (Named `front_source` rather than `source` because the latter is reserved for the paraminfo data source.) |
| fronts   | array  | `[]`         | Front curve definitions (used when `front_source` is `"synthetic"`). See below. |
| cold, warm, occluded, stationary, trough, ridge | object | – | Per-type style overrides, given directly in the layer with the front type as the key. See below. |

For automatic front *diagnosis* from gridded data, use the `TFP` metaparameter with
`IsobandLayer` or `IsolineLayer` (documented below). That produces Hewson's Thermal
Front Parameter field directly as an isoband/isoline plot, which is how TFP is used in
operational forecasting — as a diagnostic aid for a trained eye, not as an automatic
detector.

##### `fronts` array (synthetic source)

Each element in the `fronts` array defines one front curve:

| Name   | Type   | Default  | Description |
| ------ | ------ | -------- | ----------- |
| type   | string | `"cold"` | Front type: `"cold"`, `"warm"`, `"occluded"`, `"stationary"`, `"trough"`, or `"ridge"`. |
| side   | string | `"left"` | `"left"` or `"right"`. With `"right"` the path is walked from the last point to the first, which mirrors the glyphs to the other side of the line: an uppercase glyph is then drawn on the right side of the point sequence, a lowercase one on the left. |
| points | array  | –        | Array of `[longitude, latitude]` pairs (WGS84) defining the front path. Required. |

##### Style overrides

The style of each front type can be overridden with an object whose key is the front type name
(for example `"cold": { "spacing": 80 }`).  Any omitted field keeps its default value.

| Name       | Type   | Default                | Description |
| ---------- | ------ | ---------------------- | ----------- |
| line_css   | string | (type-specific)        | CSS class name applied to the `<use>` stroke path. |
| glyph_css  | string | (type-specific)        | CSS class name applied to the `<text>` glyph group. |
| glyph1     | string | (type-specific)        | Character rendered at odd-numbered symbol positions. |
| glyph2     | string | (type-specific)        | Character rendered at even-numbered symbol positions. |
| font_size  | double | `30.0`                 | Glyph size in pixels. |
| spacing    | double | `60.0`                 | Arc-length spacing between glyph centres in pixels. Zero disables the symbols. |

##### Example 1 – synthetic fronts (cold, warm, occluded, stationary)

<img src="images/fronts_ex.png">

The product JSON that produced the image above:

```json
{
    "title": "Weather fronts – synthetic example",
    "projection": {
        "xsize": 700, "ysize": 500,
        "crs": "EPSG:3857", "bboxcrs": "WGS84",
        "x1": -2, "y1": 47, "x2": 42, "y2": 67
    },
    "views": [{
        "qid": "v1",
        "layers": [
            { "layer_type": "background",
              "attributes": { "fill": "rgb(190,230,255)" } },
            { "qid": "land", "layer_type": "map",
              "map": { "schema": "natural_earth", "table": "admin_0_countries", "minarea": 50 },
              "attributes": { "fill": "rgb(220,220,210)", "stroke": "none" } },
            { "qid": "borders", "layer_type": "map",
              "map": { "lines": true, "schema": "natural_earth",
                       "table": "admin_0_countries", "minarea": 50 },
              "attributes": { "fill": "none", "stroke": "#555", "stroke-width": "0.5px" } },
            {
                "qid": "wf",
                "layer_type": "fronts",
                "css": "fronts/fronts.css",
                "front_source": "synthetic",
                "fronts": [
                    { "type": "cold", "side": "left",
                      "points": [[6,56.5],[8.5,55.5],[11,54.5],[14.5,54],[18,54.5],[21.5,55.5],[24.5,57],[27,59]] },
                    { "type": "warm", "side": "right",
                      "points": [[6,56.5],[5.5,58.5],[6,60.5],[7.5,62.5],[9,64],[11,65]] },
                    { "type": "occluded", "side": "left",
                      "points": [[6,56.5],[5,54.5],[4.5,52],[5,50],[7,48.5]] },
                    { "type": "stationary", "side": "left",
                      "points": [[27,59],[30,59.5],[33,60.5],[36,62],[38,63.5]] }
                ]
            }
        ]
    }]
}
```

The CSS file (`fronts/fronts.css`) defines the stroke colours for the front lines and the
fill colour for the symbol shapes:

```css
.coldfront       { fill: none; stroke: #0044cc; stroke-width: 2.5; }
.warmfront       { fill: none; stroke: #cc2200; stroke-width: 2.5; }
.occludedfront   { fill: none; stroke: #880088; stroke-width: 2.5; }
.stationaryfront { fill: none; stroke: #444444; stroke-width: 2.0; }
.trough          { fill: none; stroke: #996600; stroke-width: 1.5; stroke-dasharray: 6 3; }
.ridge           { fill: none; stroke: #006622; stroke-width: 1.5; stroke-dasharray: 6 3; }

.coldfrontglyph       { fill: #0044cc; stroke: none; }
.warmfrontglyph       { fill: #cc2200; stroke: none; }
.occludedfrontglyph   { fill: #880088; stroke: none; }
.stationaryfrontglyph { fill: #444444; stroke: none; }
.troughglyph          { display: none; }
.ridgeglyph           { display: none; }
```

#### HovmoellerLayer

A Hovmöller layer renders a two-dimensional time–space cross-section (or vertical cross-section)
as a grid of coloured rectangles inside an ordinary SVG product.  Unlike all other layers the
coordinate axes are **not** a geographic map projection.  Three slice geometries are supported:

| `direction`   | X axis (columns)               | Y axis (rows)       | Fixed coordinate(s)          |
| ------------- | ------------------------------ | ------------------- | ---------------------------- |
| `time_lon`    | Longitude, evenly spaced       | Time steps          | Latitude, pressure level     |
| `time_lat`    | Latitude, evenly spaced        | Time steps          | Longitude, pressure level    |
| `time_level`  | Pressure levels                | Time steps          | Latitude + longitude         |

All directions iterate **all** time steps available in the querydata, the oldest time at the
top; the `time` query-string parameter is ignored.

Each cell is coloured by matching the interpolated value against the first matching `Isoband`
definition, using the same isoband JSON and CSS files as `IsobandLayer`.

The canvas pixel dimensions are taken from the product-level `projection.xsize` /
`projection.ysize`.  No geographic `crs` is required in the projection block.

##### HovmoellerLayer settings

| Name        | Type     | Default   | Description |
| ----------- | -------- | --------- | ----------- |
| parameter   | string   | –         | Parameter name, e.g. `"GeopHeight"` or `"Temperature"`. Required. |
| level       | double   | –         | Pressure level in hPa for `time_lon` and `time_lat`. Inherited from the shared `Properties` block so it can also be set via the `level=` query-string parameter. |
| direction       | string   | `time_lon` | Slice geometry: `time_lon`, `time_lat` or `time_level`. |
| latitude        | double   | `60.0`     | Fixed latitude for `time_lon` and `time_level`. |
| longitude       | double   | `25.0`     | Fixed longitude for `time_lat` and `time_level`. |
| lon_min         | double   | `5.0`      | Western longitude bound for `time_lon`. |
| lon_max         | double   | `35.0`     | Eastern longitude bound for `time_lon`. |
| lat_min         | double   | `55.0`     | Southern latitude bound for `time_lat`. |
| lat_max         | double   | `70.0`     | Northern latitude bound for `time_lat`. |
| nx              | integer  | `50`       | Number of evenly-spaced sample points along the space axis, at least 2. Ignored for `time_level` (the number of levels in the data is used). |
| isobands        | string   | –          | Path to the isoband colour definitions, e.g. `"json:isobands/geoph500.json"`. |
| css             | string   | –          | Path to the CSS stylesheet for the isoband classes. |

**Notes on level ordering and sparse data**

For `time_level` the levels are drawn from left to right in the order they are stored in the
data; the order is not changed by the layer.

With only six pressure levels (as in the test data) the cells are wide and the diagram is more
schematic than meteorologically detailed, but it clearly shows the vertical structure.  Finer
resolution requires model-level or high-density pressure-level querydata.

##### Example 1 – time × longitude (classic Hovmöller)

Shows how 500 hPa geopotential height ridges and troughs propagate eastward along 60°N
over 10 days.

```json
{
    "title": "Hovmoeller GeopHeight 500 hPa",
    "producer": "ecmwf_skandinavia_painepinta",
    "projection": { "xsize": 700, "ysize": 500 },
    "views": [{
        "layers": [{
            "layer_type": "hovmoeller",
            "parameter": "GeopHeight",
            "level": 500,
            "direction": "time_lon",
            "latitude": 60.0,
            "lon_min": 5.0,
            "lon_max": 35.0,
            "nx": 53,
            "isobands": "json:isobands/geoph500.json",
            "css": "isobands/geoph500.css"
        }]
    }]
}
```

Request: `GET /dali?customer=…&product=hovmoeller_geoph500`

![Hovmöller time × longitude – 500 hPa geopotential height](images/hovmoeller_geoph500.png)

*Time increases downward (oldest at top). X axis: 5°E–35°E along 60°N. Colour scale: blue = trough / low GPH, red = ridge / high GPH.*

##### Example 2 – time × latitude

Shows the meridional propagation of the 500 hPa ridge/trough pattern along 20°E.

```json
{
    "title": "Hovmoeller GeopHeight 500 hPa – time vs latitude",
    "producer": "ecmwf_skandinavia_painepinta",
    "projection": { "xsize": 700, "ysize": 500 },
    "views": [{
        "layers": [{
            "layer_type": "hovmoeller",
            "parameter": "GeopHeight",
            "level": 500,
            "direction": "time_lat",
            "longitude": 20.0,
            "lat_min": 52.0,
            "lat_max": 70.0,
            "nx": 57,
            "isobands": "json:isobands/geoph500.json",
            "css": "isobands/geoph500.css"
        }]
    }]
}
```

Request: `GET /dali?customer=…&product=hovmoeller_geoph500_time_lat`

![Hovmöller time × latitude – 500 hPa geopotential height](images/hovmoeller_geoph500_time_lat.png)

*Time increases downward (oldest at top). X axis: 52°N–70°N along 20°E.*

##### Example 3 – time × pressure level

Shows the vertical thermal evolution at a fixed location (60°N, 20°E) over the forecast
period.  All levels in the querydata are used automatically.

```json
{
    "title": "Hovmoeller Temperature – time vs pressure level",
    "producer": "ecmwf_skandinavia_painepinta",
    "projection": { "xsize": 700, "ysize": 500 },
    "views": [{
        "layers": [{
            "layer_type": "hovmoeller",
            "parameter": "Temperature",
            "direction": "time_level",
            "latitude": 60.0,
            "longitude": 20.0,
            "isobands": "json:isobands/temperature_levels.json",
            "css": "isobands/temperature_levels.css"
        }]
    }]
}
```

Request: `GET /dali?customer=…&product=hovmoeller_temperature_time_level`

![Hovmöller time × pressure level – temperature at 60°N 20°E](images/hovmoeller_temperature_time_level.png)

*Time increases downward (oldest at top). X axis: pressure levels in data order, here from surface (1000 hPa, left) to upper troposphere (300 hPa, right). Colour scale: red = warm (surface, low levels), blue = cold (upper troposphere).*

#### GraticuleLayer

The graticule layer is used to draw a latitude-longitude grid.

A sample configuration from the tests (graticule_num_cross):

<pre><code><sub>
{
    "title": "Graticule demo",
    "producer": "kap",
    "language": "fi",
    "projection":
    {
        "crs": "data",
        "xsize": 500,
        "ysize": 500
    },
    "views":
    [
        {
            "qid": "v1",
            "layers":
            [
                {
                    "qid": "l1",
                    "layer_type": "map",
                    "map":
                    {
                        "schema": "natural_earth",
                        "table": "admin_0_countries",
                        "minarea": 100
                    },
                    "attributes":
                    {
                        "id": "europe_country_lines",
                        "fill": "none",
                        "stroke": "#222",
                        "stroke-width": "1px"
                    }
                },
                {
                    "qid": "l2",
                    "layer_type": "graticule",
                    "attributes":
                    {
                        "font-family": "Roboto",
                        "font-size": 10,
                        "text-anchor": "middle"
                    },
                    "graticules":
                    [
                        {
                            "layout": "grid",
                            "step": 1,
                            "except": 10,
                            "attributes":
                            {
                                "fill": "none",
                                "stroke": "#888",
                                "stroke-width": "0.2px"
                            }
                        },
                        {
                            "layout": "grid",
                            "step": 10,
                            "attributes":
                            {
                                "fill": "none",
                                "stroke": "#000",
                                "stroke-width": "0.5px"
                            },
                            "labels":
                            {
                                "layout": "cross",
                                "dy": 5,
                                "attributes":
                                {
                                    "fill": "black"
                                },
                                "textattributes":
                                {
                                    "filter": "url(#rectbackground?border=black&background=white&borderwidth=1)"
                                }
                            }
                        }
                    ]
                }
            ]
        }
    ]
}

</sub></code></pre>

The generated image is:
<img src="images/graticule.png">

##### GraticuleLayer settings
 |Name|Type|Default value|Description|
 |----|----|-------------|-----------|
 |graticules|[Graticule]|-|Vector of graticule definitions|
 |mask      |(string)   |-|Optional mask to be used (for example "url(#alphadilation)"|
 |mask_id   |(string)   |-|If empty, qid+mask will be used|
 |precision |(double)   |1.0|Coordinate output precision|

##### Graticule settings

 |Name|Type|Default value|Description|
 |----|----|-------------|-----------|
 |layout|(string)|"grid"|Normal "grid" or "ticks" at the image edges|
 |step  |(integer)|10   |Desired multiples in degrees. Must divide 180 evenly.|
 |except|([int)]) |-    |Undesired multiples in degrees|
 |length|int      |5    |Tick length in pixels when layout=ticks|
 |attributes|(Attributes)|-|Presentation attributes for the lines|
 |labels|(GraticuleLabels)|-|Optional label definitions for the lines|

 ##### GraticuleLabels

|Name|Type|Default value|Description|
|----|----|-------------|-----------|
|layout|(string)|"none"|Label layout algorithm: none, center (centers of the grid cell edges), edge_center (the outermost such centers of each line inside the image), cross (lines which would display most of the labels) or ticks (tick end points)|
|step|int|-|Desired multiples in degrees, by default inherited from Graticule settings|
|orientation|(string)|"horizontal"|Label orientation: horizontal|auto|
|degree_sign|(bool)|true|If true, a degree sign will be appended to the number|
|minus_sign|(bool)|true|If false, N/S/W/E will be appended at the end|
|dx|(int)|0|X-offset when applicable in the selected layout|
|dy|(int)|0|Y-offset when applicable in the selected layout|
|attributes|(Attributes)|-|Presentation attributes for the group of labels|
|textattributes|(Attributes)|-|Presentation attributes for individual labels|

#### CircleLayer

The circle layer is typically used to draw circles of specific radius around airports to indicate a specific area of interest.

A sample configuration from the plugin tests:

<pre><code><sub>
{
    "title": "Circles",

    "projection":
    {
        "xsize": 500,
        "ysize": 500,
        "crs": "EPSG:3035",
        "bboxcrs": "WGS84",
        "cx": 25,
        "cy": 60,
        "resolution": 1
    },
    
    "views": [
        {
            "qid": "v1",
            "layers": [
                {
                    "qid": "mymap",
                    "layer_type": "map",
                    "map":
                    {
                        "lines": true,
                        "schema": "natural_earth",
                        "minarea": 50,
                        "table": "admin_0_countries"
                    },
                    "attributes":
                    {
                        "id": "europe",
                        "stroke": "#333",
                        "stroke-width": "0.5px",
                        "fill": "none"
                    }
                },
                {
                    "layer_type": "circle",
                    "qid": "c",
                    "places":
                    [
                        "Helsinki",
                        "Tampere",
                        "Turku"
                    ],
                    "circles":
                    [
                        {
                            "radius": 20,
                            "attributes":
                            {
                                "stroke": "black",
                                "stroke-width": 1.5
                            }
                        },
                        {
                            "radius": 50,
                            "attributes":
                            {
                                "stroke": "black",
                                "stroke-width": 0.5
                            }
                        }
                    ],
                    "attributes":
                    {
                        "fill": "none"
                    }
                }
            ]
        }
    ]
}

</sub></code></pre>

The image generated from the configuration file:

<img src="images/circles.png">

##### CircleLayer settings
 |Name|Type|Default value|Description|
 |----|----|-------------|-----------|
 |places|[string]|-|List of location names|
 |geoids|[int]|-|List of geonames.org IDs|
 |keyword|(string)|-|Keyword for the database list of location names|
 |features|(string)|-|List of feature names such as SYNOP,PPL etc (applies to places search only)|
 |lines|(bool)|true|Treat the circles as polylines or as polygons|
 |circles|Circle/[Circle]|-|One or several circle definitions|
 |labels|(CircleLabels)|-|Optional circle radius labels|

##### Circle settings

 |Name|Type|Default value|Description|
 |----|----|-------------|-----------|
 |radius|(length)|-|Circle radius (plain numbers in kilometres)|
 |attributes|(Attributes)|-|Presentation attributes for the circle|
 

##### CircleLabels settings

 |Name|Type|Default value|Description|
 |----|----|-------------|-----------|
 |layout|[string]|-|Positions for labels (top, left, right, bottom, east, west, north, south)|
 |attributes|(Attributes)|-|Common attributes for all labels|
 |textattributes|(Attributes)|-|Attributes for individual labels|
 |dx|(int)|0|Coordinate adjustment|
 |dy|(int)|0|Coordinate adjustment|
 |prefix|(string)|-|Prefix for the label, for example "R="|
 |suffix|(string)|-|Suffix for the label, for example " km"|
 


#### TranslationLayer

The translation layer can be used  to create products that support multiple languages. When a product is requested we can use "language" parameter to define which language to use. In this case the "language" parameter overrides the value of the "language" attribute in the product file.

The table below shows a simple example  on the usage of   the translation layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
   "title": "MyTranslationDemo ",
   "language": "en",
   "projection":
   {
    "crs": "data",
    "xsize": 500,
    "ysize": 500
   },
   "attributes":
   {
    "filter": "url(#shadow)"
   },
   "views": [
    {
     "qid": "v1",
     "attributes":
     {
      "id": "view1"
     },
     "layers": [
    {
       "layer_type": "translation",
       "translations":
       {
        "en": "Hello World!",
        "fi": "Moro maailma!"
       },
       "attributes":
       {
        "x": "250",
        "y": "250",
        "font-family": "Verdana",
        "font-weight": "bold",
        "font-size": "55",
        "fill": "yellow",
        "stroke": "black",
        "text-anchor": "middle",
        "filter": "url(#shadow)"
       }
    } ]
    } ]
}</sub></code></pre></td><td><img src="images/hello_ex.png"></td></tr>
<tr><td><img src="images/moro_ex.png"></td></tr>
</table>


The table below contains a list of attributes that can be defined for the translation layer in addition to the common layer attributes.

<pre><b>TranslationLayer </b></pre>
| Name         | Type            | Default value | Description                                                                                                  |
| ------------ | --------------- | ------------- | ------------------------------------------------------------------------------------------------------------ |
| tag          | string          | "text"        | The SVG tag to be used.                                                                                      |
| translations | {string:string} | -             | The text to be selected for the active language. The language code is the key, the value is the translation. |


#### WindRoseLayer

The windrose layer can be used to add "wind roses" into the view. A wind rose shows the average wind speed for different directions over the given time interval.

The table below shows a simple example  on the usage of   the windrose layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{
   "projection": ...,
   "defs": ...,
   "views": [
  {
     "layers": [
    {
       "layer_type": "windrose",
       "timezone": "UTC",   "starttimeoffset": -12, "endtimeoffset": 12,
       "css": "wind/windrose.css",
       "windrose": {
        "minpercentage": 3, "radius": 30, "sectors": 8,
        "symbol": "windrose",
        "attributes": { "class": "WindRose" },
        "connector": {
           "startoffset": 2, "endoffset": 30,
           "attributes": { class": "RoseConnector" }
        },
        "parameter": "max_t(WindSpeed)",
        "limits": [
           { "hilimit": 8,"attributes": { "class": "LightWind" } },
           { "lolimit": 8, "hilimit": 14, "attributes":
             { "class": "ModerateWind" } },
           { "lolimit": 14, "attributes":  { "class": "HeavyWind" } } ]
       },
       "observations": [
      {
        "parameter": "mean_t(T)",
         "label": { "dx": 25,   "dy": 16, "suffix": " &#176;C" },
         "attributes": { class": "RoseTemperature"}
      },
      {
         "parameter": "mean_t(ws_10min)",
         "label": { "dx": 25,  "dy": 3, "suffix": " m/s" },
         "attributes":  { "class": "RoseMeanWind"}
      },
      {
         "parameter": "max_t(ws_10min)",
         "label": { "dx": 25,   "dy": -10, "suffix": " m/s" },
         "attributes": { "class": "RoseMaxWind"}
      } ],
          "stations": [
      {
         "fmisid": 100908, "longitude": 23,  "latitude": 61,
         "symbol": "station",
         "attributes": { "class": "StationMarker"},
         "title": {
          "text": "Utö, "dx": -10,  "dy": -26,
          "attributes": { "class": "StationName" }
         }
      },
      {
           "fmisid": 101673, "longitude": 25.3,  "latitude": 63.8,
         "symbol": "station",
         "attributes": { "class": "StationMarker" },
         "title": {
          "text": "Ulkokalla", "dx": -20, "dy": -26,
          "attributes": { "class": "StationName" }
         }
      } ]
    } ]
  } ]
}</sub></code></pre></td><td><img src="images/windrose_ex.png"></td></tr>
</table>


The table below contains a list of attributes that can be defined for the windrose layer in addition to the common layer attributes.

<pre><b>WindRoseLayer </b></pre>
| Name            | Type            | Default value | Description                                                                                             |
| --------------- | --------------- | ------------- | ------------------------------------------------------------------------------------------------------- |
| timezone        | string          | "UTC"         | The time zone used for the time settings.                                                               |
| starttimeoffset | int             | 0             | Defines the (backward) time period with respect to the valid time of the actual time set for the layer. |
| endtimeoffset   | int             | 24            | Defines the (backward) time period with respect to the valid time of the actual time set for the layer. |
| windrose        | _WindRose_      | -             | Wind rose appearance definitions.                                                                       |
| stations        | _[Station]_     | -             | The stations to use for the observations.                                                               |
| observations    | _[Observation]_ | -             | The observations to be used.                                                                            |



#### OSMLayer

The OSM layer renders OpenStreetMap data from one of two sources:

1. **Vector tile datasets of the OSM engine** (recommended): PMTiles files such as the Protomaps basemap builds, rendered server side with MapLibre styles. Set `dataset` and `style`.
2. **PostGIS data loaded with `osm2pgsql`**: set `feature_sets`, see [PostGIS data](#osm-postgis-data) below.

##### Vector tile datasets

The OSM engine serves the PMTiles files found in its data directory (`directory` in the engine configuration, for example `/smartmet/data/osm`). Each subdirectory is a dataset whose files share the same tile schema. The files of a dataset are combined by resolution: each tile is taken from the most detailed file containing it, and zoom levels missing from all files are cut from ancestor tiles. A server can thus be localized by installing a global file with few zoom levels and a detailed file for the local region:

```
/smartmet/data/osm/protomaps/world.pmtiles    whole world, zoom 0-8
/smartmet/data/osm/protomaps/nordic.pmtiles   Nordic countries, zoom 0-15
```

The data is not packaged. The `smartmet-osm-update` tool of the engine downloads the Protomaps builds (the whole planet or extracts) and the NLS tiles of Finland (`-m fmi`) and installs them atomically; the engine notices new files at its next directory rescan. Files on network file systems such as NFS are supported, and of versioned file names such as `planet-20261017.pmtiles` only the newest is used, so updates can be installed next to the old file. The datasets can also be stored in PostgreSQL (`smartmet-osm-pgload`). See the developer guide of the engine.

The styles are MapLibre style documents in the engine's style directory (`/usr/share/smartmet/osm/styles`). The engine package ships styles for the Protomaps schema:

| Style | Purpose |
|---|---|
| `meteo-light`, `meteo-dark`, `meteo-white` | Backgrounds for weather data: land, water, subtle landcover, borders, faint major roads and place names. The background colour is the sea colour so that the areas outside Web Mercator (beyond ±85°) look like sea. |
| `meteo-light-nls`, `meteo-dark-nls`, `meteo-white-nls` | The same with Finland from the NLS (Maanmittauslaitos) tiles of [fmi-nls-tiles](https://github.com/fmidev/fmi-nls-tiles): main roads at every scale, current maakunta boundaries and the place names NLS chooses for each scale. Needs the dataset `nls`; the maps must credit © Maanmittauslaitos. |
| `versatiles-positrino`, `versatiles-positrino-dark`, `versatiles-gray`, `versatiles-gray-dark` | Muted general purpose basemaps (Positron and Dark Matter lookalikes), good for data visualization |
| `protomaps-white`, `protomaps-grayscale`, `protomaps-black` | Protomaps data visualization flavors |
| `protomaps-light`, `protomaps-dark`, `versatiles-muted`, `versatiles-colorful` | Full general purpose maps, too busy as backgrounds for most weather data |
| `coastline-black`, `coastline-white`, `coastline-gray` | Transparent overlay of the sea coastline, to be drawn on top of weather data |
| `coastline-lakes-black`, `coastline-lakes-white`, `coastline-lakes-gray` | The same with the shores of lakes and other inland water |

The renderer supports background, fill, line, circle and point symbol layers with MapLibre expressions (including `within`), legacy filters and legacy functions. Line labels, icons (except as dots for point symbols), patterns, 3D features and GeoJSON or raster sources are not rendered. The image may be in any projection; the zoom level is chosen like MapLibre does from the resolution at the centre of the image.

A style may have several vector sources, for example the Protomaps world and the NLS tiles of Finland; each style layer is then drawn from the dataset of its source. A single source style uses the `dataset` of the layer. In a style with several sources a source is mapped to the dataset given in `sources`, else to the dataset named by the source URL (`pmtiles://nls`, `https://cdn/nls-20261106.json`), else the source name if such a dataset exists, else `dataset`. The styles of [fmi-protomaps](https://github.com/fmidev/fmi-protomaps) thus work unchanged. Each version of a file with a dated name (`nls-20261106.pmtiles`) is also available as the dataset `nls@20261106`, so a style or a layer can pin the data of a given date while the dataset `nls` follows the newest version. A version named in a source URL but not installed is reported once and the newest version is used.

The Protomaps based styles correct known problems of the Protomaps data: region boundaries are drawn from zoom 6 only (Natural Earth's at lower zooms are outdated), disputed country borders are dotted lines of their own layer `boundaries_country_disputed` (leave them out with `"exclude": ["boundaries*disputed"]`), small towns near the Finnish border need 50 000 inhabitants below zoom 7, and Finnish city districts are placed before their parts. See the developer guide of the engine.

| Property | Type | Default | Description |
|---|---|---|---|
| `dataset` | string | - | Dataset name in the OSM engine |
| `style` | string | - | Style name in the OSM engine style directory |
| `labels` | bool | true | Render the symbol layers of the style |
| `icons` | bool | true | Draw a dot for point symbols with an icon, for example towns |
| `include` | array | all | Style layer ids to render; an id ending in `*` is a prefix |
| `exclude` | array | none | Style layer ids to skip; an id ending in `*` is a prefix |
| `zoom` | number | automatic | Fixed style zoom level |
| `zoom_offset` | number | 0 | Adjustment to the automatic zoom level, for example 1 for more detail |
| `font_family` | string | `Noto Sans, DejaVu Sans, sans-serif` | Fallback fonts for the labels |
| `sources` | object | none | Datasets of the style sources, for example `{ "nls": "nls@20261106" }` to pin a version |
| `attribution` | bool | false | Draw the data attribution (© OpenStreetMap) into the lower right corner |
| `override` | object | none | SVG attributes replacing those of the rendered paths: `stroke`, `stroke-width`, `stroke-opacity` and `stroke-dasharray` of lines and polygon outlines, `fill` and `fill-opacity` of polygon fills. Labels and point symbols are not changed. |

OpenStreetMap data requires the attribution "© OpenStreetMap contributors" to be visible on maps; draw it with `attribution` or show it in the client.

Weather data is best drawn between the background and its labels, which is done by splitting the style into two layers:

```json
"layers": [
  { "layer_type": "osm", "dataset": "protomaps", "style": "meteo-light",
    "exclude": ["places_*", "boundaries*", "water_label_*"] },
  { "layer_type": "isoband", "...": "the weather data" },
  { "layer_type": "osm", "dataset": "protomaps", "style": "meteo-light",
    "include": ["places_*", "boundaries*", "water_label_*"], "attribution": true }
]
```

**Coastlines.** The `coastline-*` styles draw the outline of the land polygons, which is the sea coastline, on a transparent background. The land and water polygons of the OpenStreetMap data are cut into pieces of 1x1 degrees, but the cuts are not drawn: only the real shores are stroked. Draw the coastline after the weather data, and choose the colour and the line width with `override` if the shipped variants do not fit:

```json
"layers": [
  { "layer_type": "isoband", "...": "the weather data" },
  { "layer_type": "osm", "dataset": "protomaps", "style": "coastline-black",
    "override": { "stroke": "#404040", "stroke-width": 1.2 } }
]
```

The line widths of the styles grow with the zoom level (from 0.5 pixels for the whole world to 1.2 pixels at city scale); a `stroke-width` override is the same at all scales. `include` and `exclude` select the `coastline` and `shoreline` layers of the `coastline-lakes-*` styles separately, so lake shores can be drawn thinner in a second layer.

The OGC API - Tiles interface returns the vector tiles of the dataset directly for `f=mvt` requests in the WebMercatorQuad tiling (`EPSG:3857`), cutting tiles beyond the available zoom levels from their ancestors. Raster tiles are rendered in any tiling. The OGC API - Styles resource of such a collection (`/tiles/collections/{id}/styles/default`) returns the MapLibre style of the layer with its vector source pointing at the tiles of the collection, so that clients such as MapLibre GL JS can render the same basemap themselves.

<a id="osm-postgis-data"></a>
##### PostGIS data

The PostGIS mode renders OpenStreetMap data loaded into PostGIS via `osm2pgsql`. It supports polygon features (landuse, water, buildings), linear features (roads, coastlines, administrative boundaries) and place-name labels. Each layer response carries an HTTP ETag derived from the OSM data age, enabling efficient HTTP caching. The OGC API – Tiles endpoint also supports Mapbox Vector Tile (MVT/PBF) output via the `addMVTLayer` mechanism.

**Data setup and scale guidance**

OSM data is not bundled; it must be downloaded and imported separately. The appropriate data source depends heavily on the target map scale:

| Scale (km/px) | Recommended layer | Notes |
|---|---|---|
| > 5 km/px (continental/global) | `MapLayer` with Natural Earth | Natural Earth is already part of the GIS engine; no extra import needed. Better generalised than OSM for small-scale overviews. |
| 1–5 km/px (global overview) | Natural Earth or simplified OSM planet | A simplified OSM planet extract (e.g. osmdata.xyz land polygons, ~400 MB) is usable here but offers no significant advantage over Natural Earth. Full planet.osm.pbf (~80 GB uncompressed) is needed for global coverage below ~5 km/px. |
| 0.1–1 km/px (regional) | Regional Geofabrik extract | E.g. `scandinavia-latest.osm.pbf` (~350 MB). OSM PostGIS starts paying off in detail and feature richness below ~500 m/px. |
| < 0.1 km/px (city/local) | Full local OSM extract | Geofabrik city or sub-region extract; can include buildings, POIs, fine road network. |

> **Note:** A simplified OSM planet extract is NOT a good substitute for Natural Earth at global scales (> 5 km/px). Its generalisation is inconsistent and file sizes are large for the quality achieved. Use Natural Earth (via `MapLayer`) for global/continental backgrounds and reserve OSM PostGIS for regional or local detail layers.

Import command using `osm2pgsql`:
```sh
osm2pgsql -d smartmet -U smartmet \
  --schema osm_scandinavia \
  --middle-schema osm_scandinavia \
  --output flex --style osm2pgsql-flex-config.lua \
  scandinavia-latest.osm.pbf
```

`osm2pgsql` creates the standard tables `planet_osm_polygon`, `planet_osm_line`, `planet_osm_point` and `planet_osm_roads` inside the configured schema.

**ETag / caching**

Configure a `timestamp_file` path. After each `osm2pgsql` import, touch that file:
```sh
touch /var/smartmet/osm/scandinavia.timestamp
```
The layer uses the file's modification time as the data version. All tile responses for the same viewport return HTTP `304 Not Modified` until the file is touched again.

**Multi-resolution strategy**

Use `MapLayer` (Natural Earth) for global context and switch to OSMLayer for regional/local detail:

| Resolution range | Layer type | Data source | Purpose |
|---|---|---|---|
| > 5 km/px | `map` (Natural Earth) | Built-in GIS engine | Global/continental background |
| 0.5–5 km/px | `osm` (simplified extract) | osmdata.xyz land polygons or similar | Coarse regional overview |
| < 0.5 km/px | `osm` (full regional extract) | Geofabrik regional `.osm.pbf` | Detailed local map |

**CSS styling and themes**

The `css` field of each feature set specifies the stylesheet file to load. The `attributes.class` field selects which CSS class from that stylesheet applies to the SVG elements rendered for that feature set. This means one CSS theme file can style all feature types:

```json
{ "css": "osm/osm-bright", "attributes": { "class": "water" } }
```

See the [OSM style themes](#osm-style-themes) section below for ready-made CSS files.

**Sample configuration**

The example below combines Natural Earth (global background) with an OSM PostGIS layer (regional detail). Both feature sets use the `osm-bright` theme from `osm/osm-bright.css`.

```json
{
  "layer_type": "group",
  "layers": [
    {
      "comment": "Global background from Natural Earth — no OSM import needed",
      "layer_type": "map",
      "minresolution": 2.0,
      "map": { "schema": "natural_earth", "table": "admin_0_countries", "minarea": 50 },
      "attributes": { "fill": "rgb(220,220,210)", "stroke": "none" }
    },
    {
      "comment": "Regional OSM detail — requires osm_scandinavia PostGIS schema",
      "layer_type": "osm",
      "maxresolution": 2.0,
      "timestamp_file": "/var/smartmet/osm/scandinavia.timestamp",
      "feature_sets": [
        {
          "pgname": "postgis",
          "schema": "osm_scandinavia",
          "table": "planet_osm_polygon",
          "where": "natural = 'water'",
          "mvt_layer_name": "water",
          "css": "osm/osm-bright",
          "attributes": { "class": "water" }
        },
        {
          "pgname": "postgis",
          "schema": "osm_scandinavia",
          "table": "planet_osm_polygon",
          "where": "landuse IN ('forest','wood')",
          "mvt_layer_name": "landuse_forest",
          "css": "osm/osm-bright",
          "attributes": { "class": "forest" }
        },
        {
          "pgname": "postgis",
          "schema": "osm_scandinavia",
          "table": "planet_osm_line",
          "where": "highway IN ('motorway','trunk','primary','secondary')",
          "lines": true,
          "mvt_layer_name": "roads_major",
          "css": "osm/osm-bright",
          "attributes": { "class": "primary" }
        },
        {
          "pgname": "postgis",
          "schema": "osm_scandinavia",
          "table": "planet_osm_point",
          "where": "place IN ('city','town','village')",
          "fieldnames": ["name", "place"],
          "labels": true,
          "mvt_layer_name": "place_labels",
          "css": "osm/osm-bright",
          "attributes": { "class": "place_label" }
        }
      ]
    }
  ]
}
```

> **Note:** A rendered sample image will be added once OSM data has been imported. See the data setup instructions above.

A layer with `dataset` renders a vector tile dataset of the OSM engine (see above); otherwise it renders the PostGIS `feature_sets`. The table below lists the attributes of the PostGIS mode (in addition to the common layer attributes).

<pre><b>OSMLayer</b></pre>
| Name             | Type              | Default      | Description |
| ---------------- | ----------------- | ------------ | ----------- |
| timestamp_file   | string            | -            | Path to a file whose modification time represents the OSM data age. Touch after each `osm2pgsql` import to invalidate HTTP ETags. (With `dataset` the ETag follows the files of the dataset automatically.) |
| precision        | double            | 1.0          | Coordinate precision for SVG path output. |
| feature_sets     | _[FeatureSet]_    | -            | **Required.** Array of feature set definitions (see below). |

<pre><b>OSMLayer FeatureSet</b></pre>
| Name             | Type              | Default         | Description |
| ---------------- | ----------------- | --------------- | ----------- |
| pgname           | string            | -               | **Required.** PostGIS connection name as defined in the GIS engine configuration. |
| schema           | string            | -               | **Required.** Database schema (e.g. `osm_scandinavia`). |
| table            | string            | -               | **Required.** Table within the schema (e.g. `planet_osm_polygon`, `planet_osm_line`, `planet_osm_point`). |
| where            | string            | -               | Optional SQL WHERE clause to filter rows (e.g. `"natural = 'water'"`). |
| fieldnames       | [string]          | []              | OSM tag columns to fetch and include as MVT feature attributes (e.g. `["name","highway"]`). `"name"` is added automatically when `labels` is true. |
| lines            | boolean           | false           | `true` → apply line clipping (for road/river geometries); `false` → apply polygon clipping. |
| labels           | boolean           | false           | Render the `name` attribute as SVG `<text>` labels. Simple pixel-distance collision avoidance skips overlapping labels. In MVT output the `name` attribute is always included as a feature property for client-side label rendering. |
| minarea          | area              | -               | Minimum polygon area (plain numbers in km²) filter passed to the GIS engine. |
| mindistance      | length            | -               | Minimum distance simplification filter (plain numbers in kilometres) passed to the GIS engine. |
| mvt_layer_name   | string            | table name      | Name of the layer in MVT output. Defaults to the `table` value. |
| css              | string            | -               | CSS stylesheet file to load for this feature set. Combine with `attributes.class` to select which class from the file is applied to SVG elements. |
| attributes       | _Attributes_      | -               | SVG attributes for the `<g>` group containing this feature set. Use `"class"` here to name the CSS class from the stylesheet; other attributes (e.g. `"opacity"`) override or supplement the CSS. |

**OSM style themes**

Several ready-made CSS theme files are provided under `layers/osm/`. Each file defines CSS classes for common OSM feature types. Reference the same file in every feature set and set `attributes.class` to the appropriate feature class name.

Available themes (see file headers for full attribution):

| File | Based on | Character |
|---|---|---|
| `osm/osm-bright.css` | OpenMapTiles OSM Bright | Colorful, classic cartographic style with coloured road hierarchy |
| `osm/positron.css` | CartoDB Positron | Very light, minimal greyscale — designed as a neutral data backdrop |
| `osm/dark-matter.css` | CartoDB Dark Matter | Dark/night style — high contrast for coloured overlays on dark background |
| `osm/osm-liberty.css` | OSM Liberty | Free OSM Bright alternative; slightly cooler tones, same class names |

> **Note:** These CSS files define the visual style but cannot be tested until OSM data has been imported into PostGIS. Class names are identical across all themes so switching themes is a one-line change (edit the `css` field).

**CSS class reference**

All theme files define the following CSS classes:

| Class | OSM source | Geometry |
|---|---|---|
| `water` | `natural=water`, `waterway=*` | Polygon |
| `forest` | `landuse=forest`, `landuse=wood`, `natural=wood` | Polygon |
| `scrub` | `natural=scrub`, `natural=heath` | Polygon |
| `grass` | `landuse=grass`, `landuse=meadow`, `natural=grassland` | Polygon |
| `beach` | `natural=beach`, `natural=sand` | Polygon |
| `glacier` | `natural=glacier` | Polygon |
| `residential` | `landuse=residential` | Polygon |
| `commercial` | `landuse=commercial`, `landuse=retail` | Polygon |
| `industrial` | `landuse=industrial` | Polygon |
| `park` | `leisure=park`, `leisure=recreation_ground`, `leisure=nature_reserve` | Polygon |
| `hospital` | `amenity=hospital` | Polygon |
| `school` | `amenity=school`, `amenity=university`, `amenity=college` | Polygon |
| `airport` | `aeroway=aerodrome` | Polygon |
| `buildings` | `building=*` | Polygon |
| `motorway` | `highway=motorway` | Line |
| `trunk` | `highway=trunk` | Line |
| `primary` | `highway=primary` | Line |
| `secondary` | `highway=secondary` | Line |
| `tertiary` | `highway=tertiary` | Line |
| `road` | `highway IN (residential, unclassified, living_street)` | Line |
| `service_road` | `highway IN (service, track)` | Line |
| `footway` | `highway IN (footway, cycleway, path)` | Line |
| `railway` | `railway=rail` | Line |
| `railway_transit` | `railway IN (subway, light_rail, tram)` | Line |
| `coastline` | `natural=coastline` | Line |
| `admin_country` | `boundary=administrative AND admin_level=2` | Line |
| `admin_state` | `boundary=administrative AND admin_level IN (3,4)` | Line |
| `place_label` | `place IN (city, town, village, suburb)` | Point / label |
| `road_label` | Road labels | Line / label |

#### PostGISLayer

The PostGIS layer can be used  to create image layers based on data queried from the PostGIS database. 

The table below shows a simple example  on the usage of   the PostGIS layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
   "title": "Ice map",
   "projection":
   {
    "crs": "EPSG:2393",  // YKJ
    "bboxcrs": "WGS84",
    "xsize": 800, "ysize": 800, "resolution": 1.75,
    "cx": 19,
    "cy": 60
   },
   "views": [
  { // *** View 1
     "attributes": { "id": "view1"},
     "layers": [
    { // *** Layer 1: Ice map
       "layer_type": "postgis",
       "lines": false,
       "pgname": "icemap",
       "schema": "icemap",
       "table": "seaice",
       "time_column": "publicationdate",
       "time_truncate": "day",
       "geometry_column": "geom",
       "css": "ice/icemap.css",
       "filters": "json:ice/icemap.json",
       "attributes":  { "id": "iceareas"  }
    },
    { // *** Layer 2 : Country borders
       "layer_type": "map",
       "enable": "png",
       "map":
       {
        "lines": true,
        "schema": "natural_earth",
        "table": "europe_country_wgs84",
        "minarea": 20,
        "mindistance": 5
       },
       "attributes":
       {
        "id": "europe_country_line",
        "class": "Border"
       }
    } ]
  } ]
}</sub></code></pre></td><td><img src="images/postgis_ex.png"></td></tr>
</table>

The table below contains a list of attributes that can be defined for the PostGIS layer in addition to the common layer attributes.

<pre><b>PostGISLayer </b></pre>
| Name            | Type      | Default value | Description                                                                                                                                                                                                  |
| --------------- | --------- | ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| lines           | boolean   | false         | Should the data be handled as if it would be stroked or filled. This will alter how the data will be clipped to the view - polygons will either be preserved for filling or cut into polylines for stroking. |
| pgname          | string    | -             | Required. Identifier of PostGIS database. The GIS-engine configuration file defines connection info (host,database,username,password) for pgname.                                                                      |
| schema          | string    | -             | Required. The database schema used in the query.                                                                                                                                                             |
| table           | string    | -             | Required. The database table used in the query.                                                                                                                                                              |
| geometry_column | (string)  | -             | The name of the geometry column in the specified schema.table. Used only in GetCapabilities responses.                                                                                                       |
| time_column     | (string)  | -             | The name of the time column in the specified schema.table. If set, only rows whose time equals the valid time are selected.                                                                                  |
| time_truncate   | (string)  | -             | Compare the times truncated to a minute, hour, day, week, month or year.                                                                                                                                     |
| filters         | _[Filters]_ | -           | Each filter generates one PostGIS query with its own where condition and attributes.                                                                                                                         |
| precision       | (double)  | 1.0           | Precision of printed SVG coordinates.                                                                                                                                                                        |



#### IceMapLayer

IceMapLayer inherits database-related functionality such as PostGISLayer definitions and filters from the PostGISLayer.

The table below shows a simple example  on the usage of  the PostGIS layer.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{ // *** Product
   "title": "Ice map",
   "projection":
   {
    "crs": "EPSG:2393",  // YKJ
    "bboxcrs": "WGS84",
    "xsize": 800, "ysize": 800, "resolution": 1.75,
    "cx": 19,
    "cy": 60
   },
   "views": [
  {
     "attributes": { "id": "view1"},
     "layers": [
    {
       "layer_type": "postgis",
       "pgname": "icemap",
       "schema": "icemap",
       "table": "seaice",
       "time_column": "publicationdate",
       "time_truncate": "day",
       "geometry_column": "geom",
       "css": "ice/icemap.css",
       "filters": "json:ice/icemap.json",
       "attributes":
       {
        "id": "iceareas"
       }
      },
      {
         "qid": "l3-",
         "enable": "png",
         "layer_type": "map",
         "map":
         {
          "lines": true,
          "schema": "natural_earth",
          "table": "europe_country_wgs84",
          "minarea": 20,
          "mindistance": 5
         },
         "attributes":
         {
          "id": "europe_country_line",
          "class": "Border"
         }
      }
     ]
  }
 ]
}</sub></code></pre></td><td><img src="images/icemap_ex.png"></td></tr>
</table>


The table below contains a list of attributes that can be defined for the ice map layer in addition to the common layer attributes.

<pre><b>IceMapLayer </b></pre>
<table>
<tr>
<th>Name </th>
<th>Type </th>
<th>Default Value </th>
<th colspan="2"> Description </th></tr>
<tr><td>attribute_columns</td><td>(string)</td><td>-</td><td colspan="2">Comma-separated list of columns in specified schema.table.</td></tr>
<tr><td>additional_columns</td><td>(string)</td><td>-</td><td colspan="2">Comma-separated list of additional columns to be read.</td></tr>
<tr><td>firstname_column</td><td>(string)</td><td>-</td><td colspan="2">Column name in specified schema.table. Primary name of the location, e.g. 'Helsinki'. This is used by 'named_location'-layer.</td></tr>
<tr><td>secondname_column</td><td>(string)</td><td>-</td><td colspan="2">Column name in specified schema.table.Secondary name of the location, e.g. 'Helsingfors'. This is used by 'named_location'-layer.</td></tr>
<tr><td>nameposition_column</td><td>(string)</td><td>-</td><td colspan="2">Column name for the position of the location name.</td></tr>
<tr><td>text_column</td><td>(string)</td><td>-</td><td colspan="2">Column name for the text of a text field.</td></tr>
<tr><td>textposition_column</td><td>(string)</td><td>-</td><td colspan="2">Column name for the position of the text.</td></tr>
<tr><td>angle_column</td><td>(string)</td><td>-</td><td colspan="2">Column name for the rotation angle.</td></tr>
<tr><td>labeltext_column</td><td>(string)</td><td>-</td><td colspan="2">One of the attribute columns, used as the label text.</td></tr>
<tr><td>fontname_column</td><td>(string)</td><td>-</td><td colspan="2">Column name for the font name of the label.</td></tr>
<tr><td>fontsize_column</td><td>(string)</td><td>-</td><td colspan="2">Column name for the font size of the label.</td></tr>
<tr><td>longitude</td><td>(string)</td><td>-</td><td colspan="2">Longitude of a fixed position.</td></tr>
<tr><td>latitude</td><td>(string)</td><td>-</td><td colspan="2">Latitude of a fixed position.</td></tr>
<tr><td>table_attributes</td><td>JSON</td><td>-</td><td colspan="2">Attributes of a table.</td></tr>
<tr><td>table_data</td><td>JSON</td><td>-</td><td colspan="2">Contents of a table.</td></tr>
<tr><td rowspan="11">layer_subtype</td><td rowspan="11">(string)</td><td rowspan="11">"geometry"</td><td colspan="2">Specifies the actual layer type. Full list of supported types is listed in the table below. If layer_subtype is missing or unknown, geometry type is assumed.</td></tr>
<tr><td><b>Name</b></td><td><b>Description</b></td></tr>
<tr><td>geometry</td><td>The geometries of the result set.</td></tr>
<tr><td>symbol</td><td>A symbol. Position of symbol is fetched from database.</td></tr>
<tr><td>named_location</td><td>Location with name. Position of location is fetched from database. symbol-property can be defined to mark the location on map. firstname_column, secondname_column can be defined to show location name on map.</td></tr>
<tr><td>text_field</td><td>A text field.</td></tr>
<tr><td>degree_of_pressure</td><td>Degree of pressure for ice: a symbol and a label.</td></tr>
<tr><td>mean_temperature</td><td>Ellipse type of label, where we have background ellipse and text written on .</td></tr>
<tr><td>traffic_restrictions</td><td>Traffic restrictions.</td></tr>
<tr><td>ice_egg</td><td>Ice egg.</td></tr>
<tr><td>*label</td><td>Rectangle type of label, where we have a background rectangle and text written on it. Attributes for background rectangle and foreground text is defined in filters' 'attribute' and 'text_attribute' sections. '*'-character is a wildcard-character: The beginning of the name can be anything, as long as it ends with 'label'-string.</td></tr>
<tr><td>symbol</td><td>string</td><td>-</td><td colspan="2">Name of file containing the symbol-definition in SVG-format. This is needed only if value of layer_subtype-property is 'symbol'. The requested geometry determines the position of the symbol.</td></tr>
<tr><td>pattern</td><td>string</td><td>-</td><td colspan="2">Name of the file containing the pattern definition in SVG-format. The pattern is applied on the requested geometry, for example diagonal hatching on polygonal area.</td></tr>
<tr><td>precision</td><td>(double)</td><td>1.0</td><td colspan="2">Precision of printed SVG coordinates.</td></tr>
</table>

#### FinnishRoadObservationLayer

FinnishRoadObservationLayer can be used to show weather conditions at road weather stations all over Finland.

The table below shows a simple example on the usage of FinnishRoadObservationLayer layer. Note! synop-font must be used to show the weather symbols correctly.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{
    "title": "Road observations",
    "producer": "road",
    "timestep": 15,
    "language": "fi",
    "projection":
    {
    },
    "views": [
        {
	    "qid": "v1",
	    "attributes":
	    {
		"id": "view1"
	    },
            "layers": [
		{
		    "qid": "finland",
		    "layer_type": "map",
		    "map":
		    {
			"schema": "natural_earth",
			"table": "admin_0_countries",
			"where": "iso_a2 IN ('FI','AX')"
		    },
		    "attributes":
		    {
			"id": "finland_country",
			"fill": "rgb(255, 255, 204)"
		    }
		},
                {
                    "qid": "finland-roads",
                    "layer_type": "map",
                    "map": {
                        "schema": "natural_earth",
                        "table": "europe_roads_eureffin",
                        "where": "cntryname='Finland'",
                        "lines": true
                    },
                    "attributes": {
			"fill": "none",
			"stroke": "rgb(150,150,150)",
			"stroke-width": "0.6px"
                    }
                },
		{
		    "tag": "g",
		    "layers": [
			{
			    "qid": "l4",
			    "layer_type": "map",
			    "map":
			    {
				"schema": "natural_earth",
				"table": "admin_0_countries",
				"minarea": 100
			    },
			    "attributes":
			    {
				"id": "europe_country_lines",
				"fill": "none",
				"stroke": "#222",
				"stroke-width": "0.3px"
			    }
			},
			{
			    "qid": "road_weather_stations_observations",
			    "layer_type": "finnish_road_observation",
			    "keyword": "road_weather_stations_master",
			    "mindistance": 20,
			    "attributes":
			    {
				"font-family": "synop",
				"font-style": "normal",
				"font-weight": "normal",
				"font-size": 48
			    }
			}
		    ]
		}
            ]
        }
    ]
}
</sub></code></pre></td><td><img src="images/finnish_road_observations.png"></td></tr>
</table>

The table below contains a list of attributes that can be defined for finnish road observation layer.

<pre><b>FinnishRoadObservationLayer</b></pre>

| Name        | Type        | Default value | Description                                                                       |
| ----------- | ----------- | ------------- | --------------------------------------------------------------------------------- |
| positions   | _Positions_ | -             | The positions for the symbols.                                                    |
| label       | _Label_     | -             | Label definitions.                                                                |
| maxdistance | length      | 5             | Maximum distance for a station to be accepted close enough to the position (plain numbers in kilometres).       |
| mindistance | int         | -             | Minimum distance in pixels between symbols.                                       |
| missing     | int         | 106           | Synop-font symbol for missing observations. Zero disables showing missing values. |
| keyword     | (string)    | -             | The geonames keyword identifying the stations, used instead of positions.         |


##### Algorithm to deduce weather condition symbol

Step 1)  Get the following parameters at requested timestep:

1) Mean air temperature (ILMA) of the observations from previous 24 hours
2) Precipitation type (SADE) of the nearest observation, maximum 20 minutes away
3) Precipitation form (RST) of the nearest observation, maximum 20 minutes away

Step 2) Get symbol for each station by using the following function, where 'r' is precipitation type and 'rform' is precipitation form:

<pre>if (r == 1)
    {
      if (rform == 9) return 51;         // drizzle, not freezing, intermittent, slight
      if (rform == 10) return 52;        // rain, not freezing, intermittent, slight
      if (rform == 11) return 53;        // intermittent fall of snowflakes, slight
      if (rform == 18) return 213;       // drizzle, freezing, slight
      if (rform == 19) return 223;       // rain, freezing, slight
    }
  if (r == 2)
    {
      if (rform == 9) return 209;        // drizzle, not freezing, intermittent, moderate
      if (rform == 10) return 219;       // rain, not freezing, intermittent, moderate
      if (rform == 11) return 229;       // intermittent fall of snowflakes, moderate
      if (rform == 18) return 214;       // drizzle, freezing, moderate or heavy
      if (rform == 19) return 224;       // rain, freezing, moderate or heavy
    }
  if (r == 3)
    {
      if (rform == 9) return 212;       // drizzle, not freezing, continous, heavy
      if (rform == 10) return 222;      // rain, not freezing, continous, heavy
      if (rform == 11) return 232;      // continous flall of snowflakes, heavy
      if (rform == 18) return 214;      // drizzle, freezing, moderate or heavy
      if (rform == 19) return 224;      // rain, freezing, moderate or heavy
    }
  if (rform == 13) return 225;          // rain or drizzle and snow, slight
  if (rform == 14) return 244;          // shower(s) of snow pellets or snow hail
  if (rform == 15) return 233;          // ice needles (with or without fog) 
  if (rform == 16) return 234;          // snow grains (with or without fog)
  if (rform == 17) return 236;          // ice pellets (sleet)

  // r 4,5,6 are redundant but re-check in case there is no match in the the cases above
  if (r == 4) return 53;        // intermittent fall of snowflakes, slight
  if (r == 5) return 229;       // intermittent fall of snowflakes, moderate
  if (r == 6) return 232;      // continuous flall of snowflakes, heavy
</pre>

Step 3) Get priority for each station by using the following function, where symbol is the symbol of the station and t2m is mean temperature of the station:

<pre>
 if(t2m <= 0)
	{
	  // WINTER: t2m < 0
	  switch (symbol)
		{
		case 106:
		  return 0;
		  break;
		case 53:
		case 229:
		  return 1; 
		  break;
		case 232:
		case 233:
		case 234:
		case 236:
		case 244:
		  return 2; 
		  break;
		case 225:
		  return 5;
		  break;
		case 51:
		case 213:
		  return 6;
		  break;
		case 209:
		  return 7;
		  break;
		case 52:
		case 212:
		case 214:
		case 223:
		  return 8;
		  break;
		case 219:
		  return 9;
		  break;
		case 222:
		case 224:
		  return 10;
		  break;
		}

	}
  else if(t2m < 10)
	{
	  // SPRING OR AUTUMN: 0 > t2m < 10
	  switch (symbol)
		{
		case 106:
		  return 0;
		  break;
		case 51:
		case 52:
		case 53:
		case 213:
		case 223:
		case 225:
		  return 1;        // slight
		  break;
		case 209:
		case 219:
		case 229:
		case 233:
		case 234:
		case 236:
		case 244:
		  return 2;     // moderate
		  break;
		case 212:
		case 214:
		case 222:
		case 224:
		case 232:
		  return 4;      // heavy
		  break;
		}
	}
  else
	{
	  // SUMMER: t2m >= 10
	  switch (symbol)
		{
		case 51:
		case 52:
		case 106:
		  return 0;
		  break;
		case 209:
		case 219:
		  return 1;
		  break;
		case 212:
		case 222:
		  return 2;
		  break;
		case 213:
		  return 3;
		  break;
		case 214:
		  return 4;
		  break;
		case 225:
		  return 5;
		  break;
		case 53:
		case 223:
		  return 6;
		  break;
		case 224:
		case 229:
		  return 7;
		  break;
		case 232:
		  return 8;
		  break;
		case 233:
		case 234:
		case 236:
		case 244:
		  return 9;
		  break;
		}
	}
</pre> 

Step 4) Show stations on the map starting from the highest priority. If there already is a station nearby on the map (mindistance parameter), don't show the station.


#### PresentWeatherObservationLayer

PresentWeatherObservationLayer can be used to show present weather conditions at Automatic Weather Stations (AWS).

The table below shows a simple example on the usage of PresentWeatherObservationLayer layer. Note! synop-font must be used to show the weather symbols correctly.

<table>
<tr>
<th>Product configuration file </th>
<th> Produced image layer</th>
<tr><td rowspan="40">
<pre><code><sub>
{
    "title": "Present weather observations",
    "producer": "opendata",
    "timestep": 10,
    "language": "fi",
    "projection":
    {
    },
    "views": [
        {
	    "qid": "v1",
	    "attributes":
	    {
		"id": "view1"
	    },
            "layers": [
		{
		    "qid": "finland",
		    "layer_type": "map",
		    "map":
		    {
			"schema": "natural_earth",
			"table": "admin_0_countries",
			"where": "iso_a2 IN ('FI','AX')"
		    },
		    "attributes":
		    {
			"id": "finland_country",
			"fill": "rgb(255, 255, 204)"
		    }
		},
                {
                    "qid": "finland-roads",
                    "layer_type": "map",
                    "map": {
                        "schema": "natural_earth",
                        "table": "europe_roads_eureffin",
                        "where": "cntryname='Finland'",
                        "lines": true
                    },
                    "attributes": {
			"fill": "none",
			"stroke": "rgb(150,150,150)",
			"stroke-width": "0.6px"
                    }
                },
		{
		    "tag": "g",
		    "layers": [
			{
			    "qid": "l4",
			    "layer_type": "map",
			    "map":
			    {
				"schema": "natural_earth",
				"table": "admin_0_countries",
				"minarea": 100
			    },
			    "attributes":
			    {
				"id": "europe_country_lines",
				"fill": "none",
				"stroke": "#222",
				"stroke-width": "0.3px"
			    }
			},
			{
			    "qid": "wawa_observations",
			    "layer_type": "present_weather_observation",
			    "keyword": "synop_fi",
			    "parameter": "WW_AWS",
			    "mindistance": 20,
			    "attributes":
			    {
				"font-family": "synop",
				"font-style": "normal",
				"font-weight": "normal",
				"font-size": 48
			    }
			}
		    ]
		}
            ]
        }
    ]
}
</sub></code></pre></td><td><img src="images/present_weather_observations.png"></td></tr>
</table>

The table below contains a list of attributes that can be defined for present weather observation layer.

<pre><b>PresentWeatherObservationLayer</b></pre>

| Name        | Type        | Default value | Description                                                                       |
| ----------- | ----------- | ------------- | --------------------------------------------------------------------------------- |
| positions   | _Positions_ | -             | The positions for the symbols.                                                    |
| label       | _Label_     | -             | Label definitions.                                                                |
| maxdistance | length      | 5             | Maximum distance for a station to be accepted close enough to the position (plain numbers in kilometres).       |
| mindistance | int         | -             | Minimum distance in pixels between symbols.                                       |
| missing     | int         | 106           | Synop-font symbol for missing observations. Zero disables showing missing values. |
| keyword     | (string)    | -             | The geonames keyword identifying the stations, used instead of positions.         |

##### Algorithm to deduce present weather symbol

Step 1) Get WaWa code (ww_aws) for the desired timestep

Step 2) Get symbol for each station by using the following get_symbol(float wawa-code) function:

<pre>
float convert_possible_wawa_2_ww(float theValue)
{
    static const float wwCodeArray[100] =   
{0, 1, 2, 3, 4, 5, 0, 0, 0, 0,
 10, 0,13, 0, 0, 0, 0, 0,18, 0,
 28,21,20,21,22,24,29, 0, 0, 0,
 42,41,43,45,47,48, 0, 0, 0, 0,
 61,63,65,61,65,71,75,66,67, 0,
 50,51,53,55,56,57,57,58,59, 0,
 60,61,63,65,66,67,67,68,69, 0,
 70,71,73,75,79,79,79,77,78, 0,
 80,80,81,81,82,85,86,86, 0,89,
 92,17,93,96,17,97,99, 0, 0, 8};

    if(theValue >= 100 && theValue <= 199)
        return wwCodeArray[static_cast<int>(theValue-100)];
    return theValue;
}

int get_symbol(float wawa)
{
  float value = convert_possible_wawa_2_ww(wawa);
  if(value != kFloatMissing && value > 3)
	{
	  if(value == 99)
		return 48; // synop fontin viimeinen arvo 255 osuu synop arvolle 98, onneksi myös 99 löytyy fontista, mutta sen sijainti on vain 48
	  else
		return (157 + value);
	}
  return 106; // Missing symbol 'Z'
}
</pre>

Step 3) Get priority for each station by using the following function:

<pre>
int get_symbol_priority(int symbol)
{
  switch (symbol)
	{
	case 106:
	  return 0;
	  break;
	case 170:
	case 171:
	case 172:
	case 173:
	  return 1;
	  break;
	case 162:
	case 163:
	case 164:
	case 165:
	case 167:
	case 168:
	case 169:
	case 174:
	case 177:
	case 178:
	case 179:
	case 180:
	case 181:
	case 182:
	case 183:
	case 184:
	case 185:
	case 186:
	case 198:
	case 207:
	case 208:
	case 213:
	case 215:
	case 217:
	case 218:
	case 227:
	case 235:
	case 242:
	case 244:
	case 246:
	case 248:
	case 249:
	case 250:
	case 251:
	  return 5;
	  break;
	case 187:
	case 188:
	case 189:
	case 193:
	case 195:
	case 197:
	case 199:
	case 200:
	case 209:
	case 210:
	case 219:
	case 220:
	case 225:
	case 228:
	case 229:
	case 233:
	case 234:
	case 236:
	case 237:
	case 240:
	  return 7;
	  break;
	case 161:
	case 175:
	case 211:
	case 216:
	case 221:
	case 223:
	case 230:
	case 231:
	case 238:
	case 252:
	case 253:
	  return 8;
	  break;
	case 201:
	case 202:
	case 203:
	case 204:
	case 205:
	case 206:
	case 212:
	case 239:
	case 241:
	case 243:
	case 245:
	case 247:
	  return 9;
	  break;
	case 166:
	case 176:
	case 190:
	case 191:
	case 192:
	case 194:
	case 196:
	case 214:
	case 222:
	case 224:
	case 226:
	case 232:
	case 254:
	case 255:
	case 48:
	  return 10;
	  break;
	}
  
  return 0;
}
</pre>
#### MetarLayer

MetarLayer renders METAR aviation weather observations as standard meteorological station plots, one plot per airport. It queries raw TAC METAR (or SPECI) messages from the AVI engine and decodes them directly, so no pre-processing pipeline is required.

Each station plot can include:
- **Wind barb** — direction and speed in knots with standard meteorological barb notation
- **Temperature / dew point** — displayed in METAR convention (e.g. `03` / `M02`)
- **Visibility** — in metres, capped at 9999
- **Present weather** — raw TAC tokens (e.g. `-RA`, `TSRA`, `+SN`)
- **Sky condition** — cloud layers as amount+base (e.g. `BKN025`) or `CAVOK`/`SKC`
- **QNH pressure** — in hPa
- **Wind gust** — in knots when reported
- **Aviation status box** — colour-coded LIFR / IFR / MVFR / VFR category

The wind direction variability group (e.g. `200V280`) following the wind group is not plotted;
the visibility, weather and cloud groups after it are decoded normally.

> **Requires:** The AVI engine (`engines/avi`) must be configured and loaded. The plugin itself starts without the engine, or with the engine in its dummy mode (`disabled = true` in the engine configuration), but MetarLayer requests then fail with "AVI engine is not available". MetarLayer is compiled out when `WITHOUT_AVI` is defined.

**Aviation flight rule categories**

The status box colour is derived from ceiling and visibility:

| Category | Colour | Ceiling | Visibility |
|---|---|---|---|
| LIFR (Low IFR) | magenta | < 500 ft | < 1600 m |
| IFR | red | 500–999 ft | 1600–4999 m |
| MVFR (Marginal VFR) | blue | 1000–2999 ft | 5000–7999 m |
| VFR | green | ≥ 3000 ft | ≥ 8000 m |

**Sample configuration**

```json
{
  "qid": "metar_obs",
  "layer_type": "metar",
  "message_type": "METAR",
  "exclude_specis": true,
  "font_size": 10,
  "plot_size": 60,
  "mindistance": 50,
  "show_temperature": true,
  "show_dewpoint": true,
  "show_visibility": true,
  "show_wind": true,
  "show_pressure": true,
  "show_gust": true,
  "show_weather": true,
  "show_sky_info": true,
  "show_status": true,
  "attributes": { "id": "metar_layer" }
}
```

To restrict the plot to specific airports or countries:

```json
{
  "layer_type": "metar",
  "icaos": ["EFHK", "ESSA", "EKCH"],
  "countries": ["FI", "SE", "NO", "DK"]
}
```

<pre><b>MetarLayer</b></pre>

| Name              | Type       | Default    | Description |
| ----------------- | ---------- | ---------- | ----------- |
| message_type      | string     | `"METAR"`  | AVI message type to query: `"METAR"`, `"SPECI"`, `"AWSMETAR"`, etc. |
| message_format    | string     | `"TAC"`    | Message format. Currently only `"TAC"` (raw METAR text) is supported. |
| exclude_specis    | boolean    | `true`     | Skip SPECI (special) reports when `message_type` is `"METAR"`. |
| font_size         | int        | `10`       | Base font size in pixels for all text elements in the station plot. |
| plot_size         | int        | `0`        | Bounding-box side length in pixels. `0` = auto (6 × `font_size`). |
| show_temperature  | boolean    | `true`     | Show temperature in the upper-left quadrant of the station plot. |
| show_dewpoint     | boolean    | `true`     | Show dew point below the temperature. |
| show_visibility   | boolean    | `true`     | Show visibility in metres in the lower-left quadrant. |
| show_wind         | boolean    | `true`     | Draw a wind barb at the station centre. |
| show_pressure     | boolean    | `true`     | Show QNH pressure (hPa) in the upper-right quadrant. |
| show_gust         | boolean    | `true`     | Show wind gust speed (kt) below the pressure when reported. |
| show_weather      | boolean    | `true`     | Show present-weather TAC tokens (e.g. `-RA`, `TSRA`) below the station symbol. |
| show_sky_info     | boolean    | `true`     | Show sky-condition string (`CAVOK`, `SKC`, or cloud layer list) in the lower-right quadrant. |
| show_status       | boolean    | `true`     | Draw a colour-coded aviation status box (LIFR/IFR/MVFR/VFR) at the station centre. |
| color             | string     | -          | Override all element colours with a single SVG colour value. When omitted each element uses its default colour. |
| mindistance       | int        | `0`        | Minimum pixel distance between rendered station plots. Plots closer than this threshold are suppressed (most-recent observation wins). |
| icaos             | [string]   | -          | Restrict rendering to the listed ICAO station codes. All stations are shown when omitted. |
| countries         | [string]   | -          | Restrict rendering to stations in the listed ISO 3166-1 alpha-2 country codes (e.g. `"FI"`, `"SE"`). All countries are shown when omitted. |


#### FrameLayer

The frame layer draws a geographic frame between an inner and an optional outer border,
with optional latitude and longitude scale tics and labels along the inner border. It is
used for example in ice charts.

```json
{
  "layer_type": "frame",
  "dimension": { "inner_border": "9 53, 31 66.5", "outer_border": "6 50, 34 69" },
  "scale": {
    "small_tic_step": 0.1, "small_tic_length": 5,
    "intermediate_tic_step": 0.5, "intermediate_tic_length": 10,
    "long_tic_step": 1.0, "long_tic_length": 15,
    "tic_position": "outside", "label_position": "outside", "label_step": 1.0
  },
  "attributes": { "class": "MapFrameWhite" },
  "scale_attributes": { "stroke": "black", "font-family": "Arial", "font-size": "10" }
}
```

<pre><b>FrameLayer</b></pre>
| Name             | Type         | Default value | Description                                                                                       |
| ---------------- | ------------ | ------------- | ------------------------------------------------------------------------------------------------- |
| dimension        | object       | -             | Required. `inner_border` (required) and `outer_border` as `"lon lat, lon lat"` (bottom left, top right) in WGS84. |
| scale            | object       | -             | Optional scale tics and labels, see below.                                                        |
| scale_attributes | _Attributes_ | -             | SVG attributes for the tics and the labels (font-family, font-size etc).                          |
| pattern          | (string)     | -             | A pattern to be included for the frame.                                                           |
| precision        | (double)     | 1.0           | Precision of the SVG coordinates.                                                                 |

<pre><b>FrameLayer scale</b></pre>
| Name                    | Type     | Default value | Description                                                       |
| ----------------------- | -------- | ------------- | ----------------------------------------------------------------- |
| long_tic_step           | (double) | -             | Step of the long tics in degrees. No long tics if not set. At most 10000 tics are allowed. |
| long_tic_length         | (int)    | 10            | Length of the long tics in pixels.                                |
| intermediate_tic_step   | (double) | -             | Step of the intermediate tics in degrees. At most 10000 tics are allowed. |
| intermediate_tic_length | (int)    | 10            | Length of the intermediate tics in pixels.                        |
| small_tic_step          | (double) | -             | Step of the small tics in degrees. At most 10000 tics are allowed. |
| small_tic_length        | (int)    | 10            | Length of the small tics in pixels.                               |
| tic_position            | string   | "outside"     | Tics inside or outside the inner border.                          |
| label_step              | (double) | -             | Step of the labels in degrees. No labels if not set.              |
| label_position          | (string) | "outside"     | Labels "inside" or "outside" the inner border.                    |

Each tic type is drawn independently of the others, also at negative coordinates. Labels are
drawn at the tics which are multiples of `label_step`, also at negative coordinates. An
intermediate tic is not drawn where there is a long tic, and a small tic is not drawn where
there is a long or an intermediate tic.

#### SatelliteLayer

The satellite layer renders satellite imagery served by the satellite engine. The producer is
the satellite and the parameter is the product (composite). Precoloured images are drawn as
such using nearest neighbour interpolation; products holding values (for example cloud top
temperature) need a colormap. The image closest to the requested time is used. A product
containing a satellite layer defaults to true colour PNG output, see
[Output formatting](#output-formatting).

```json
{ "layer_type": "satellite", "producer": "meteosat", "parameter": "natural" }
```

<pre><b>SatelliteLayer</b></pre>
| Name           | Type     | Default value | Description                                                                                       |
| -------------- | -------- | ------------- | ------------------------------------------------------------------------------------------------- |
| producer       | string   | -             | Required. The satellite.                                                                          |
| parameter      | string   | -             | Required. The satellite product.                                                                  |
| time_tolerance | (string or int) | 1 hour | The maximum distance of the image time from the requested time, as a duration string or in minutes. |
| colormap       | (string) | -             | A colormap for products holding values. Required for them, an error for precoloured products.     |
| smooth_colors  | (bool)   | true          | Interpolate the colormap colours linearly.                                                        |
| compression    | (int)    | 1             | PNG compression level of the image embedded into the SVG.                                         |

#### GeoTiffLayer

The geotiff layer produces raw GeoTIFF output by fetching grid data directly from the grid
engine and writing it via GDAL, bypassing the SVG pipeline. It takes the same settings as the
[RasterLayer](#rasterlayer); only grid engine data sources are supported.

#### GroupLayer

The group layer renders its sublayers (the common `layers` setting) as a group. Its only own
setting is `compression` (int, default 1).

#### GridLayer

The grid layer draws the cell outlines of the querydata grid of the producer, which is useful
for inspecting the data resolution. It has no settings beyond the common layer attributes.

#### WeatherObjectsLayer

The weather objects layer renders meteorological features detected from wind data with the
dynlib library. Each entry of the `objects` array selects one detector.

```json
{
  "layer_type": "weather_objects",
  "objects": [
    { "type": "jet_axes", "producer": "ecmwf" },
    { "type": "trough_axes" }
  ]
}
```

<pre><b>WeatherObjectsLayer objects</b></pre>
| Name             | Type     | Default value      | Description                                                                                       |
| ---------------- | -------- | ------------------ | ------------------------------------------------------------------------------------------------- |
| type             | string   | -                  | Required. `jet_axes`, `trough_axes`, `convergence_lines`, `deformation_lines` or `vorticity_lines`. Fronts are not supported. |
| u                | string   | "WindUMS"          | The U-component parameter.                                                                        |
| v                | string   | "WindVMS"          | The V-component parameter.                                                                        |
| producer         | (string) | the default model  | The producer.                                                                                     |
| level            | (int)    | -                  | The level.                                                                                        |
| smoothing_passes | (int)    | library default    | 1-2-1 smoothing passes before the detection. At most 100. |
| max_points       | (int)    | 10000              | Maximum number of points.                                                                         |
| max_lines        | (int)    | 500                | Maximum number of lines.                                                                          |
| css_class        | (string) | e.g. "jet-axis"    | CSS class of the objects. The defaults are jet-axis, trough-axis, convergence-line, deformation-line and vorticity-line. |
| css_file         | (string) | -                  | An external CSS file to be included.                                                              |

### Structure definitions 

The product, view and layer definitions contain several attributes of type  structure. This section  defines attributes used in these structures.  

#### Attribute structure 


The _Attributes_ structure is used  to define attributes for the current  Scalable Vector Graphics (SVG) element. This structure has quite many elements  such as Product, View,  Layer, etc. In this way we can define the drawing colors or the line widths that are used when the related SVG element is created. 

The _Attribute_ definitions are just plain mappings from strings to strings, i.e.. the attribute names and values are directly copied into the related XML element in the SVG file. 


Using an attribute name or a value that is not in the  the SVG specification may result in errors in the SVG file created.

The _Attributes_ structure can contain one or several attribute definitions. For example:

<pre><code>
	"attributes":
	{
   		"stroke": "black",
   		"stroke-width": "0.1"
	}
</code></pre>

If the attribute value is a number, it can be given without the quotation marks. For example:

<pre><code>
	"attributes":
	{
    		"stroke": "black",
    		"stroke-width": 0.1
	}
</code></pre>

However, it should be noted that the number will then also be printed as a number into the SVG properties. In this particular case it would be wiser to use the string form, since the number 0.1 is not exactly an IEEE-754 number, and we  actually get something a bit different in the output. Note that the  integers  in general are safe to be used without quotes.


#### AttributeSelection structure 

Sometimes there is a need to use different SVG attributes and symbols according to field values that are used for the image drawing. For example, if there is sunny weather in location X and rainy weather in location Y, we probably want to use different weather symbols and SVG attributes for these locations in our weather map. 

The _AttributeSelection_ structure encapsulates an _Attributes_ structure, a symbol and its  usage condition in the same structure. The usage condition defines when the symbol and the attributes can be used. There is usually one AttributeSelection structure available for each condition. For example, if we have a data field that can have five different values then we probably have the AttributeSelection structure for each of these values.

The table below contains a list of attributes that can be defined in the AttributeSelection structure.

<pre><b>AttributeSelection </b></pre>
| Name       | Type         | Default value | Description                                      |
| ---------- | ------------ | ------------- | ------------------------------------------------ |
| value      | (double)     | -             | The value to be matched.                         |
| lolimit    | (double)     | -             | The lower limit to be matched.                   |
| hilimit    | (double)     | -             | The upper limit to be matched.                   |
| symbol     | (string)     | -             | The symbol name to be associated with the match. |
| attributes | _Attributes_ | -             | The SVG attributes associated with the match.    |
| translation | {string:string} | -          | Translations of a text for the match, the language code is the key. |

<b>EXAMPLE: Selecting a precipitation symbol according to a value: </b>

<pre><code>
	[
       		 {
            		"value": 0,
            		"symbol": "drizzle"
        	},
        	{
            		"value": 1,
            		"symbol": "rain"
        	},
        	...
        	{
            		"value": 6,
            		"symbol": "hail"
        	}
	]

</code></pre>

<b>EXAMPLE: Selecting a weather symbols and attributes:</b>

<pre><code>
	[
        	{
            		"value": 1,
            		"symbol": "sunny",
            		"attributes":
            		{
             			"class": "Sunny"
            		}
      		},
     		{
            		"value": 2,
            		"symbol": "partly_cloudy",
            		"attributes":
            		{
             			"class": "PartlyCloudy"
            		}
      		},
       	 ...
	]


</code></pre>


<b>EXAMPLE: Selecting attributes according to a value range: </b>

<pre><code>
	[
        	{
            		"lolimit": 3,
            		"hilimit": 5,
            		"attributes":
            		{
             			"class": "ModerateWindArrow_3_5"
            		}
        	},
      		{
 	     		"lolimit": 5,
            		"hilimit": 7,
            		"attributes":
            		{
             			"class": "ModerateWindArrow_5_7"	
            		}
        	},
      		{
            		"lolimit": 7,
            		"hilimit": 10,
            		"attributes":
            		{
             			"class": "FreshWindArrow_7_10"
           		}
      		},
        	...
	]

</code></pre>

####  Projection structure

The Projection structure can be used to define a projection for a product, views or layers. The "projection" attribute is one of the shared attributes that is inherited from top to down in the product hierarchy. So, if the "projection" attribute is defined on the product level then all the views and the layers are using it, unless they do not override the value of this attribute.

The table below contains a list of attributes that can be defined in the Projection structure. 

<pre><b>Projection</b></pre>
| Name       | Type     | Default value | Description                                                                                                                                                                                                                        |
| ---------- | -------- | ------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| crs        | (string) | -             | The projection description as understood by GDAL, or "data" implying the projection of the selected producer.                                                                                                                      |
| bboxcrs    | (string) | -             | The projection description for defining the bounding box coordinates only. If not defined, the bounding box coordinates are expected to be in the same projection as the image.                                                    |
| xsize      | (int)    | -             | Width of the projection in pixels, 2-10000. The "xsize" request parameter overrides the value.                                                                                                                                     |
| ysize      | (int)    | -             | Height of the projection in pixels, 2-10000. The "ysize" request parameter overrides the value.                                                                                                                                    |
| size       | (double) | -             | With crs="data" only: a size multiplier for the data grid size used instead of xsize and ysize. The "size" request parameter overrides the value.                                                                                  |
| x1         | (double) | -             | Bottom left X-coordinate of the bounding box.                                                                                                                                                                                      |
| y1         | (double) | -             | Bottom left Y-coordinate of the bounding box.                                                                                                                                                                                      |
| x2         | (double) | -             | Top right X-coordinate of the bounding box.                                                                                                                                                                                        |
| y2         | (double) | -             | Top right Y-coordinate of the bounding box.                                                                                                                                                                                        |
| cx         | (double) | -             | Center coordinate of the bounding box.                                                                                                                                                                                             |
| cy         | (double) | -             | Center coordinate of the bounding box.                                                                                                                                                                                             |
| resolution | (length) | -             | The resolution of the image, plain numbers in kilometres per pixel. A resolution of 2.5 means one pixel is approximately 2.5 kilometers in the projection used. The description is not valid if the projection is geographic (latlon) instead of geometric. |
| geoid      | (int)    | -             | A geonames id whose coordinates are used as the center point, overriding cx and cy.                                                                                                                                                |
| place      | (string) | -             | A location name whose coordinates are used as the center point, overriding cx and cy.                                                                                                                                              |
| bbox       | (string) | -             | The bounding box as "x1,y1,x2,y2" in bboxcrs (or crs) coordinates. Geographic systems are given in the axis order of their EPSG definition, for example latitude first for EPSG:4326. Projected systems are given easting first, also those which EPSG defines northing first such as EPSG:3035, unlike in WMS 1.3.0 GetMap requests.                                                                   |

The bounding box of the projection can be defined in the following ways:

<b>1. Bounding box with corners</b>
A bounding box is defined using the  corner points and it should consist of "x1", "y1", "x2", "y2" and either "xsize" or "ysize". If both "xsize" and "ysize" are given, the aspect of the image may become distorted.

<b>2. Bounding box with a center point</b>
A bounding box is defined using a center coordinate and it should  consist of "cx", "cy", "resolution" and both "xsize" and "ysize".

<b>3. Bounding box from data</b>
If "crs" = "data"  is given and the a bounding box coordinates are not given, the bounding of the data will be used. The size still has to be defined separately.


<b>CRS definitions </b>

OGR/GDAL supports numerous ways to define a spatial reference. Currently OGRSpatialReference::SetFromUserInput supports the following methods:

1.	Well Known Text definition - passed on to importFromWkt().
2.	"EPSG:n" - number passed on to importFromEPSG().
3.	"EPSGA:n" - number passed on to importFromEPSGA().
4.	"AUTO:proj_id,unit_id,lon0,lat0" - WMS auto projections.
5.	"urn:ogc:def:crs:EPSG::n" - ogc urns
6.	PROJ.4 definitions - passed on to importFromProj4().
7.	Filename - file read for WKT, XML or PROJ.4 definition.
8.	Well known name accepted by SetWellKnownGeogCS(), such as NAD27, NAD83, WGS84 or WGS72.
9.	WKT (directly or in a file) in ESRI format should be prefixed with ESRI:: to trigger an automatic morphFromESRI().
10.	"IGNF:xxx" - "+init=IGNF:xxx" passed on to importFromProj4().


#### Defs structure 

The _Defs_ structure is used  to define header information such as styles, symbols, paths not to be drawn directly, etc.  for the generated SVG image. 

The table below contains a list of attributes used in this structure.

<pre><b>Defs</b></pre>
| Name   | Type                   | Default value | Description                                                                                                                                                                                                                                                                                                                                                          |
| ------ | ---------------------- | ------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| qid    | (string)               | -             | An identifier for the definitions section. Usually this can be left empty, unless the query string is to be used, or some times when path data is generated into the definitions section to avoid conflicting names with the paths in the body section.                                                                                                              |
| styles | {string:string:string} | -             | A map from CSS class names such as ".Temperature" to a map of attribute name-value pairs. This is mostly useful when testing different styles before exporting the settings to a CSS file, or if the style is so particular to the current product that it is not desirable to put it into a shared external file.                                                   |
| layers | _[Layer]_              | -             | An array of Layer structures which generate content to the header only. Many layers change their behavior when defined in the definitions section. For example, normally the IsobandLayer module would generate both path data into the definitions section and a respective use-tag into the body section. In the definitions section no use-tag will be generated. |


#### Smoother structure

Two independent smoothers are available; only one runs per layer.

**Savitzky-Golay** (`size`/`degree`) is good at preserving local minima and maxima if at least degree 2 is used. Larger sizes with degree 2 tend to smooth data well while preserving extrema, higher degrees preserve original data better.

**Trax grid smoother** (`method`) is selected by giving a `method`. It supersedes `size`/`degree` when both are present. The methods are:

- `box` — separable box blur (normalized convolution). With `passes` >= 3 it approximates a Gaussian. Cheap and smooth, but it attenuates extrema like any low-pass filter. Cost is O(N) per pass *independent of radius* (running sums), so it is the cheapest way to smooth at any scale.
- `median` — per-window median. Removes spikes of either sign, keeps step edges sharp, and never invents a value that was not in the data (no overshoot). Preserves the value of features broader than the window. Uses an exact 2D window, so unlike `box`/`morphology` its cost grows with radius.
- `morphology` — grayscale opening/closing with a box element. Opening removes bright features smaller than the element while preserving the value of larger ones; closing does the same for dark features; `openclose` does both. Preserves the magnitude of broad extrema. Unlike `box` and Savitzky-Golay it never averages or interpolates: it takes the window minimum (erode) or maximum (dilate), so the output is the exact value of some input cell, and the structuring element is a flat, axis-aligned square (separable min/max along x then y, chosen because it runs in O(N) per pass independent of radius). The result is therefore terraced into square-cornered plateaus, which the contourer traces as visibly **blocky, axis-aligned boundaries** — a circular element would round them but would not be separable. Use `morphology` when you specifically want to delete small bright and/or dark speckles while preserving the exact magnitude of the larger features (e.g. cleaning isolated spurious pixels without flattening real peaks); prefer `box` or `median` when smooth-looking contours matter more than exact extremum values.

The radius/passes are in grid cells (index space), not projected distance.

With grid engine data the `box`, `median` and `morphology` methods are forwarded to the grid
engine for isoband, isoline and intersection queries. The grid engine currently applies them
only to function and metric level parameters; other grid parameters are contoured unsmoothed.
Savitzky-Golay is not applied to grid engine data.

**Method gallery** — the same temperature field and projection, smoothed by each method at a **matched scale**. The point of a smoother comparison is to judge how each method treats features of a given size, so the parameters here are deliberately tuned to remove roughly the same spatial scale rather than to a fixed `radius` value: at equal `radius` the rank/morphological filters remove much more than the polynomial Savitzky-Golay fit, which would make the comparison misleading. The Savitzky-Golay `size 3` window (7&times;7) sets the reference scale, and `box`/`median`/`morphology` are dialed to match it (`box radius 1, passes 3`; `median radius 2`; `morphology radius 2`). At this matched scale the differences are about *character*, not amount:

- `Savitzky-Golay` keeps the most fine structure and the strongest extrema (a local polynomial fit), at the highest cost.
- `box` removes the same scale of detail but, being a linear low-pass, attenuates the cold pockets the most.
- `median` gives sharp, overshoot-free edges — every output value existed in the input — and preserves the value of features broader than the window.
- `morphology` (openclose) keeps the magnitude of the broad extrema but leaves visibly blocky, axis-aligned boundaries from its flat box structuring element.

<p><img src="images/smoother_compare.png" width="100%"></p>

**Cost matters as much as character.** The gallery above is tuned to equal smoothing *quality*, which flatters Savitzky-Golay — but it is the slowest filter, while `box` and `morphology` are O(N) per pass independent of radius and `median` sits in between (its cost grows with radius). On a busy server the right question is usually not "which preserves extrema best?" but "which is the cheapest filter that smooths well enough?" — and for plain speckle removal that is almost always `box`. The gallery below repeats the comparison at each method's **minimal setting** (Savitzky-Golay reduced to a 5&times;5 window, the others to a single 3&times;3-class pass): a single cheap `box` pass already removes the grid speckle nearly as well as the much more expensive Savitzky-Golay fit. Reach for Savitzky-Golay only when you genuinely need its exact extremum-height preservation and can afford the CPU; otherwise prefer `box` (general smoothing), `median` (spike/edge preservation) or `morphology` (speckle removal with magnitude preservation).

<p><img src="images/smoother_compare_small.png" width="100%"></p>

`box` also smooths correctly inside a missing-data footprint: the smoothing stays within the valid region and the missing-data boundary is preserved (the `preserve_missing` default).

<p><img src="images/smoother_missing.png" width="320"></p>

The table below contains a list of attributes used in this structure.

<pre><b>Smoother</b></pre>
| Name             | Type   | Default value | Description                                                                      |
| ---------------- | ------ | ------------- | -------------------------------------------------------------------------------- |
| size             | int    | -             | Savitzky-Golay: implies 2*N+1 adjacent points are used in the weighted mean.     |
| degree           | int    | -             | Savitzky-Golay: degree of the polynomial to fit to the data, 1-5. Used both with `size` and with method `savitzky-golay`. |
| method           | string | -             | Trax smoother: `box`, `median` or `morphology` (also `pyramid` for very large radii, `savitzky-golay` and `none`). Enables the Trax smoother path. |
| radius           | int    | 0             | Trax smoother: window/element half-width in grid cells (2*radius+1 wide). For `savitzky-golay` 1-6, like `size`. |
| passes           | int    | 3             | Trax smoother: number of repeats (box: passes>=3 approximates a Gaussian).       |
| boundary         | string | normalized    | Trax smoother: edge handling — `normalized`, `replicate` or `reflect`.           |
| morphology       | string | openclose     | Morphology only: `open`, `close` or `openclose`.                                 |
| preserve_missing | bool   | true          | Trax smoother: keep input NaN cells missing instead of filling from neighbours.  |


### Sampling structure

Data to be contoured may be interpolated to another resolution. When used for temperature and topographic data is available, this may be used to provide higher apparent resolution by applying a lapse rate correction to the temperature. The desired resolution may be absolute or relative to the image resolution.

Sampling is applied to querydata only, not to grid engine data. See `docs/grid-support.md` for the settings of the contour layers that grid engine data does not use.

| Name               | Type   | Default value | Description                                                                         |
| ------------------ | ------ | ------------- | ----------------------------------------------------------------------------------- |
| resolution         | length | -             | Desired resolution per pixel (plain numbers in kilometres)                                          |
| relativeresolution | double | -             | Desired relative resolution with respect to the resolution of the image resolution. |
| minresolution      | length | -             | Sampling is applied only if the image resolution (km/pixel) is at least this        |
| maxresolution      | length | -             | Sampling is applied only if the image resolution (km/pixel) is less than this       |

#### Heatmap structure

Heatmap settings for "flash" producer's data. Currently parameter's (e.g. peak power) values are not used when building heatmap (they could be used for weighting). Heatmap library (https://github.com/lucasb-eyer/heatmap) supports use of custom kernels for stamp generation. Currently three kernels are implemented.

The table below contains a list of attributes used in this structure.

<pre><b>Heatmap</b></pre>
| Name       | Type     | Default value | Description                                                 |
| ---------- | -------- | ------------- | ----------------------------------------------------------- |
| resolution | length   | -             | Heatmap grid resolution (plain numbers in kilometres).                                         |
| radius     | length   | -             | Stamp radius (plain numbers in kilometres).                                               |
| kernel     | (string) | exp           | Stamp generation: linear, sqrt or exp (standard deviation). |
| deviation  | (double) | 10.0          | Deviation for exp.                                          |


#### Isoband structure

The table below contains a list of attributes used in the Isoband structure.

<pre><b>Isoband</b></pre>
| Name       | Type         | Default value | Description                                                                                                        |
| ---------- | ------------ | ------------- | ------------------------------------------------------------------------------------------------------------------ |
| qid        | string       | -             | The identifier for the isoband.                                                                                    |
| lolimit    | (double)     | -             | The low limit value for the isoband. If omitted, -infinity is implied.                                             |
| hilimit    | (double)     | -             | The high limit value for the isoband. If omitted, +infinity is implied.                                            |
| value      | (double)     | -             | Set both low and high limits for the isoband. Usually used for discrete data with nearest neighbour interpolation. |
| attributes | _Attributes_ | -             | The SVG attributes for the isoband. Usually only a class is given.                                                 |
| label      | (_Text_)     | -             | Translatable label for the isoband.                                                                                |

If both lolimit and hilimit are omitted, the missing values isoband will be generated.

#### Intersection structure

The table below contains a list of attributes used in the Intersection structure.

<pre><b>Intersection</b></pre>
| Name            | Type       | Default value | Description                                                                               |
| --------------- | ---------- | ------------- | ----------------------------------------------------------------------------------------- |
| lolimit         | (double)   | -             | The low limit value for the intersecting isoband. If omitted, -infinity is implied.       |
| hilimit         | (double)   | -             | The high limit value for the intersecting isoband. If omitted, +infinity is implied.      |
| value           | (double)   | -             | Sets both the low and the high limit.                                                     |
| level           | (double)   | -             | The level from which to pick the intersecting isoband.                                    |
| producer        | (string)   | -             | The model from which to take the isoband, if not the same model as in the isoband itself. |
| parameter       | string     | -             | The parameter whose isoband is used to intersect the actual isoband.                      |
| smoother        | (Smoother) | -             | How to smoothen the intersecting isoband.                                                 |
| interpolation   | (string)   | linear        | Interpolation method: linear, nearest (or midpoint, discrete) or logarithmic.             |
| unit_conversion | (string)   | -             | Name of desired unit conversion. Unit conversions are listed in the configuration file.   |
| multiplier      | (double)   | 1.0           | A multiplier for valid data values for unit conversion purposes.                          |
| offset          | (double)   | 0.0           | An offset for valid data for unit conversion purposes.                                    |

Note: Intersections work also for observation data. Instead of logical geometry operations the values are merely compared to the limits. For example, one may choose to render observed wind speed only when temperature is below zero.

#### Isoline structure

The table below contains a list of attributes used in the Isoline structure.

<pre><b>Isoline</b></pre>
| Name                                                         | Type         | Default value | Description                                                                                             |
| ------------------------------------------------------------ | ------------ | ------------- | ------------------------------------------------------------------------------------------------------- |
| qid                                                          | string       | -             | The identifier for the isoline.                                                                         |
| value                                                        | double       | -             | The isoline value. The default is NaN, which means calculating the line between missing and valid data. |
| attributes                                                   | _Attributes_ | -             | The SVG attributes for the isoline. Often omitted completely, and the _IsolineLayer_ level attributes are used instead commonly for all isolines. |
| label                                                        | (_Text_)     | -             | Translatable label for the isoline.                                                                     |

#### Isofilter structure

Isolines and isobands can be smoothened by postprocessing the calculated polygons with a low pass filter.

<pre><b>Isofilter</b></pre>
| Name       | Type    | Default value | Description                                                                                                |
| ---------- | ------- | ------------- | ---------------------------------------------------------------------------------------------------------- |
| type       | string  | none          | Smoother type: none, average, linear, gaussian, tukey, taubin. Gaussian filtering seems to work best for plain smoothing; taubin additionally preserves feature sizes (see below). |
| radius     | double  | 0             | Filtering distance along the isoline in pixels. Zero disables filtering. Depending on the roughness of the data good values tend to be in the range 10-30 pixels. |
| iterations | integer | 1             | Number of passes. Zero disables filtering. Using 2-3 passes tends to remove small details better than simply increasing the radius. |
| lambda     | double  | 0.5           | Taubin shrinking-pass factor, in the open interval (0,1). Only used when type=taubin. |
| mu         | double  | -0.53         | Taubin inflating-pass factor. Must be negative with magnitude greater than `lambda`. Only used when type=taubin. |
| bezier     | double or object | 0    | Cubic Bezier fitting of the contours: the maximum deviation in pixels (2-100, 0 disables), or an object with `accuracy` and `maxdepth` (recursion depth 1-20, default 10). Not applied to GeoJSON, TopoJSON or KML output. See the [Bezier examples](examples/dali.md). |
| validate   | bool or object | true     | Adaptive validity backoff (enabled by default; set to `false` to disable). With wide radii the smoother can pull a narrow isoband across itself, producing a self-intersecting polygon that is invalid for clipping. The whole set of geometries is re-smoothed at a halved radius until every polygon is valid; this keeps the shared edges between adjacent isobands coherent (gap-free), unlike repairing a single band. Only active when a smoothing filter is configured (`type`/`radius` set), so unsmoothed geometry is never validity-checked. See below. |

Note that zooming into an image reduces the amount of smoothing since the set radius now covers a smaller area of the original data, and hence original details can be seen better.

The plain moving-average smoothers (average, linear, gaussian, tukey) always shrink: they pull every vertex towards the local average, so feature sizes collapse and a narrow isoband can fold onto itself. The `taubin` type alternates a shrinking pass (factor `lambda`) with an inflating pass (factor `mu`), so the overall shape and feature sizes (areas) are preserved while small details are still removed. This keeps isoband areas truer and reduces — but does not eliminate — smoothing-induced self-intersections, so it combines well with the `validate` setting.

The `validate` setting may be given as a boolean (`true` to enable with defaults) or as an object for finer control:

<pre><b>Isofilter validate</b></pre>
| Name    | Type | Default | Description |
| ------- | ---- | ------- | ----------- |
| enabled | bool | true    | Whether the backoff is active. The backoff is enabled by default; pass `"validate": false` (or `{"enabled": false}`) to turn it off. |
| tries   | int  | 4       | Maximum number of radius halvings before giving up. After exhausting the budget the geometry is left unsmoothed (which is always valid) rather than emitted invalid. Allowed range 1–10. |
| bisect  | bool | true    | After halving finds a valid radius, take one bisection step back towards the previous (larger, invalid) radius to retain as much smoothing as possible while staying valid. |
| debug   | bool | false   | Log a line whenever a backoff fires, reporting the initial and final smoothing radius. |

Validation only re-smooths when an actual radius/type is set, and for isolines it is effectively a no-op (a self-crossing line is still OGC-valid). It is most useful for isobands rendered with a wide gaussian radius.

#### LegendLabels structure

The table below contains a list of attributes used in the LegendLabels structure.

<pre><b>LegendLabels</b></pre>
<table>
<tr>
<th>Name </th>
<th>Type </th>
<th>Default Value </th>
<th colspan="2"> Description </th></tr>
<tr><td rowspan="6">type</td><td rowspan="6">(string)</td><td rowspan="6">"range"</td><td colspan="2">Legend label type.</td></tr>
<tr><td><b>Value</b></td><td><b>Description</b></td></tr>
<tr><td>none</td><td>No labels will be generated.</td></tr>
<tr><td>lolimit</td><td>The lower limit of the isoband will be used, unless the lolimit is missing.</td></tr>
<tr><td>hilimit</td><td>The upper limit of the isoband will be used, unless the hilimit is missing.</td></tr>
<tr><td>range</td><td>A range of values will be used. If lolimit is missing, "&lt; hilimit" is used. If hilimit is missing, "&gt; lolimit" is used. If both limits are missing, the text "MISSING" is returned. Otherwise a label of the form "lolimit...hilimit" is used where the string separating the limits is configurable separately.</td></tr>
<tr><td>format</td><td>(string)</td><td>-</td><td colspan="2">printf-type format for the labels. Normally not needed, but if decimals are involved it may be best to define a format such as "%.1f" since not all numbers (such as 0.1) can be represented exactly as IEEE-754 numbers.</td></tr>
<tr><td>dx</td><td>int</td><td>30</td><td colspan="2">X-coordinate offset from the respective legend symbol.</td></tr>
<tr><td>dy</td><td>int</td><td>0</td><td colspan="2">Y-coordinate offset from the respective legend symbol. Depending on the type of the legend, one may often have to define this value to be the height of the respective symbol plus possibly half of the used font size.</td></tr>
<tr><td>separator</td><td>(string)</td><td>"\u2013" (endash)</td><td colspan="2">The string separating the isoband lolimit and hilimit when type=range is used.</td></tr>
<tr><td>conversions</td><td>{string:string}</td><td>-</td><td colspan="2">Conversions from automatically generated labels to alternate strings. Typically one may wish to change the values at the bottom and at the top of the legend to strings such as "&lt; lolimit" or "&gt; hilimit". The value may also be a map from language codes to translations.</td></tr>
<tr><td>attributes</td><td><i>Attributes</i></td><td>-</td><td colspan="2">The SVG attributes for the labels.</td></tr>
</table>


#### LegendSymbols structure

The table below contains a list of attributes used in the LegendSymbols structure.

<pre><b>LegendSymbols</b></pre>
| Name       | Type       | Default value | Description                                                                                                                                                                                                |
| ---------- | ---------- | ------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| css        | (string)   | -             | External CSS file to be included for the symbols.                                                                                                                                                          |
| symbol     | (string)   | -             | The default symbol for the legend.                                                                                                                                                                         |
| start      | (string)   | -             | The optional symbol to be used for the start of the legend.                                                                                                                                                |
| end        | (string)   | -             | The optional symbol to be used for the end of the legend.                                                                                                                                                  |
| missing    | (string)   | -             | The optional symbol to be used for missing values. If not defined, no symbol will be generated for the isoband nor the respective label, meaning no translation will be necessary for the "MISSING" label. |
| attributes | Attributes | -             | The extra SVG attributes for the symbol beyond the ones defined in the isoband.                                                                                                                            |

#### Text structure

The text structure is used to define translatable strings with optional styling attributes. The structure may for example be used to define fixed labels for isobands.

<pre><b>Text</b></pre>
| Name         | Type       | Default value | Description                                  |
| ------------ | ---------- | ------------- | -------------------------------------------- |
| (any string) | string     | -             | Translation for specific language            |
| default      | (string)   | -             | The default translation                      |
| attributes   | Attributes | -             | The extra SVG attributes for the translation |

#### Map structure

The table below contains a list of attributes used in the Map structure.


<pre><b>Map</b></pre>
| Name                | Type    | Default value | Description                                                                                                                                                                                                  |
| ------------------- | ------- | ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| pgname              | string  | ""            | The PostGIS connection name defined in the GIS engine configuration. Empty uses the GIS engine default connection.                                                                                            |
| schema              | string  | ""            | The database schema.                                                                                                                                                                                         |
| table               | string  | ""            | The database table.                                                                                                                                                                                          |
| where               | string  | ""            | The optional where clause for the PostGIS query. For example "cntryname='Finland'"                                                                                                                           |
| lines               | boolean | false         | Should the data be handled as if it would be stroked or filled. This will alter how the data will be clipped to the view - polygons will either be preserved for filling or cut into polylines for stroking. |
| minarea             | area    | -             | Minimum area for polygons (plain numbers in square kilometres). For Finland useful values are around 10-100.                                                                                                                 |
| mindistance         | length  | -             | Feature generalization tolerance (plain numbers in kilometres). For Finland useful values are around 1-4.                                                                                                                    |
| amalgamation_length | length  | -             | Maximum gap length the polygon amalgamator may bridge to merge nearby polygons (e.g. archipelago islands). Give a unit, for example `"1km"` or `"0.01deg"`: a plain number is **in the coordinate units of the map data** — for `EPSG:4326` decimal degrees, not metres or kilometres (at 60° N, 0.05° ≈ 3 km). See [Map amalgamation and simplification](#map-amalgamation-and-simplification). |
| amalgamation_area   | area    | -             | After amalgamation, drop polygons whose area is below this threshold. Give a unit, for example `"1.5km2"` or `"0.0005deg2"`: a plain number is **in the coordinate units of the map data squared** — for `EPSG:4326` at 60° N, 0.0005°² ≈ 1.5 km². |
| amalgamation_mainland_area | area   | -        | Optional speedup: polygons whose individual geographic area (plain numbers in km²) is at or above this threshold bypass the amalgamation triangulation entirely and are emitted unchanged. The intent is "the mainland" — a few huge polygons that would otherwise dominate the CDT input vertex count without benefiting from amalgamation. Typical archipelago value: 1000 km². The amalgamated island outlines may slightly overlap the mainland coastline — visually they abut at the coastline anyway. |
| amalgamation_mainland_amalgamate | boolean | false | When true, mainland polygons identified by `amalgamation_mainland_area` are individually run through the constrained Delaunay triangulation instead of being emitted unchanged. The single-polygon CDT pass closes concavities — small bays and inlets whose gap triangles all have edges shorter than `amalgamation_length` — producing a visibly more solid coastline that recognisably matches what residents would expect. Pays the per-mainland CDT cost (≈ 220 ms extra on the gshhg-h Northern-Baltic test) but is still much cheaper than putting the mainland into the global cluster CDT, since there is no clustering or neighbour search. Has no effect unless `amalgamation_mainland_area` is also set. |
| simplifier          | string  | -             | Polygon/line simplification algorithm. Only `visvalingam_whyatt` (area-based vertex removal) is supported; `none` disables simplification.                                                                  |
| tolerance           | double  | -             | Simplification tolerance in **pixels**. Converted to a CRS coordinate-unit² area threshold using the projection box before being applied (Visvalingam-Whyatt removes vertices whose triangle-with-neighbours area is below this). Typical useful values are 1–3 px. |
| coverage            | bool    | false         | Simplify the polygons of the shape **together** as a coverage (GEOS `CoverageSimplifyVW`): the shared borders of neighbouring polygons stay one line, with no gaps or slivers even at heavy simplification. `tolerance` (pixels) is then a linear tolerance: one pixel of the projection box times `tolerance`; `simplifier` is not used. For regional maps (a group of municipalities with their lines). An input that is not a valid coverage is simplified anyway, with one warning in the server log. |

##### Map amalgamation and simplification

The `amalgamation_*` and `simplifier`/`tolerance` options thin the polygons returned by PostGIS before they are clipped, projected, and rendered. They reduce SVG path length on dense coastlines, archipelagos, and high-resolution country borders, and let a single map dataset render cleanly across multiple zoom levels.

The pipeline applied by the GIS engine, in order:

1. **Amalgamator** (`amalgamation_length` / `amalgamation_area`): merges nearby polygons by triangulating the gaps between them with a constrained Delaunay triangulation. Gap triangles whose edges are all shorter than `amalgamation_length` are accepted as part of the merged outline; the shapetools `amalgamate` tool used the same idea. `amalgamation_area` filters polygons inside this step; setting only `amalgamation_area` filters small polygons without merging.
2. **minarea**: drops individual polygons whose area is below this km² threshold. Still useful after amalgamation to remove the small islands the amalgamator could not merge into a neighbour.
3. **mindistance**: runs GEOS `SimplifyPreserveTopology` with a kilometre tolerance. Independent of the new pixel-based simplifier and may be combined with it.
4. **Simplifier** (`simplifier` + `tolerance`): Visvalingam-Whyatt vertex removal applied per polygon. The underlying `Fmi::GeometrySimplifier` can also preserve shared boundaries when an upstream step has produced a topology with vertices shared between polygons (e.g. the contour engine's isoband/isoline output, or the output of the amalgamator above), but for typical PostGIS map data — where each feature is a separate polygon with its own copy of every vertex — the engine asks the simplifier to operate without cross-feature anchoring so that simplification is actually performed.

Amalgamation runs first so that the subsequent `minarea` and the new simplifier see the merged outline rather than each input island in isolation, and so that `amalgamation_area` does not pre-empt the more familiar `minarea` filter on un-merged polygons.

`tolerance` is specified in output pixels and converted to a CRS coordinate-unit² area threshold once per request using the active projection. Typical values are around 1–3 pixels: small enough that the silhouette is preserved at the chosen resolution, large enough that ~50–75 % of redundant vertices are removed.

> **Why Visvalingam-Whyatt only.** Earlier versions also supported Douglas-Peucker (`"douglas_peucker"`) but it was removed in favour of VW. DP keeps the points furthest from the chord between consecutive anchors, which on a smoothly-curving coastline tends to keep the tips of peninsulas while straight-cutting the bays between them — visibly spiky at any non-trivial tolerance. Worse, on closed rings without topology preservation DP needs synthetic anchors, which the implementation finds via an O(n²) all-pairs distance search per ring; on a single ~10 000-vertex coastline ring this alone takes 30+ seconds. VW is O(n log n), tracks the overall shape character better on natural features, and works equally well for the rare polygonal/man-made cases.

###### Choosing an algorithm

The four operations attack different problems and can be combined freely. A short comparison:

| Operation                       | What it does                                                                                                                                                                                                                                  | When to reach for it                                                                                                                                                                       |
| ------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `minarea`                       | Drops whole polygons below a km² threshold (despeckle). Vertex count of surviving polygons is unchanged.                                                                                                                                      | Removing slivers and tiny islands from a coastline at a given zoom. Cheap and predictable; keep it on by default for high-resolution country tables.                                       |
| `mindistance` (GEOS DP, in km)  | Per-geometry Douglas-Peucker via GEOS `SimplifyPreserveTopology`. Each input polygon is simplified independently; tolerance is absolute (km).                                                                                                 | A simple "thin the geometry" knob in absolute distance. Tolerance interpretation does not depend on the rendering resolution, which is good for cache reuse but bad for multi-zoom rendering.            |
| `amalgamation_length` / `_area` | Merges nearby polygons by triangulating the gaps between them and accepting gap triangles with edges shorter than `amalgamation_length`; then optionally drops merged outlines below `amalgamation_area`. **Topology change.** With `amalgamation_mainland_area` (and the recommended `amalgamation_mainland_amalgamate`), large mainland polygons go through their own per-polygon CDT so their bays close up too, producing a more solid coastline. | Archipelagos and any dataset with hundreds of small islands close together (Stockholm archipelago, Saimaa lakes, fjord coastlines). Equivalent to the old shapetools `amalgamate` tool.   |
| `simplifier=visvalingam_whyatt` | Area-based vertex removal: repeatedly removes the vertex whose triangle with its neighbours has the smallest area. Tolerance is in **pixels²**.                                                                                              | The recommended default for any vertex thinning. Preserves overall shape character on natural features (coastlines, rivers, lake outlines); equally fine for polygonal/man-made features. |

Rules of thumb:

- For an archipelago or a coastline with thousands of small islands, run the amalgamator first; the simplifier alone will leave you with thousands of separate triangles instead of fewer, recognisable outlines.
- `minarea` after amalgamation is still useful to trim the small islands that were too far from a neighbour to be merged.
- Give the amalgamator parameters with units, for example `"amalgamation_length": "1km"`. A plain number for `amalgamation_length` or `amalgamation_area` is in the coordinate units of the map data (degrees in `EPSG:4326`, metres in projected CRS), **not km**. At 60° N, 1° lat ≈ 111 km and 1° lon ≈ 56 km — so `amalgamation_length=0.05` ≈ 3 km and `amalgamation_area=0.0005` ≈ 1.5 km².

The seven examples below are drawn from the regression suite (`test/dali/customers/test/products/map_*.json`) and double as reference outputs. All seven render the same Northern-Baltic view (lon 18°–27°, lat 59°–65°, 900×600 px) of the high-resolution `gshhg.gshhs_h_l1` table (GSHHG-h L1 land polygons, ≈ 200 m vertex spacing, ~14 000 polygons in the bbox prefilter). They are directly comparable so that the visual effect of each option is easy to read. The four amalgamation rows (`map_amalgamate`, `map_amalgamate_wide`, `map_amalgamate_extreme`, `map_amalgamate_pathological`) form a deliberate calibration sequence — `amalgamation_length` 0.01 → 0.02 → 0.05 → 0.1 — showing how the silhouette degrades as the gap distance grows past a sensible value for the rendering pixel scale, all the way to "the algorithm still produces valid topology but the output is nonsensical."

| Description                                                                                                                                                                          | Map JSON snippet                                                                                                                                              |
| ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `map_baseline.json` — no simplification. Reference image showing the full source resolution (≈ 45 000 vertices in the rendered output, every individual skerry preserved).          | `{ "schema": "gshhg", "table": "gshhs_h_l1", "where": "the_geom && ST_MakeEnvelope(17, 58, 28, 66, 4326)" }`                                                  |
| `map_simplifier_vw.json` — Visvalingam-Whyatt @ 5 px + `minarea=2` km² (~89 % reduction, ≈ 5 200 remaining). Blockier than the baseline but preserves the overall shape character; the recommended default. | `{ ..., "simplifier": "visvalingam_whyatt", "tolerance": 5.0, "minarea": 2 }`                                                                                 |
| `map_amalgamate.json` — amalgamation, `amalgamation_length=0.01` (≈ 0.6 km gap), `amalgamation_mainland_area=1000` km² with `amalgamation_mainland_amalgamate=true`, `minarea=2` km². Nearby skerries merge into landmasses that survive `minarea`; mainland polygons are individually triangulated so their own bays close up below the gap-triangle threshold. The archipelago character is preserved (rather than dissolved as in the simplifier-only cases) and the coastline reads as visibly more solid than a coastline that keeps every concavity. | `{ ..., "amalgamation_length": 0.01, "amalgamation_mainland_area": 1000, "amalgamation_mainland_amalgamate": true, "minarea": 2 }`                       |
| `map_amalgamate_wide.json` — same as above but `amalgamation_length` doubled to `0.02` (≈ 1.2 km gap). Demonstrates how the visual silhouette degrades as the gap distance grows: the Finnish coast still reads cleanly, the Stockholm and Åland archipelagos dissolve further into bigger blobs, and individual skerry clusters in the southern bbox start to merge into single landmasses. Useful as a calibration reference for how aggressive `amalgamation_length` should be at a given pixel scale. | `{ ..., "amalgamation_length": 0.02, "amalgamation_mainland_area": 1000, "amalgamation_mainland_amalgamate": true, "minarea": 2 }`                       |
| `map_amalgamate_extreme.json` — same as above but `amalgamation_length` raised to `0.05` (≈ 3 km gap), 5× the recommended default. Demonstrates what "too aggressive" looks like: the Stockholm archipelago has dissolved into the Swedish mainland, Åland is a single solid blob no longer recognisable as an archipelago, the Estonian and Latvian coasts have lost most of their detail, and southern Finnish bays have filled in. The output is no longer a faithful representation of the source dataset. Use as a "do not exceed" reference. | `{ ..., "amalgamation_length": 0.05, "amalgamation_mainland_area": 1000, "amalgamation_mainland_amalgamate": true, "minarea": 2 }`                       |
| `map_amalgamate_pathological.json` — `amalgamation_length=0.1` (≈ 6 km gap), 10× the recommended default. Demonstrates outright algorithm breakdown at a gap distance much larger than the source data's natural island spacing: mainland coastlines reduce to cartoonish silhouettes and the gap-triangle pass starts producing scattered "ghost" white spots (narrow interior holes inside the merged region that survive the boundary walk) in the Bothnian Sea and Gulf of Finland. Useful only to show that the algorithm degrades gracefully rather than failing — it still produces valid topology, just nonsensical output. | `{ ..., "amalgamation_length": 0.1, "amalgamation_mainland_area": 1000, "amalgamation_mainland_amalgamate": true, "minarea": 2 }`                        |
| `map_amalgamate_units.json` — the settings of `map_amalgamate.json` with units: `"amalgamation_length": "0.01deg"`, `"amalgamation_mainland_area": "1000km2"`, `"minarea": "2000000m2"`. Renders identically to `map_amalgamate.json`. In a projected table `"0.01deg"` would be converted to 1112 m. | `{ ..., "amalgamation_length": "0.01deg", "amalgamation_mainland_area": "1000km2", "amalgamation_mainland_amalgamate": true, "minarea": "2000000m2" }` |
| `map_amalgamate_simplified.json` — same amalgamation + `minarea` followed by Visvalingam-Whyatt @ 1.5 px. The recommended pipeline for archipelago / dense-coastline rendering. | `{ ..., "amalgamation_length": 0.01, "amalgamation_mainland_area": 1000, "amalgamation_mainland_amalgamate": true, "minarea": 2, "simplifier": "visvalingam_whyatt", "tolerance": 1.5 }`                                                    |

#### MapStyles structure

Individual map features can be styled based on a forecast value assigned for the area. For example, one can colour regions based on the forecast warning level for the area.

The table below contains a list of attributes used in the MapStyles structure.

<pre><b>MapStyles</b></pre>
| Name       | Type               | Default value | Description                                                                                              |
| ---------- | ------------------ | ------------- | -------------------------------------------------------------------------------------------------------- |
| field      | string             | ""            | The database field used to identify the region (region number or name).                                  |
| parameter  | string             | ""            | The forecast parameter name.                                                                             |
| features   | [MapFeature]       | -             | Optional mapping from field names to station numbers. If omitted, database field must be a region number |
| attributes | AttributeSelection | -             | Mapping from forecast value to presentation attributes                                                   |

Note: Optional FeatureMapping attributes override common MapLayer attributes, and attributes based on the actual data value override both.

#### MapFeature structure

Feature mappings are used to make database shape names to region numbers to be picked from forecast data. Feature mappings are not needed if the database contains region numbers directly. However, feature mappings can also be used to style individual regions.

The table below contains a list of attributes used in the MapFeature structure.

<pre><b>MapFeature</b></pre>
| Name       | Type         | Default value | Description                                                                                       |
| ---------- | ------------ | ------------- | ------------------------------------------------------------------------------------------------- |
| value      | string       | -             | The value of the database field to be mapped to a region number, typically the name of the region |
| number     | int          | -             | The region number to be picked from the forecast.                                                 |
| attributes | [Attributes] | -             | Region specific presentation attributes                                                           |

Note: Optional FeatureMapping attributes override common MapLayer attributes, and attributes based on the actual data value override both.

#### Positions structure 

The Positions structure can be used  to define a list of positions which are needed in quite many layers. For example, in the NumberLayer this structure defines positions for the printed number, in the SymbolLayer it defines positions for the symbols and in the ArrowLayer it defines positions for the arrows. 

The table below contains a list of attributes used in this structure.

<pre><b>Positions</b></pre>
<table>
<tr>
<th>Name </th>
<th>Type </th>
<th>Default Value </th>
<th colspan="2"> Description </th></tr>
<tr><td rowspan="8">layout</td><td rowspan="8">(string)</td><td rowspan="8">grid</td><td colspan="2">Layout type. If can have one of the following values:</td></tr>
<tr><td><b>Value</b></td><td><b>Description</b></td></tr>
<tr><td>grid</td><td>This layout places symbols in a fixed step pixel grid. Sometimes not the best choice for arrow-layers, experts prefer graticule-layouts.</td></tr>
<tr><td>data</td><td>This layout places symbols at the coordinates defined by the used querydata or the stations themselves if observations are used.</td></tr>
<tr><td>keyword</td><td>This layout places symbols at the coordinates of the locations associated with the given database keyword.</td></tr>
<tr><td>station</td><td>This layout places symbols at the stations listed by the user.</td></tr>
<tr><td>latlon</td><td>This layout places symbols at the locations listed by the user.</td></tr>
<tr><td>graticule</td><td>This layout places symbols along the edges of a NxN graticule grid with a fixed step size in degrees.</td></tr>
<tr><td>graticulefill</td><td>This layout places symbols along the edges of a NxN graticule grid plus inside the graticule cell while satisfying the set minimum distance condition. A symbol is also placed at the north pole if it is inside the image. This layout is recommended for arrow-layers.</td></tr>
<tr><td>xmargin</td><td>uint</td><td>0</td><td colspan="2">Extra margin for coordinate generation</td></tr>
<tr><td>ymargin</td><td>uint</td><td>0</td><td colspan="2">Extra margin for coordinate generation</td></tr>
<tr><td>x</td><td>uint</td><td>5</td><td colspan="2">Grid layout: X-coordinate of the first number</td></tr>
<tr><td>y</td><td>uint</td><td>5</td><td colspan="2">Grid layout: Y-coordinate of the first number</td></tr>
<tr><td>dx</td><td>uint</td><td>20</td><td colspan="2">Grid layout: X-coordinate offset to the next number on the same row</td></tr>
<tr><td></td><td>uint</td><td>-</td><td colspan="2">Other layouts: X-coordinate adjustment for the selected position</td></tr>
<tr><td>dy</td><td>uint</td><td>20</td><td colspan="2">Grid layout: Y-coordinate offset to the next number on the next row</td></tr>
<tr><td></td><td>uint</td><td>-</td><td colspan="2">Other layouts: Y-coordinate adjustment for the selected position</td></tr>
<tr><td>ddx</td><td>uint</td><td>0</td><td colspan="2">Grid layout: X-coordinate adjustment for the next row in grid layout</td></tr>
<tr><td>size</td><td>uint</td><td>10</td><td colspan="2">Graticule/GraticuleFill layout: size of the graticule cell in degrees</td></tr>
<tr><td>step</td><td>uint</td><td>1</td><td colspan="2">Graticule layout: step size for the graticule in degrees</td></tr>
<tr><td>mindistance</td><td>double</td><td>50</td><td colspan="2">GraticuleFill layout: minimum distance between parallel and meridian symbols in pixels</td></tr>
<tr><td>keyword</td><td>string</td><td>-</td><td colspan="2">Keyword layout: the database keyword</td></tr>
<tr><td>stations</td><td><i>[Station]</i></td><td>-</td><td colspan="2">Station layout: the user listed stations</td></tr>
<tr><td>locations</td><td><i>[Location]</i></td><td>-</td><td colspan="2">LatLon layout: the user listed locations</td></tr>
<tr><td>direction</td><td>string</td><td>-</td><td colspan="2">Direction parameter. Specify a direction parameter or both "u" and "v" attributes</td></tr>
<tr><td>u</td><td>string</td><td>-</td><td colspan="2">U-component of the direction parameter</td></tr>
<tr><td>v</td><td>string</td><td>-</td><td colspan="2">V-component of the direction parameter</td></tr>
<tr><td>directionoffset</td><td>int</td><td>0</td><td colspan="2">Extra displacement in the direction of the specified parameter</td></tr>
<tr><td>rotate</td><td>int</td><td>0</td><td colspan="2">Extra rotational displacement</td></tr>
<tr><td>outside</td><td><i>Map</i></td><td>-</td><td colspan="2">Only coordinates outside this shape will generate output</td></tr>
<tr><td>inside</td><td><i>Map</i></td><td>-</td><td colspan="2">Only coordinates inside this shape will generate output</td></tr>
<tr><td>intersect</td><td><i>[Intersection]</i> or <i>Intersection</i></td><td>-</td><td colspan="2">Isobands in which the positions must be</td></tr>
</table>

Note: The direction is positive for wind. For currents one may use "rotate"=90 or a negative "directionoffset". If an extra rotation is desired, it is recommended to use a negative offset.

If the layout is not "data" and the producer refers to observations, the generated candidate locations will be snapped to the nearest stations if the "maxdistance" condition set for the layer is satisfied. This way one may for example place candidate points into a grid and get an evenly distributed sample of the full set of stations.

The margins can be used to generate point locations outside the image area. This is useful for example if the symbols to be placed at the locations can be expected to overflow to adjacent WMS tiles. xmargin and ymargin can be set simultaneously using the "margin" setting.

#### Label structure 

The table below contains a list of attributes used in the Label structure.


<pre><b>Label</b></pre>
| Name            | Type     | Default value | Description                                                                                     |
| --------------- | -------- | ------------- | ----------------------------------------------------------------------------------------------- |
| dx              | int      | 0             | X-coordinate offset of the number from the actual coordinate.                                   |
| dy              | int      | 0             | Y-coordinate offset of the number from the actual coordinate.                                   |
| unit_conversion | (string) | -             | Name of desired unit conversion. Unit conversions are listed in the configuration file.         |
| multiplier      | double   | 1             | Multiplier for the number for unit conversion purposes.                                         |
| offset          | double   | 0             | Offset for the number for unit conversion purposes.                                             |
| missing         | string   | "-"           | Label for missing values. No text is output if the value is empty.                              |
| precision       | int      | 0             | Number of decimals.                                                                             |
| multiple        | double   | 0             | If nonzero, round value to multiple of set value                                                |
| rounding        | string   | "tonearest"   | Rounding mode: tonearest, towardzero, upward or downward.                                       |
| locale          | string   | -             | Locale for printing the number, for example fi_FI.                                              |
| prefix          | string   | ""            | Prefix for the number.                                                                          |
| suffix          | string   | ""            | Suffix for the number, usually for units.                                                       |
| plusprefix      | string   | ""            | Prefix replacing the sign for non-negative numbers.                                             |
| minusprefix     | string   | ""            | Prefix replacing the sign for negative numbers.                                                 |
| orientation     | string   | "horizontal"  | Horizontal or auto. Currently used only by IsolabelLayer                                        |
| padding_char    | string   | -             | Padding character for numbers.                                                                  |
| padding_length  | int      | -             | Padding length for numbers. Padding is done if length of number is shorter than padding_length. |


Note: signed prefixes are needed in aviation charts where negative temperatures are typically shown without a sign. In the exceptional case where positive numbers are actually needed, they are displayed using a plus sign or a "PS"-prefix.

A number that rounds to zero is printed without a sign (`-0.2` with precision 0 is `0`, or `plusprefix` + `0` with signed prefixes). In a product with a `press` block the press setting `zero_sign` (on by default) keeps the sign instead, as printf and qdpress print it: `-0`, `-0.0`, or `minusprefix` + `0`. See `docs/press-layers.md`.

#### LabelConfig structure

The `LabelConfig` structure is used by [LocationLayer](#locationlayer) to place location name labels next to point symbols. See [LabelConfig settings](#labelconfig-settings) for the complete reference including algorithm-specific parameters and the `classes` population-override array.

The key fields are summarised here for quick reference:

<pre><b>LabelConfig (summary)</b></pre>
| Name            | Type     | Default         | Description                                                                   |
| --------------- | -------- | --------------- | ----------------------------------------------------------------------------- |
| algorithm       | string   | `"none"`        | `none` \| `fixed` \| `greedy` \| `priority-greedy` \| `simulated-annealing`  |
| candidates      | int      | 8               | Candidate positions per label: 4, 8, or 16 (Imhof preference order).         |
| offset          | double   | 5.0             | Pixel gap between symbol anchor and label.                                    |
| font_family     | string   | `"sans-serif"`  | SVG font family.                                                              |
| font_size       | double   | 11              | Base font size in pixels.                                                     |
| font_weight     | string   | `"normal"`      | `"normal"` or `"bold"`.                                                       |
| fill            | string   | `"#333333"`     | Label text colour.                                                            |
| stroke          | string   | `"white"`       | Halo colour (empty string = no halo).                                         |
| stroke_width    | double   | 2.0             | Halo width in pixels.                                                         |
| stroke_opacity  | double   | 0.75            | Halo opacity.                                                                 |
| max_labels      | int      | 200             | Hard cap on labels processed.                                                 |
| marker_eviction | bool     | `false`         | Greedy: a label may evict the markers of lower-priority locations.            |
| fixed_position  | string   | `"ne"`          | Fixed-algorithm position: `n` `ne` `e` `se` `s` `sw` `w` `nw`.               |
| simulated_annealing | object | -             | SA sub-object: `iterations`, `initial_temperature`, `cooling_rate`, `overlap_weight`, `position_weight`. |
| classes         | array    | `[]`            | Population-range style overrides (lolimit, hilimit, font_size, font_weight, fill). |

#### Location structure

The table below contains a list of attributes used in the Location structure.

<pre><b>Location</b></pre>
| Name      | Type   | Default value | Description                               |
| --------- | ------ | ------------- | ----------------------------------------- |
| longitude | double | -             | The longitude of the coordinate.          |
| latitude  | double | -             | The latitude of the coordinate.           |
| dx        | int    | -             | X-coordinate adjustment for the location. |
| dy        | int    | -             | Y-coordinate adjustment for the location. |


#### Observation structure

The table below contains a list of attributes used in the Observation structure.

<pre><b>Observation</b></pre>
| Name       | Type         | Default value | Description                                      |
| ---------- | ------------ | ------------- | ------------------------------------------------ |
| parameter  | string       | -             | The parameter name of the observation.           |
| label      | _Label_      | -             | How to render the observed value.                |
| attributes | _Attributes_ | -             | SVG rendering attributes for the generated text. |




#### Station structure

The table below contains a list of attributes used in the Station structure.

<pre><b>Station</b></pre>
| Name       | Type       | Default value | Description                                                                                                    |
| ---------- | ---------- | ------------- | -------------------------------------------------------------------------------------------------------------- |
| fmisid     | (int)      | -             | fmisid of the station.                                                                                         |
| wmo        | (int)      | -             | wmo-number of the station.                                                                                     |
| lpnn       | (int)      | -             | LPNN-number of the station (Finland only)                                                                      |
| geoid      | (int)      | -             | geonames database identifier for the station                                                                   |
| longitude  | (double)   | -             | The longitude for the location of the wind rose. Default is to place the wind rose at the station coordinates. |
| latitude   | (double)   | -             | The latitude for the location of the wind rose. Default is to place the wind rose at the station coordinates.  |
| symbol     | (string)   | -             | An optional symbol to be placed at the station.                                                                |
| attributes | Attributes | -             | The SVG rendering attributes for the symbol                                                                    |
| title      | Title      | -             | The title for the wind rose.                                                                                   |
| dx         | (int)      | -             | Station specific positional adjustment for the symbol attached to the station.                                 |
| dy         | (int)      | -             | Station specific positional adjustment for the symbol attached to the station.                                 |

Note that both longitude and latitude have to be specified in order to alter the location where a number or something else will be displayed instead of the station coordinates.


#### WindRose structure

The table below contains a list of attributes used in the WindRose structure.

<pre><b>WindRose</b></pre>
| Name          | Type                 | Default value | Description                                                                                                                        |
| ------------- | -------------------- | ------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| minpercentage | int                  | 0             | Required percentage of observations for a sector to be shown. This can be used to prevent very small sectors which are irrelevant. |
| radius        | int                  | 20            | The radius of the wind rose.                                                                                                       |
| sectors       | int                  | 8             | The number of wind direction sectors in the wind rose. At most 360. |
| symbol        | (string)             | -             | The symbol for the wind rose, usually either a circle or omitted.                                                                  |
| attributes    | _Attributes_         | -             | The SVG attributes for the symbol.                                                                                                 |
| connector     | _(Connector)_        | -             | How to connect the wind rose to the location of the station.                                                                       |
| parameter     | (string)             | -             | The wind direction parameter name.                                                                                                 |
| limits        | _AttributeSelection_ | -             | SVG styling based on the average wind speed in the sector.                                                                         |


#### Connector structure

The table below contains a list of attributes used in the Connector structure.

<pre><b>Connector</b></pre>
| Name        | Type         | Default value | Description                                                                                   |
| ----------- | ------------ | ------------- | --------------------------------------------------------------------------------------------- |
| startoffset | int          | 0             | Start offset for the connecting line. Usually zero, unless a symbol is placed at the station. |
| endoffset   | int          | 0             | End offset for the connecting line. Usually matches the radius of the wind rose.              |
| attributes  | _Attributes_ | -             | The SVG rendering attributes for the connecting line.                                         |



#### Filters structure

The table below contains a list of attributes used in the Filter structure.

<pre><b>Filters</b></pre>
| Name            | Type         | Default value | Description                                          |
| --------------- | ------------ | ------------- | ---------------------------------------------------- |
| where           | (string)     |               | WHERE condition to be appended to the database query |
| attributes      | _Attributes_ |               | SVG-attributes for geometry                          |
| text_attributes | _Attributes_ |               | SVG-attributes for text                              |


# Using dynamically created grids

### Introduction

A layer usually contains the "parameter" attribute definition, which refers to the grid data that is needed in order to draw the current layer. Typically the value of the "parameter" attribute is a parameter name that points to   fixed grid data, which means that this data is pre-calculated. In this case the biggest drawback is that if we want to get grids that are calculated differently then we need a pre-calculation process that calculates these grids and stores them in such way that they can be accessed. 

Luckily now there is a way to calculate new grids on the fly and use their data as they were fixed grids. The basic idea is that the "parameter" attribute can contain a function that defines how the new grid should be calculated. This feature is available only for producers that use grid-engine. 

There are two different ways to create new grids:

1) We can create new grids that uses data from other grids that have the same timestamp. 
2) We can create grids that uses data from multiple timesteps. For example, calculating max temperature values for a day.

### Grids with the same timestamp

<b>Here are some examples that calculate a new grid from other grids that have the same timestamp:</b>

The new grid contains maximum values from 3 ensemble grids (1,3,5):
<pre>
    "parameter" : "MAX{Temperature:MEPS:1093:6:0:3:1;Temperature:MEPS:1093:6:0:3:3;Temperature:MEPS:1093:6:0:3:5}"
</pre>

The new grid contains average values counted from 14 ensemble grids (1-14):
<pre>
    "parameter" : "AVG{Temperature:MEPS:1093:6:0:3:1-14}"
</pre>

The new grid contains probability percentage that the values in 14 ensemble grids (1-14) are below zero (= in range -1000 .. 0):
<pre>
   "parameter": "IN_PRCNT{-1000;0;Temperature:MEPS:1093:6:0:3:1-14}"
</pre>
	
### Grids calculated over multiple timesteps 

The basic idea is that, we can have multiple timesteps before and after the requested time. The timestep size (in minutes) can be used in order to calculate timestamp for the requested data. The requested data is expressed in timestep index range (not actual time lengths). The index number 0 refers to the requested time, the first timestep before the requested time is referred with the index number -1, and the first timestep after the requested time is referred with the index number 1. If functions require additional parameters (like value range), these parameters are added after the timestep range and timestep size definitions.

<b>Here are some examples:</b>

The new grid contains maximum values from the previous 24 timesteps.Timestep size = 60 minutes, range of grid indexes = [-23 .. 0] counted from the requested time.
<pre>
    "parameter" : "/MAX{Temperature;-23;0;60}"
</pre>
	
The new grid contains probability percentage that the temperature drops below the zero (= is in range -1000..0) during the following 48 hours.
<pre>
    "parameter": "/IN_PRCNT{Temperature;0;47;60;-1000;0}"
</pre>


### Functions

Dynamic grid calculation uses C++ or LUA functions for creating new grids. C++ functions are faster than LUA functions and that's why we try to implement most common functions with C++. At least the following functions are currently available for producing new grids:
<pre>
    AVG		=> Calculate average/mean values.
    MAX		=> Calculate maximum values.
    MIN		=> Calculate minimum values.
    MUL		=> Multiplies grid values with a multiplyer. This can be used also for dividing grid values (i.e. multiplier = 1/divider).
    SUM		=> Add 1-N grids together. If there are additional numbers in the function then these numbers are added to each grid value.
    IN_PRCNT	=> Returns the probability percent that the value in the given grids is inside the given value range.
    OUT_PRCNT	=> Returns the probability percent that the value in the given grids is outside the given value range.
</pre>


# JSON references and includes

Product JSON files support two mechanisms for composing and reusing configuration fragments.

## `json:` value references

Any JSON string value that starts with `json:` causes the corresponding file to be loaded and
the string replaced with the parsed JSON content.  Paths are resolved relative to the customer
`layers/` directory (e.g. `<root>/customers/<customer>/layers/`), or if the path starts with
`/`, relative to the Dali root directory.

```json
{
    "isobands": "json:isobands/temperature.json",
    "label":    "json:numbers/integers.json"
}
```

When a `json:` value appears as an element of an array, the loaded JSON replaces that element
(useful for including complete layer definitions):

```json
"layers": [
    "json:paths/legendmask.json",
    { "layer_type": "map", "..." }
]
```

## `ref:` cross-references

Any string value of the form `ref:<dotted.path>` is replaced with the value found by following
the dotted path in the current JSON document.  The top-level `refs` object is a conventional
place to collect reusable fragments:

```json
{
    "refs": {
        "finland": {
            "schema": "natural_earth",
            "table":  "admin_0_countries",
            "where":  "iso_a2 IN ('FI','AX')"
        },
        "myprojection": "json:maps/finlandprojection.json"
    },
    "projection": "ref:refs.myprojection",
    "views": [{
        "layers": [{
            "layer_type": "isoband",
            "inside": "ref:refs.finland"
        }]
    }]
}
```

## Processing pipeline

The product JSON goes through the following stages, which can be inspected individually
by adding `type=cnf&stage=<n>` to the request:

| Stage | `stage=` value | Operation |
|-------|---------------|-----------|
| Raw JSON | `1` | File loaded as-is, no substitution |
| Reference substitution | `2` | Query-string (and WMS variant) `json:` and `ref:` replacements applied |
| Include expansion | `3` | `json:` includes loaded from files, recursively |
| Reference resolution | `4` | `ref:` references resolved |
| Variable expansion | (default) | WMS variant settings and query-string variable overrides applied |


# Symbol substitutions via URI

SVG resources referenced via `url(#name)` — markers, fill patterns, filters, and gradients —
can be parameterised by appending a query string to the fragment identifier:

```
url(#<symbol-name>?<param1>=<value1>&<param2>=<value2>)
```

The plugin loads the SVG resource file, substitutes every `$(variableName=defaultValue)`
placeholder with the supplied value (or the default if the parameter is absent), and injects
the result into the SVG `<defs>` section.

**Example — coloured spearhead marker:**

In the JSON attributes:
```json
"marker-end": "url(#spearhead?fill=#606060)"
```

In the marker SVG file (`markers/spearhead.svg`):
```svg
<marker id="spearhead" markerWidth="9" markerHeight="9"
        viewBox="0 0 10 10" orient="auto" refX="1" refY="5">
  <path d="M 0 0 L 10 5 L 0 10 z" fill="$(fill=black)"/>
</marker>
```

The placeholder `$(fill=black)` is replaced with `#606060`.  If `fill` is not supplied in the
URL, the default value `black` is used.

Multiple parameters are separated by `&`:
```json
"filter": "url(#rectbackground?border=black&background=white&borderwidth=1)"
```

Parameter names may contain letters, digits, `_` and `-`, and values also the characters `#.,%+`;
any other character is an error. A parameter without a value is ignored, so its default is used.

**Supported SVG attributes for parameterised references:**

| Attribute | Resource type |
|-----------|--------------|
| `filter` | SVG filter element |
| `marker` | SVG marker element |
| `marker-start` | SVG marker element |
| `marker-mid` | SVG marker element |
| `marker-end` | SVG marker element |
| `fill` | SVG pattern element |
| `linearGradient` | SVG linearGradient element |
| `radialGradient` | SVG radialGradient element |

Each resource is included in the `<defs>` block only once per unique name, regardless of how
many times it is referenced.  If the same symbol name is used with different parameters in the
same product, only the first reference wins — use distinct names in that case.

**File search order** for SVG resources:

1. `<root>/customers/<customer>/<subdir>/<name>.svg`
2. `<root>/<name>.svg`
3. `<root>/resources/layers/<subdir>/<name>.svg`
4. `<root>/resources/<subdir>/<name>.svg`
5. `<root>/resources/<name>.svg`

The `<subdir>` is `markers/`, `patterns/`, `filters/`, or `gradients/` depending on the
attribute type.  An absolute path (starting with `/`) skips the customer directory and
searches from the Dali root directly.

Filters are a special case: after steps 1–2 they are searched only in
`<root>/resources/filters/<name>.svg` (they do not fall back through the
`resources/layers/` and `resources/` locations used by the other resource types).

The files of press products named by a path relative to the customer directory (`press.palette`,
`press.icc_profile`, `press.settings`, a `press.names` file, multisymbol `table` files
`mappings/<table>.json`, and the block files `areas/<name>.json`, `symbols/<set>/mapping.json`
and `superblocks/<name>.json`) are searched in two places only:

1. `<root>/customers/<customer>/<path>`
2. `<root>/resources/<path>`

See docs/press-layers.md (section 3).


# Dali querystring parameters

The Dali endpoint (default URL `/dali`) accepts the following query parameters.

**Required parameter:**

| Parameter | Type | Description |
|-----------|------|-------------|
| `product` | string | Path to the product JSON file relative to `customers/<customer>/products/`. Example: `product=temperature` loads `.../products/temperature.json`. |

**Content and data selection:**

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `customer` | string | config default | Customer name; selects the sub-tree under `<root>/customers/`. |
| `type` | string | `svg` | Output format: `svg`, `png`, `webp`, `pdf`, `ps`, `xml`, `geojson`, `topojson`, `kml`, `geotiff`, `mvt`, `datatile`, or `cnf` for the expanded product JSON. |
| `producer` | string | config default | Data producer (querydata model name). |
| `time` | string | latest | Valid time in any format accepted by the MacGyver time parser (ISO 8601, SQL, epoch, offset from now). |
| `time_offset` | int | 0 | Minutes added to `time`. |
| `origintime` | string | latest | Querydata origin time (model run time). |
| `interval_start` | int | – | Start of observation time interval in minutes before `time + time_offset`. |
| `interval_end` | int | – | End of observation time interval in minutes after `time + time_offset`. |
| `timestep` | int | – | Timestep in minutes. |
| `level` | double | – | Pressure level in hPa. |
| `elevation` | double | – | Grid-data level value; takes precedence over `level` when both are given. |
| `elevation_unit` | string | – | Unit of the `elevation` value. |
| `levelId` / `levelid` | int | – | Level type ID. |
| `forecastNumber` | int | – | Ensemble member number. |
| `forecastType` | int | – | Forecast type. |
| `geometryId` | int | – | Grid geometry ID. |
| `source` | string | config default | Primary forecast source override. |
| `language` | string | config default | Language code, e.g. `fi`, `en`, `sv`. |
| `tz` | string | `UTC` | Timezone used when parsing `time`. |

**Layout and clipping:**

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| `width` | int | – | Image width in pixels (20–10000). The image area may not exceed `max_image_size`. |
| `height` | int | – | Image height in pixels (20–10000). |
| `margin` | int | – | Sets both `xmargin` and `ymargin`. |
| `xmargin` | int | 0 | X-margin for symbol clipping (pixels). |
| `ymargin` | int | 0 | Y-margin for symbol clipping (pixels). |
| `clip` | bool | false | Wrap each layer in a `<clipPath>`. |
| `precision` | double | – | Number of decimals used when writing coordinates into the SVG output. |

**Overriding JSON structure fields:**

| Parameter | Type | Description |
|-----------|------|-------------|
| `title` | string | Override the product `title` field. |
| `projection` | JSON | Override the top-level `projection` block. |
| `views` | JSON | Override the top-level `views` array. |
| `defs` | JSON | Override the top-level `defs` block. |
| `attributes` | JSON | Override the top-level `attributes` block. |
| `animation` | JSON | Override the `animation` block. |
| `png` | JSON | Override the `png` output options block. |
| `webp` | JSON | Override the `webp` output options block. |
| `svg_tmpl` | string | Select a CTPP2 template by name (see [Template selection](#template-selection)). |

## Product modification via querystring

Any field inside the product JSON can be overridden at request time by using dotted
`qid.fieldname` parameter names.  A `qid` must first be assigned to the layer or object to
be modified.

**Example:** override the weather parameter and producer of a layer whose `qid` is `"temp_layer"`:

```
GET /dali?product=temperature&temp_layer.parameter=DailyMeanTemperature&temp_layer.producer=daily00
```

This is equivalent to editing the JSON as:
```json
{ "qid": "temp_layer", "parameter": "DailyMeanTemperature", "producer": "daily00", "..." }
```

Dotted parameters work at any nesting depth as long as each intermediate object has a `qid`.

## Template selection

Products are rendered through a CTPP2 template.  The template is selected in the following
order of precedence:

1. The `svg_tmpl` query-string parameter.
2. The `svg_tmpl` field in the product JSON.
3. The entry in the `templates` config block matching the requested `type` (e.g. `geojson`,
   `topojson`, `kml`).
4. The `templates.default` config entry.
5. Hard-coded fallback: `"svg"`.

Template files are `.c2t` files stored in the directory configured by `templatedir` (default
`/usr/share/smartmet/wms`).

**Example `templates` block in the plugin configuration:**

```
templates:
{
    default  = "svg";
    geojson  = "geojson";
    topojson = "topojson";
    kml      = "kml";
}
```

## DataTile output

The `datatile` output type produces a standard PNG where pixel RGBA values encode raw
float data rather than visual colours.  This is the standard technique used by web
weather visualisation platforms to deliver gridded meteorological fields to browser-side
JavaScript that renders particle animations, interpolated overlays, and similar effects.

Unlike GeoTIFF output (which carries full float32 precision but requires GDAL on the
client), datatile PNGs can be loaded by any browser as a normal image and decoded in a
few lines of JavaScript.

### Requesting datatile output

Via the Dali endpoint, set `type=datatile` in the query string or in the product JSON:

```
GET /dali?customer=grid&type=datatile&product=datatile_temperature&time=200808050800
```

Via WMS GetMap, use the MIME type `application/x-datatile+png` as the FORMAT:

```
GET /wms?service=wms&request=GetMap&version=1.3.0&layers=grid:datatile_temperature&styles=&crs=EPSG:4326&bbox=34,-12,74,40&width=64&height=64&format=application/x-datatile%2Bpng&time=200808050800
```

Via WMTS and OGC API Tiles, use `datatile` as the format extension or `f=` parameter:

```
GET /wmts/1.0.0/grid:wind_speed_and_direction_1/default/EPSG:3857/5/9/18.datatile?TIME=20080805T080000
GET /tiles/collections/grid:wind_speed_and_direction_1/tiles/EPSG:3857/5/9/18?f=datatile&datetime=2008-08-05T08:00:00Z
```

The WMTS capabilities advertise the format and a matching `.datatile` ResourceURL.

### Encoding schemes

The encoding scheme is described in PNG `tEXt` metadata chunks embedded in the
output, so clients can self-discover the scale and offset.

**Single-band encoding** (one scalar parameter such as temperature or precipitation):

| Channel | Meaning |
|---------|---------|
| R       | High byte of 16-bit quantised value |
| G       | Low byte of 16-bit quantised value |
| B       | 0 (reserved) |
| A       | 255 = valid, 0 = missing/nodata |

PNG tEXt chunks: `datatile:bands=1`, `datatile:min`, `datatile:max`,
`datatile:encoding=uint16`, and `datatile:parameter` with the queried parameter
name (as the producer names it, e.g. `Precipitation1h` or `PRECIP-MM`).

Client-side decode:

```javascript
value = (R * 256 + G) / 65535.0 * (max - min) + min;
```

**Dual-band encoding** (two parameters, e.g. wind U + V or direction + speed):

| Channel | Meaning |
|---------|---------|
| R       | High byte of 16-bit quantised band 1 |
| G       | Low byte of 16-bit quantised band 1 |
| B       | High byte of 16-bit quantised band 2 |
| A       | Low byte of 16-bit quantised band 2 |

Valid values are quantised to [1, 65535]; a pixel with all four bytes zero indicates
missing data.

PNG tEXt chunks: `datatile:bands=2`, `datatile:min1`, `datatile:max1`,
`datatile:min2`, `datatile:max2`, `datatile:encoding=uint16`, and
`datatile:components` telling what the bands hold: `uv` (band 1 = U, band 2 = V,
m/s) or `dirspeed` (band 1 = meteorological direction the wind blows from in
degrees, band 2 = speed with the layer's multiplier/offset applied).

Client-side decode:

```javascript
value1 = (R * 256 + G - 1) / 65534.0 * (max1 - min1) + min1;
value2 = (B * 256 + A - 1) / 65534.0 * (max2 - min2) + min2;
```

### Supported layer types

Any layer that supports GeoTIFF output also supports datatile output.  The first
datatile-capable layer found in the product is used:

| Layer type    | Bands | Notes |
|---------------|-------|-------|
| `isoband`     | 1     | Scalar parameter |
| `isoline`     | 1     | Scalar parameter |
| `raster`      | 1     | Scalar parameter |
| `number`      | 1     | Scalar parameter |
| `symbol`      | 1     | Scalar parameter |
| `arrow`       | 1 or 2 | Single-param (speed or direction only) yields 1 band; combined direction+speed or U+V yields dual-band |

For `arrow` layers in U+V mode, the raw U and V components are encoded directly
(not converted to direction and speed), since client-side particle systems need
the original vector components.

### Pipeline

The datatile output bypasses the SVG/CTPP rendering pipeline entirely, following
the same architecture as GeoTIFF and MVT outputs.  The data flow is:

```
Request → Product::generateDataTile()
          → Layer::generateDataTile()
            → Grid engine query (same as GeoTIFF path)
              → Float values quantised to RGBA pixels
                → PNG encoded with tEXt metadata
                  → Cached and returned
```

## GetCapabilities

The Dali endpoint exposes a JSON catalog of the products available on the server.
Unlike the WMS `GetCapabilities` response this is not an OGC document — it is a
simple JSON structure intended for UIs, dashboards, and scripts that want to
enumerate Dali products and their time dimensions.

```
GET /dali?request=GetCapabilities
GET /dali?request=GetCapabilities&customer=ely
```

The optional `customer=<name>` parameter restricts the listing to a single
customer. When omitted, every customer directory under `root/customers/` is
listed in alphabetical order, and products within a customer are listed in
alphabetical path order so that the output is deterministic across runs.

Each product entry contains the fields that are visible in the top-level
product JSON (no `json:` reference expansion is performed) plus a time
dimension resolved via the Querydata engine when the product declares a
`producer`:

| Field          | Description |
|----------------|-------------|
| `name`         | Product name relative to the customer's `products/` directory, without the `.json` extension. |
| `path`         | Array of path segments `[customer, …, leaf]`, useful for building tree UIs. |
| `title`        | Product `title` if present. |
| `abstract`     | Product `abstract` if present. |
| `producer`     | Producer declared at the top of the product JSON. |
| `source`       | Product `source` if present. |
| `image`        | Output dimensions (`width`, `height`) and `format` (defaults to `svg`). |
| `projection`   | Selected projection fields: `crs`, `bboxcrs`, `xsize`, `ysize`, `x1`, `y1`, `x2`, `y2`, `cx`, `cy`, `resolution`. |
| `time`         | `default` (latest valid time), `origintime` (latest origin time, omitted for multifile producers such as radar whose times span all files), and `values`: a comma-separated list of `start/end/PTnM`-style intervals and single times. Missing times (e.g. radar frames) split the intervals, so `20130910T100000/20130910T101000/PT5M,20130910T102000,20130910T103000/20130910T103500/PT5M` lacks 10:15 and 10:25. Times without any even steps are listed one by one. |
| `url_template` | URL template clients can expand, e.g. `/dali?customer=ely&product=temperatureoverlay&time={time}`. |

Response example (abbreviated):

```json
{
  "service" : "Dali",
  "version" : "1.0.0",
  "customers" : [
    {
      "name" : "ely",
      "products" : [
        {
          "name" : "temperatureoverlay",
          "path" : ["ely", "temperatureoverlay"],
          "title" : "Temperature Overlay",
          "url_template" : "/dali?customer=ely&product=temperatureoverlay&time={time}"
        }
      ]
    }
  ]
}
```

A per-product parse or lookup failure is reported inline as
`{"name": "...", "error": "parse_error"}` (or `"unreadable"` / `"exception"`)
so a single bad product JSON does not break the whole catalog.

## Debugging parameters

The following parameters are useful during development and are silently ignored in production
or stripped by the allowed-parameter filter if not in the `allowed_keys` set.

| Parameter | Description |
|-----------|-------------|
| `printjson=1` | Print the fully expanded product JSON to the server console. |
| `printhash=1` | Print the CTPP2 CDT object to the server console. |
| `printparams=1` | Print the grid parameter list used by the product. |
| `timer=1` | Print timing information per product generation stage. |
| `type=cnf` | Return the expanded product JSON instead of rendering. |
| `stage=1`–`4` | With `type=cnf`, return the intermediate JSON at the given [pipeline stage](#processing-pipeline). |
| `debug=1` | Include exception/backtrace details in error responses instead of a terse message. |
| `quiet=1` | Suppress server-side logging of the error when a request fails. |


# WMS querystring parameters

The WMS endpoint (default URL `/wms`) implements OGC WMS 1.3.0.  The set of accepted
versions is configured by the `supported_versions` setting (see the `wms` group in the
[plugin configuration](#wms-group)); `1.3.0` is the standard version.  When an older
version such as `1.1.1` is enabled, the axis-order rules and the `SRS` parameter name of
that version apply.

Parameter names are matched case-insensitively, so `REQUEST`, `request`, and `Request` are
equivalent.

### GetCapabilities

```
GET /wms?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetCapabilities
```

Returns the capabilities document listing all available layers, CRS, and formats.

The `<BoundingBox>` of a layer gives its coordinates in the axis order of the CRS, as GetMap reads
`BBOX`: latitude first for example in `EPSG:4326` and `EPSG:4258`, northing first for example in
`EPSG:3035`, `EPSG:3047` and `EPSG:2393`, longitude or easting first for example in `CRS:84`,
`EPSG:3067` and `EPSG:3857`. The WMTS `TopLeftCorner` and the OGC API Tiles `pointOfOrigin` of
tile matrix sets follow the axis order of their CRS too.

| Parameter | Description |
|-----------|-------------|
| `SERVICE=WMS` | Must be `WMS`. |
| `VERSION` | WMS version. |
| `REQUEST=GetCapabilities` | Request type. |
| `FORMAT` | `text/xml` (default) or `application/json`. |
| `LANGUAGE` | Language code for titles/abstracts; defaults to the configured default language. |
| `NAMESPACE` | Restrict the listing to the layer with this name and the layers in the namespace, whose names start with the value and a colon. A value of the form `/regex/` is searched case-insensitively in the layer names instead, for example `/fmi:ecmwf:pop:rain\|fmi:wwi:pop:snow/`. By default the regex may be long enough to list every available layer; `wms.get_capabilities.max_namespace_length` sets a fixed limit. The WMTS GetCapabilities (`/wmts/1.0.0/WMTSCapabilities.xml?namespace=...`) and the OGC API - Tiles `/tiles/collections` and `/tiles/styles` listings accept the same parameter. |
| `LAYOUT` | Layer hierarchy in the response: `flat` (default), `recursive`, or `recursivetimes`. Overrides the configured default. |
| `STARTTIME` / `ENDTIME` | Limit the advertised time dimension to the given range (ISO 8601). |
| `DIM_REFERENCE_TIME` | Advertise the time dimension for the given model run (origin time). |
| `ENABLEINTERVALS` | `1` / `0`: force the multi-interval time dimension on or off, overriding the configured default. |
| `SHOW_HIDDEN` | `1`: include layers flagged `hidden` in the response. |

### GetMap

Required parameters:

| Parameter | Description |
|-----------|-------------|
| `SERVICE=WMS` | Must be `WMS`. |
| `VERSION` | WMS version, e.g. `1.3.0`. Must be one of the configured `supported_versions`. |
| `REQUEST=GetMap` | Request type. |
| `LAYERS` | Comma-separated list of layer names. |
| `STYLES` | Comma-separated list of styles (may be empty: `STYLES=`). |
| `CRS` (WMS 1.3) or `SRS` (WMS 1.1) | Coordinate reference system identifier, e.g. `EPSG:4326`. |
| `BBOX` | Bounding box: `minx,miny,maxx,maxy` in the axis order of the CRS, for example latitude first in `EPSG:4326`, northing first in `EPSG:3035` and longitude first in `CRS:84`. |
| `WIDTH` | Image width in pixels, at least 2. |
| `HEIGHT` | Image height in pixels, at least 2. |
| `FORMAT` | Output MIME type; must be one of the server's configured formats. Common values: `image/png`, `image/webp`, `image/svg+xml`, `application/pdf`, `application/geo+json`, `application/topo+json`, `image/tiff` (GeoTIFF), `application/vnd.mapbox-vector-tile` (MVT), `application/x-datatile+png` ([DataTile](#datatile-output)). |

Optional parameters:

| Parameter | Description |
|-----------|-------------|
| `TRANSPARENT=TRUE\|FALSE` | Whether the background is transparent. The background is filled with `BGCOLOR` only if `TRANSPARENT=FALSE` is given. Without the option the background is transparent, although the default in the standard is `FALSE`. |
| `BGCOLOR=0xRRGGBB` | Background colour, white by default (used only when `TRANSPARENT=FALSE`). |
| `EXCEPTIONS` | Exception reporting format: `XML` (default), `application/json` or `JSON`, `INIMAGE`, or `BLANK`. |
| `TIME` | Time selection: `current` or a single ISO 8601 time. Lists and intervals are rejected with `InvalidDimensionValue`. Without a time each layer uses its own most current time, which is the `default` of the dimension in the capabilities. |
| `ELEVATION` | Elevation value, for example `850` or `850.0` (forwarded to the layer as the `level` parameter). |
| `DIM_REFERENCE_TIME` / `ORIGINTIME` | Select the model run (origin time). `DIM_REFERENCE_TIME` is the standard WMS dimension name; `ORIGINTIME` is an equivalent alias. Both are forwarded to Dali as `origintime`. An invalid reference time for a grid producer is rejected. |
| `DIM_INTERVAL_START` | Extension: start of observation time interval in minutes before `TIME` (integer). |
| `DIM_INTERVAL_END` | Extension: end of observation time interval in minutes after `TIME` (integer). |
| `DIM_MEMBER` | Perturbed ensemble member of a grid layer with a `member` dimension (integer). The lowest member is drawn by default. Layers without the dimension ignore the parameter. |

If the default value of a dimension is used, the response has a `Warning` header for it as
WMS 1.3.0 requires, for example

```
Warning: 99 Default value used: TIME=2008-08-05T12:00:00Z ISO8601
```

### GetFeatureInfo

```
GET /wms?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetFeatureInfo&LAYERS=<name>&QUERY_LAYERS=<name>
        &CRS=EPSG:4326&BBOX=...&WIDTH=...&HEIGHT=...&STYLES=&I=<col>&J=<row>
```

`GetFeatureInfo` reuses the full GetMap parameter set (`LAYERS`, `STYLES`, `CRS`/`SRS`,
`BBOX`, `WIDTH`, `HEIGHT`, `TIME`, …) to reconstruct the map, plus:

| Parameter | Description |
|-----------|-------------|
| `QUERY_LAYERS` | Comma-separated list of layers to query (subset of `LAYERS`). Required. The layers not listed are ignored. |
| `I` / `J` | Pixel column / row of the query point (WMS 1.3 names). Required. |
| `INFO_FORMAT` | Response MIME type, `application/json` or `text/html`. Required. |

### GetLegendGraphic

```
GET /wms?SERVICE=WMS&VERSION=1.3.0&SLD_VERSION=1.1.0&REQUEST=GetLegendGraphic&LAYER=<name>&FORMAT=image/png
```

Returns a legend image for the named layer.

Required parameters:

| Parameter | Description |
|-----------|-------------|
| `VERSION` | WMS version. |
| `SLD_VERSION` | SLD specification version, e.g. `1.1.0`. |
| `LAYER` | Layer name (singular, unlike GetMap's `LAYERS`). |
| `FORMAT` | Output MIME type, e.g. `image/png`. |

Optional parameters:

| Parameter | Description |
|-----------|-------------|
| `STYLE` | Style name; defaults to `default`. |
| `WIDTH` / `HEIGHT` | Legend size in pixels; default `500` × `500`. |
| `TIME` | Time used to resolve a time-dependent legend; defaults to `current`. |


# WMS GetMap and GetCapabilities configuration

A product definition may at the top level include the following settings which directly affect WMS GetCapabilities and GetMap requests:

<pre><b>WMS settings</b></pre>
| Name         | Type              | Default value | Description                                                                                        |
| ------------ | ----------------- | ------------- | -------------------------------------------------------------------------------------------------- |
| hidden       | (bool)            | false         | If true the WMS will not appear in GetCapabilities responses but GetMap requests continue to work. |
| title        | _Text_            | -             | Obligatory title for the WMS layer                                                                 |
| name         | string            | -             | Name of the WMS layer. By default the name is deduced from the path of the configuration file.     |
| abstract     | (_Text_)          | -             | Abstract for the layer.                                                                            |
| keyword      | (string or list of strings) | -   | Keywords for the layer.                                                                            |
| opaque       | (int)             | 0             | Is the WMS layer opaque.                                                                           |
| queryable    | (int)             | 0             | Does the layer support GetFeatureInfo requests. Requests are rejected with `LayerNotQueryable` only if the value is explicitly 0. |
| cascaded     | (int)             | 0             | How many times the layer has been cascaded.                                                        |
| no_subsets   | (int)             | 0             | Can only the full bounding box be requested.                                                       |
| fixed_width  | (int)             | 0             | Nonzero implies the size cannot be changed.                                                        |
| fixed_height | (int)             | 0             | Nonzero implies the size cannot be changed                                                         |
| capabilities_start | (duration)  | -             | Limit start time of GetCapabilities                                                                |
| capabilities_end   | (duration)  | -             | Limit end time of GetCapabilities                                                                  |
| disable_wms_time_dimension | (bool) | false   | If true, the time dimension is not listed in GetCapabilities.                                      |
| timestep     | (int)             | -             | List in GetCapabilities only the querydata valid times which are multiples of this many minutes counted from UTC midnight. |
| level        | (int)             | -             | The default elevation listed in GetCapabilities. Like `levelId`, the first layer defining the setting wins, then the view, then the product. `elevation` is an alias. |
| crs          | object            | -             | `enable` and/or `disable` lists of CRS references to be listed for the layer in GetCapabilities.   |
| interval_start, interval_end | (int) | -        | An interval dimension for the layer in minutes.                                                    |
| intervals    | array             | -             | Several interval dimensions, each an interval_start integer or an object with interval_start, interval_end and default. |
| interval     | (int)             | -             | The interval_start of the default interval in the intervals array. By default the first one is the default. |

### Ensemble member dimension

A grid layer which selects perturbed ensemble members (`"forecastType": 3`, or the 6th field
of the parameter name) without fixing the member (`forecastNumber`, or the 7th field of the
parameter name) gets a `member` dimension listing the perturbed members available in the grid
content:

```xml
<Dimension name="member" units="" default="1" multipleValues="0" nearestValue="0">1,2,3,4,5</Dimension>
```

The member is selected with `DIM_MEMBER` in WMS GetMap and GetFeatureInfo, with a `Member`
path segment or the `member` query parameter in WMTS, and with the `member` query parameter
in OGC API Tiles, whose collection extent lists the members under `member`. The lowest member
is used by default. The control member is not part of the dimension: a layer for it is
configured with `"forecastType": 4` as before.

The GetCapabilities list of available times occasionally needs to be limited. For example, one might have weather observations for more than one hunder years, and one would not want to generate a full many or time slider for all available times. Typically the observation engine provides metadata for observation producers which are more useful for example for time series requests than WMS requests.

The time duration can be

 * an integer, which are understood to be minutes
 * a string with an ISO-8601 time duration such as "P10D", "P1Y", "PT24H" etc
 * an integer string not starting with P, and ending with a time suffix such as "100d"

Using ISO-8601 is recommended, the other syntaxes are supported mostly for backward compatibility as the same time duration parser is used in several other places.

The geographic bounding box of a layer without forecast or observation data, such as a map
layer, is the union of the bounding boxes of its map layers. If none of them returns a
geometry, the global bounding box -180,-90,180,90 is advertised.


## WMS layer variants

In meteorology it is common to have multiple weather models with the same parameters available. For example for temperature the WMS layer settings would typically differ only in the name, title and abstract, and the product settings in the name of the producer and occasionally the name of the weather parameter (road temperature, ground temperature).

In such cases one use the same JSON file for the product settings, and define how the different variants are change in the settings. Below is an example how one might define some variants. It is also possible to change individual settings deeper in the JSON structure as long as a <code>qid</code> has been set. Substitutions then work as if the setting has been changed via the <code>qid</code> using a querystring. For example if a _IsobandLayer_ layer has a <code>qid</code> with value <code>temp_layer</code>, one can change the parameter used by the layer by using <code>temp_layer.parameter=SomeTemperature</code> in the querystring, or by using <code>"temp_layer.parameter": "SomeTemperature"</code> in the variant settings.

<pre>Sample variant configuration<code>
{
    "parameter": "Temperature", // default
    "producer": "pal", // default

    // all variants to be generated
    "variants":
    [
	{
	    "name": "fmi:pal:temperature",
	    "title": "FMI Forecast Temperature",
	    "abstract": "Terrain corrected temperature using atmospheric lapse rate and terrain elevation produced by FMI."
	},
	{
	    "name": "fmi:pal:dailymeantemperature",
	    "parameter": "DailyMeanTemperature",
	    "producer": "daily00",
	    "title": "FMI Forecast Mean Temperature",
	    "abstract": "Daily mean temperature produced by FMI."
	},
	{
	    "name": "fmi:roadmodel:roadtemperature",
	    "parameter": "RoadTemperature",
	    "producer": "roadmodel_skandinavia_pinta",
	    "title":
	    {
    		"en": "Roadmodel Troad",
     		"fi": "Tienpintalämpötila"
	    },
	    "abstract":
	    {
		    "en": "Road temperature produced by roadmodel",
    		"fi": "Tiesäämallin laskema tienpintalämpötila"
	    }
	}
    ],

    // Common settings
    "projection": {},
    "styles":
    [
	...
    ],
    "views":
    [
	...
    ]
}
</code></pre>

Variant settings are applied in two phases, exactly like query string options. Settings whose value is an include or a reference (<code>"json:..."</code> or <code>"ref:..."</code>) are substituted before the includes are expanded, so a variant may select for example a different isobands file with <code>"l1.isobands": "json:isobands/hires.json"</code>. All other settings are applied after the includes have been expanded, when the <code>qid</code>s inside the included files are visible. The same two phases are used for WMS GetMap, WMTS and OGC API Tiles requests and when building GetCapabilities.

# Configuration 
In order to use the Dali plugin you need to edit two configuration files. These files are the main configuration file of the SmartMet Server environment and the Dali plugin specific configuration file.

## Main configuration file

The main configuration file is named as "smartmet.conf". The main purpose of this configuration file is to define which plugins and engines need to be loaded when the server is started. In addition, it defines which configuration files these plugins and engines are using.

In order to use the Dali plugin you need to do the following steps:

1. Check that there is the "dali" entry listed in the "plugins" attribute. If not, you should add it.

<pre><code>
	plugins = ["dali"]
</code></pre>


2. Check that the "engines" attribute contains all required engines such as AuthEngine, Contour, GeoEngine, GIS, ObsEngine, QEngine". Notice that the "geoengine" entry must be before the "obsengine" entry because of some linking reasons such as the  ObsEngine uses the  GeoEngine's functions.

<pre><code>
	engines = ["authengine","contour","geoengine","gis","obsengine","qengine"]
</code></pre>


3. Check that there is a dedicated configuration entry for the Dali plugin. In this entry you can disable or enable the usage of the Dali plugin. In addition, we  can define the name and path of the configuration file for the Dali plugin.

<pre><code>
		dali:
		{
			disabled = false;
			configfile = "/etc/smartmet/plugins/dali.conf"
		}

</code></pre>


## Plugin configuration file

The plugin configuration file uses libconfig++ syntax.  The path to this file is set in
`smartmet.conf` under the `dali.configfile` key.

### Required settings

| Setting | Description |
|---------|-------------|
| `root` | Root directory for Dali product files.  Customer-specific content lives under `<root>/customers/<customer>/`. |
| `wms.root` | Root directory for WMS product files.  Separate from `root` to allow different access controls. |
| `wms.supported_versions` | Comma-separated list of the supported WMS versions, for example `"1.3.0"`. |
| `wms.supported_references` | The supported CRS references: an `epsg` array of EPSG codes and a `crs` list of other definitions (both are required). |
| `templates` | Group mapping output type names to CTPP2 template base names (without `.c2t`).  A `default` entry is required. |
| `regular_attributes` | Array of allowed SVG regular attribute names (see the SVG specification appendix). Event attributes (`onclick`, `onload` etc.) are not accepted even if listed. |
| `presentation_attributes` | Array of allowed SVG presentation attribute names. |
| `allowed_tags` | Optional array of SVG element names allowed as the `tag` of a tag layer. When set, only the listed names are accepted (filter primitives such as `feGaussianBlur` must then be listed too). The default is to accept `circle`, `clipPath`, `defs`, `desc`, `ellipse`, `filter`, `g`, `image`, `line`, `linearGradient`, `marker`, `mask`, `path`, `pattern`, `polygon`, `polyline`, `radialGradient`, `rect`, `stop`, `svg`, `switch`, `symbol`, `text`, `textPath`, `title`, `tspan`, `use` and any filter primitive (`fe*`). The `numOctaves` of `feTurbulence` can be at most 8, and at most 32 in total for the product. |

### Optional settings

| Setting | Default | Description |
|---------|---------|-------------|
| `url` | `/dali` | URL path of the native Dali endpoint. |
| `model` | `pal_skandinavia` | Default querydata producer name. |
| `language` | `en` | Default language code. |
| `languages` | – | Comma-separated list of supported language codes. The default language is always included. |
| `customer` | `fmi` | Default customer name. |
| `primaryForecastSource` | `querydata` | Default primary forecast source (`querydata` or `grid`). If set to an empty string, `grid` is used for producers known to the grid engine. |
| `template` | `svg` | Default CTPP2 template base name (deprecated in favour of `templates.default`). |
| `templatedir` | `/usr/share/smartmet/wms` | Directory containing CTPP2 `.c2t` template files. |
| `css_cache_size` | 1000 | Maximum number of cached CSS stylesheets. |
| `flash_expiration_seconds` | 30 | Expiration time of images whose flash (lightning) observation window may still receive strokes. |
| `flash_data_latency_seconds` | 120 | A flash observation window ending this long ago or earlier is considered closed. |
| `observation_expiration_seconds` | 60 | Expiration time of images whose observation (or aviation message) window may still receive late data. |
| `observation_data_latency_seconds` | 10800 | An observation (or aviation message) window ending this long ago or earlier is considered closed: late reports are no longer expected, and the image is cached without a data fingerprint. Images of open windows are cached only with a fingerprint of the data (the latest data update time of the producer), or not at all. |
| `max_image_size` | 20971520 | Maximum allowed image area in pixels (width × height). The capabilities advertise the side of a square of this size as `MaxWidth` and `MaxHeight`, unless `max_width` or `max_height` in `wms.get_capabilities.service` is smaller. |
| `max_animation_frames` | 400 | Maximum number of frames in an animation: `animation.timesteps` × `animation.loopsteps`, and `webp.frames`. |
| `max_animation_memory_bytes` | 536870912 | Maximum estimated aggregate memory for an animation. The estimate includes retained ARGB frames, encoder working memory, per-frame overhead, and SVG copies; byte-size strings such as `"512M"` are accepted. |
| `featureinfo.location_search_radius` | 50 | Search radius in kilometers for the nearest place name in GetFeatureInfo responses. Zero disables the lookup. |
| `contour.worker_threads` | 0 | Size of the contouring worker pool of the trax library, as a count or as a percentage of the cores (`"50%"`), capped to the number of cores. Zero disables the pool. |
| `precontour.statistics` | `true` | Record the usage statistics of contouring recipes (data, parameter, spatial reference and contouring options) for precontouring, see [precontouring.md](precontouring.md). Reported by the private admin request `what=wms:precontour`. |
| `precontour.statistics_max_recipes` | 2000 | Maximum number of recipes tracked. The least used ones are dropped. |
| `precontour.statistics_half_life` | 3600 | Half life in seconds of the decaying request rates, contouring costs and lead time histograms. |
| `precontour.leadtime_coverage` | 0.95 | Fraction of the requests the reported lead time range of a recipe must cover. |
| `precontour.enabled` | `false` | Precontour the data selected by the usage statistics as soon as it arrives. Requests then clip the stored full grid contours instead of contouring. Isoband and isoline layers of enabled grid producers contour the native grid with the contour engine instead of the query server. Requires `precontour.statistics`. Status: private admin request `what=wms:precontour-status`. |
| `precontour.producers.<name>.enabled` | `precontour.enabled` | Producer specific override of `precontour.enabled`. Grid producers are named as the grid engine names them. |
| `precontour.threads` | 2 | Number of low priority precontouring threads. |
| `precontour.max_memory` | 4G | Memory budget of the precontoured geometries. The least recently used ones are dropped. |
| `precontour.score_threshold` | 1.0 | Minimum score of a recipe for precontouring, in seconds of contouring per hour (request rate times the average contouring time). |
| `precontour.max_recipes_per_producer` | 50 | Maximum number of recipes precontoured per producer. |
| `precontour.interval` | 60 | Seconds between the selection rounds which also precontour recipes selected after the data arrived. |
| `precontour.max_load` | 0 | Precontouring waits while the 1 minute load average exceeds this. 0 means the number of cores. |
| `precontour.crs.default` | `["EPSG:3857"]` | WMS spatial references in which every selected recipe is precontoured. |
| `precontour.crs.threshold` | 1.0 | Score (seconds of contouring per hour) a recipe needs in another spatial reference to be precontoured in it too. |
| `precontour.disk.enabled` | false | Store the precontoured geometries also on disk, and reuse them after a restart. |
| `precontour.disk.path` | `/var/cache/smartmet/precontour` | Directory of the disk store, dedicated to it. |
| `precontour.disk.max_size` | 50G | Size limit of the disk store, the least recently used files are deleted first. |
| `precontour.disk.max_age` | 86400 | Seconds after which stored files are deleted. |
| `precontour.disk.min_free` | 10G | Writing stops while the free space of the filesystem is below this. |
| `precontour.disk.cleanup_interval` | 300 | Seconds between the sweeps of the disk store. Data not loaded is not deleted during the first interval after startup. |
| `precontour.force` | | List of `{ layer = "..."; crs = [...]; }` groups: WMS layers precontoured for all time steps even if precontouring is not enabled. Grid layers are precontoured only if their producer is enabled. `crs` defaults to `precontour.crs.default` and must hold EPSG codes. |
| `wms.url` | `/wms` | URL path of the WMS endpoint. |
| `wms.max_layers` | 10 | Maximum number of WMS layers per GetMap request (DDoS protection). Advertised as `LayerLimit` in the capabilities, unless `wms.get_capabilities.service.layer_limit` is smaller. |
| `wms.quiet` | `false` | If true, suppress WMS error stack traces in the log. Also suppresses the layer metadata update reports. |
| `wms.margin` | 0 | Default `xmargin` and `ymargin` for WMS GetMap products which do not set them. |
| `wms.get_capabilities.layout` | `flat` | Default layer hierarchy of GetCapabilities: `flat`, `recursive` or `recursivetimes`. |
| `wms.get_capabilities.enableintervals` | `false` | List the interval dimensions in GetCapabilities by default. |
| `wms.get_capabilities.update_interval` | 5 | Interval in seconds between the layer metadata updates. |
| `wms.get_capabilities.disable_updates` | `false` | Disable the metadata updates after the initial scan. |
| `wms.get_capabilities.expiration_time` | 60 | Expiration time in seconds of the GetCapabilities responses. |
| `wms.report_metadata_updates` | `true` | If false, do not log the layer metadata update statistics (the first update, and later updates taking over 5 seconds with the slowest product files). |
| `wmts.url` | `/wmts` | URL path of the WMTS endpoint. |
| `wmts.tile_width` | 1024 | Default WMTS tile width. |
| `wmts.tile_height` | 1024 | Default WMTS tile height. |
| `tiles.url` | `/tiles` | URL path of the native tile endpoint. |
| `openapi.enabled` | `true` | Serve the generated OpenAPI definitions at `/tiles/api` and `/wmts/api`, and list them (kinds `tiles` and `wmts`) in the API catalog of the server at `/api`. Like the capabilities, they list only the layers the apikey of the client has access to; they are generated for each apikey and regenerated when the capabilities change. |
| `openapi.ui` | `true` | Serve the documentation pages at `/tiles/api/docs` and `/wmts/api/docs`, rendered by Swagger UI. The pages show the executed request with its URL and as bash, Python, R and JavaScript snippets, and as scripts looping over time periods when the request has a time window. JSON and XML responses are shown as a collapsible tree. |
| `openapi.swagger_ui_dir` | `/usr/share/smartmet/swagger-ui` | Directory of the Swagger UI files (package `smartmet-swagger-ui`); no CDN is used. |
| `openapi.expand_collections` | `true` | Describe each Tiles collection with its own styles and levels, if there are at most `max_enum` collections. |
| `openapi.max_enum` | 1000 | Longer value lists are left out of the definitions. |
| `openapi.contact`, `openapi.license` | – | Optional OpenAPI contact (`name`, `url`, `email`) and license (`name`, `url`) groups. |
| `openapi.map_tiles`, `openapi.map_tile_size`, `openapi.map_attribution` | –, 256, – | Background map of the location maps of the documentation pages. Only the EDR plugin's pages have such maps, so these have no effect here. |
| `authenticate` | `true` | Enable API-key authentication (requires the authentication engine). |
| `observation_disabled` | `false` | Disable the observation engine (for deployments without ObsEngine). The engine is then not looked up, and layers needing observations fail with "Observation engine is not available". |
| `gridengine_disabled` | `false` | Disable the grid engine (for deployments without GridEngine). |
| `heatmap.max_points` | 4000000 | Maximum number of points in a heatmap layer. |

### `cache` group

Controls the image cache used for binary formats (PNG, WebP, PDF).

| Setting | Default | Description |
|---------|---------|-------------|
| `cache.directory` | `/var/smartmet/imagecache` | Filesystem cache directory path. |
| `cache.memory_bytes` | 104857600 | Maximum memory cache size in bytes. |
| `cache.filesystem_bytes` | 209715200 | Maximum filesystem cache size in bytes. |

Both sizes may be given either as an integer (`104857600L`) or as a string with an optional
unit (`"100M"`, `"100MB"`, `"100 MiB"`).  The unit is case insensitive and all units are
binary multiples, so `"1KB"` and `"1KiB"` both mean 1024 bytes.

### `templates` group

Maps product type strings to CTPP2 template names.  The `default` entry is used when no
specific entry matches.

```
templates:
{
    default  = "svg";
    geojson  = "geojson";
    topojson = "topojson";
    kml      = "kml";
}
```

### `precision` group

Overrides the default SVG coordinate precision (number of decimal places) per output type or
layer type. A key matching the output type (for example `geojson`) is used first, then a key
matching the layer type (`isoband`, `isoline`, `map`, `wkt`, `stream`, `circle`, `frame`,
`graticule`, `icemap`, and `topojson` for isobands in TopoJSON output). The key `default` sets
the fallback, and without it the precision is 1.0. A layer level `precision` setting overrides
these.

```
precision:
{
    default  = 0.3;
    geojson  = 5.0;
    topojson = 5.0;
}
```

### `unit_conversion` group

Defines named unit conversions that can be referenced in product JSON.  Each conversion
applies `output = input * multiplier + offset`.

```
unit_conversion:
{
    ms_to_knots:          { multiplier = 1.94384449244; }
    celsius_to_fahrenheit:{ multiplier = 1.8; offset = 32.0; }
    celsius_to_kelvin:    { offset = 273.15; }
}
```

### `wms` group

The `wms` group contains a `get_capabilities` sub-group for configuring the
`GetCapabilities` response (service metadata, contact information, supported CRS list,
supported output formats, INSPIRE extended capabilities, etc.) and a `get_legend_graphic`
sub-group for legend layout and symbol translations.  See the test configuration file for
a fully annotated example.

### Sample configuration file

Below is a minimal but complete plugin configuration file:

```
// Dali plugin configuration

url       = "/dali";
model     = "pal_skandinavia";
language  = "en";
languages = "en,fi,sv";
customer  = "default";

root = "/var/smartmet/dali";

templatedir = "/usr/share/smartmet/wms";

templates:
{
    default  = "svg";
    geojson  = "geojson";
    topojson = "topojson";
    kml      = "kml";
}

precision:
{
    default  = 0.3;
    geojson  = 5.0;
    topojson = 5.0;
}

cache:
{
    directory        = "/var/cache/smartmet/dali";
    memory_bytes     = "100M";
    filesystem_bytes = "500M";
}

max_image_size = 20971520;  // 20 M pixels
max_animation_frames = 400;
max_animation_memory_bytes = "512M";

unit_conversion:
{
    ms_to_knots:           { multiplier = 1.94384449244; }
    celsius_to_fahrenheit: { multiplier = 1.8; offset = 32.0; }
    celsius_to_kelvin:     { offset = 273.15; }
}

// WMS endpoint settings
wms:
{
    url        = "/wms";
    root       = "/var/smartmet/wms";
    max_layers = 10;
    quiet      = false;

    get_capabilities:
    {
        version         = "1.3.0";
        disable_updates = false;
        expiration_time = 60;
        // Maximum length of a NAMESPACE=/regex/ value, 0 (default) = long enough to list all layers
        max_namespace_length = 0;

        service:
        {
            title = "SmartMet Web Map Service";
        };

        capability:
        {
            request:
            {
                getcapabilities: { format = ["text/xml"]; dcptype: ({ http: { get: { online_resource = "https://example.com/wms"; }; }; }); };
                getmap:          { format = ["image/png", "image/svg+xml"]; dcptype: ({ http: { get: { online_resource = "https://example.com/wms"; }; }; }); };
            };
            exception = ["XML", "INIMAGE", "BLANK"];
            master_layer: { title = "SmartMet WMS"; queryable = 0; opaque = 1; };
        };
    };
};

// SVG attribute white-lists (abbreviated; full lists in the standard configuration)
regular_attributes      = ["id", "class", "width", "height", "viewBox", "transform", /* ... */];
presentation_attributes = ["fill", "stroke", "stroke-width", "opacity", "font-size", /* ... */];
```


---


---

# Examples

The following pages document the test suite outputs, demonstrating the rendering capabilities of each API endpoint.  Map-projection examples are kept in a single separate document since map rendering is a supporting capability shared across all APIs rather than their primary purpose.

| Document | Contents |
|----------|----------|
| [Map Projections](examples/maps.md) | All PROJ-supported projections tested via the `/dali` `map` product |
| [Dali Examples](examples/dali.md) | All `/dali` endpoint test cases: output formats, isobands, isolabels, symbols, wind, METAR, Hovmoeller, fire weather, world projections, and more |
| [WMS Examples](examples/wms.md) | `/wms` GetMap, GetCapabilities, GetFeatureInfo, and GetLegendGraphic test cases |
| [WMTS Examples](examples/wmts.md) | `/wmts` GetCapabilities, GetTile (isoband and temperature numbers) |
| [OGC Tiles Examples](examples/tiles.md) | `/tiles` GetCollections and GetTile test cases |
