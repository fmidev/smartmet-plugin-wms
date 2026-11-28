# Press layers and the `press` block

Reference of the press (newspaper page) additions to the Dali renderer, exactly as implemented on
branch `dalipress`. It is the schema source for the Press workspace of the editor and for the
`qdpress` converter. Where this text and the code disagree, the code is right; please report it.

Contents: [conventions](#1-conventions) -
[plugin configuration](#2-plugin-configuration) -
[the `press` block](#3-the-press-block) -
[`table`](#4-layer-table) - [`timetext`](#5-layer-timetext) -
[`textblock`](#6-layer-textblock) - [`image`](#7-layer-image) -
[`tag` array and groups](#8-tag-layer-tags-array-and-groups) - [`group`](#83-group-layer-press-containers) -
[blocks and superblocks](#84-blocks-and-superblocks-common-rules) -
[`repeat`](#89-repeat-copies-over-times-and-positions) -
[semantics](#9-semantics) - [conditions](#96-conditions) -
[not yet supported](#10-not-yet-supported) -
[editor support](#11-editor-support) - [`pointgrid`](#12-layer-pointgrid) -
[`extreme`](#13-layer-extreme) - [`centres`](#14-layer-centres) - [`chart`](#15-layer-chart) -
[editor metadata `template`](#16-editor-metadata-template)

## 1. Conventions

- Press products are ordinary Dali product JSON files. They are served only through the Dali
  interface (not WMS, tiles or WMTS: a product with a `press` block is rejected there).
- All coordinates, sizes and offsets are SVG user units (pixels of the product's `projection`
  `xsize`/`ysize`) relative to the parent: the page for a top level layer, the group origin inside a
  `tag: "g"` group. The y axis points down. `x`,`y` of text-like layers is the SVG text anchor
  position (baseline start, see CSS `text-anchor`), of `image` the top-left corner, of `table`
  the top-left corner of the table including headers.
- Type names: `number` is any JSON number, `int` is a JSON integer, `string`, `bool`, `object`,
  `array`. "Required" means the layer throws at init if the key is missing. "Throws" means the
  product request fails with that error; there is no silent fallback unless stated.
- Layer selection: `"layer_type": "table" | "pointgrid" | "extreme" | "centres" | "chart" |
  "timetext" | "textblock" | "image"` (a layer without `layer_type` is a `tag` layer). The eight
  types throw `Press layer '<type>' requires press.enabled` unless the plugin is configured with
  `press.enabled = true`.
- Generic layer keys inherited from `Layer`/`Properties` and available on all eight layers (not
  described here): `qid`, `css` (style sheet path), `attributes` (SVG attributes, see below),
  `language`, `producer`, `origintime`, `time`, `time_offset`, `tz`, `visible`, `enable`,
  `disable`, `minresolution`, `maxresolution`, `source` (data source; `textblock` reuses the name,
  see there) and the other Dali layer properties. Layer-level `language` selects the text language
  (default: the product `language`, then the plugin's default language); layer-level `producer`
  selects the querydata of `table`, `pointgrid`, `extreme`, `centres`, of `timetext` kind
  `origintime` and the default producer of the `chart` series;
  `time`/`time_offset` give the valid time all press time logic starts from. Precedence: the
  request `time`, then a `time` in the product, view or layer, then (only for a product with a
  `press` block) the default product time: the run time (request `runtime`, else the wall clock
  captured once per request) truncated to the full hour. A product without a `press` block and
  without a time still throws `Time has not been set for all layers`. The default is part of the
  product hash, so a page changes hourly.
- `attributes` is the usual Dali attribute object (`{"font-size": "10px", "class": "x", ...}`). On
  `table`, `pointgrid`, `centres`, `chart`, `extreme`, `textblock` and `timetext` the attributes go
  to the enclosing element (`<g>` resp. `<text>`), so SVG presentation attributes and CSS classes
  are inherited by the content. On `image` they go to the `<use>`.
- A layer with a non-empty `qid` gets `id="<qid>"` on its group (`table`, `pointgrid`,
  `centres`, `chart`, `textblock`), `<text>` (`extreme`) or `<use>` (`image`) unless `attributes.id`
  is given.
  `timetext` does not add an `id`.
- Output is SVG text; numbers in coordinates are printed with at most two decimals (except the
  `image` transform, which prints full precision).
- Within `table`, `times`, `geometry`, headers, `stripes`, `grid`, `locations[]`, `cells[]`,
  `missing`, `classes[]`, `aggregate` an unknown key throws `Table layer: unknown setting '<key>' in
  <context>`. `press` rejects unknown keys too. The layer-level keys of `timetext`, `textblock`, `image`
  and of `tags[]` entries are not checked for unknown names.

## 2. Plugin configuration

libconfig keys of the WMS plugin configuration (`Config.cpp`).

| Key | Type | Default | Meaning / validation |
|---|---|---|---|
| `press.enabled` | bool | `false` | Master switch. When false a product with a `press` block, and any press layer, throws. |
| `press.texts.<name>` | group | none | Named server side text for `textblock.source`. Must be a group with a non-empty `path`, otherwise the configuration fails to load. |
| `press.texts.<name>.path` | string | required | File path. A relative path is resolved against the directory of the plugin configuration file. |
| `press.texts.<name>.encoding` | string | `""` | Must be `"UTF-8"` or `"ISO-8859-1"`; the empty default is invalid, so it is effectively required. ISO-8859-1 is converted to UTF-8 when read. |

Example (from the test configuration):

```
press:
{
   enabled = true;
   texts:
   {
      forecast = { path = "../dali/texts/forecast_fi.txt"; encoding = "ISO-8859-1"; };
   };
}
```

The text file is read on every render. If it is unreadable the textblock is dropped and a warning
is logged. The file size and modification time are part of the cache key.

## 3. The `press` block

Top level key of the product JSON. Its presence makes the product a press product. All keys are
optional; an empty object `{}` is valid. An unknown key throws `Press does not have a setting named
'<key>'`. The product-level hash includes all values.

**Press file paths.** The files a press product names by a path or name, `palette`, `icc_profile`,
`settings` and a `names` file here, the multisymbol `table` (4.8) and the area presets, symbol-set
mappings and superblock definitions of the blocks (8.4), are relative to the customer directory
`<root>/customers/<customer>/`. If the customer has no such file, the same relative path in the
shared resources `<root>/resources/` is used, like the other Dali files (symbols, CSS, `json:`
includes): for example `"area": "finland"` reads `customers/<customer>/areas/finland.json`, else
`resources/areas/finland.json`. Errors about a file missing in both name the customer path.

| Key | Type | Default | Allowed / validation | Effect |
|---|---|---|---|---|
| `colour_mode` | string | `"rgb"` | `"rgb"` or `"cmyk"`, else throws | `"cmyk"` converts PDF output (`type: pdf`) to DeviceCMYK. Other output types are unaffected. Throws at render if the server was built without CMYK PDF support. |
| `palette` | string | `""` (none) | Path relative to the customer directory; absolute paths and `..` throw (checked for every output type) | CMYK palette JSON: an object whose keys are `"#rrggbb"` (case insensitive, unique) and values are arrays of four numbers 0-100 (C,M,Y,K). Palette colours are used as given; other colours go through the ICC profile. Read only for CMYK PDF. |
| `icc_profile` | string | `""` (server default CMYK profile) | Path relative to the customer directory, same path rules; must be a CMYK profile | ICC profile for the colours not in the palette. |
| `zero_sign` | bool | `true` | | Default of the number format `zero_sign`: print the sign of zero. Also decides the sign of a label value rounded to zero in the number, isoline label (isolabel) and wind rose labels of the product (the Label structure of `reference.md`): `true` prints `-0` (or `minusprefix` + `0`) for a negative value that rounds to zero, as qdpress; `false`, and a product without a `press` block, print no sign. |
| `compat` | string | `"none"` | `"none"` or `"qdpress"`, else throws | `"qdpress"` makes the default table local time mode `legacy` (see 9.1). |
| `tz` | string | `"UTC"` | Time zone name known to the time zone database (checked when used) | The product time zone: defines the product day, the `product` local time mode and the zone of a `timetext` without its own `tz`. A product or view level `tz` (the Dali property) does not change it. |
| `decimal_separator` | string | `"."` | any string | Default of the number format `decimal_separator`. |
| `page` | object | none | See 3.1; unknown keys throw | Print page: trim size, bleed and optional crop marks. |
| `settings` | string | none | Path relative to the customer directory, same path rules as `palette` (checked for every output type) | The customer switches file read by layer and view conditions, see 9.6. A missing file means empty settings. |
| `names` | object or string | none | An object `{ "<language tag>": { ... } }`, or a path relative to the customer directory (same path rules as `palette`, checked for every output type) of a JSON file holding that object. Per language tag the optional keys `weekdays`, `weekdays_abbr` (7 strings, Monday first), `months`, `months_abbr`, `months_in_date` (12 strings); an unknown key, a non-array, a wrong length or a non-string throws, as does an invalid language tag, an empty path or any other type. | House-style names that replace the built-in or ICU names of the time tokens `%A`, `%a`, `%B`, `%b` and `%#B` (9.4) for that language, one list at a time (a list that is not given keeps the built-in or ICU names). The tag is looked up with the fallback of 9.4 (`sv-FI` finds `sv`). Not used by `%{...}`. A file is read once per request and its path, modification time and size are part of the product hash (a missing file throws). Nothing ships with it; the converter writes `en.weekdays_abbr` (`Mo` ... `Su`, the qdpress two letter English weekdays) in the products that use them. |
| `number_locale` | bool | `false` | `true` or `false`, else throws | Default of the number format `locale` (9.3): numbers of all cells use the decimal separator, minus sign and digits of the layer language. |
| `preview` | object | none | Only the key `min_stroke_width`, a number above 0 and at most 100; anything else throws | Screen previews, see 3.2. The hash includes it only when set. |

Which keys reach the layers: `zero_sign`, `decimal_separator` and `number_locale` as defaults of the number
format of `table` cells, and `zero_sign` also by the labels of `number`, `isolabel` and `windrose` layers; `names` by every layer that formats times; `tz` and `compat` by `table` and `timetext`; `colour_mode`, `palette` and
`icc_profile` only the PDF conversion; `preview` only the svg and png responses; `settings` and `tz` by conditions (9.6). A press layer in a
product without a `press` block uses the defaults in the table above.

Minimal example (`press_cmyk.json`):

```json
"press": { "colour_mode": "cmyk", "palette": "palettes/press_test.json" }
```

and (`press_table_symbols.json`): `"press": { "tz": "Europe/Helsinki" }`.

### 3.1 `press.page`

```json
"press": { "page": { "width": 148, "height": 210, "unit": "mm", "bleed": 3, "crop_marks": true } }
```

| Key | Type | Default | Validation | Effect |
|---|---|---|---|---|
| `width`, `height` | number | required | greater than 0 | Trim (finished page) size in `unit`. |
| `unit` | string | `"mm"` | `"mm"` or `"pt"`, else throws | Unit of `width`, `height` and `bleed`. 1 mm = 72 / 25.4 pt. |
| `bleed` | number | `0` | not negative | Bleed on every side of the trim, in `unit`. |
| `crop_marks` | bool | `false` | | Draw crop marks, see below. |

The SVG root is `trim + 2 x bleed` points wide and high. `width`, `height` and `viewBox="0 0 W H"`
of the root carry the exact point values (4 decimals), so the PDF page is exactly that size
(A5 with 3 mm bleed: MediaBox `[0 0 436.5354 612.2835]`). The Dali integer `width`/`height` of
the product are the sizes rounded up. A product with `press.page` must not set the product level
`width` or `height` (throws); the page decides the size, and the top level `projection` `xsize` and
`ysize` are not used for it.

Layer coordinates are page points measured from the top left corner of the trim: the generator
wraps all views in `<g transform="translate(bleed,bleed)">`, so a layer at 0,0 is at the trim
corner and negative coordinates draw into the bleed. The wrapper and the crop marks are emitted by
the SVG template, not as layers: they have no `data-qid` and do not change the qid of any layer.

Crop marks are eight `<line>` elements, stroke `black`, `stroke-width` 0.25 pt, each 3 mm long,
starting 1 mm outside a trim corner and running outwards along the trim edge lines (a horizontal
and a vertical line per corner). They are written last, after the page group, in root coordinates.
They need bleed: the marks reach 4 mm from the trim, so with a bleed smaller than 4 mm they are
clipped by the page edge (acceptable, not an error). The page settings are part of the product
hash. Without `press.page` the output is unchanged.

Only PDF output (`type=pdf`) has the exact page size. `type=ps` (EPS) is produced by the shared
SVG converter and still gives a page rounded to whole points.

### 3.2 `press.preview.min_stroke_width`

```json
"press": { "preview": { "min_stroke_width": 0.75 } }
```

Opt-in minimum stroke width of the screen outputs. Converted EPS artwork has hairlines: the
finland-mask outline is a 0.5 pt stroke (5 x the 0.1 matrix of the cairo symbol) drawn at the image
scale 0.73, 0.37 px. Ghostscript draws every stroke at least one device pixel wide, browsers and
librsvg fade such a line to almost nothing, so in a preview the Finnish border looks missing.
With the setting the `svg` (also `image/svg+xml`) and `png` responses get every effective stroke
width below the minimum raised to it. Only `svg` and `png` are affected: `pdf`, `ps`, `webp` and
the other raster and vector formats are never changed (the pdf or webp of a product with the
setting is the one without it). Without the setting nothing changes.

The value is in product pixels: the root user units of the SVG (the `xsize`/`ysize` pixels of a
product, the points of a `press.page`), which are CSS pixels of an svg shown at 100 % and the
pixels of the png; at 2x zoom 0.75 is 1.5 device pixels. The converter writes `0.75`.

How (`press/MinStroke.cpp`, applied to the finished SVG document, after the cache):

- The elements of the document are parsed (comments, CDATA and processing instructions are kept
  as they are) and the rendered tree is walked from the root. The content of `defs`, `symbol`,
  `clipPath`, `mask`, `marker`, `pattern`, gradients and filters is visited only through a `use`
  (with the use's transform, the symbol `viewBox` scale of the use `width`/`height`, and the
  inheritance of the use), so a converted EPS symbol inlined once and used by image and symbol
  layers is measured at every use site.
- The scale at an element is the smaller singular value (the thinnest direction) of the product
  of the root `viewBox` scale and the `transform` attributes of the element and its ancestors,
  including the element's own transform (a stroke is drawn in the coordinates of its element, as
  the `matrix(0.1 0 0 -0.1 ...)` of the cairo symbol paths). A `vector-effect: non-scaling-stroke`
  uses the root scale.
- The stroke-width in effect at a drawn element (`path`, `rect`, `circle`, `ellipse`, `line`,
  `polyline`, `polygon`, `text`, `tspan`, `textPath`) is the first of: its `style` attribute, the
  most specific (then last) matching rule of the `<style>` sheets (selectors `tag`, `.class`,
  `#id`, `tag.class`; of a complex selector the last compound), its `stroke-width` attribute, else
  the one inherited from the parent. This covers the layer `attributes` (a style on the layer
  group of isolines and isobands, attributes of `tag` rects) and the CSS classes.
- Every declaration gets the smallest scale of the drawn elements it applies to. When its width
  (a number, optionally `px`) times that scale is below the minimum, the declaration is rewritten
  to `minimum / scale` (6 significant digits). A shape with a `stroke` but no width anywhere (the
  default 1) gets a `stroke-width` attribute when 1 x scale is below the minimum.
- Zero widths stay zero; other units (`%`, `em`, `mm`), `inherit` and the like stay; a declaration
  that applies to no drawn element stays. A raised width of an element whose stroke is `none`
  draws nothing, so fills are not affected.
- A declaration used at several scales (one symbol drawn at two sizes) is raised for the smallest
  one: the larger copies may get a stroke wider than the minimum.
- A `use` of its own ancestor (a reference cycle, which SVG does not draw) is skipped. The walk
  has a budget of 20 visits per element of the document (at least 10^6); a document whose uses
  fan out beyond it (8 uses of a group of 8 uses, many levels deep) is returned unchanged, with a
  warning logged once.

Tests `press_min_stroke_on` (svg: 0.3 -> 0.75, a 1 stroke in a group scaled by 0.5 -> 1.5, a 2
stroke unchanged), `press_min_stroke_on_png`, `press_min_stroke_off` (no setting: unchanged),
`press_min_stroke_on_pdf` (equal to `press_min_stroke_off_pdf` in every stream, apart from the
cairo creation date), unit test `test_press_minstroke` (also a self-referencing use and 16 levels
of 8-fold fan-out).

## 4. Layer `table`

Replaces qdpress `#Segment` / `#Parameters` tables. One layer renders the whole table: headers,
stripes, grid lines and all cells, as a single `<g>`. Rows are locations and columns are times,
unless `geometry.transpose` is true. Requires querydata (`producer`) when `cells` has other than
`name` and `time` cells.

### 4.1 Layer keys

| Key | Type | Default | Validation |
|---|---|---|---|
| `x` | number | `0` | Left edge of the table. |
| `y` | number | `0` | Top edge of the table. |
| `locations` | array of object | required | Non-empty array, see 4.2. |
| `times` | object | required | See 4.3. |
| `geometry` | object | required | See 4.4. |
| `row_header` | object | none | See 4.5; omitted = class empty, offsets 0. |
| `column_header` | object | none | See 4.5. |
| `stripes` | object | none | See 4.6. |
| `grid` | object | none | See 4.7. |
| `cells` | array of object | `[]` | Each entry see 4.8. Several cells in one array overlap in the same table cell and are placed with their own `dx`,`dy`. |

A table without `cells` renders only headers, stripes and grid and needs no data.

### 4.2 `locations[]`

| Key | Type | Default | Validation |
|---|---|---|---|
| `name` | string | `""` | The row/column header text when there is no display name for the language. |
| `display` | object | none | `{ "<language>": "<text>" }`, values must be strings. The language is the layer language, looked up with the tag fallback of 9.4 (`sv-FI` finds `sv`). Used by the headers and by `name` cells. |
| `longitude` | number | required | Throws `... needs coordinates` if missing. |
| `latitude` | number | required | |
| `tz` | string | none | Time zone name. For `localtime: "station"` a missing `tz` is looked up from the coordinates at init. |
| `fmisid` | int | none | `chart` only: the observation station of the observation series (15.1); any other layer throws on it as an unknown key. |
| `dx` | number | `0` | Not a number throws. Added to the x of the whole row of the location (its column with `transpose`): cells, the location header and the stripe of the row. Keeps an irregular station block (qdpress station lists with their own positions) one table. Not allowed in `pointgrid`, `extreme` or `chart` locations (unknown key throws). |
| `dy` | number | `0` | As `dx` for y. |

The data is read at the nearest point (point data) or interpolated (gridded data) at the location.
A location outside the data gives missing cells (`missing` rendering).

### 4.3 `times`

| Key | Type | Default | Validation |
|---|---|---|---|
| `days` | array of int | required | Non-empty, integers only. Day offsets from the product day; one column per entry, in the given order. Negative offsets allowed. |
| `hour` | int | `12` | 0-23, else throws. Wall clock hour of the cell time in the local time mode, the same for every column. |
| `hours` | array of int | none | One hour 0-23 per entry of `days` (same length), else throws; together with `hour` throws. Column `j` is the product day + `days[j]` at `hours[j]` in the local time mode, so one table can have sub-daily columns (e.g. `"days": [0, 0, 1, 1], "hours": [12, 18, 0, 6]`). The time headers and the cell times use `hours[j]`. |
| `localtime` | string | by `press.compat`: `"product"`, or `"legacy"` for `compat: "qdpress"` | `"utc"`, `"product"`, `"station"` or `"legacy"`, else throws. See 9.1. |

### 4.4 `geometry`

| Key | Type | Default | Validation |
|---|---|---|---|
| `row_height` | number | required | Must be > 0, else throws. |
| `column_width` | number | required | Must be > 0, else throws. |
| `header_column_width` | number | `0` | Width of the left header column (0 = none). Not range checked. |
| `header_row_height` | number | `0` | Height of the top header row (0 = none). Not range checked. |
| `transpose` | bool | `false` | Rows = times and columns = locations when true. |

Cell `(location i, time j)` has top-left `(x + header_column_width + col * column_width,
y + header_row_height + row * row_height)` with `(row,col) = (i,j)`, or `(j,i)` if transposed.
Cell `dx`,`dy` and header `dx`,`dy` are added to the rectangle's top-left to give the text/symbol
position. The location header of row `i` is at `(x, y + header_row_height + i * row_height)`; the
time header of column `j` at `(x + header_column_width + j * column_width, y)`. The `dx`,`dy` of
location `i` (4.2) are added to its cells, its location header and (not transposed) the stripe of
its row; time headers and grid lines do not move.

### 4.5 `row_header`, `column_header`

When not transposed `row_header` holds the location names and `column_header` the times; when
transposed they swap roles (rows are then times, columns locations). Either block may be given
even when the matching header size is 0 (the text is then still emitted).

| Key | Type | Default | Validation |
|---|---|---|---|
| `class` | string | `""` | CSS class of the header texts. |
| `dx` | number | `0` | Offset from the header rectangle's top-left. |
| `dy` | number | `0` | Text baseline offset. |
| `format` | string | `"%a"` | Time format (9.4); used only by the block that shows times, ignored on the location block. Invalid format throws at render. |
| `draw` | bool | `true` | Not a boolean throws. `false`: the block emits no header texts at all (the header size in `geometry` still applies). |
| `tz` | string | none | Only on the block that shows times (on the location block throws). A time zone name (unknown throws at init), or `"legacy"`: the qdpress station local time, see below. Empty throws. |
| `tz_location` | int | `0` | Only on the block that shows times (on the location block throws). Index into `locations` (out of range or negative throws): the location whose cell times the headers show and whose coordinates `"legacy"` uses. Without `tz` it has no effect. |

Without `tz` all time headers show the wall clock time of column `j` in the product time zone (UTC
when `localtime` is `utc`), always computed for the first location. In `station` mode the header
is therefore still in the product time zone.

With `tz` a time header shows the cell time (UTC instant, by `localtime`) of column `j` at location
`tz_location` in that zone; the cell times themselves do not change. `"legacy"` reproduces qdpress
`#TimeText` in a segment (NFmiTimeParamRect, NFmiStationPoint::LocalTime) for that location: inside
the qdpress Finland box (longitude 19.1-31.6 and latitude 59.5-70.15, both exclusive) Finnish time
(`Europe/Helsinki`, daylight saving time of the instant); elsewhere UTC + the legacy longitude
offset of 9.1 (daylight saving flag of the product day). The qdpress WMO number table is not
reproduced: give the zone name instead. The same rule holds for a transposed table (the times are
then the row headers). qdpress evaluates the time text at the station being drawn, the first one
for a header row; `tz_location` selects another.

### 4.6 `stripes`

| Key | Type | Default | Validation |
|---|---|---|---|
| `every` | number (int) | `0` | Row index `r` is striped when `every > 0`, `r >= offset` and `(r - offset) % every == 0`. 0 or negative: no stripes. |
| `offset` | number (int) | `0` | First striped row. |
| `class` | string | `""` | CSS class of the `<rect>`s (full table width, row height, header row excluded). Fill and colour come from CSS. Without a class the stripes get `fill="#e6eef5"` (SVG would otherwise fill them black). Moved by the location `dx`,`dy` of the row when not transposed. |

### 4.7 `grid`

| Key | Type | Default | Validation |
|---|---|---|---|
| `vertical` | bool | `false` | `<line>` between adjacent columns, and at the header edge when `header_column_width > 0`. Spans the table height. |
| `horizontal` | bool | `false` | Lines between rows, and under the column header when `header_row_height > 0`. |
| `class` | string | `""` | CSS class of the lines. Without a class the lines get `stroke="#808080" stroke-width="0.5" fill="none"` (SVG would otherwise draw nothing). |

### 4.8 `cells[]`

Every cell definition is evaluated for every location and time. Common keys:

| Key | Type | Default | Validation |
|---|---|---|---|
| `type` | string | `"number"` | `"number"`, `"symbol"`, `"text"`, `"multisymbol"`, `"name"`, `"time"` or `"constant"`, else throws. Selects the allowed key set. `multisymbol`, `name`, `time` and `constant` cells have their own key sets, see below. |
| `parameter` | string | required | Querydata parameter name (e.g. `Temperature`, `WeatherSymbol3`); malformed names throw at init; a parameter that is not in the data throws at render (`parameter not available in the data`), except `SolarElevation`, see below. |
| `class` | string | `""` | Base CSS class; the value class of `classes[]` is appended after a space. |
| `dx`, `dy` | number | `0` | Offset of the text (`number`) or of the symbol origin (`symbol`) from the cell's top-left. |
| `classes` | array | `[]` | Value dependent classes, see below. |
| `missing` | object | none | `{ "text": string, "class": string }`, both optional, unknown keys throw. |
| `aggregate` | object | none | See 9.2. Absent: the value at the cell time (momentary). |
| `factor` | number | `1` | Allowed in `number`, `symbol`, `text` and `multisymbol` cells (not in `name`, `time`, `constant`). Replaces qdpress `ValueFactor`: the value is multiplied by it right after it is read (and aggregated), before the number format, `classes[]`, the symbol selection and the text rules. A missing value stays missing. Must be a finite non-zero number, else throws. See below. |
| `active_rows` | array of int | none | The cell is drawn only in these table rows (0-based, rows as drawn: the locations, or the times with `transpose`). Non-empty array of integers >= 0, else throws. Absent: every row. In a `pointgrid` the location indexes. Replaces qdpress `StationTableActive`/`TimeTableActive`; the converter enumerates their start/step/stop. |
| `active_columns` | array of int | none | As `active_rows` for the columns (the times, or the locations with `transpose`). Not allowed in a `pointgrid` (throws). A cell must be active in both its row and its column. |

`active_rows` and `active_columns` are accepted by every cell type, including `multisymbol`,
`name` and `time`.

`SolarElevation` (a `number`, `symbol` or `text` cell parameter, or a `multisymbol` parameter) is
computed when the data does not have it, as qdpress always does (`NFmiParamRect::SunElevation`):
the sun elevation in degrees (`NFmiLocation::ElevationAngle`) at the data point of the location
and the cell time. It is a momentary value: an `aggregate` block is ignored for it, as qdpress
ignores the integration. Data that has the parameter is read as usual.

`factor` (qdpress `ValueFactor`, e.g. `1.944` for m/s to knots) is applied in the cell evaluation after
the time `aggregate` (qdpress ReadCurrentValue: `value = value * ValueFactor` after the integration)
and only to a non-missing value. The `rotate` direction of a symbol cell is a separate parameter and
is never multiplied. In a `multisymbol` cell it multiplies every parameter value (as qdpress, where
every `MultiParams` value goes through the same reading), so `rules[]` ranges and `table` rules see the
scaled values; a missing FogIntensity or ProbabilityThunderstorm is replaced by 0 after the scaling
(a missing value is not scaled). `SolarElevation` is also multiplied: qdpress computes it in the same
reading step, which the factor follows. The night variant of a multisymbol cell uses the real sun
elevation, not the scaled value. The factor is part of the product hash only when it is not 1, so
products without it keep their hashes. Test product `press_table_factor`.

`number` cells additionally: `format` (object, see 9.3; default is the page defaults, precision
0). `symbol` cells additionally:

| Key | Type | Default | Validation |
|---|---|---|---|
| `symbols` | array | required | Non-empty. Each entry is an attribute selection as in the `symbol` layer: `value` (exact match) or `lolimit` (inclusive) / `hilimit` (exclusive), `symbol` (symbol name in the customer symbol directory), `attributes`, `translation`, `qid`; unknown keys throw. The first matching entry wins. An entry with neither `value` nor limits matches every value (catch-all). An entry with `value` together with limits throws when it is matched, at render time, not at init. A value without a matching entry or without `symbol` draws nothing. A missing value never matches limit based entries. |
| `scale` | number | `1` | Multiplied with `symbols[].attributes.scale` (which is consumed) and written as `scale(s)` after `translate(x,y)` of the `<use>` transform. |
| `rotate` | object | none | Rotates the symbol by a direction parameter, see below. |
| `missing_symbol` | string | none | Symbol drawn instead of the missing text when the cell value is missing (as the multisymbol key). Must be a non-empty string, else throws. Class: `class` + `missing.class`; never rotated; `scale` applies. Also in a `pointgrid`. |

#### `rotate` (symbol cells)

Unknown keys throw.

| Key | Type | Default | Description |
|---|---|---|---|
| `parameter` | string | required | Direction parameter, e.g. `WindDirection`. Throws if empty. |
| `offset` | number | `0` | Degrees added to the direction. |
| `north` | string | `"grid"` | `"grid"`: the direction is drawn as is (relative to the page up). `"true"`: the direction is from true north; the grid north convergence of the layer projection at the location (its `place` longitude/latitude, else the data point) is added, computed as in the `arrow` layer (`Fmi::OGR::gridNorth`). Pointgrid only: a table throws (`rotate 'north' 'true' needs a map (pointgrid)`). Other values throw. |

The symbol is rotated by `direction + offset` degrees clockwise around its anchor (the transform
is `translate(x,y) rotate(a) scale(s)`, the angle in the shortest decimal form; `rotate(a)` is
left out without a `rotate` block, so such outputs do not change). The direction is the momentary
value of the parameter at the cell time and location (the `aggregate` block applies only to the
cell `parameter`), read from the same producer. With `north: "true"` on a polar stereographic
projection whose `lon_0` is the qdpress `VerticalLongitude`, the angle is `direction - longitude +
lon_0 + offset`, the qdpress correction of rotating symbols (`NFmiRotatingParamRect::AdjustToMap`);
on other projections the true convergence of that projection. A missing direction draws no symbol (a missing
cell value still draws the missing text, or the `missing_symbol`). The wind speed under the calm limit is handled by the
`symbols` mapping of the cell `parameter`: use a second symbol cell without `rotate`.

A `symbol` cell does not accept `format`; a `number` cell does not accept `symbols`/`scale` (unknown
key throws).

`text` cells map the value to a text by ranges (e.g. wind direction letters). Additional keys
(`format`, `symbols` and `scale` are not accepted, unknown keys throw):

| Key | Type | Default | Validation |
|---|---|---|---|
| `texts` | array | required | Non-empty, else throws. Entries are described below. The first matching entry wins. |
| `circular` | number | none | Period of the value, e.g. `360` for directions; must be positive, else throws. The value (and a `value` of an entry) is normalised into [0, circular) before matching, and an entry with `lolimit` > `hilimit` wraps around (matches v >= lolimit or v < hilimit). Without `circular` a `lolimit` > `hilimit` throws at init. |

#### `texts[]`

| Key | Type | Default | Description |
|---|---|---|---|
| `value` | number | none | Exact match. Together with `lolimit`/`hilimit` throws at init. |
| `lolimit` | number | none | Matches if value >= lolimit (inclusive). |
| `hilimit` | number | none | Matches if value < hilimit (exclusive). |
| `text` | string or object | required | The output text. A string is used in every language; an object maps languages to texts, resolved as in other Dali texts, with the tag fallback of 9.4: the layer `language` (`sv-FI` finds `sv`), then the plugin default language, then `default`; if none exists rendering throws. Anything else throws at init. The text is XML-escaped. |
| `class` | string | `""` | CSS class appended after the cell `class` and the matching `classes[]` class. |

An entry with neither `value` nor limits matches every value (catch-all). A value that no entry
matches draws nothing (an empty cell). A missing value draws the missing text/class as in the other
cell types. Unknown keys throw.

`classes[]` entries (all keys optional, unknown keys throw, `class` is the output):

| Key | Type | Meaning |
|---|---|---|
| `lolimit` | number | Matches if value >= lolimit. |
| `hilimit` | number | Matches if value < hilimit. |
| `negative` | bool | Matches if the printed text carries a minus sign (`true`) or not (`false`), after rounding and the `zero_sign` rule. |
| `class` | string | CSS class returned. |

An entry matches when all its given conditions hold; the first matching entry is used, later ones
are ignored. Missing values use only `missing.class`; `classes` never apply to them.

Rendering of a cell: `number` -> `<text class="<class> <value class>" x y>formatted</text>`;
`symbol` -> `<use class=... xlink:href="#<symbol>" transform="translate(x,y)[ rotate(a)][ scale(s)]"/>` and
the symbol is included once in the document defs. A missing value (or no data at the location or
time) renders as `<text class="<class> <missing.class>">` with the format's missing text
(`missing.text`, else `format.missing`, default `"-"`) for both cell types.

`multisymbol` cells choose a symbol from several parameters by a decision table (qdpress
`MultiMapping`/`MoniMuunnos` with `MultiParams`/`MoniParametrit`). They have their own key set
(unknown keys throw; `parameter`, `symbols`, `classes`, `missing` and `format` are not accepted):

| Key | Type | Default | Validation |
|---|---|---|---|
| `type` | string | required | `"multisymbol"`. |
| `parameters` | array of string | required | Non-empty array of querydata parameter names, else throws; malformed names throw at init, a parameter not in the data throws at render. The values are momentary at the cell time unless `aggregate` is given. |
| `aggregate` | object or array | none | The time aggregation (9.2) of the parameter values, as qdpress integrates every parameter of a `MultiParams` symbol over the period of the cell (`Mean = -1 +1`, `Max = ...`). An object applies to every parameter; an array has one entry per parameter (count mismatch throws), each an aggregate object or `null` (that parameter momentary). The window, `allow_missing`, `temp_not_mean` and the wind rule of 9.2 apply to each parameter separately; the symbol is chosen by the aggregated values. A missing FogIntensity or ProbabilityThunderstorm is still replaced by 0 after the aggregation, `SolarElevation` is momentary, and the night variant uses the sun elevation at the cell time. |
| `rules` | array | none | The decision table inline, see `rules[]`. Exactly one of `rules` and `table` must be given, else throws. |
| `table` | string | none | Name of a shared rules file `mappings/<table>.json` in the customer directory, else in the resources (3) (subdirectories allowed; empty, absolute or `..` names throw at init). The file is read at render (cached by path, modification time and size); a missing or invalid file throws naming the path. |
| `class` | string | `""` | CSS class of the `<use>`. |
| `dx`, `dy` | number | `0` | Offset of the symbol origin from the cell's top-left (table) or the point (pointgrid). |
| `scale` | number | `1` | As for symbol cells. |
| `rotate` | object | none | As for symbol cells: rotated by the direction parameter, no symbol without a direction. |
| `missing_symbol` | string | none | Symbol drawn when no rule matches and a missing value was met while checking the rules (qdpress `Missing`), see below. Must be a non-empty string, else throws. |
| `night` | object | none | Night variants of the rule symbols, see `night`. |
| `active_rows` | array of int | none | As for the other cells (4.8). |
| `active_columns` | array of int | none | As for the other cells (4.8); not in a `pointgrid`. |

#### `night` (multisymbol cells)

Unknown keys throw. `"night": {}` uses the default suffix.

| Key | Type | Default | Description |
|---|---|---|---|
| `suffix` | string | `"_night"` | Appended to the symbol name of the matching rule. Must be a non-empty string, else throws. |

When the matching rule has a symbol, the symbol name plus `suffix` exists in the customer symbols
(or inline) and the sun elevation at the location (the data point) and the cell time is below
-0.83 degrees, the night variant is drawn instead. qdpress (`NFmiSymbolParamRect` with
`DayNightSymbols`) appends `_night` at the same elevation limit (`NFmiLocation::ElevationAngle`,
the same function is used here) but only to the symbols of a fixed name list; here the existence
of the night symbol decides, a symbol without a night variant is drawn as is. The missing symbol
has no night variant.

#### `rules[]` (multisymbol cells)

Unknown keys throw.

| Key | Type | Default | Validation |
|---|---|---|---|
| `when` | array | required | One entry per parameter (count mismatch throws). An entry is `[lo, hi]` or `null`. A bound is a number or a string `"$<name>"` naming a settings variable (9.6, `settings.variables`), resolved per request; an unknown variable is a render error naming it. A range with `lo > hi` (given or resolved) never matches, as in qdpress; the render logs one warning per process naming the rule, it is not an error. |
| `symbol` | string or null | required | Symbol name in the customer symbol directory. `null`: the rule matches but draws nothing (qdpress `None`). |

Matching follows qdpress `NFmiMultiParamMapping::Map` and differs from the other cell types:

- Both bounds are **inclusive**: a value matches `[lo, hi]` when `lo <= value <= hi` (the
  `symbols`, `texts` and `classes` limits elsewhere are half-open `lolimit <= v < hilimit`). The
  comparison is done in single precision like qdpress, so `0.04` matches a data value of `0.04`.
  A qdpress single value (`MoniMuunnos = 3, ...`) is written `[3, 3]`.
- `null` matches any value, also a missing one; a missing value (32700 or not finite) matches
  only `null`. qdpress replaces a missing `FogIntensity` or `ProbabilityThunderstorm` by 0, and
  so does this cell.
- The first rule whose every entry matches wins. No matching rule draws nothing, or
  `missing_symbol` if a missing value was met: as qdpress `NFmiMultiParamMapping::Map`, the
  entries of each rule are checked in order up to the first one that fails, and a missing value
  among the checked entries of any rule counts (a missing value matched by `null` too).

The rules file is an object `{ "parameters": [...], "rules": [...] }`; `parameters` is optional
and, when given, must equal the cell's `parameters` (same names, same order), else throws. The
hash of the layer includes the parameters, the table name, the file path, modification time and
size, the resolved rules (so the variable values used), the symbol files, the missing symbol, the
night suffix and which night variants exist (and their files).

Example (`press_table_multisymbol.json`, the shared file `mappings/press_weather.json`):

```json
{ "type": "multisymbol", "class": "weathersymbol", "dx": 16, "dy": 10, "scale": 0.3,
  "parameters": ["TotalCloudCover", "PrecipitationForm", "Precipitation1h"],
  "table": "press_weather" }
```

```json
{
  "parameters": ["TotalCloudCover", "PrecipitationForm", "Precipitation1h"],
  "rules": [
    { "when": [[85, 110], null, [0, "$H"]], "symbol": "weather/1_II/3" },
    { "when": [[85, 110], [1, 1], ["$H", 0.5]], "symbol": "weather/1_II/31" },
    { "when": [[85, 110], [1, 1], [0.5, 99]], "symbol": "weather/1_II/32" }
  ]
}
```

`name` cells draw the display name of the location (`locations[].display` in the layer language,
else `name`), for example station names on a map (`pointgrid`) or a name column of a table. Keys
(others throw):

| Key | Type | Default | Description |
|---|---|---|---|
| `type` | string | none | `"name"`. |
| `class` | string | `""` | CSS class of the `<text>`. |
| `dx`, `dy` | number | `0` | Offset of the text from the cell's top-left (table) or the point (pointgrid). |
| `time_suffix` | object | none | The time of the cell is appended to the name (qdpress `#StationName` with a `#SubTimeText`: `Kokkola 21.11. klo 14`). Keys `format` (required, time format tokens 9.4, include a leading space yourself), `language` and `tz` as in a `time` cell (below), and `hours` (int, default 0): hours added to the cell time (qdpress `Hour` of the sub time text differing from the segment hour); unknown keys, a missing `format`, a bad format, language or zone throw at init. |
| `active_rows` | array of int | none | As for every cell. |
| `active_columns` | array of int | none | As for every cell. |

Output: `<text class="<class>" x y>name</text>` (XML-escaped), with `time_suffix` the name followed by
the formatted time of the cell (the column time of a normal table, the row time of a transposed
one, the `at` time of a `pointgrid` location). They read no data: a layer whose
cells are all `name` (or `time`) cells needs no querydata.

```json
{ "type": "name", "class": "name", "dx": -66, "dy": 14, "active_columns": [0] }
```

`time` cells draw the time of the cell (qdpress `#Time` in a cell): the column time of a normal
table, the row time of a transposed one, the `at` time of a `pointgrid` location. This allows
several time columns (for example the same hour in two zones) in one table. Keys (others throw):

| Key | Type | Default | Description |
|---|---|---|---|
| `type` | string | none | `"time"`. |
| `class` | string | `""` | CSS class of the `<text>`. |
| `dx`, `dy` | number | `0` | Offset of the text from the cell's top-left (table) or the point (pointgrid). |
| `active_rows` | array of int | none | As for every cell. |
| `active_columns` | array of int | none | As for every cell. |
| `format` | string | `"%H:%M"` | Time format tokens (9.4); an invalid format (unknown token, bad flag, bad `%{...}`) throws at init. |
| `language` | string | the layer language | A BCP 47 language tag (9.4); a tag that does not parse or a language ICU has no data for throws at init. |
| `tz` | string | the `tz` of the table time header if it has one, else `press.tz` | A zone name (unknown throws at init) or `"legacy"`: the qdpress station local time of the cell's location, the same rule as the header `tz` (Finland box: `Europe/Helsinki`, elsewhere the longitude offset). Empty throws. |

Output: `<text class="<class>" x y>time</text>`. They read no data: a layer whose cells are all
`name` and `time` cells needs no querydata. The hash includes the time keys only for `time`
cells.

```json
{ "type": "time", "class": "time", "format": "%H.%M", "tz": "legacy", "dx": 30, "dy": 14 }
```

`constant` cells draw a fixed text for every location and time they are active in (qdpress `#Text`
inside `#Parameters`: a legend text per station). Keys (others throw):

| Key | Type | Default | Description |
|---|---|---|---|
| `type` | string | none | `"constant"`. |
| `text` | string or object | required | The text. A string is used in every language; an object maps languages to texts with the fallback of the `texts[].text` of text cells (the layer language with its tag fallback, the plugin default language, then `default`; rendering throws when none exists). The text is XML-escaped. A missing key or any other type throws at init. |
| `class` | string | `""` | CSS class of the `<text>`. |
| `dx`, `dy` | number | `0` | Offset of the text from the cell's top-left (table) or the point (pointgrid). |
| `active_rows` | array of int | none | As for every cell. |
| `active_columns` | array of int | none | As for every cell. |

Output: `<text class="<class>" x y>text</text>`. They read no data: a layer whose cells are all
`name`, `time` and `constant` cells needs no querydata.

```json
{ "type": "constant", "class": "legend", "dx": 16, "dy": 30, "text": { "fi": "Selkeää", "sv": "Klart" } }
```

### 4.9 Example

Copied from `press_table_values.json` (`layers[]` entry):

```json
{
  "qid": "taulukko", "layer_type": "table", "css": "press/table.css",
  "attributes": { "font-family": "Roboto", "font-size": "11px", "text-anchor": "end" },
  "x": 0, "y": 0,
  "locations": [
    {"name": "Helsinki", "longitude": 24.94, "latitude": 60.17,
     "display": {"sv": "Helsingfors"}, "tz": "Europe/Helsinki"},
    {"name": "Oulu", "longitude": 25.47, "latitude": 65.01}
  ],
  "times": { "days": [0, 1, 2], "hour": 12, "localtime": "utc" },
  "geometry": { "row_height": 19.3, "column_width": 33, "header_column_width": 105,
                "header_row_height": 16, "transpose": false },
  "row_header": { "class": "name", "dx": 4, "dy": 13 },
  "column_header": { "format": "%a", "class": "weekday", "dx": 16, "dy": 12 },
  "stripes": { "every": 2, "offset": 0, "class": "stripe" },
  "grid": { "vertical": true, "horizontal": false, "class": "gridline" },
  "cells": [
    { "type": "number", "parameter": "Temperature", "class": "temp", "dx": 29, "dy": 13,
      "format": { "precision": 0, "plus": "below_ten" },
      "classes": [ {"negative": true, "class": "cold"}, {"lolimit": 18.5, "class": "hot"} ],
      "missing": { "text": "-", "class": "missing" } }
  ]
}
```

A symbol cell (`press_table_symbols.json`) and an aggregate cell (`press_table_aggregate.json`):

```json
{ "type": "symbol", "parameter": "WeatherSymbol3", "class": "weathersymbol",
  "dx": 16, "dy": 10, "scale": 0.3,
  "symbols": [ { "value": 1, "symbol": "weather/1_II/1" },
               { "lolimit": 21, "hilimit": 30, "symbol": "weather/1_II/21" } ],
  "missing": { "text": "?", "class": "missing" } }

{ "type": "number", "parameter": "Temperature", "class": "min", "dx": 38, "dy": 14,
  "format": { "precision": 0 },
  "aggregate": { "function": "min", "hours": [8, 19], "backup_day": true },
  "missing": { "text": "-", "class": "missing" } }
```

## 5. Layer `timetext`

Replaces `#TimeText`, `#ComputerTime` and `#SunTime`: one localised text. Emits
`<text x y>` with the layer `attributes`.

| Key | Type | Default | Validation |
|---|---|---|---|
| `kind` | string | `"valid"` | `valid`, `now`, `origintime`, `sunrise`, `sunset`, else throws. `now` is the run time: the Dali request parameter `runtime` if given (9.6), else the wall clock. |
| `x`, `y` | number | `0`, `0` | Text position. |
| `day` | int | `0` | Day offset from the product day (`valid`, `sunrise`, `sunset`). |
| `hour` | int | `12` | 0-23 else throws. Wall clock hour in `hour_tz` (`valid` only). |
| `hour_tz` | string | `""` (the zone of the text) | Time zone name, unknown throws at init. The zone in which `hour` is given (`valid` only, ignored by the other kinds): `hour: 12, hour_tz: "UTC"` with the text in `Europe/Helsinki` and format `klo %-H` prints `klo 14` in winter and `klo 15` in summer. |
| `second` | object | none | A second time for the kind `valid` (qdpress `#SubTimeText` with its own Day and Hour: `16.11.-21.11.`), else throws. Keys `day` (int, default the layer `day`) and `hour` (0-23, default the layer `hour`), unknown keys throw; the hour is in `hour_tz` as the first time's. The tokens of `format` with the flag `2` (`%2-d`, `%2-m`, `%2Y`, `%2{MMMd}`, 9.4) show it, the other tokens the first time. A format with the flag `2` and no `second` throws at init. `second: {}` is the first time. |
| `format` | string | `"%A %-d.%-m."` | Time format (9.4). Checked at init. |
| `longitude`, `latitude` | number | `24.94`, `60.17` | Location of the sun times. Not range checked. |
| `polar` | string | `"-"` | Text when the sun does not rise or set on that local date (the fallback of `polar_day` and `polar_night`). |
| `polar_day`, `polar_night` | string or object | none (then `polar`) | The text when the sun stays above (`polar_day`, midnight sun) or below (`polar_night`) the horizon: a string, or `{ "fi": "...", "sv": "...", "default": "..." }` per language (the layer language with the tag fallback of 9.4, the plugin default language, then `default`; no match gives `polar`). Which one applies is decided by the sun at the solar noon of the date by Fmi::Astronomy (the elevation against the sunrise horizon, -0.833 degrees), so it is right in both hemispheres: Longyearbyen is `polar_night` in November and `polar_day` in June, McMurdo (78 S) the other way round. An event that exists is always printed with its time, also when it falls on another local date (Oulu at midsummer: the sunset of 21.6. is at 0:20 on 22.6. and prints as such, in the `format`; a sunrise late on the previous date likewise). The polar texts are used only when the sun truly does not rise or set: no sunrise before and no sunset after the solar noon of the date within half a day (the polar flags of Fmi::Astronomy alone are not used, they are also set for the Oulu case). |

Other keys used: layer `language` (a BCP 47 tag, 9.4; a bad tag or a language without ICU data throws at init), layer `tz`
(time zone of the text; only a `tz` key in the timetext layer itself counts, otherwise the text
is in `press.tz`; a `tz` inherited from the product or a view is ignored, as Dali defaults it to
UTC), layer `producer` (`origintime`), `time`. The cache key includes the zone of the text and
`hour_tz`.

`tz: "location"` (kinds `sunrise` and `sunset` only, other kinds throw at init) is not a zone name: the zone is the time zone of `longitude`/`latitude`, looked up from the geonames time zone polygons (the lookup of the table `localtime: "station"`, so it works for any place on Earth; a place the lookup gives no zone for throws). The date of the sun times is the calendar date of the product day plus `day` at that location, and the time is shown in that zone: Tokyo on the product day 26.11. prints Tokyo's sunrise of 26.11. in JST whatever the press zone is. Without it nothing changes; the cache key has the flag and the coordinates.

| `kind` | Text |
|---|---|
| `valid` | The time `day` days after the product day at `hour` wall clock time in `hour_tz` (default `tz`), shown in `tz`. |
| `now` | The wall clock time of the request in `tz`. `day`, `hour` ignored. Fixed when the layer is initialised, and part of the cache key. |
| `origintime` | Origin time of the producer's newest (or requested `origintime`) querydata in `tz`. Throws when there is no data. |
| `sunrise`, `sunset` | The sun event of the local date (product day + `day`) in `tz` (`"location"`: the zone of the place), at `longitude`/`latitude`. `polar_day` or `polar_night`, else `polar`, only when the sun does not rise or set (an event on another local date is printed, see `polar_day`). |

Example (`press_timetext.json`):

```json
{ "qid": "t1", "layer_type": "timetext", "x": 10, "y": 15, "kind": "valid",
  "day": 1, "hour": 12, "format": "%A %-d.%-m.", "language": "fi",
  "tz": "Europe/Helsinki", "attributes": { "font-size": "10px" } }
```

## 6. Layer `textblock`

Replaces `#Text`/`#ColumnText`: a wrapped paragraph block, either inline text or a named server
side text. Emits `<g>` with one `<text>` per line.

| Key | Type | Default | Validation |
|---|---|---|---|
| `x`, `y` | number | `0`, `0` | Position of the first line's baseline start. |
| `width` | number | `100` | Wrap width, must be > 0. |
| `line_height` | number | derived: `1.2 *` the height of "Ag" in the layer font | Must be > 0 when given. Distance between baselines. |
| `text` | string or object | none | Inline text. A string, or `{ "fi": "...", "sv": "...", "default": "..." }` per language (string values; an `attributes` key is also accepted and ignored here). Language choice, in order: the layer language (with the tag fallback of 9.4: `sv-FI` finds `sv`), the plugin's default language, then `default`; if none exists the render throws. |
| `source` | string | `""` | Name in the plugin's `press.texts`. Unknown name throws at init. |
| `prefix` | string or object | none | Text put in front of the `text` or the `source` text before it is laid out (qdpress `AddInFront`: `Bottenviken: ` before the sea area forecast). Written as `text`: a string, or an object per language with the same language rules (a missing language throws at render). Nothing is added to an empty or unreadable source text. Include the space yourself. |
| `align` | string | `"start"` | `"start"`, `"left"`, `"right"` or `"justify"`, else throws. `start` is left for left-to-right and right for right-to-left paragraphs; on the classic layout it equals `left` and `right` throws. See below. |
| `layout` | string | by script | `"classic"` or `"unicode"`, else throws. Default: `unicode` when the text contains a character whose script is not Latin, Greek, Cyrillic, Common or Inherited, or a strong right-to-left character; otherwise `classic`. See "Unicode layout". |
| `direction` | string | `"auto"` | `"auto"` (per paragraph from the first strong character), `"ltr"` or `"rtl"`, else throws. Unicode layout only: with `layout` `classic` (given, or by language) it throws. |
| `shape` | array of `[x, y]` | none | At least 3 numeric points, else throws. A polygon in layer coordinates: every line spans the polygon at its baseline instead of `x .. x + width`. With `shape`, `y` and `width` are ignored (`x` too); the first baseline is `line_height / 2` below the top (smallest y) of the polygon. See "qdpress paragraphs". |
| `hyphenate` | string | `"none"` | `"none"` or `"qdpress"`, else throws. `qdpress` breaks words that do not fit at the hyphenation points of qdpress and prints a hyphen. |
| `avoid_orphans` | bool | `false` | qdpress `AvoidOrphanSyllables`: drops the points that leave one to three letters next to a word end or punctuation. Needs `hyphenate: "qdpress"`, else throws. |
| `tolerance` | number | `0` | Must be >= 0. A line that misses at most this much width is output as it is; the next word is not hyphenated (qdpress `Tolerance`, 20 units in its base EPS). |
| `indent` | number | `0` | The first line of each paragraph starts this much later and is this much shorter (qdpress `Indent`). |

Exactly one of `text` and `source` is required; both or neither throws. Font family and size come
from the layer `attributes` (`font-family`, `font-size`, `font-style`, `font-weight`), as the wrap
width is measured with that font. The size may be fractional: a plain number or `<n>px` (pixels),
or `<n>pt` (converted to pixels, 1pt = 4/3 px); other units (`em`, `%`, keywords) and values not
> 0 throw at init. Without `font-size` the text is measured at the default 10px and
`font-size="10px"` is written on the `<g>`, so the rendered size matches the wrapping (a CSS rule
setting another size would break the wrapping; set the size in `attributes`). Missing
`font-family` is measured as Roboto. The classic layout measures with the cairo toy font API
(the unicode layout with pango, see below): `bold`, `bolder` and numeric weights >= 600 are
measured bold, all others regular (e.g. light).

Wrapping: words are packed greedily (the qdpress rules of "qdpress paragraphs" below add hyphenation, tolerance, indent and polygons); a word wider than the box gets its own line; a blank line
separates paragraphs (empty line kept as a gap, runs of blank lines collapse, leading and trailing
blank lines dropped) and a single newline is a space. An empty or unreadable text emits nothing.

Alignment: `"left"` emits each line as `<text x y>line</text>`. `"justify"` (the qdpress paragraph
default, `Justification true` of the PostScript prologue: `widthshow` adds the missing width
evenly to the spaces of a line) fills every line except the last line of a paragraph (and a line
of a single word) to `width`: the line is
`<text x y><tspan x="x0">word</tspan><tspan x="x1">word</tspan>...</text>`, word i at
`x + natural start of word i + i * (width - natural line width) / (words - 1)`, measured with the
same font as the wrapping. Each word is positioned explicitly because librsvg ignores
`textLength`/`lengthAdjust`. The last line of a paragraph is a plain left aligned `<text>`.

### qdpress paragraphs

The keys `shape`, `hyphenate`, `avoid_orphans`, `tolerance` and `indent` make a block print as
qdpress prints a paragraph or area text (`Paragraph` and `SetNewMargins` of `startEpsTavu3.ps`); the
converter writes them for `#Text` objects with `AreaPath`/`AreaBorders` and for paragraph texts.
With the default values the output (and the cache hash) is what it was without them. Both layouts
(classic and unicode) use the same rules.

- Line spans: without `shape` every line spans `x .. x + width`. With `shape` the span of line *i*
  (baseline `top + line_height / 2 + i * line_height`) is the smallest and largest x of the
  polygon inside the strip `baseline - 1 .. baseline + 1` (the crossings of the edges with the strip
  and the vertices in it; for a polygon that splits a line in two parts the outer extent, as in
  qdpress). A line the strip misses (below the polygon, a gap) has the span of the previous line, so
  the text goes on downwards; qdpress areas usually end in such a "pit".
- Fitting: words are added while the line (words joined by one space) fits. When the next word
  does not fit: a line that misses at most `tolerance` of its span is output as it is; otherwise
  with `hyphenate` the word is broken at the last hyphenation point whose prefix and a hyphen
  (`-`, U+002D) still fit, the line is output with the hyphen and the rest of the word starts the
  next line (and can be broken again); a hyphen of the text itself (`lumi-tai`) is a point too,
  without a second hyphen, but not before a digit (`-5`). A word without a fitting point moves to
  the next line; a word wider than an empty line gets the line to itself. `indent` shortens the
  first line of each paragraph and moves its start (from the right edge for a right-to-left
  paragraph). Justified lines (`align: "justify"`) fill their own span (the span less the indent),
  hyphenated lines too; the last line of a paragraph is not justified. The unicode layout does the
  same over its segments; with `hyphenate` its only break opportunities are the spaces and the
  hyphenation points (as in qdpress, `m/s` or `1991–2020` are not broken at the `/` or the dash,
  as ICU would allow).
- `hyphenate: "qdpress"`: the rule of qdpress `NFmiHyphenationString::CreateHyphens`, used for
  every language of the newspaper texts (Finnish rules also for Swedish): a point before every
  consonant that is followed by a vowel (`aeiouyäöå`), except at a word start, after the first
  letter of a word, within two letters of an irregular point, after two consonants at a word start,
  after a `-`, and in a column wider than 12 font sizes within 8 characters of the end of the
  text. The irregular points (`pohjois-osa`, `lämpö-aste`, `sade-alue`, ... and a few Swedish and
  Latvian words) are found first. A rectangle narrower than 12 font sizes (`width / font-size < 12`)
  is a narrow column; a `shape` never is. The rule looks at the whole paragraph (its start and end).
  The set of points is a property of this rule only: a `patterns` (libhyphen) value can be added
  later. Not supported: continuing one column across several blocks (`InParagraph`) and
  `CharSpaceJustification` of qdpress.

Examples: `press_textblock_shape.json` (the three area paths of the qdpress `regressiotesti`
product, scaled by 4), `press_textblock_hyphen.json` (rectangles, narrow column, orphan syllables,
indent, tolerance, unicode layout).

```json
{ "qid": "s1", "layer_type": "textblock", "line_height": 8, "align": "justify",
  "hyphenate": "qdpress", "tolerance": 6, "indent": 8,
  "shape": [[20, 20], [110, 20], [60, 100], [110, 180], [60, 260], [110, 340], [20, 340]],
  "text": "Aamupäivästä alkaen kovaa lumi- tai vesisadetta, illalla poutaa.",
  "attributes": { "font-family": "Roboto", "font-size": "6px" } }
```

### Unicode layout

For Arabic, Hebrew, Persian, Urdu (right-to-left), Thai, Lao, Khmer, Myanmar (no spaces between
words), Chinese, Japanese, Korean, Devanagari and every other script the classic layout cannot
handle. It is chosen by `layout: "unicode"` or, without `layout`, by the text itself: any character
of a script other than Latin, Greek, Cyrillic, Common and Inherited (ICU `uscript_getScript`), or any
strong right-to-left character. Text in Latin, Greek and Cyrillic script (also `pt`, `de`, ...) stays
on the classic layout, so existing products are not affected. `direction` and `align: "right"`
exist only here (with the classic layout they throw; `align: "start"` is `left` there).

- Paragraphs: a blank line is a paragraph break, as are U+2029 and U+001C..U+001E; runs of blanks
  collapse, leading and trailing blank lines are dropped, one empty line is kept between
  paragraphs. A single newline is a space (as the CSS segment break transformation), except between
  two characters of a script written without spaces (Han, Hiragana, Katakana, Thai, Lao, Khmer,
  Myanmar), where it is removed. U+0085, VT and FF are spaces; U+2028 forces a line break (the line
  before it is not justified). The bidi controls U+202A..U+202E and U+2066..U+2069 take part in the
  analysis but are not written to the pieces.
- Direction: per paragraph, `auto` from the first strong character (ICU, default left-to-right
  when there is none), or forced by `direction`.
- Line break opportunities are those of ICU for the layer language (UAX #14 with ICU dictionaries
  for Thai, Lao, Khmer, Myanmar, CJK); the text between two opportunities is a segment, trailing
  spaces (U+0020 and the ideographic space U+3000) belong to the segment before them and are not
  drawn at the end of a line. Wrapping is greedy over segments; a segment wider
  than the box gets a line of its own (no character level splitting, an over-long word overflows
  the box as in the classic layout).
- Widths come from pango with fontconfig (the shaping and font fallback librsvg draws with),
  with the layer `font-family`, `font-size`, `font-style` and `font-weight`, unhinted and
  unrounded, in the language of the layer; numeric weights (100..1000) are used as they are,
  `bold` and `bolder` are 700, `lighter` 300. `font-family` may be a comma separated list; quotes
  are ignored. The default `line_height` is `1.2 *` (ascent + descent) of the pango font metrics
  for the language (not the height of "Ag").
- Each visual line is a `<text y text-anchor="start">` holding one
  `<tspan x direction="ltr|rtl" unicode-bidi="bidi-override">piece</tspan>` per piece. A piece is a
  segment (or the part of one inside a bidi run) in logical order; `direction` is the direction of
  its bidi run (digits and Latin words inside Arabic are `ltr` pieces, numbers are not reversed).
  `x` is the piece's anchor edge: its left edge for `ltr`, its right edge for `rtl`. The pieces
  are ordered visually and `bidi-override` stops the renderer from reordering again, so librsvg,
  browsers and the PDF converter give the same result. The box spans `x .. x + width` in both
  directions; there is no `x` on the `<text>`.
- `align`: `start` (default), `left` and `right` place the line at the box edge; `justify` fills
  every line but the last of a paragraph to `width`: the missing width is divided evenly over the
  spaces of the line, or over the gaps between its pieces when the line has no spaces (Thai,
  Chinese); the last line of a paragraph is aligned as `start`. Arabic kashida is not used.
- Fonts are a deployment requirement: the server resolves them with fontconfig for measuring
  and the renderer for drawing, both must see the same fonts for the scripts in use. The tests use
  Droid Arabic Kufi, Droid Sans Thai and Noto Sans CJK SC.

Examples: `press_textblock_arabic.json`, `press_textblock_thai.json`, `press_textblock_chinese.json`
and `press_textblock_mixed.json` (`direction: "auto"`: an Arabic and an English paragraph).

```json
{ "qid": "a1", "layer_type": "textblock", "x": 10, "y": 18, "width": 200, "line_height": 20,
  "align": "justify", "text": "غدا يكون الطقس ... 25 درجة ...\n\n...",
  "attributes": { "font-family": "Droid Arabic Kufi", "font-size": "12px" } }
```

Example (`press_textblock.json`):

```json
{ "qid": "b1", "layer_type": "textblock", "x": 10, "y": 15, "width": 200, "line_height": 12,
  "text": { "fi": "Huomenna on pilvistä.", "sv": "I morgon är det molnigt." },
  "attributes": { "font-family": "Roboto", "font-size": "10px" } }

{ "qid": "b2", "layer_type": "textblock", "x": 10, "y": 80, "width": 200,
  "line_height": 12, "source": "forecast" }
```

Justified (`press_textblock_justify.json`):

```json
{ "qid": "j1", "layer_type": "textblock", "x": 10, "y": 15, "width": 150, "line_height": 12,
  "align": "justify", "text": "Huomenna on pilvistä ... heikkenee.\n\nLauantaina poutaa ...",
  "attributes": { "font-family": "Roboto", "font-size": "10px" } }
```

## 7. Layer `image`

Replaces `#SubImage`/`#FixedSymbol`: places an SVG file from the customer's symbol directory as a
`<use>`.

| Key | Type | Default | Validation |
|---|---|---|---|
| `symbol` | string | required | Symbol name in the customer symbol directory (as for `symbol` layers, e.g. `press/legend`). Throws if empty. The file must have a valid `viewBox` (4 numbers, width and height > 0) on its root element, checked at render. |
| `x`, `y` | number | `0`, `0` | Top-left corner of the artwork on the page. |
| `width` | number | none | > 0 when given. |
| `height` | number | none | > 0 when given. |
| `rotate` | number | `0` | Degrees clockwise around `(x, y)`. |
| `clip` | object | none | Clip rectangle, see below. The generic boolean layer key `clip` does not apply to `image`. |

At least one of `width` and `height` is required. With both the artwork is stretched
non-uniformly; with one the other follows the aspect ratio of the `viewBox`.

The transform of the `<use>`, with `vb = (vbx, vby, vbw, vbh)`, `sx = width / vbw`,
`sy = height / vbh` (a missing one takes the value of the other):

```
translate(x,y) [rotate(rotate)] scale(sx,sy)
```

`rotate(...)` appears only when `rotate != 0`. The `<use>` also gets `width="vbw" height="vbh"`:
the viewport of the referenced `<symbol>` or `<svg>` is then the viewBox size, and its viewBox
maps `(vbx, vby)` to the `<use>` origin (without them the viewport would be the whole page). The
root element of the file must therefore be a `<symbol>` or `<svg>` with the `viewBox`; a `<g>`
root has no viewport, its `viewBox` would be ignored. Layer `attributes` go to the `<use>`.

### `clip`

Replaces qdpress `Clip`/`PlottingAndClipping`. All keys are required, unknown keys throw.

| Key | Type | Default | Description |
|---|---|---|---|
| `x`, `y` | number | required | Top-left corner of the rectangle in the parent coordinates (the page, or the group origin inside a `tag: "g"` group). Not a number throws. |
| `width`, `height` | number | required | Size of the rectangle, must be > 0, else throws. |

The rectangle is not rotated or scaled with the image: qdpress sets the clip path before the image
transformation (`NFmiPsWriting::WriteEPSConcatClipping`). Output: a
`<clipPath id="<generated>"><rect x y width height/></clipPath>` followed by
`<g clip-path="url(#<generated>)">` containing the `<use>` (a `clip-path` on the `<use>` itself
would be transformed with it). Without `clip` the output is the plain `<use>` as before.

Example (`press_image.json`):

```json
{ "qid": "i2", "layer_type": "image", "symbol": "press/legend", "x": 10, "y": 60,
  "width": 80, "height": 50, "attributes": { "class": "stretched" } }
```

Clipped and rotated (`press_image_clip.json`):

```json
{ "qid": "i2", "layer_type": "image", "symbol": "press/legend", "x": 150, "y": 20,
  "height": 40, "rotate": 90, "clip": { "x": 100, "y": 20, "width": 60, "height": 30 } }
```

## 8. `tag` layer: `tags` array and groups

### 8.1 `tags` (additional key of the generic `tag` layer)

A set of plain elements in one layer, rendered as one `<g>` carrying the layer `attributes`, with
one child element per entry. It exists so that a text/rect/line set is one editable item.

| Key | Type | Default | Validation |
|---|---|---|---|
| `tags` | array of object | none | Must be an array. Mutually exclusive with `tag`, inner `layers` and `cdata` (each throws). The layer then needs no `tag`. An empty array does not count as given: the layer falls through to the `TagLayer tag must be defined and be non-empty` error unless `tag` is set. |
| `tags[].tag` | string | required | Element name; non-empty string else throws. Not validated as an SVG element. |
| `tags[].attributes` | object | none | Element attributes (same format as layer `attributes`). |
| `tags[].cdata` | string or object | none | Element content as for `cdata` of a tag layer (string or per language object, language chosen as for `textblock.text`: layer language, plugin default language, `default`; Dali's tag layer itself does not use the tag fallback of 9.4, so an `sv-FI` layer needs an `sv-FI` key here), XML-escaped. Without it the element is self-closing. |

Unknown keys in an entry are ignored. An entry that is not an object throws.

```json
{ "qid": "items", "layer_type": "tag",
  "tags": [
    { "tag": "rect", "attributes": { "x": "0", "y": "0", "width": "80", "height": "20",
                                      "fill": "none", "stroke": "black" } },
    { "tag": "text", "attributes": { "x": "4", "y": "14" }, "cdata": "Otsikko <&>" }
  ] }
```

### 8.2 Groups: `tag: "g"` with `layers`

Existing Dali mechanism, used to move or hide a panel as one unit. A layer with
`"tag": "g"`, `attributes` (typically `transform`) and an inner `layers` array becomes `<g ...>`
around the generated inner layers. The children use coordinates relative to the group origin, so
moving a panel changes only `translate(x,y)`. Groups nest. Children inherit the properties of the
group (producer, time, language, ...). From `press_tag_group.json`:

```json
{ "qid": "panel", "tag": "g",
  "attributes": { "transform": "translate(100,50)" },
  "layers": [ { "qid": "items", "layer_type": "tag", "tags": [ ... ] } ] }
```

Caveat: the Dali "negative x/y means from the right/bottom edge" rewrite of tag layers with both
`x` and `y` attributes uses the view box, not the group, so avoid negative `x`/`y` attributes inside
groups.

### 8.3 `group` layer (press containers)

`"layer_type": "group"` is the one container of press products: every press group, block and
superblock is a `group` or derives from it. It always writes one `<g>` around its inner `layers`,
so the group has a real element, its `qid` is marked with `data-qid` (11) and it can be moved,
hidden or given a condition as one unit. Replaces `tag: "g"` in press products (the older
`tag: "g"` groups keep working unchanged). The `group` layer type used to write no element at all;
a product relying on that gets a `<g>` now.

| Key | Type | Default | Description |
|---|---|---|---|
| `layers` | array | `[]` | Inner layers, in coordinates relative to the group origin. They inherit producer, time, language, ... as for any layer. An empty array gives an empty `<g>`. |
| `x`, `y` | number | none | Translation of the group origin in the parent coordinates (page points). Written as `translate(x,y)` in front of `attributes.transform`: with `x: 100, y: 50` and `transform: "scale(2)"` the element has `transform="translate(100,50) scale(2)"`. Either key alone uses 0 for the other. Not a number throws. |
| `attributes` | object | none | SVG attributes of the `<g>` (`transform`, `class`, `clip-path`, ...). |
| `condition` | object | none | Press condition (see 9.6). A false condition writes nothing at all, not even the `<g>`. |
| `compression` | int | `1` | Unused. |

```json
{ "qid": "panel", "layer_type": "group", "x": 100, "y": 50,
  "layers": [ { "qid": "dot", "tag": "circle", "attributes": { "cx": "5", "cy": "5", "r": "4" } } ] }
```

Test product `press_group.json`. The key set is the common one of all blocks: `qid`, `x`, `y`,
`attributes`, `css`, `condition` and the inherited `producer`, `time`, `language`.

### 8.4 Blocks and superblocks: common rules

A block is a layer type that expands into existing layers when the product is initialised:
`weathermap` (8.5). A superblock (8.6) is a layer type that expands a local
JSON definition. `table`, `chart`, `extreme`, `textblock`, `timetext` and `image` are already block
level and are used as they are. Blocks and superblocks derive from the `group` layer (8.3): each
writes one `<g>` with its `qid`, `attributes`, `x`/`y` translation and `condition`, and its inner
layers (written by the plugin, never by the editor) are inside it. The plugin builds them in
`init`, so the preview, the cache hash and `qidattributes` see the real layers.

Common keys of every block and superblock (the `group` keys of 8.3 plus):

| Key | Type | Default | Description |
|---|---|---|---|
| `qid` | string | none | Identity. The inner layers get the qids `<qid>.<part>` (`<qid>.bg`, `<qid>.t1`, ...); a `weathermap` without a qid gives its parts none, a superblock needs a qid (it throws without one). Every part keeps the whole chain, also inside nested superblocks (`day2.map.t1`). Dots in qids of the product JSON are rejected (press products: `The qid ... must not contain dots`); the dotted form is made by the plugin. After the expansion the qids of all inner layers must be unique: a duplicate throws naming the qid and the two layer types. |
| `x`, `y` | number | `0`, `0` | Top-left corner in the coordinates of the parent (page points). |
| `width`, `height` | number | required for map blocks | Size in page points. |
| `producer`, `time`, `language`, `condition`, `attributes`, `css` | | | As for other layers. The inner layers inherit producer, time and language. |
| `layers` | | not allowed | A block builds its own layers; giving `layers` throws. |

Parts are drawn by the existing layers; a block is `weathermap` only (`contourmap` and the plain symbol map are the same block). Blocks read these customer files (paths relative to `dali/customers/<customer>/`, else the same path in `dali/resources/`, see 3):

- `areas/<name>.json`: area presets (8.7), named by `area`. `<name>` is the bare name.
- `symbols/<set>/mapping.json`: symbol-set mappings (8.8), named by `symbols`. `<set>` is the path
  of the set and may be nested (`dalipress/laitos`).
- `superblocks/<name>.json`: superblock definitions (8.6), named by `definition`; `<name>` may have subdirectories: `"definition": "local_paper/block1"` is `superblocks/local_paper/block1.json`.

`<name>` and `<set>` are relative paths of letters, digits and `_-./`; an empty name, a leading `/`,
`..` or an empty part throws. The top level `mappings/` directory is not used: it holds the
multisymbol decision tables. The contents of the files are in the hash of the product, a changed
file is read on the next request.

### 8.5 `weathermap`

One block for a map: an artwork or drawn background, contours, overlay map layers and the weather
symbols and numbers at towns, drawn on top of each other in this order. A plain symbol map and a
plain contour map are the same block with a part left out. It replaces a group of a background
`image` and one `pointgrid` per time, and a view with its own projection that includes a partial
view. Test products `press_weathermap.json` (renders equal to the hand-written group, `checks/
press_weathermap.sh`), `press_weathermap_contours.json` (equal to the hand-written isoband layer),
`press_weathermap_contours_clip.json`, `press_weathermap_combined.json` (contours and towns).

| Key | Type | Default | Description |
|---|---|---|---|
| `x`, `y` | number | `0`, `0` | Top-left corner in the parent coordinates. |
| `width`, `height` | number | none | Size in page points. Required with `area` (both), and `width` with a background symbol. Not positive or not a number throws. |
| `area` | string or object | none | Area preset name (8.7) or an inline area. Required (else it throws at init) when there are `contours`, `overlay` or a `map` background, and for towns without `place.x`/`place.y`. |
| `background` | object | none | Exactly one of `symbol` (an `image` stretched to `width` x `height`) and `map` (a GIS `map` layer drawn in `area`: `schema`, `table`, ... as the `map` layer key), plus optional `attributes`. Unknown keys throw. |
| `contours` | array | none | Contour layers drawn in list order, see below. Non-empty. |
| `overlay` | array | none | `map` layers drawn over the contours (coast, borders): `{"map": {...}, "attributes": {...}}`; the area projection. |
| `inside`, `outside` | object | none | A shape (a Map, as in the isoband layer: `schema`, `table`, `where`, ...), usually the include `"json:shapes/<name>.json"` (a Map file in the customer `layers/shapes/`, else the resources). Applied to the contours (passed to every isoband and isoline layer) and to the town items (towns whose data point is outside draw no items, 12.6). Not applied to the background, the overlay or the isolabel layers (isolabel has no masks). A contour entry that has its own `inside` (or `outside`) as well throws: the layers have one inside and one outside shape; use the other slot, or a mask on one of them. Items combine the block-wide mask and their own (all must hold). Not an object throws. |
| `towns` | array | none | Non-empty. Each town: `name`, `display` (as a pointgrid location), `longitude` and `latitude` (the data point, both required), `tz`, `place`, `dx`, `dy`. `place: {x, y}` is a hand-placed position in block coordinates; `place: {longitude, latitude}` or no place is projected through `area`. `dx`, `dy` (also inside `place`) move the drawn position. A town that is neither hand-placed nor projectable (no `area`) throws `Weathermap '<qid>' town '<name>' has no place {x, y} and the block has no area to project it with`. Unknown keys throw. |
| `items` | array | from `show` | What is drawn at each town: pointgrid cells (4.8 and 12.1) `{type, parameter, symbols, format, dx, dy, class, scale, inside, outside, intersect, ...}`; any key of a cell is allowed, with the masks of 12.6. `type` is `number` (default), `symbol`, `text`, `name`, ..., or `wind`. The missing keys of an item default as the `show` shortcut expands (below). `items` and `times` without `towns` throw. |
| `show` | array of string | `["symbol", "temperature"]` with `towns` | Shortcut when `items` is absent: `symbol`, `temperature` and `wind` expand to the minimal items `{type: "symbol", parameter: "WeatherSymbol3"}`, `{type: "number", parameter: "Temperature"}` and `{type: "wind", parameter: "WindSpeedMS"}`, in this order; then the item defaults apply, so the minimal items and `show` render identically (`checks/press_weathermap_items.sh`). Other values throw. |
| `symbols` | string or array | none | Default symbol set path (8.8) or table of the `symbol` items. |
| `wind_symbols` | string or array | none | Symbol set (8.8) or table of the `wind` items, the arrows by the wind speed. |
| `at` | object | pointgrid default | The time of the town items (12.4) when `times` is absent. It is also the default time of the `contours` entries without `at` or `time` (resolved like a view `at`, 9.7, so only `day`, `hour`, `localtime` `utc`/`product`, `on`, `latest` can be used then). |
| `times` | array | one, `at` | Several times of the town items draw one pointgrid each (a qdpress segment with several steps). Each entry is `{at: {...}, dx, dy}` (or the `at` object itself); `dx`/`dy` offset all the towns of that time. |
| `clip` | bool | `true` with a `qid` and contours, overlay or a `map` background; else `false` | Clip to `0,0,width,height` of the block with a `clipPath` `<qid>_clip` (in the block coordinates, after `x`, `y` and `attributes.transform`). `true` without a `qid` or without `area` throws. Town items are not clipped by default so that symbols at the edge stay whole. |

A **regional map** (a group of municipalities filled, with their lines, as local maps of papers show
their region) is one shape file used three times, simplified with `"coverage": true` so that the
municipalities keep shared borders at heavy simplification (reference.md, Map settings): the fill
(`background`), the lines (`overlay`) and the mask of the contours and town items (`inside`). The same
options give the same cached geometry, so the three line up exactly. Test `press_weathermap_region`:

```json
"background": { "map": "json:shapes/regions/yla-savo.json", "attributes": { "fill": "#f3e6c8" } },
"overlay": [ { "map": "json:shapes/regions/yla-savo.json",
               "attributes": { "fill": "none", "stroke": "#ffffff", "stroke-width": "0.6" } } ],
"inside": "json:shapes/regions/yla-savo.json"
```

with `layers/shapes/regions/yla-savo.json`
`{"schema": "fminames", "table": "kunnat", "where": "kuntano IN (140, 239, 263, 402, 595, 762, 925)", "tolerance": 6, "coverage": true}`.

One `contours[]` entry (a group of its layers, with the area projection, `producer`, `time` and
`css` of the entry). Unknown keys throw.

| Key | Type | Default | Description |
|---|---|---|---|
| `qid` | string | `contour<i>` | Part name (`background`, `towns*` and `overlay*` are the block's own parts and throw), `i` from 1: the group's qid is `<map qid>.<qid>`, its layers `<map qid>.<qid>.isobands`, `.isolines`, `.labels`. Two entries with the same qid throw. |
| `parameter` | string | required | The contoured parameter. |
| `producer` | string | the block's | Data of this entry. |
| `at` | object | the block's `at` | Valid time as a view `at` (9.7); replaced by `time` before init, for press products (with a `press` block) and the layers of the product JSON. Not allowed in a superblock definition or a product without `press` (throws; use `time`). A block `at` with a contour that has neither `at` nor `time` has the same limit and throws there instead of silently using the view time. |
| `time` | | the block's | The generic `time`. Not together with `at`. |
| `isobands` | array | none | The isobands of an `isoband` layer, or the Dali include string `"json:isobands/<name>.json"` (customer `layers/isobands`, then the resources), which the server expands before the block sees it. With such an include and no `css` the entry gets `"css": "isobands/<name>.css"` when that file exists (customer `layers`, else the resources), so the classes of the isobands are defined. |
| `isoband_attributes`, `isoline_attributes` | object | `attributes` | `attributes` of the isoband and the isoline layer. |
| `attributes` | object | none | Styling of the entry's isoband and isoline layers unless the specific key is given. |
| `isolines` | array | none | The `isolines` of an `isoline` layer (`{value, attributes, ...}`). At least one of `isobands` and `isolines`, else throws. |
| `labels` | object | none | `{"attributes": {...}}`: an `isolabel` layer for the `isolines` (needs them). |
| `time_aggregate` | object | none | `{"function": "sum", "interval_start": N}`: the sum of the time steps of the last N minutes, as the isoband keys `time_aggregate` and `interval_start` (a 72 hour sum is 4320). |
| `inside`, `outside` | object | the block's | Shapes (Maps, usually `"json:shapes/<name>.json"`), the isoband and isoline keys, combined with the block-wide ones as above. |
| `intersect` | object or array | none | The isoband and isoline key: Intersections such as `{"parameter": "Temperature", "hilimit": 0}` (only where the parameter is below 0), evaluated with the data of the layer. |
| `smoothing` | string or object | `"none"` | `"none"`: no smoother, no filter. `"shape2ps"`: the rule of 9.8: a box smoother from the area's `grid.cell_m` and the Bezier filter `{accuracy 2, maxdepth 8}`. `{"method": "shape2ps", "factor": 2, "radius": 10}` sets the PseudoGaussian numbers (`radius` in pixels or `radius_m` in metres of the area; defaults 2 and 10); `shape2ps` throws without `grid.cell_m` or with a geographic area. An object without `method` is explicit: `{"smoother": {...}, "filter": {...}}` as in the layer. |
| `css` | string | none | The `css` of the entry's layers. |

Item defaults (a key the item gives is never changed; the cell keys of 4.8 apply otherwise):

| Item | Defaults |
|---|---|
| `symbol` | `dx` 0, `dy` 0; `symbols` is the block `symbols` (a set path: its mapping gives the value to symbol table, the `scale` unless the item has one, the `parameter` unless given), else the item's own array or set path; none of them throws. |
| `number`, `Temperature` | `dx` 0, `dy` 14 (below the symbol), `format` `{"precision": 0}`. |
| `number`, `WindSpeedMS` | `dx` 0, `dy` 26, `format` `{"precision": 0}`. |
| `wind` | A `symbol` cell: `parameter` `WindSpeedMS`, `rotate` `{"parameter": "WindDirection"}` (the symbol is rotated by the wind direction, 4.8), `dx` 0, `dy` 0; `symbols` is the item's own, else the block `wind_symbols`; none of them throws. |

Expands to, in drawing order: `group` (translate `x`,`y`, the clip path) -> `<qid>.background` (`image`
or `map`) -> the contour groups -> `<qid>.overlay1`, ... (`map`) -> the town items: `<qid>.towns`
(one time) or `<qid>.towns1`, `<qid>.towns2`, ... (`pointgrid`; symbols are drawn before numbers
by the order of `items`). With an `area` the contours, the maps and the pointgrids get its
projection with `xsize` = `width`, `ysize` = `height`; without one the pointgrids use the
projection of the view. Hand-placed towns need no projection at all: when every town has `place: {x, y}` and the block has no `area`, the product needs no `projection` either (a press product with only `press.page`); the data is read at the longitude and latitude of the town and the position is `place` (test `press_weathermap_placed`; internally the pointgrid gets a geographic placeholder projection unless the product has one). A block without any part throws.

### 8.6 `superblock`

A composition of blocks, time texts, images and other layers with a layout and a few exposed
settings, defined in a customer file; new combinations need no code. The instance:

| Key | Type | Default | Description |
|---|---|---|---|
| `definition` | string | required | The name of `superblocks/<name>.json`, with subdirectories if any (`local_paper/block1`). |
| `settings` | object | `{}` | The values of the declared parameters. |
| `qid`, `x`, `y`, `attributes`, `condition`, ... | | | Common block keys (8.4). The instance writes `group` (translate `x`,`y`) -> the parts. |

The definition `superblocks/<name>.json` (test `mappanel.json`, `mappair.json`, product
`press_superblock.json`):

| Key | Type | Default | Description |
|---|---|---|---|
| `title`, `description` | string | none | For the editor. |
| `parameters` | object | `{}` | `<name>: {type, default, label, choices, min, max}`. Names: letters, digits, `_`. |
| `refs` | object | none | Targets of `ref:` includes inside the definition. |
| `parameters.<name>.type` | string | required | `int`, `number`, `string`, `bool`, `object` or `array`. |
| `parameters.<name>.default` | | none | Without a default the setting is required. It must have the type. |
| `parameters.<name>.label` | string | none | Form label. |
| `parameters.<name>.choices` | array | none | Allowed values (of the type). |
| `parameters.<name>.min`, `max` | number | none | Limits of an `int` or `number`. |
| `width`, `height` | number | none | Size of the superblock for the editor. |
| `layers` | array | required | The parts, any layers (blocks, other superblocks). Coordinates are in the instance group. |

- Checks at init, all throwing with the superblock and the setting named (`Superblock 'mappanel':
  unknown setting 'nope'`, `... setting 'day' must be of the type int`, `... is above the maximum`,
  `... is not one of the choices`, `... setting 'must' is required, it has no default`). A
  parameter whose default or choice has the wrong type, an unknown definition key and a missing file
  throw as well.
- Substitution touches values only, never keys: a string value exactly `"$name"` becomes the typed
  value of the parameter (also inside arrays and nested objects), `${name}` inside a longer string
  is textual (numbers and booleans as text, an `object` parameter cannot be used in a text). A
  string that is not of these forms (`"$5"`, `"$"`) stays as it is; an unknown `$name` throws.
  A text that starts with `$$` is a literal: one dollar is removed (`"$$EUR"` is `$EUR`); the converter writes it so. There are no expressions.
- Part qids become `<qid>.<part>` (every qid of the parts and of their `layers` arrays gets the
  prefix); two instances of one definition on a page therefore have unique qids. A superblock
  nested in a superblock continues the chain (`pair.left.map.t1`). An instance without a `qid`
  leaves the part qids as they are. Nesting is limited to 8 levels.
- **`repeat`** on a part (an element of any `layers` array of the definition): `{"repeat": {"over": "$towns", "as": "town", "dx": "$step", "dy": 0}, ...the part...}` makes one copy of the part for every element of the `array` parameter `towns`. `over` is `"$name"` of an array parameter (anything else, an unknown or non-array parameter throws); `as` is the name of the loop variable (letters, digits, `_`; it must not be a parameter name); `dx`, `dy` are numbers or `"$name"` of number parameters, default 0. Inside the copy `"$town.<field>"` is the typed member of the element and `"${town.<field>}"` its text, `"$town"` the whole element and `"$town_index"` / `"${town_index}"` the 0-based index (an int); an unknown member or a member of an element that is not an object throws (`unknown member 'zip' of 'town'`). Outside a repeat `$town.x` stays a literal. Copy *i* is put in a `group` translated by `(i*dx, i*dy)` (no group if both are 0). An element that is an object may carry an optional numeric member `x` and/or `y`: that copy is translated by it instead of `i*dx` (`i*dy`), the offset of that copy from the origin of the first copy (columns that are not equally spaced, e.g. the qdpress `StationTable` x 231, 297, 360, 425 = towns with `x` 0, 66, 129, 194); elements without it keep `i*dx` (`i*dy`), an element with `x` or `y` is grouped even when `dx` and `dy` are 0, and a non-numeric `x`/`y` throws (`the element member 'x' must be a number`). The members are also ordinary members (`$town.x`). Test `press_sun_times_columns`, and every qid of the copy (the part and the `layers` arrays inside it) gets `.<i>`: a part `qid: "town"` in the instance `sun` is `sun.town.0`, `sun.town.1`, ..., its inner `sunrise` is `sun.sunrise.0` ... An empty array draws nothing (a superblock may be empty). **Repeats do not nest**: a repeat inside a repeated part throws `repeat inside a repeat is not supported`; a part that needs a table of rows and columns uses two array levels as one flat array of objects. There are no other expressions: any arithmetic (a rule length from step and count) is a parameter the caller gives. Unknown keys of `repeat` throw. Tests `press_sun_times*`, `test_press_blocks`.
- The definition goes through the include expansion of the products before the substitution: `json:` includes (`"isobands": "json:isobands/<name>.json"`, `"inside": "json:shapes/finland.json"`) and `ref:` paths work in it; a substituted value is never expanded. The files of areas, mappings and definitions are read through the plugin's JSON cache (checked by modification time).
- The cache hash has the definition (it is expanded into the layers) and the settings.

#### Sun times superblock (`superblocks/sun_times.json`, press customer; contract for Slayer)

Sunrise and sunset columns of any number of towns anywhere on Earth under a title and a rule. Settings (all optional): `title`; `day` (-1..9 from the product day); `format` (default `"%{Hm}"`, the time style of the language; `"%-H:%M"`, `"%H.%M"` etc. allowed); `font`, `title_size`, `size`; `step` (distance of the town columns, default 64.33) and `width` (rule length, default 219: the caller gives about `step` x the number of towns, there is no arithmetic); `polar_day`, `polar_night` (texts when the sun does not set or rise, default `"-"`); `towns`, an array of `{name, longitude, latitude}` of any length (default Varkaus, Helsinki, Oulu, Utsjoki; every member is required, a missing one throws); a town may also have an optional `x`, the offset of its column from the first column (used instead of its index x `step`; for unequally spaced columns, the converter writes `x` for every town and `step` = the first spacing). Replaces the earlier draft with the fixed four towns and `town1`, `lon1`, `lat1`, `x2` ... settings: use `towns` and `step` instead. The times are shown in the local time zone of each town (`tz: "location"`), so the format is the only time zone dependent thing.

### 8.7 Area presets: `areas/<name>.json`

| Key | Type | Default | Description |
|---|---|---|---|
| `projection` | object | required | `crs`, `bboxcrs`, and `cx`, `cy`, `resolution` or `x1`, `y1`, `x2`, `y2` as in a Dali projection. `xsize` and `ysize` throw: they come from the block `width` and `height`. |
| `grid` | object | none | `{"producer": "<name>", "cell_m": 7490}`: the data grid cell size in metres, used by `smoothing: "shape2ps"` (9.8). |
| `title` | string | none | Description. |

An inline `area` object is either such a preset or the bare projection. Unknown keys throw.

### 8.8 Symbol-set mappings: `symbols/<set>/mapping.json`

Maps the values of a parameter to symbols of the set, so that blocks name the set instead of
repeating a table of 26 entries.

| Key | Type | Default | Description |
|---|---|---|---|
| `parameter` | string | `"WeatherSymbol3"` | The parameter of a `symbol` item that uses the set. |
| `values` | object | required | `"<value>": "<symbol name>"`, the name relative to the set directory (`symbols/<set>/`). The keys are numbers; each value is an exact match. Non-empty. |
| `scale` | number | none | Default `scale` of the symbol items that have none (> 0); the converter writes the one most products use for the set (for example 0.15 for `FMI/Weather/Classic`, a ~200 x 300 pt map may want 0.3). |
| `title` | string | none | Description. |

The block makes the cell `symbols` `[{"value": v, "symbol": "<set>/<name>"}, ...]` from it. A value
without a symbol draws nothing, as for the cell. Night variants are not supported (use a
multisymbol cell). Unknown keys throw.

### 8.9 `repeat` (copies over times and positions)

`"layer_type": "repeat"` draws its inner `layers` several times: once per time of `times` and/or at
the positions of a `grid`, so that the towns, styles and areas of a product that repeats per time
step (weekday headers, a strip of maps 8 hours apart, a 2 x 2 grid of Finland maps, a column of
dots) are written once. It derives from `group` (8.3): one `<g>` with the `qid`, `x`/`y`,
`attributes` and `condition` of the layer, and the copies inside it, built as inner layers in
`init` (the preview, the hash and `qidattributes` see the copies). Test products
`press_repeat_grid`, `press_repeat_strip`, `press_repeat_dots` (each renders as the written-out
copies next to it, `checks/press_repeat_*.sh`).

```json
{ "layer_type": "repeat", "qid": "finland_days", "x": 8, "y": 152,
  "times": [ { "from": { "day": 1, "hour": 14 }, "every": 8, "count": 4 },
             { "days": [2, 3, 4], "hour": 15 },
             { "day": 5, "hour": 12 } ],
  "grid": { "columns": 2, "dx": 69.5, "dy": 113.2 },
  "copies": [ {}, { "set": { "map.contours.0.isobands": "json:isobands/temperature_wide.json" } } ],
  "layers": [ { "qid": "map", "layer_type": "weathermap", "...": "..." },
              { "qid": "day", "layer_type": "timetext", "...": "..." } ] }
```

| Key | Type | Default | Description |
|---|---|---|---|
| `qid` | string | required | Throws without one: it names the copies. |
| `layers` | array | required | The layers of one copy, written for the first copy (its time and position). Any layers, also another `repeat` (nesting, below). |
| `times` | array | none | Time generator entries, below. Expanded in order and concatenated: the order of the list is the order of the copies. |
| `count` | int | none | Without `times`: the number of position-only copies, 1-1000. `times` and `count` together throw; one of them is required. |
| `grid` | object | none | `{columns, dx, dy}`: copy *i* is at column `i % columns`, row `i / columns` (integer division), translated by `column * dx`, `row * dy`. `columns` (int >= 1) defaults to the number of copies (one row), `dx`, `dy` (numbers) to 0. Unknown keys throw. Without a grid every copy is at the origin of the repeat. |
| `copies` | array | none | Per copy settings by index, `{x, y, set}`. Shorter than the number of copies is fine, longer throws. `x`, `y`: the offset of that copy from the origin of the repeat instead of its grid position (each replaces its own axis). `set`: overrides, below. Unknown keys throw. |
| `x`, `y`, `attributes`, `condition`, `producer`, `time`, `language`, `css` | | | As for `group` (8.3); the copies inherit producer, time and language. |

**`times` entries.** At most 1000 copies in all.

| Entry | Copies |
|---|---|
| `{"from": {"day": D, "hour": H}, "every": E, "count": N}` | N times E hours apart from day D hour H (`every` an int > 0, `count` an int >= 1). The hours roll over into the next days: from day 1 hour 14 every 8 hours gives 1/14, 1/22, 2/06, 2/14. |
| `{"days": [D1, D2, ...], "hour": H}` | The days at one hour, in the order given: `{"days": [1, 4, 3, 2], "hour": 12}` draws day 1 first. |
| `{"day": D, "hour": H}` | One time. |

`day` defaults to 0 (within ±366, else throws) and `hour` to 12 (0-23, else throws); `every` x
`count` is at most 366 x 24 hours. The day is counted from the product day
(9.1) as in `at`. Each entry may give the zone of its hours with `localtime` (`"utc"` or
`"product"`, the default, `press.tz`) or `hour_tz` (a zone name, as in `timetext`), at the entry
level or in `from`, not both; all entries of a repeat must use the same zone (else throws). Unknown
keys throw.

**Time of a copy.** The inner layers' times are written for the first copy. Copy *i* moves every
time inside it by Δ*i* = time(*i*) − time(0), in wall clock hours of the zone of the entries. The
relative times are moved in their own convention, day and hour normalised (hour 22 + 8 hours =
hour 6 of the next day), so a local hour stays the same across a daylight saving change:

- `at` of any layer (`pointgrid`, `extreme`, `centres`, `weathermap`), the `weathermap` `times[]`
  and `contours[].at` (resolved to the time after the shift, as in 9.7), `at.latest` is not moved;
- `timetext` `day`/`hour` and `second` (written out in full);
- `condition.data` `day`/`hour` of any layer (the converter's segment conditions);
- `table` `times` (whole days move `days`; other shifts write `days` and `hours`);
- `chart` `period` `from.day`/`to.day` by the whole days between the copies' dates
  (`from: "month_start"` stays);
- an absolute `time` string of any layer or contour entry is moved by Δ*i* wall clock hours of
  the entries' zone (`hour_tz`, UTC for `localtime: "utc"`, else `press.tz`).

A layer with an absolute `time` moves by that time only: its own relative keys and those of the
layers inside it are not shifted, as they already follow the layer's valid time (9.1). A
`weathermap` `times` entry with only `dx`/`dy` has the block's `at` and is not changed (the block
`at` moves). Default times are written out before the shift so that they move too: a `pointgrid`,
`extreme` or `centres` without `at` gets `{"day": 0, "hour": 12}`, a `weathermap` with towns and
neither `at` nor timed `times` entries gets the block `at` `{"day": 0, "hour": 12}` (unless it has
contours on the view time, without `at` or `time`; then a shifted copy throws `give the weathermap
an 'at'`). Every copy is normalised this way, copy 0 too (a shift by 0 writes the keys), so a `set`
path such as `<qid>.at.hour` exists in every copy. The zone of the `times` entries and the zones of
the inner layers may differ: the difference is counted in the entries' zone and added to each
inner time in its own zone, so across a daylight saving change the inner times keep their own wall
clock hour. Layers without a time are copied unchanged; the inner layers of a `superblock`
instance are not visible to the repeat, so its `settings` (a `day` parameter, say) are not
shifted: use `set`. With `count` the copies are position-only.

**Keys written into every copy.** The normalisation writes exactly these keys (copy 0 included);
they are the time paths a `set` can name (`<inner qid>.<path>`), the editor offers them:

| Layer | Keys written |
|---|---|
| any layer with `condition.data` that has `day` and `hour` | `condition.data.day`, `condition.data.hour` |
| any layer with an absolute `time` | `time` only (nothing else in that layer or inside it) |
| `timetext` | `day`, `hour`; with `second`: `second.day`, `second.hour` |
| `pointgrid`, `extreme`, `centres` | `at.day`, `at.hour` (`at` is created when missing; an existing `at.localtime` is kept, none is written; `at.latest: true` is left as is) |
| `weathermap` | `at.day`, `at.hour` (created for towns without a time, see above); `times[i].at.day`, `times[i].at.hour` (or `times[i].day`, `times[i].hour` for an entry that is the `at` itself; entries with only `dx`/`dy` untouched); `contours[i].at.day`, `contours[i].at.hour` where the entry has an `at` |
| `table` | `times.days[i]` and `times.hours[i]` (one hour per column; `times.hour` is removed) |
| `chart` | `period.to.day` (`period` and `to` are created when missing, `from` defaults to `"month_start"`); `period.from.day` when `from` is an object |

Other keys of a copy keep the form they have in `layers`.

**`set`.** `"<inner qid>.<key path>": value`, the path dotted with array indices as numbers
(`"map.contours.0.isobands"`, `"day.format"`, `"dot.attributes.fill"`). The qid is that of an
inner layer of the copy as written in `layers` (also nested in a group); the path must exist in
that layer (else throws, naming the key: `Repeat 'r': set 'dot.nope': the path does not exist
('nope')`, `no inner layer has the qid ...`, an array index out of range `... is not an index of
an array of N elements`); the value replaces it as is, after the time shift
(a `set` of a time is the final time). A key without a path throws. A `json:` include as the value is
expanded with the rest of the product JSON; a set of `<qid>.contours.<n>.isobands` to an include
`json:isobands/<name>.json` also sets `<qid>.contours.<n>.css` to `isobands/<name>.css` when that
file exists and the contour of the template has a css (the default of 8.5), unless the copy sets
the css itself (test `press_repeat_grid`).

**Names and output.** Every qid in copy *i* becomes `<repeat qid>.<inner qid>.<i>`
(`finland_days.map.2`, nested ones too), so the ids that layers make from their qids (clip paths,
isoband paths) are unique per copy. References in the copy to such ids by an inner qid
(`"clip-path": "url(#map_clip)"`, `#map.contour1...`) are renamed with it (`url(#finland_days.map.2_clip)`).
An inner `weathermap` needs a qid (`repeat '<qid>': inner weathermap needs a qid`), and two repeat
layers of a product with the same qid throw. A copy at an offset other than 0,0 is wrapped in a `group`
(a `<g transform="translate(x,y)">` without qid); a copy at the origin is not wrapped. Output:
`<g data-qid="<qid>" ...>` -> copy 0, copy 1, ... in order.

**Nesting.** A `repeat` may contain repeats, to any depth (a row of columns, a grid of days of
hours). The total number of copies is at most 1000 over the nesting (the product of the counts),
else it throws `more than 1000 copies in all with the enclosing repeats`.

- The outer copy *i* moves the inner repeat like any inner layer: its `times` entries move by Δ*i*
  as relative times in their own convention (`from` and `{day, hour}` normalised, `{days, hour}`
  keeps one hour and moves all the days by the same carry), and so do the layers inside it. The
  inner copy *j* of outer copy *i* is therefore at inner time *j* moved by Δ*i*. An inner repeat
  with an absolute `time` moves by that only.
- Names: the inner repeat is renamed like any inner layer (`<outer>.<inner>.<i>`); the layers
  inside it are named by the inner repeat: `<outer>.<inner>.<i>.<q>.<j>` (and so on deeper), all
  unique. Repeat qids must be unique per product after the expansion: two repeats with the same
  qid under the same chain of enclosing repeats throw.
- The normalisation of the outer copies reaches the inner repeat's layers, and an outer `set`
  may name any existing path inside the inner repeat, e.g. `"hours.times.0.hour"`,
  `"hours.copies.1.set.<key>"` (the path must exist) or an inner layer's key by its qid (it is
  found also inside the inner repeat and applies to all its copies). The inner repeat's own keys
  can be set as a whole as well: `"hours.count": 3` with `"hours.copies": [{}, {"y": 10}, {"y":
  30}]` gives outer copy *i* another number of inner copies (`count`, `copies` and `times` must
  exist in the inner repeat as written in `layers`).
- Editors: a `set` value should not hold layers (a `layers` array or layer objects): layers that
  exist only in a set value cannot be selected or edited. The converter never writes such sets.
- The superblock part `repeat` (8.6) is a different feature and still does not nest.

Test product `press_repeat_nested` (a row of two days, each a column of three hours).

**Hash.** The copies are the inner layers, so the layer hash covers `times`, `grid`, `copies`,
`count` and the inner layers. Products without `repeat` layers are unchanged.

## 9. Semantics

### 9.1 Product day and local time modes

The product day is the calendar date of the layer valid time (`time` + `time_offset`) in the
`press.tz` zone. The Dali request parameter `dayshift` (integer days, default 0, may be negative;
qdpress `Ennakko` / `qdpress -s`; anything else than an integer within ±366 makes the request
fail) applies to press products only (a product without a `press` block ignores it, it is not
even validated) and moves the whole page: the product `time` (from the product or the request, or
the default run hour) is moved by that many days in the wall clock of `press.tz` (a nonexistent
local hour moves one hour forward) before the product is read, so every layer, press or not, of
the press product and the product hash see the shifted valid time, and with it the shifted
product day: table columns, `timetext` days, charts, conditions (9.6) and for example the `time`
layer and the data times of isoband layers. A layer or view with an absolute
`time` of its own is not shifted (a `time_offset` is relative and is). Table columns and
`timetext` `day` offsets count from the product day. The table `hour` is
interpreted by `times.localtime`:

| Mode | Cell time (UTC) | Aggregate window hours | Default for |
|---|---|---|---|
| `utc` | `hour` UTC | UTC hours | |
| `product` | `hour` local time in `press.tz` | local hours in `press.tz` | `compat: "none"` |
| `station` | `hour` local time in the location's `tz` | local hours in the location's `tz` | |
| `legacy` | `hour` minus the qdpress longitude offset | same offset | `compat: "qdpress"` |

- Local times that do not exist (spring forward) resolve to one hour later; ambiguous times use
  the library default.
- `station` needs a zone for every location: from `locations[].tz`, else looked up by coordinates
  at init; if none is found the render throws.
- `legacy` reproduces qdpress: offset hours = `trunc((|lon| + 7.5) / 15 + dst)` negated for negative
  longitudes, `dst` = 1 if daylight saving time is
  in effect in `Europe/Helsinki` on the product day at 12:00 (one flag for the whole product),
  else 0. This is deliberately qdpress-compatible, not geographically exact.
- `timetext` always uses its own `tz` (default `press.tz`) and ignores `localtime`.

### 9.2 The `aggregate` block (cell)

Computes the cell value over a window of hours of the cell's local day instead of the momentary
value at the cell time. It replaces the qdpress time integration on a parameter
(`IntegrationPeriod`/`AllowMissing`/`TempNotMean`/backup day/year range).

| Key | Type | Default | Validation | qdpress equivalent |
|---|---|---|---|---|
| `function` | string | required | `max`, `min`, `mean`, `sum`, else throws | the integration function (`Max`, `Min`, `Mean`, `Sum`) |
| `hours` | array of 2 int | required | `[first, last]`, both ints, `first <= last` and `first >= -23`, else throws | the hour window of the day |
| `relative` | bool | `false` | | hours are offsets from the hour of the cell time (`hour`) instead of hours of the day |
| `years` | array of 2 int | none | two ints | climatology: set the year of the window start and end |
| `backup_day` | bool | `false` | | move the window one day (24 h) earlier |
| `allow_missing` | bool | `false` | | `AllowMissing`: missing hours are skipped; otherwise one missing hour makes the result missing |
| `temp_not_mean` | bool | `false` | | `TempNotMean`: a Temperature parameter is not aggregated, the momentary value at the cell time is used |

Window rules:
- `hours` are hours of the local day of the cell time, in the mode of 9.1. Values above 23 run into
  the following days (`[8, 31]` is 08:00 to 07:00 next day), `first` may be negative down to -23
  (previous day). The window includes both ends.
- With `relative: true` each hour is added to the local hour of the cell time first.
- `backup_day` is applied first, then `years` sets the years of the start and end relative to the
  year of the window midpoint: the start gets `first` plus its year difference to the midpoint,
  the end `last` plus its difference. A window crossing New Year keeps its length, e.g. the
  Finnish local day 1.1.2026 (31.12.2025 22 UTC to 1.1.2026 21 UTC) with `[1961, 1990]` runs
  from 31.12.1960 22 UTC to 1.1.1990 21 UTC. Feb 29 becomes Feb 28 in a non-leap year. Years
  giving an end before the start (`first > last`) throw.
- Wind speed (the total wind speed parameter, `WindSpeedMS`) is never aggregated: the momentary value is
  used (one warning per server run), whatever the function.
- Without `aggregate`, the value at the cell time: interpolated in space for gridded data, the exact
  time step for point data (missing if the time is not in the data).

### 9.3 Number formatting (cell `format`)

All keys optional. A non-object `format` and an unknown key (e.g. `precison`) throw at init;
`precision` must be an int and `plus` a string.

| Key | Type | Default | Meaning |
|---|---|---|---|
| `precision` | int | `0` | Decimals, printf `%.<n>f` rounding. |
| `whole_from` | number | none | When `abs(value) >= whole_from` the precision is 0 (qdpress `%.(1)f` style: decimals only for small values). Compared to the unrounded value. |
| `plus` | string | `"none"` | `none`; `always` prefixes `+` to every non-zero value; `below_ten` prefixes `+` only when value `< 9.5` (qdpress `%(+)`), so `+3`, but `12`, and `-5` stays `-5`. |
| `zero_sign` | bool | page `zero_sign` (`true`) | `true`: printf semantics, a value that rounds to zero keeps its sign (`-0`, `-0.0`). `false`: a minus sign is dropped when no digit 1-9 remains. |
| `minus` | string | `"-"` | Text printed instead of the ASCII minus (e.g. U+2212). |
| `decimal_separator` | string | page `decimal_separator` (`"."`) | Replaces the decimal point. |
| `missing` | string | `"-"` | Text of a missing value (also overridden by the cell's `missing.text`). A value is missing when it is the data missing value (32700) or not finite. |
| `prefix`, `suffix` | string | `""` | Printed before (before the minus sign) and after the number; not printed for a missing value. |
| `locale` | bool | page `number_locale` (`false`) | `true` or `false`, else throws. `true`: the decimal separator, the minus sign and the digits come from the ICU number symbols of the layer language (the `-u-nu-` extension of the tag picks the digits: `ar-u-nu-arab` prints `١٢٫٥`); the explicit `decimal_separator` and `minus` of this format still win over them (the page `decimal_separator` does not). `zero_sign`, `precision`, `whole_from`, `plus`, `prefix` and `suffix` work as without it; `plus` still prints an ASCII `+`. The `negative` class condition tests the sign of the value as before (it does not depend on the localised minus text). Without a language (init time checks) it is not applied. A language ICU has no data for throws. Applies also to numbers without a `format` object when `press.number_locale` is true. |

Zero: an exact `0.0` prints as `0` (no decimals, no plus), a negative zero (`-0.0`, as stored in
some data) prints `-0` when `zero_sign` is true. `plus` and `whole_from` use the unrounded value.
The `negative` class condition tests the printed text after all these rules, so with
`zero_sign: false` a `-0.2` at precision 0 is not negative.

### 9.4 Time format tokens and languages

Used by `timetext.format`, `row_header`/`column_header` `format`, time cells, extreme `{time}` and
the chart axes and titles. Text outside tokens is copied. Token = `%` + optional flags + letter (or
`{skeleton}`). Unknown tokens, a trailing `%`, an invalid `%{...}`, an invalid language tag and a
language ICU has no data for throw (a format of `timetext` and time cells at init, the others at
render). A bad format or language at init fails the whole product even when a condition switches the
layer off.

**Languages** are BCP 47 tags: `fi`, `sv`, `en`, `ar`, `ru`, `pt-BR`, `zh-Hant`, `sr-Latn`, ...
The tag must parse and ICU must have date data for its language, else it throws (no silent
fallback to English). Unicode extensions choose calendar and digits for `%{...}` only:
`th-u-ca-buddhist`, `ar-u-nu-arab`, `ne-u-nu-deva`. Only the `-u-` extension with the keywords `ca`
and `nu` is accepted: private use (`-x-`), other extensions and other `-u-` keywords throw. Variants
are kept (`ca-ES-valencia` is not `ca-ES`; its fallbacks are `ca-ES`, then `ca`).

**`fi`, `sv` and `en` use the compiled-in house-style names and case code** (never ICU), also for a
tag whose language subtag is one of them (`sv-FI`, `SV`, `en-GB`): their output does not depend on
the ICU version. For every other language the names come from ICU.

| Token | `fi`, `sv`, `en` (compiled-in) | Other languages (ICU) |
|---|---|---|
| `%A` | weekday name (`maanantai`, `måndag`, `Monday`) | weekday, stand-alone, wide (`понедельник`) |
| `%a` | short weekday (`ma`, `må`, `Mon`) | weekday, stand-alone, abbreviated (`пн`) |
| `%B` | month name (`tammikuu`, `januari`, `January`) | month, stand-alone, wide (`ноябрь`) |
| `%#B` | partitive: Finnish adds `ta` (`tammikuuta`), nothing for `sv`, `en` | month, format (in date) context, wide (Russian genitive `ноября`) |
| `%b` | short month (`tammi helmi maalis huhti touko kesä heinä elo syys loka marras joulu`, `jan feb mar apr maj jun jul aug sep okt nov dec`, `Jan` ... `Dec`) | month, stand-alone, abbreviated (`нояб.`) |
| `%{skeleton}` | ICU style, see below | ICU style, see below |
| `%d` | day of month, 2 digits | same: Gregorian, ASCII digits |
| `%m` | month number, 2 digits | same |
| `%H` | hour 0-23, 2 digits | same |
| `%M` | minute, 2 digits (always padded) | same |
| `%Y` | year, 4 digits | same |
| `%y` | year, 2 digits | same |
| `%%` | a percent sign | same |

Flags (before the letter): `2` the token shows the second time of a `timetext` with `second` (section 5;
elsewhere it throws): `%-d.%-m.–%2-d.%2-m.` on 16 November and 21 December gives `16.11.–21.12.`, the
second time may be in another month or year (`%Y–%2Y`); `-` no zero padding (`d`, `m`, `H` only, ignored for others); `^` upper
case (names and `%{...}` only; throws for other tokens); `~` capitalised first letter (names and
`%{...}` only; throws for other tokens; `^` wins when both are given); `#` partitive (`%#B` only,
ignored on other tokens). In `fi`, `sv` and `en`: `^` upper-cases ASCII letters and `ä ö å é`
(`%^B` = `KESÄKUU`), `~` the first letter (`%~a` = `Su`, `%~A` in `sv` = `Söndag`, `%~#B` =
`Marraskuuta`). In other languages `^` is upper case with the rules of the language (ICU: Turkish
`%^A` of `Pazartesi` is `PAZARTESİ`) and `~` title-cases the first character (grapheme) with the
language's rules; both change nothing for scripts without case.

**`%{skeleton}`** (all languages, `fi`, `sv` and `en` included): an ICU date skeleton such as
`MMMMd`, `yMMMMEEEEd`, `Hm`, `MMMy`. The best pattern of the language is made by ICU and the time is
formatted with it: `%{MMMMd}` on 23 November 2026 gives `23. marraskuuta` (`fi`), `23 november`
(`sv`), `November 23` (`en`), `23 ноября` (`ru`). The output is always ICU style, also in `fi`,
`sv` and `en` (`%{MMMd}` in `sv` gives `23 nov.`); the tokens above remain the way to the house
style. It is the only token that honours the calendar and digit extensions of the tag
(`th-u-ca-buddhist` and `%{y}`: `พ.ศ. 2569`; `ar-u-nu-arab` and `%{d}`: `٢٣`); plain `%Y` and `%d`
stay Gregorian with ASCII digits. The flags `^` and `~` apply to the whole output. An empty
skeleton, an unterminated `%{` and a skeleton with a character that is not an ICU date pattern letter
throw; so do the time zone letters `z Z v V O X x` (the text is always the local time of the layer
zone, there is no zone name to print). The formatted time is the same local time as for the other tokens (9.1).

**Translation objects** (`{"fi": ..., "sv": ..., "default": ...}` in the layer `text`, `display`,
`names`, text cell `text`, chart title `text`): the language is looked up with BCP 47 fallback: the
tag as written, then the tag with trailing subtags removed one at a time (`sv-FI` finds `sv`,
`zh-Hant-TW` finds `zh-Hant`, then `zh`; extensions such as `-u-nu-arab` are ignored), then the same
for the plugin default language, then `default`. Tags without subtags (`fi`, `sv`, `en`) behave
as before.

House-style names for any language: `press.names` (section 3).

Names of `fi`, `sv` and `en` are lower case in Finnish and Swedish; use `~` for the capitalised
forms of qdpress (`Ww`, `Wwww`, `Nnnn`). Text layout for complex scripts (shaping, right-to-left,
font fallback, line breaking without spaces) is not part of this: such languages print the right
names, the layout may be off.

### 9.5 CSS classes of cell texts

CSS is applied through the layer `css` style sheet and `attributes`. The class attribute of a cell
text or symbol is, in order: the cell `class`; then the first matching `classes[]` rule; for a
missing value instead `missing.class`; for a `text` cell the `class` of the matching `texts[]` entry
comes last. Joined with one space, empty parts omitted. Stripes, grid lines and headers use the
`class` of their own blocks. There is no class derived from the parameter name.

### 9.6 Conditions

Any layer (of any type, also nested ones) and any view may have a `condition`. When it does not
hold, the layer or view generates nothing: no element, no empty group and, with
`qidattributes=1`, no `data-qid` (the editor can tell switched-off nodes by their absence). It is
evaluated when the layer or view is about to be generated. `condition` is a press feature: with
`press.enabled = false` in the plugin configuration a `condition` key throws, like the press
layers. It works in products without a `press` block (then `press.tz` is UTC and there are no
customer settings), but is meant for press products.

```json
"condition": { "weekdays": [2, 4], "dates": ["3103-2909"], "min_run_hour": 14,
               "switch": "snow_season", "not": false }
```

| Key | Type | Default | Description |
|---|---|---|---|
| `weekdays` | array of int | none (any day) | Non-empty, each `1`, `2`, `3`, `4`, `5`, `6` or `7` (ISO: 1 = Monday, 7 = Sunday), else throws. Holds when the product day is one of the weekdays. |
| `dates` | array of string | none (any date) | Non-empty, each `"ddmm-ddmm"` with a valid day and month (2902 allowed), else throws. Holds when the product day is in any of the inclusive ranges; a range whose end is before its start wraps the year (`"0112-2802"` = 1.12. - 28.2.). |
| `min_run_hour` | int | none (any hour) | 0-23, else throws. Holds when the hour of the run time in `press.tz` is at least this. |
| `switch` | string | none | Any non-empty name, else throws. Holds when the customer switch is on for the product day (see `settings` below). |
| `data` | object | none | Data availability, see `condition.data` below. Holds when the producer's querydata has the given time and, by default, a non-missing value of the parameter at it. |
| `not` | bool | `false` | `true` or `false`, else throws. `true` negates the result of all the other keys. |
| `on` | string | `"product"` | `product`, `run`, else throws. The day `weekdays` and `dates` refer to: `product` the product day (including `dayshift`), `run` the day of the run time in `press.tz` without `dayshift`. qdpress evaluates its weekday and date directives on the run day (`-s` shifts only the data days), so converted products use `run`. `switch` and `data` always use the product day. |

All given keys must hold (AND); `{}` always holds and `{"not": true}` never. Unknown keys and bad
values throw `Condition does not have a setting named '<key>'` or a message naming the key.
For OR, use several layers.

#### `condition.data`

Replaces the qdpress behaviour of silently dropping the texts of a segment whose data time is
missing (for example "coldest the night before last" when last night's observations have not
arrived yet): put the same `condition` on the layers that depend on that data.

```json
"condition": { "data": { "producer": "pal_skandinavia", "parameter": "Temperature",
                         "day": -1, "hour": 18 } }
```

| Key | Type | Default | Description |
|---|---|---|---|
| `producer` | string | required | Querydata producer. An unknown producer (no data for it) throws; it is a configuration error, not a false condition. |
| `parameter` | string | required, except with `require: "time"` | Parameter name as in `table` cells, for example `Temperature`. An unknown name or a parameter the data does not have throws. With `require: "time"` the key is optional: a time check does not need a parameter, and without it the condition cannot fail because the newest data lacks a parameter (the converter omits it); a given parameter is still checked. |
| `day` | int | required | Days from the product day (9.1, including `dayshift`), negative for earlier days. |
| `hour` | int | required | 0-23 else throws. Wall clock hour in `hour_tz` (default `press.tz`) on that day; a nonexistent local hour (spring forward) moves one hour forward, as in `table`. |
| `hour_tz` | string | `press.tz` | A time zone name (unknown or empty throws): the zone of `hour`, as in `timetext`. `"UTC"` gives a fixed UTC hour that does not move with daylight saving time (the converter uses it: a segment qdpress places at 12 UTC is found at 12 UTC in summer and winter). The day offset is counted from the product day in that zone as the date of the hour. |
| `location` | object | none (any location) | `{"longitude": 24.94, "latitude": 60.17}`, both required numbers. Tests that point only: the nearest station of point data (without a distance limit: any station of the data counts, however far), or the value of grid data interpolated in space at the exact time (missing outside the grid). Without it any location or grid point with a value at that time makes the condition hold; grid data is scanned until the first valid value. Not used with `require: "time"`. |
| `require` | string | `"value"` | `value`, `time`, else throws. `value`: the data has the time and a non-missing value. `time`: the data has the time, whatever the values (as qdpress, which keeps a segment whose data time exists). |

Holds when the data has exactly that time (never interpolated in time, also with `location`) and,
with `require: "value"`, a non-missing value. A time not in the data, or only missing values with
`require: "value"`, gives false (the layer is dropped); `"not": true` inverts that. `producer`, `day` and `hour` are required, `parameter` too unless `require` is `"time"`, and unknown keys throw. The newest data
of the producer is used. The layer hash includes the hash of the producer's model and the
evaluated result, so a cached image changes when the data arrives.

**Context.** The product day is that of 9.1 (valid time of the layer or view in `press.tz`, which
includes `dayshift`, which applies to press products only); a layer without a valid time uses
the run time moved by `dayshift` instead.
The run time is the Dali request parameter `runtime` (an ISO time such as `20261122T1300`, UTC
unless the string says otherwise; a value that does not parse makes the request fail), else the
wall clock at the start of the request. WMS, WMTS and tile requests ignore `runtime` and `dayshift`.
The run day (`"on": "run"`) is the date of the run time in `press.tz`.

**Customer settings file.** `press.settings` names a JSON file in the customer directory (for
example `press/settings.json`); it replaces the qdpress global `inc/season_status.txt` and is
meant to be edited by the editor. It is read once per request. A product without
`press.settings`, or a missing file, means empty settings. Unknown keys, values other than those
below, bad date ranges and invalid JSON throw an error naming the file.

```json
{
  "switches": {
    "snow_season": { "value": "default", "default_dates": ["0111-3004"] },
    "summer": { "value": "off" },
    "pollen_season": { "value": "on" }
  },
  "variables": { "H": 0.04 }
}
```

#### `settings`

Top level of the settings file.

| Key | Type | Default | Description |
|---|---|---|---|
| `switches` | object | `{}` | Switch name (any string) to a switch object, see `settings.switches.<name>`. A switch not listed is off, except the built-in default of `winter_time`. |
| `variables` | object | `{}` | Variable name (any string) to a number, see `settings.variables.<name>`. |

#### `settings.switches.<name>`

| Key | Type | Default | Description |
|---|---|---|---|
| `value` | string | `"default"` | `"on"`, `"off"` or `"default"`, else throws. `"on"` and `"off"` are used as is; `"default"` uses `default_dates`. |
| `default_dates` | array of string | none | Each `"ddmm-ddmm"` as in the condition `dates`, else throws. With `value` `"default"`, the switch is on when the product day is in any of the ranges. Without them the switch is off, except `winter_time`, whose built-in default is "no daylight saving time in `press.tz` on the product day at 12 UTC" (qdpress `Talviaika = OLETUS`, "todellinen"). |

#### `settings.variables.<name>`

| Key | Type | Default | Description |
|---|---|---|---|
| `<name>` | number | none | A number, else throws. The qdpress `$#` variables (precipitation thresholds). Used as `"$<name>"` range bounds of `multisymbol` cells (4.8); conditions do not use them. |

Switch names are free strings. The qdpress `season_status.txt` names map to:

| qdpress | switch | qdpress `#if` |
|---|---|---|
| `Lumikausi` | `snow_season` | `#ifSnowPeriod` |
| `Talviaika` | `winter_time` | `#ifWinterTime` |
| `Kesä` | `summer` | `#ifSummer` |
| `Siitepölykausi` | `pollen_season` | `#ifPollenPeriod` |

Other qdpress conditions: `#ifConditionDateDDMM-DDMM` → `dates`, `#ifConditionHourN` →
`min_run_hour: N`, weekday conditions (`#ifFriday`, `#ifConditionDayTuTh`, ...) → `weekdays`,
`#ifNot...` → `not: true`, `#...Else` blocks → a second layer with `not: true`.
`Ennakko` / `-s` → request parameter `dayshift`. qdpress has built-in season defaults (for
example summer 31.5.-31.8.); here only `winter_time` has one, so give the others
`default_dates` in the settings file (`"summer": {"default_dates": ["3105-3108"]}`).
`#ifPollenOrSnowPeriod` has no equivalent (a condition has one switch and no OR): define a
switch of its own in the settings file, e.g. `pollen_or_snow_season`.

**Caching.** The hash of a layer or view with a condition includes the condition, the product day
(when `weekdays`, `dates` or `switch` is used), the run hour (only with `min_run_hour`), and for a
switch the path, modification time and size of the settings file, so editing the file or the
clock passing the hour invalidates cached products. `dayshift` is in the hash of every layer
through the shifted valid time.

Test products: `press_conditions` (with `runtime` and `dayshift` variants, settings in
`test/dali/customers/test/press/settings.json`).

### 9.7 View time `at` (embedded maps)

A top level view of a press product may give its valid time with `at` instead of `time`. It is
meant for maps embedded in a page, for example a temperature map of tomorrow 12 UTC drawn by an
`isoband` layer, whose layers only know the generic `time`. Before the product is initialized
(after the default product time and the `dayshift`, 9.1) `at` is replaced by the absolute UTC
`time` of the view; the layers of the view inherit it as usual, and the product hash sees the
resolved time. Only views of products with a `press` block are resolved (elsewhere `at` stays an
unknown key). A view with both `at` and `time` throws; an unknown key in `at` throws
`Table layer: unknown setting '<key>' in at`.

| Key | Type | Default | Description |
|---|---|---|---|
| `day` | int | `0` | Day offset from the base day. Not an integer throws. |
| `hour` | int | `12` | 0-23, else throws. Wall clock hour in the `localtime` zone. |
| `localtime` | string | `"product"` | `"utc"` or `"product"` (`press.tz`), else throws. The table modes `station` and `legacy` need a location and are not allowed. |
| `on` | string | `"product"` | `"product"`: the base day is the product day (moved by `dayshift`); `"run"`: the run day (request `runtime`, else the wall clock, in `press.tz`, not moved by `dayshift`), as the condition key `on` (9.6). A map that production draws once a day relative to its own run, such as the qdpress partials (`time now +1 12`), uses `"run"`. |
| `latest` | bool | `false` | `true`: the last valid time of the querydata of the view `producer` (else the product `producer`); used for analyses whose time is that of the newest data (kriging maps). Cannot be combined with the other keys (throws). No querydata for the producer throws. |

A nonexistent local time (spring forward) resolves one hour later, as in tables.

```json
{ "qid": "partial", "at": { "day": 1, "hour": 12, "localtime": "utc", "on": "run" },
  "projection": { "crs": "EPSG:3067", "bboxcrs": "EPSG:4326", "x1": 19, "y1": 59.5,
                  "x2": 32, "y2": 70.2, "xsize": 400, "ysize": 656 },
  "layers": [ { "qid": "t", "layer_type": "isoband", "parameter": "Temperature", ... } ] }
```

Positioning a view on the page uses ordinary Dali means: the view `projection` gives its own
size, an inner `tag: "g"` group with `transform: "translate(x,y) scale(sx,sy)"` places and scales
it, and a `clip-path` attribute of the view (a `clipPath` in `defs.layers`) clips it in page
coordinates. The `qdpress -J` converter writes embedded partial maps this way, sharing the map
definition between the page and a standalone product with `json:`/`ref:` includes.

A partial that shows a sum over time (the qdpress 3 day precipitation forecast, qdscript
`SUMT(-72,0,PAR353)`) uses the isoband key `time_aggregate: "sum"` with the generic
`interval_start` (minutes): the isobands of the sum of the querydata time steps in
(valid time - interval_start, valid time] (`docs/reference.md`, isoband layer; test product
`press_isoband_sum`).

The `contours[]` entries of a `weathermap` block (8.5) take the same `at` (the layers nested in the layers of a view are searched); in a superblock definition use `time`.

Test products: `press_view_at` (all modes, `runtime` and `dayshift=1`), `press_view_at_bad`.

### 9.8 Contour smoothing equivalent to shape2ps / qdcontour2

The press partial maps used to be drawn by shape2ps and qdcontour2, which smooth the data grid with
newbase `NFmiSmoother` `PseudoGaussian <factor f> <radius a>` before contouring and then fit Bezier
curves to the contours (`bezier tight|approximate <maxerror>`). The converted Dali views
(`dali/resources/layers/partials/*.json` in wms-conf) reproduce this with existing Dali
settings only; no PseudoGaussian port is needed (experiment of 2026-11-25, 1549 runs).

**Grid smoothing.** The PseudoGaussian weight of a point at distance `d <= a` is
`a² / (a² + (f·d)²)` (a truncated Lorentzian; `d` and `a` in output pixels for shape2ps, in metres
of the area for qdcontour2, converted to pixels with the view's metres per pixel). Its per-axis
variance is

    var = ½ · ∫₀ᵃ r³ w dr / ∫₀ᵃ r w dr        (18.57 px² for f = 2, a = 10)

Dali's isoband/isoline grid smoother `"smoother": {"method": "box", "radius": R, "passes": P}`
(Trax, in grid index space, window `2R+1` cells, `P` passes) has the per-axis variance
`P · ((2R+1)² − 1) / 12` cells². Match the two with the grid cell size in output pixels
(`cell px = grid cell metres / view metres per pixel`):

    target = var / (cell px)²
    choose the smallest P in 2..4 with an integer R whose variance is within 15 % of target,
    else the closest (R, P) with P in 2..4; no smoother when target < 0.5 cells²

A `PseudoGaussian` without numbers (shape2ps radius 0; qdcontour2 default radius 1 m) means no
smoother. Grid cell sizes used: `pal_skandinavia` 7490 m, `ecmwf_eurooppa_pinta_xh` 12760 m.
Results: Europe temperature maps (`PseudoGaussian 2 10`) box R = 6, P = 2, mean distance to the
shape2ps contours 2.6 → 0.3 px; Europe pressure (qdcontour2 radius 100 km, factor 2) box R = 3,
P = 3, 0.8 → 0.3 px. The contour `filter` smoothers (gaussian, tukey, taubin, …) and Bezier
fitting alone cannot reproduce the effect (best ≥ 2.1 px).

**Bezier fitting.** All converted contour layers use `"filter": {"bezier": {"accuracy": 2,
"maxdepth": 8}}` (Dali's minimum accuracy is 2 px; shape2ps used maxerror 1–5). It makes the
curves smooth without moving them (+0.03–0.1 px). With no smoothing filter configured Dali skips
the validity backoff, so `"validate": false` is not needed.

**Precipitation sums.** Dali's `time_aggregate` over 72 hourly steps (`interval_start` 4320) is the
correct 3-day sum. The qdscript `SUMT(-72,0)` of the old map adds 73 hourly values, i.e. a 73-hour
sum (an off-by-one of the old production), so the maps differ slightly by design.

## 10. Not yet supported

- Per-location time headers in `station` mode (all headers are in the product zone), weighted
  means in `aggregate`, text layout for complex scripts (shaping, right-to-left, font fallback).

## 11. Editor support

An editor preview can map a click on the rendered SVG back to the JSON node that produced it.
Add `qidattributes=1` (or `qidattributes=true`) to a Dali request. `0`, `false` or leaving the
parameter out disables the marking; any other value makes a Dali request fail with an error
naming the parameter:

```
/dali?customer=test&product=press_qid_marking&time=200808051200&qidattributes=1
```

The rendered elements then carry `data-qid` attributes:

- The outermost element a layer emits gets `data-qid="<qid>"`, where `<qid>` is the layer's
  `qid`. This applies to every layer type, not only press layers, and to layers nested in
  another layer's `layers` (for example inside a `tag: "g"` group), so a click on an inner
  element can be resolved to the innermost layer by walking up to the nearest ancestor with a
  `data-qid`.
- Each entry of a tag layer's `tags` array gets `data-qid="<qid>/<index>"`, with a 0-based
  index into the array; the group wrapping the entries gets the plain `<qid>`.
- Each location of a `pointgrid` layer is wrapped in a `<g data-qid="<qid>/<index>" data-x="<X>"
  data-y="<Y>">`, with a 0-based index into `locations` and the projected anchor of the place
  before its `dx`, `dy` offset in view pixels (12.3), so an editor can drag the station and write
  the offset back to `place`.
- Each view's `<g>` gets `data-qid="<qid>"` with the view's `qid`, so a click on a positioned
  map resolves to its view node.
- Layers and views without a `qid` get no attribute.
- Layers and views whose `condition` does not hold (9.6) emit nothing and get no attribute.

```xml
<g data-qid="v1">
 <g data-qid="panel" transform="translate(10,30)">
  <g data-qid="items">
   <rect data-qid="items/0" .../>
   <text data-qid="items/1" x="4" y="14">Otsikko</text>
  </g>
  <g data-qid="taulukko" ... id="taulukko">...</g>
 </g>
 <circle cx="280" cy="180" data-qid="dot" r="5"/>
 <text data-qid="t1" font-size="10px" x="10" y="15">keskiviikko 6.8.</text>
</g>
```

The element marked is the first one the layer adds to the output. When that entry has no start
tag of its own (a plain `tag` layer such as a single `circle`, or the background, map, grid and
WKT layers which emit bare elements) the first of its child elements is marked instead. An
element already marked by an inner layer keeps the inner, more specific qid. Known limitations:

- A `group` layer writes a `<g>` carrying its qid (8.3); the same holds for the blocks and
  superblocks that derive from it.
- A layer that emits several sibling elements without a wrapping group gets only the first
  element marked.
- Layers that emit nothing (no data, not valid at the requested time) get no attribute.
- Layers inside `defs` are not marked.

The marking is off by default and the output without the parameter is unchanged. The flag is
part of the product hash, so marked and unmarked responses are cached and ETagged separately.
WMS GetMap, WMTS and OGC API Tiles requests ignore the parameter, whatever its value.

## 12. Layer `pointgrid`

Replaces the qdpress `#Segment` station placement (`PlaceOnMap`): the cells of a `table` (numbers,
symbols, texts) drawn at the locations on a map instead of in a grid. The layer belongs inside a
view with a map projection: positions are computed with the layer's projection (the view's, or the
product's), as for the `longitude`/`latitude` of a `tag` layer. Requires querydata (`producer`) when
`cells` has other than `name` and `time` cells.

The data point and the drawing position are separate: the value is read at the location's
`longitude`/`latitude` and drawn at its `place` (default: the data point). qdpress products
deliberately read a climatologically representative point (for example inland) and show it at the
named town on the coast.

Output: one `<g>` with the layer `attributes` (and `id="<qid>"` unless `attributes.id` is given,
`data-qid` with `qidattributes`, see 11), the cells of all locations directly inside it, in
location order and within a location in `cells` order. There is no position based culling: every
location is drawn even if its place is outside the view, so that a cell `dx`/`dy` can bring it
onto the map; the view clips the pixels. A place that cannot be projected to the view throws
`Pointgrid layer: the place cannot be projected to the view`.

Nested objects (`locations[]`, `place`, `at`, `cells[]` and their blocks) reject unknown keys
with the same `Table layer: unknown setting '<key>' in <context>` messages as the table.

### 12.1 Layer keys

| Key | Type | Default | Description |
|---|---|---|---|
| `locations` | array of object | required | Non-empty array, else throws. See 12.2. |
| `at` | object | none | The one time of all locations, see 12.4. Omitted: all defaults (day 0, hour 12). The generic `time` key keeps its usual meaning, the valid time (1). |
| `thin` | object | none | Thinning of repeated values close to each other, see 12.7. |
| `cells` | array of object | `[]` | Cell definitions exactly as in the table (4.8, including `texts[]`, `classes[]`, `missing`, `aggregate` and `name` cells), evaluated for every location. `dx`,`dy` are offsets from the location's place. `active_rows` lists location indexes (0-based), `active_columns` throws. A number, symbol or text cell may have `isoline_label` (12.8). Not an array throws. |

A pointgrid without `cells` draws nothing and needs no data, unless the projection is
`crs: "data"` (the querydata of the layer producer then defines the view). Neither does a pointgrid
with only `name` cells (`press_pointgrid_names.json`).

### 12.2 `locations[]`

| Key | Type | Default | Description |
|---|---|---|---|
| `name` | string | `""` | Name of the location, used in error messages only. |
| `display` | object | none | As in the table (4.2); drawn by `name` cells. |
| `longitude` | number | required | Data point: the value is read here. Throws `... needs coordinates` if missing. |
| `latitude` | number | required | |
| `tz` | string | none | Time zone name. For `localtime: "station"` a missing `tz` is looked up from the data point at init. |
| `place` | object | none | Drawing position, see 12.3. Omitted: the data point projected to the view. |

The data is read at the nearest point (point data) or interpolated (gridded data) at the data
point. A data point outside the data gives missing cells (`missing` rendering).

### 12.3 `place`

Either `longitude` and `latitude`, or `x` and `y`, optionally with an offset `dx`, `dy`. A place
with only `dx` and/or `dy` means the data point moved by the offset. Giving coordinates of both
kinds, an empty place, or only one key of a pair throws.

| Key | Type | Default | Description |
|---|---|---|---|
| `longitude` | number | none | Drawing position, projected with the view projection. Requires `latitude`. |
| `latitude` | number | none | Requires `longitude`. |
| `x` | number | none | Drawing position in view pixel coordinates (SVG user units), not projected. Requires `y`. |
| `y` | number | none | Requires `x`. |
| `dx` | number | `0` | Offset in pixels added to the projected position (or to `x`), after the projection and before the `dx` of each cell. Allowed with both forms and alone. The editor writes the dragged station here. |
| `dy` | number | `0` | As `dx`, vertical. |

With `qidattributes=1` (11) each location is wrapped in `<g data-qid="<qid>/<index>"
data-x="<X>" data-y="<Y>">`, with `<index>` the 0-based index in `locations` and `data-x`,
`data-y` the projected anchor in view pixels before the `dx`, `dy` offset, rounded to 0.01 (for
example `167.85`, `-5`). All the cells of the location are inside the group. Without the flag
there is no wrapper.

### 12.4 `at`

As the table `times` (4.3), but with a single day.

| Key | Type | Default | Description |
|---|---|---|---|
| `day` | int | `0` | Day offset from the product day (9.1). Not an integer throws. Negative offsets allowed. |
| `hour` | int | `12` | 0-23, else throws. Wall clock hour of the cell time in the local time mode. |
| `localtime` | string | by `press.compat`: `"product"`, or `"legacy"` for `compat: "qdpress"` | `"utc"`, `"product"`, `"station"` or `"legacy"`, else throws. See 9.1. |

An `aggregate` block of a cell (9.2) uses the local day of this time, as in a table column.

### 12.5 Example

Test product `press_pointgrid` (EPSG:3067 view of Finland):

```json
{ "qid": "kartta", "layer_type": "pointgrid", "css": "press/table.css",
  "attributes": { "font-family": "Roboto", "font-size": "11px", "text-anchor": "start" },
  "locations": [
    {"name": "Helsinki", "longitude": 24.94, "latitude": 60.17},
    {"name": "Kokkola", "longitude": 24.55, "latitude": 63.70,
     "place": {"longitude": 23.13, "latitude": 63.84}},
    {"name": "Edge", "longitude": 21.6, "latitude": 63.1, "place": {"x": -5, "y": 200}}
  ],
  "at": { "day": 0, "hour": 12, "localtime": "utc" },
  "cells": [
    { "type": "number", "parameter": "Temperature", "class": "temp", "dx": 8, "dy": 0,
      "format": { "precision": 1 }, "missing": { "text": "-", "class": "missing" } },
    { "type": "symbol", "parameter": "WeatherSymbol3", "class": "weathersymbol",
      "dx": 8, "dy": -16, "scale": 0.3,
      "symbols": [ { "value": 1, "symbol": "weather/1_II/1" } ] }
  ] }
```

Kokkola shows the value of the inland point at the coast; Edge is placed 5 pixels left of the map
and its cells are drawn at `x = 3`.

### 12.6 Masks of a cell: `inside`, `outside`, `intersect`

Opt-in keys of a pointgrid cell (a table cell throws), so that for example a snow symbol is drawn
only inside a shape or only where it is freezing. Without them the output and the hash are
unchanged. The `weathermap` items (8.5) pass them through.

| Key | Type | Default | Description |
|---|---|---|---|
| `inside` | object or array | none | A shape (a Map: `schema`, `table`, `where`, ...; usually the include `"json:shapes/<name>.json"`) or an array of them. The cell is drawn only for locations whose data point (`longitude`, `latitude`) is inside all of them. A shape that cannot be fetched throws. |
| `outside` | object or array | none | The cell is not drawn for locations whose data point is inside any of the shapes. |
| `intersect` | object or array | none | Intersections as in the isoband layer (`parameter`, `lolimit`, `hilimit`, `value`, `multiplier`, `offset`, `unit_conversion`): the cell is drawn only where the values of the parameters at the data point and the cell time satisfy the limits (the Dali Intersection semantics: all intersections must hold, a missing value does not exclude). The values come from the layer data; `producer`, `level` and `interpolation` of an intersection are not used. |

Not an object or a non-empty array throws. The shapes are in the CRS of the view; the data point is
transformed to it. Test products `press_weathermap_masks.json` (`checks/press_weathermap_masks.sh`).

### 12.7 Thinning of the points: `thin`

Opt-in layer key that drops repeated labels close to each other, the qdpress `DistanceCheck x y`
(`NFmiPressParam::CheckAndSetDistance`): a point is dropped when an already accepted point with the
same key value lies within a box. Without `thin` the output and the hash are unchanged (the hash
includes `thin` only when present). Not an object, an unknown key or a missing `dx`/`dy` throws.

| Key | Type | Default | Description |
|---|---|---|---|
| `thin.dx`, `thin.dy` | number | required | Box half-sizes in layer pixels, positive. A point is compared with the accepted points within `|Δx| < dx` and `|Δy| < dy` of its drawn position. |
| `thin.by` | string | `"value"` | `"value"`: drop only when the accepted point has the same key value (qdpress); `"any"`: drop any point within the box (plain distance thinning). Other values throw. |
| `thin.cell` | int | `0` | Index in `cells` of the key cell (>= 0, must be a cell of the layer, else throws). Its value is read at the location and time as the cell is drawn: after `aggregate` and `factor`. |
| `thin.round` | number | `1` | The key value is rounded (half away from zero) to a multiple of this before comparing (qdpress: the integer `round`). Positive. |
| `thin.group` | string | none | Opt-in. Pointgrid layers of one product rendering with the same `group` share one list of accepted points, in draw order (the qdpress list of one `#Segment`, kept over all its time steps and never cleared). Compared in page coordinates, see below. Without `group` every layer has its own list (unchanged; the hash includes `group` only when set). Not a non-empty string throws. |

- The points are tested in `locations` order; a point that is accepted is remembered, a dropped one
  is not. A dropped point draws none of its cells (the whole symbol group: a value and its
  background symbol) and no editor group (`data-qid`).
- The position of a point is its drawn position: after `place` and the place `dx`/`dy`, before the
  cell `dx`/`dy`.
- A point whose key value is missing is never dropped by `"value"` and never remembered; with
  `"any"` the key is not used (a missing value is thinned like any other point).
- The key cell is evaluated for every location, whatever its `active_rows` or masks.
- `thin.group`: qdpress compares the place of the symbol group on the page (`theAbsoluteRectOfSymbolGroup`,
  the station point including the shift of the time step), so the points of a group are compared
  at page positions: the drawn position in layer pixels plus the `x`, `y` translations of the
  enclosing `group` layers (also superblock and weathermap instances, which are groups). Other
  transforms (a `transform` attribute with a scale, a view placement) are not added: the layers of
  one group should be in the same view and projection, as the converter writes them. Each layer
  applies its own `dx`, `dy`, `by`, `round` to the shared list; a `"value"` layer compares only
  with the points remembered by `"value"` layers of the same rounded key, an `"any"` layer with all
  points. The list lives for one rendering of the product (the request), the layers see it in
  draw order (a layer skipped by its `condition` neither reads nor adds points). Test
  `press_pointgrid_thin_group` (two steps, the second in a group moved by 40, and a layer
  without a group).
- The converter writes `thin: {dx, dy, by: "value", cell, group}` for a segment with
  `DistanceCheck`, the key cell being the first number or letter cell of order <= 1, the box
  scaled like the other page offsets and `group` the qid of the segment (its pointgrids of all
  the time steps share the list as in qdpress). Test product `press_pointgrid_thin.json`
  (`checks/press_pointgrid_thin.sh`).

### 12.8 Isoline value labels: cell `isoline_label`

Opt-in key of a pointgrid `number`, `symbol` or `text` cell that draws the value as a label of an
isoline, the qdpress `EquidistanceMarking step half` and `EquidistanceAndAdjusting step radius`
(`NFmiParamRect::JustifyConturPlace`). The cell shows the value rounded to a multiple of `step`,
only where the field is near that multiple, so that the labels of a pressure field stand on the
isobars. Without the key the output and the hash are unchanged (the hash includes it only when
present). A table cell with `isoline_label` throws; a non-object, an unknown key, a missing or
non-positive number throws.

| Key | Type | Default | Description |
|---|---|---|---|
| `step` | number > 0 | required | Isoline interval. The value is rounded to the nearest multiple: `trunc((v + step/2) / step) * step` (qdpress casts to `long`, so -step/2 .. step/2 (excl.) all give 0 and the rounding is not symmetric for negatives). |
| `mode` | string | `"adjust"` | `"adjust"`: the label moves to the nearest crossing within `radius`, else nothing is drawn. `"snap"`: no move; drawn only when `|rounded - v| < tolerance`. Other values throw. |
| `radius` | number > 0 | required for adjust | Search distance in layer pixels. |
| `tolerance` | number > 0 | required for snap | Largest distance of the value from the multiple. |

- The value `v` is the cell value at the data point of the location after `aggregate` and `factor`;
  the value drawn (and mapped by `symbols`, `texts`, `classes`) is the rounded multiple. A missing
  value draws nothing (no missing text or symbol).
- `adjust`: the same cell value is read at `radius` pixels up, right, down and left of the
  placement point of the location (its place on the view, before the place and cell `dx`/`dy`,
  as qdpress searches around the station point), through the projection of the layer and the data
  of the layer (the cell value at that longitude/latitude, so bilinear as at the data point). For
  each direction where the multiple lies strictly between `v` and the sampled value the crossing
  distance is `|v - multiple| / |v - sampled| * radius`; the nearest one wins (the first of up,
  right, down, left on a tie) and the cell is drawn that far from its normal position in that
  direction. No crossing, or `v` exactly on the multiple: not drawn. A direction whose sample is
  missing or outside the projection is skipped (qdpress counts a missing sample as a very large
  value, which gives a false crossing at the data edge).
- **All four directions are used.** qdpress searches all four but its code only sets the shift for
  up and right (a copy-paste error, `else if (dirInd == 1)` three times); a label whose nearest
  crossing is down or left is dropped there. Dali moves it, so it draws more labels than qdpress.
- The shift is per cell and per location. Cells of one point with the same `isoline_label` and
  parameter (a value and its background symbol) get the same shift.
- With `thin` (12.7): a point whose key cell has `isoline_label` and is not drawn is neither
  dropped nor remembered; otherwise the key value is the rounded multiple and the position is the
  unshifted position of the point (qdpress order: the value, then `DistanceCheck` at the place of
  the symbol group, which the shift of a cell does not move).
- The layer `projection` must map the view pixels of the places to the map: for points placed by
  `place` `x`/`y` (the qdpress page points) it is the projection of the qdpress `#Map`, which the
  converter writes (polar stereographic `crs`, `bbox` in metres over the group's pixel frame);
  with the default (data) projection the samples would be read at the wrong places.
- The converter writes `isoline_label` for the cells with `EquidistanceAndAdjusting` (`mode`
  `"adjust"`, `radius` in page units = layer pixels) and `EquidistanceMarking` (`mode` `"snap"`,
  `tolerance` = half). Test product `press_pointgrid_isoline_label.json`
  (`checks/press_pointgrid_isoline_label.sh`).

## 13. Layer `extreme`

Replaces the qdpress `AreaMaximum` / `AreaMinimum` boxes: the minimum or maximum of a parameter
over all stations of point data or over a list of locations, drawn as one text with the value, the
place where it occurs and optional companion values read at the same place and time, e.g.
"Lämpimin eilen: +9,9 °C Maarianhamina" or the national records "−34,0 °C Utsjoki 1965". Requires
querydata (`producer`) with the `parameter`.

Records come from precomputed point querydata (production `extremevalues`, built by a data job):
one value per day at the record station, and the record year as parameter `Year` (291) at the same
station and time. The year is read with a companion (`{"year": {"parameter": "Year"}}`).

Candidates and selection:
- Without `locations` the candidates are all stations of point data, in data order, and `{place}`
  is the station name of the data (converted from ISO-8859-1 to UTF-8 when it is not UTF-8)
  mapped through `names`. Gridded data without `locations` throws `Extreme layer: extreme over
  grid data needs locations`.
- With `locations` the value is read at each location's `longitude`/`latitude` (point data: the
  nearest station, gridded data: interpolated) and `{place}` is the location's `display` name in
  the layer language, else its `name`.
- The value of a candidate is the value at the `at` time (point data: the exact time step), or
  with `aggregate` the aggregation over the hour window of the local day of the `at` time, exactly
  as a table cell (9.2).
- The extreme is the minimum or maximum of the non-missing values; on a tie the first candidate
  wins (records data: the data job orders the older year first). If every value is missing the
  layer draws the `missing` text.
- As in qdpress, a `PrecipitationAmount` extreme that is not positive has no place: `{place}` is
  empty and the companions are missing.
- Companions are read at the extreme's station (all-stations mode) or location at the time of the
  extreme when the aggregation found one (point data with an aggregate `function` of `min` or
  `max`), else at the `at` time.

Output: one `<text>` at `x`,`y` with the layer `attributes` (and `id="<qid>"` unless
`attributes.id` is given, `data-qid` with `qidattributes`, see 11), the text XML-escaped.

Styling by value: `classes` are the table cell class rules (9.5, first match wins) evaluated on the
extreme value, the sign as printed with `format` (a value that prints `-0` is `negative`, as in
table cells). The text's `class` is `attributes.class`, `class` and, without `parts`, the matching
rule's class, space separated, those that are given. A missing value matches no rule. With
`parts: true` the text is split into styled parts, each placeholder being a
`<tspan class="extreme-<name>">` (`extreme-value`, `extreme-place`, `extreme-time`,
`extreme-<companion>`); only the value `<tspan>` carries the matching rule's class, the `<text>`
does not (so a rule colours the number only); literal text of the template stays plain text between the
`<tspan>`s. The missing text is plain text without `<tspan>`s. Without `parts` the output is one
plain text as before.

### 13.1 Layer keys

| Key | Type | Default | Description |
|---|---|---|---|
| `parameter` | string | required | The parameter of the extreme (generic layer key), e.g. `Temperature`. Not available in the data throws. |
| `function` | string | required | `max` or `min`, else throws. |
| `locations` | array of object | none | Non-empty array of table locations (4.2, without `place`), else throws. Omitted: all stations of point data. |
| `at` | object | none | The time, as in the pointgrid (12.4): `day`, `hour`, `localtime`. `localtime: "station"` without `locations` throws. The generic `time` key keeps its usual meaning, the valid time (1). |
| `aggregate` | object | none | Time aggregation of each candidate over a window of the local day of the `at` time, the table cell `aggregate` block (9.2). |
| `companions` | object | `{}` | Companion values by placeholder name, see `companions.<name>`. A name that is not letters, digits and `_` (not starting with a digit) or is `value`, `place` or `time` throws. |
| `text` | string | `"{value} {place}"` | The text template. Placeholders: `{value}`, `{place}`, `{time}` and the companion names. An unknown placeholder, an empty one or an unterminated `{` throws at init. Other text is copied. |
| `format` | object | `{}` | Number format of `{value}` (9.3), with the page defaults. |
| `class` | string | none | Base CSS class of the `<text>`; without `parts` the matching `classes` rule's class is appended. Not a string throws. |
| `classes` | array of object | `[]` | Value classes, the table cell `classes` rules (9.1: `lolimit`, `hilimit`, `negative`, `class`), the first match wins. Evaluated on the extreme value with `format`. Not an array or an unknown key throws. |
| `parts` | boolean | `false` | `true`: every placeholder is a `<tspan class="extreme-<name>">` inside the `<text>`, see above. Not a boolean throws. |
| `time_format` | string | `"%H:%M"` | Format of `{time}` (9.4). The time is shown in UTC for `localtime: "utc"`, in the location's zone for `"station"`, else in `press.tz`. `{time}` is empty when the extreme has no time (no `aggregate` with `min` or `max`, or gridded data). |
| `names` | object | `{}` | Display names of data station names: `{"<station name in data>": {"fi": "...", "sv": "..."}}`. The layer language (with the tag fallback of 9.4), then the plugin's default language, else the data name. Not an object throws. |
| `place` | object | `{}` | How `{place}` is written (qdpress `#ExtremePlace` `MaxLength`, `Capitalize`, `FillWithUnderScore`), see `place`. Unknown keys throw. |
| `missing` | string | `"-"` | The whole text when every candidate is missing. |
| `x` | number | `0` | Text anchor position. |
| `y` | number | `0` | |

### `place`

The text of `{place}`, in the order of qdpress: the place (or `none`), cut to `max_length`, padded
with `fill`, then capitalised. The default (no key) leaves `{place}` as it is.

| Key | Type | Default | Description |
|---|---|---|---|
| `max_length` | int | none | At least 1, else throws. The longest text in characters (a UTF-8 `ä` counts one). A longer place is cut as qdpress `CutOffString`: at the last comma or space, the text before it without trailing commas and spaces, repeated until it fits; a text without any separator is cut to `max_length` characters plus a `.` (one character over the maximum). |
| `fill` | string | none | One character, else throws; needs `max_length`, else throws. The place is padded on the right to `max_length` characters with it (qdpress `FillWithUnderScore` pads with `_`). |
| `capitalize` | bool | `false` | `true`: qdpress `Capitalize`: the text is lower cased, then the first letter and the letter after every space is upper cased (`KEMI-TORNIO ÄÄNEKOSKI` gives `Kemi-tornio Äänekoski`). |
| `none` | string | `""` | The text of an extreme without a place (a `PrecipitationAmount` extreme that is not positive), before the cutting and padding: qdpress uses `-`, so `{"max_length": 5, "fill": "_", "none": "-"}` gives `-____`. |

### `companions.<name>`

| Key | Type | Default | Description |
|---|---|---|---|
| `parameter` | string | required | Parameter read at the extreme's place and time, e.g. `Year`. Not available in the data throws. |
| `format` | object | `{}` | Number format (9.3) with the page defaults: precision 0 and no plus sign unless given. A missing value prints the format's `missing` text. |

Unknown keys in a companion throw `Table layer: unknown setting '<key>' in companions.<name>`.

### 13.2 Example

Test product `press_extreme` (records from the test data `test/data/press/records_tmax`):

```json
{ "qid": "record_max", "layer_type": "extreme", "producer": "press_records_tmax",
  "time": "2026-11-22T00:00:00Z",
  "parameter": "MaximumTemperature24h", "function": "max",
  "at": { "day": 0, "hour": 0, "localtime": "utc" },
  "companions": { "year": { "parameter": "Year" } },
  "text": "{value} °C {place} {year}",
  "format": { "precision": 1, "plus": "always", "decimal_separator": ",", "minus": "−" },
  "x": 10, "y": 60, "attributes": { "font-family": "Roboto", "font-size": "10px" } }
```

draws `+9,9 °C Maarianhamina 1967`. The same product shows the warmest synop station at a time
mapped through `names`, the coldest 06-18 UTC minimum with its time (`aggregate` with
`allow_missing`), the minimum over five locations of gridded data and the `missing` text.

## 14. Layer `centres`

The pressure highs and lows of a gridded parameter, e.g. the letters of a marine weather fax
isobar map (replaces the centres qdpress got from an external job). The layer reads the whole
grid of the `parameter` at the `at` time, finds the local extrema in grid index space, converts
each extremum's grid point to the view projection and draws a letter or a symbol, optionally with
the value. Requires gridded querydata (`producer`) with the `parameter`: point data or a parameter
missing in the data throws. No data at the `at` time is not an error: the layer draws nothing and
outputs its empty `<g>` (with the `id`).

Two methods find the centres (`method`): `"window"` (the default) takes the local extrema of the
grid at the `at` time alone, `"persistence"` analyses all times of the data set together so that
the letters of an animation do not flicker or jump (14.3). The output and the marks are the same.

Extrema (method `"window"`): a grid point is a maximum (minimum) if its value is the strict maximum (minimum) of the
square window of `radius` grid cells around it and the range (maximum - minimum) of the window is
at least `min_prominence`. Of equal values (a plateau) the first point in row-major order (rows
first) is kept; a plateau wider than `radius` can give several points, one per window. Missing
values are ignored in the windows and are never extrema. Points within `radius` cells of the grid
edge are skipped (never extrema), so every tested window lies wholly inside the grid. A centre whose point is outside the
view is not drawn (unlike the `pointgrid`, which draws what its `place` offsets bring
inside).

Output: one `<g>` with the layer `attributes` and `id="<qid>"` unless `attributes.id` is given.
For each centre in grid row-major order a `<text>` (letter) or `<use>` (symbol, as in the table
symbol cells, with `transform="translate(x,y)"`) at the projected position, then, with `value`,
a `<text>` with the extremum's value at the position plus `value.dx`,`value.dy`. The page
settings give the number format defaults (9.3).

### 14.1 Layer keys

| Key | Type | Default | Description |
|---|---|---|---|
| `parameter` | string | required | The grid parameter (generic layer key), e.g. `Pressure`. |
| `method` | string | `"window"` | `"window"` or `"persistence"` (14.3), else throws. |
| `radius` | int | `8` | Method `"window"`: half width of the window in grid cells, at least 1, else throws. |
| `min_prominence` | number | `0` | Method `"window"`: minimum range of the window, in the unit of the parameter. Negative throws. |
| `at` | object | none | The time, as in the pointgrid (12.4): `day`, `hour`, `localtime`. `localtime: "station"` throws (there are no locations). The generic `time` key keeps its usual meaning, the valid time (1). |
| `high` | object | none | The mark of the maxima, see `high` / `low`. |
| `low` | object | none | The mark of the minima. At least one of `high` and `low` is required, else throws; the kind that is not given is not drawn. |
| `value` | object | none | Draw the value at each centre, see `value`. Omitted: no values. |
| `interval`, `min_depth`, ... | | | The settings of method `"persistence"`, see 14.3. |

The keys of the other method throw (`'radius' is a setting of method "window", not
"persistence"` and vice versa).

### `high` / `low`

| Key | Type | Default | Description |
|---|---|---|---|
| `text` | string | none | The letter (or text) drawn at the centre. Exactly one of `text` and `symbol` is required, else throws. |
| `symbol` | string | none | Symbol path, as in a table symbol cell, e.g. `weather/1_II/1`. |
| `scale` | number | `1` | Symbol scale. Used with `symbol` only. |
| `class` | string | none | CSS class of the `<text>` or `<use>`. |

Unknown keys throw `Table layer: unknown setting '<key>' in high` (resp. `low`, `value`).

### `value`

| Key | Type | Default | Description |
|---|---|---|---|
| `format` | object | `{}` | Number format of the value (9.3) with the page defaults. |
| `dx` | number | `0` | Offset of the value text from the centre. |
| `dy` | number | `0` | |
| `class` | string | none | CSS class of the value `<text>`. |

### 14.2 Example

Test product `press_centres` (producer `pal_skandinavia`, `Pressure` at 5.8.2008 03 UTC, 3
centres: two lows 984 and 997 hPa, one high 1017 hPa):

```json
{ "qid": "letters", "layer_type": "centres", "parameter": "Pressure",
  "at": { "day": 0, "hour": 3, "localtime": "utc" },
  "radius": 6, "min_prominence": 2,
  "high": { "text": "K", "class": "high" }, "low": { "text": "M", "class": "low" },
  "value": { "format": { "precision": 0 }, "dy": 14, "class": "centrevalue" },
  "attributes": { "font-family": "Roboto", "font-size": "16px", "text-anchor": "middle" } }
```

### 14.3 Method `persistence`

For isobar maps, especially animations and series of maps of one model run. A centre is a low
(high) that is **deep enough** and has a **closed drawn isobar** around it, and the letter stays
steady from one time to the next. All times of the data set are analysed together on the first
request that needs them; the result is cached in memory (LRU, 32 analyses; concurrent first
requests compute it once), so every map of the series uses the same tracks and a request only
looks up its time. The cache key is the data (querydata hash, modification and origin time), the
parameter, the level (the first one), the settings below and whether a DEM is available.

Algorithm (Wernli & Schwierz 2006 closed contours, measured with merge-tree persistence):

1. Per time, a coarse grid of one sample per `coarse` x `coarse` block (or the block minimum and
   maximum, `sampling: "minmax"`) is swept with a union-find in increasing (lows) or decreasing
   (highs) order. When two basins meet, the shallower one dies; its **depth** is the difference of
   the meeting level (the saddle) and its extremum. Touching the edge of the data or a missing
   value also ends a basin, so a centre at the edge or next to missing data has no depth. On a
   global grid the columns wrap around and the pole rows are not edges. Only about 7-9 % of the
   grid values of a data set are read.
2. Each basin at least `keep_depth` deep is refined at full resolution (the block and one block
   around it, then the steepest climb) to the grid extremum. It is a candidate if a multiple of
   `interval` lies within 2.5 hPa (or `slack`, if larger) of the range between the extremum and the
   saddle, and the mean terrain height of its grid cell is at most `terrain.max_height`. A basin
   less than `min_depth` deep that merged with a deeper basin of the same kind within `merge` km
   is a second top of that centre (one system), not a candidate.
3. The candidates are linked from one time to the next: the nearest one of the same kind within
   `speed` x the time step, then within `cluster` km if the old extremum, climbed to the new
   field, lies within `min_depth` of the new one (the top of a flat high moved to another bump).
4. A linked chain is drawn at the times where a drawn isobar closes around the centre to within
   `slack` (a multiple of `interval` strictly between extremum - `slack` and saddle + `slack`);
   up to `hold` hidden times inside a chain are drawn too. A drawn stretch needs at least one time
   with depth >= `min_depth` and a strictly closed isobar, two times, and `min_life` hours unless
   it touches the first or the last time of the data. Other times only need `keep_depth`
   (hysteresis). A stretch of a single time is drawn only when the data has one time or the time
   is the first or the last one of the data (a centre formed at the last step), and then only if
   it has the depth `min_depth` and a strictly closed isobar itself (no hysteresis, no slack).
5. The letter: the cells within `plateau` of the extremum (and inside its innermost drawn isobar)
   from the extremum, or from the previous letter position when that is within `seed` of the
   extremum in the same system; their weighted centroid is averaged over `smooth` times centred on
   this one (fewer at the ends of the track) and the letter goes to the plateau cell nearest to it.
   The drawn value is the value at that cell, at most `plateau` from the extremum.

Terrain: the heights come from the DEM of the geonames engine (`demdir` in geonames.conf), the
mean of the cell centre and the 8 half-way points to the neighbouring cells. Without a DEM the
mask is not applied (a warning is logged once); where the DEM has no data (NaN) it is not applied
either. Sea is 0 m.

| Key | Type | Default | Description |
|---|---|---|---|
| `interval` | number | `5` | The drawn isobar interval, the unit of the parameter. At least 0.01. |
| `min_depth` | number | `3` | Depth of a new centre. At least 0. |
| `keep_depth` | number | `0.6 * min_depth` | Depth a tracked centre keeps being drawn with. 0 to `min_depth`. |
| `coarse` | int | `4` | The coarse block in grid cells. At least 1. |
| `sampling` | string | `"sample"` | `"sample"`: one value per block; `"minmax"`: the block minimum / maximum (reads every value once; a closed coarse basin then is also closed at full resolution). |
| `slack` | number | `1` | Closed-isobar slack. 0 = strict (every drawn letter has a closed drawn isobar, more on/off flicker). |
| `hold` | int | `1` | Hidden times bridged inside a track. At least 0. |
| `terrain` | object / `false` | `{"max_height": 1000}` | Terrain mask: candidates on a grid cell higher than `max_height` metres (mean) are dropped (orographic pressure artefacts). `false`: no mask. Unknown keys throw. |
| `speed` | number | `100` | Tracking speed limit in km/h. Greater than 0. |
| `cluster` | number | `300` | Cluster link distance and plateau search radius in km. |
| `merge` | number | `600` | One system, one letter: a candidate less than `min_depth` deep whose basin merged with a deeper centre of the same kind within `merge` km (the col between them is shallower than `min_depth`) is a second top of that centre and is never drawn, not even by hysteresis. 0 turns this off. |
| `min_life` | number | `12` | Minimum lifetime in hours (and always 2 times). |
| `plateau` | number | `1` | Plateau depth of the letter position. |
| `seed` | number | `0.5` | The previous letter position is kept while within this of the extremum. |
| `smooth` | int | `0` | Smoothing window in times; 0 = 5, or 3 when the median time step is 3 h or more. |

Values below the given minimum, and wrong types, throw. All keys affect the output and are part
of the layer hash; the `window` method hashes as before the method existed.

Example (test product `press_centres_persistence`: pal_skandinavia from 5.8.2008 03 UTC, one
layer per hour 03-08 UTC; one low, 984-987 hPa, moving steadily; the 997 hPa low and the
1017 hPa high of the window example are too shallow or not closed):

```json
{ "qid": "h03", "layer_type": "centres", "method": "persistence", "parameter": "Pressure",
  "at": { "day": 0, "hour": 3, "localtime": "utc" },
  "high": { "text": "K", "class": "high" }, "low": { "text": "M", "class": "low" },
  "value": { "format": { "precision": 0 }, "dy": 14, "class": "centrevalue" } }
```

Performance (one analysis of all times, one thread): pal_skandinavia test data 135x150, 100 times
0.02 s; ECMWF Europe test data 255x195, 61 times 0.04-0.09 s; production pal 270x300, 233 times
0.2-0.26 s; production ECMWF Europe 615x480, 64 times 0.45-0.8 s. 7-9 % of the values read.

## 15. Layer `chart`

A small time series chart of one location over a period of days, e.g. the monthly fractile graph
of the newspaper weather page (replaces the matplotlib `plot_fractiles` graph of the press
production): the daily minimum and maximum temperatures of the month as thick lines, the
climatological normal minimum and maximum as thin lines and the normal mean dashed; or the
precipitation bar graphs (replace `plot_year_precipitation_bars` and
`plot_month_precipitation_bars`): the monthly precipitation sums of a year, or the daily sums of a
month, as bars with the climatological normal of each month or day as a reference mark. Each
series reads its own data: forecasts and climatology from querydata at the `location`
longitude and latitude, observations from the observation engine for the station
`location.fmisid`, so forecasts, observations and climatology can share one chart (the data point
of the observations and of the climatology need not be the same place).

Observation series: a series whose producer is an observation station type of the observation
engine (`opendata_daily`, `daily`, ...) gets one value per day from the engine for the station
`location.fmisid`, the daily values of the production data jobs: for example `MinimumTemperature`
and `MaximumTemperature` of `opendata_daily`, `rrday` of `daily` and the monthly `rrmon` of
`opendata_daily`. The values are placed by the UTC date of their time stamp (daily values are
stamped 00 UTC, monthly values at the start of the month), whatever `press.tz` is. A day without
a value is a missing value (a gap in a line, no bar). A station without any rows in the period
is not an error: its observation series draw nothing (a chart of observation series only has the
frame, the title and the x labels, no grid or y labels; other series, e.g. the climate normals, are
drawn as usual). A database error of the observation engine is logged and handled the same way,
it does not fail the product. A chart with an observation series is never served from the product
cache. Monthly values (`rrmon`) are stamped on the first day of the month, so a chart with
`period.step: "month"` must start at a month start (`"from": {"month_start": true, ...}`), else the
value of the first, partial month is lost.

Period, slots and values:
- The period is the days from `period.from` to `period.to`, both relative to the product day
  (9.1, including the day shift). A period that ends before it starts (`"month_start"` after
  `to`) has no days: the chart draws only its frame and title.
- The period is divided into slots by `period.step`: `day` gives one slot per day, `month` one
  slot per calendar month holding the days of that month within the period (a period starting
  or ending mid-month has partial first and last months, e.g. 20.1.-10.3. has slots of 12, 29
  and 10 days).
- Each series has one daily value per day: the value of its `parameter` at the chart `location`
  (gridded data: interpolated, point data: the nearest station, exactly as a table cell) at
  `hour` of the day in the series `localtime` mode, or with `aggregate` the aggregation over the
  hour window of that day (9.2), e.g. the maximum over `[8, 19]` or the minimum over `[-12, 6]`.
- The value of a slot combines the daily values of its days with the `aggregate` `function`:
  `sum` sums them (the monthly precipitation sum is the sum of the daily `sum` aggregates),
  `min` and `max` take the extreme of the daily values, `mean` their mean. A missing daily value
  makes the slot missing, unless the aggregate has `allow_missing`: then missing days are
  skipped and only a slot without any daily value is missing. A day slot is the daily value
  itself. `period.step: "month"` requires an `aggregate` in every series, else throws.
- A missing value (no data at the time, an incomplete window without `allow_missing`) breaks a
  line: each run of consecutive slots with values is one `<polyline>`. A single slot between
  missing slots is a zero length `<polyline>` (its point twice) with `stroke-linecap="round"`, a
  dot of the stroke width. A missing value has no bar and no reference mark.
- Note that aggregation sums over an empty window are 0, not missing (as in qdpress): days before
  the data have zero bars, which are not drawn.

Geometry: the chart occupies `x`, `y`, `width`, `height`. The plot area is inset by `margins`,
which leave room for the tick labels and the title. The plot width is divided into `n` equal
slots and slot `i` is at the slot centre `plot_left + (i + 0.5) * plot_width / n` (as
matplotlib `xlim(0, n)`), for the line points and the x labels. A bar is `width` slots wide,
centred at the slot centre moved by `offset` slots: its left edge is
`plot_left + (i + 0.5 + offset - width / 2) * plot_width / n`, so two series with `width: 0.4`
and offsets `-0.2` and `0.2` stand side by side. A bar goes from 0 to the value (downwards for
a negative value); a zero value has no bar. A reference mark is a horizontal `<line>` at the
value with the position and width of a bar of the same `width` and `offset`. The y axis is a
nice axis over all values of all series, and 0 when there is a `bar` series with values (bars
start at 0; reference and line values alone do not force 0): ticks at multiples of a 1, 2 or 5
times power of ten step (so 0 is a tick when the values cross it), at most `y_axis.max_ticks` of
them, the axis ending at the first ticks at or outside the values, with a maximum always above
the minimum (a single value, also all zeros, is widened by 10 % of its magnitude, 1 for zero).
The axis minimum is at the bottom of the plot area, the maximum at the top; bars are clipped to
the axis. Without any value there is no y axis, no grid, no lines, no bars and no marks.

Output: one `<g>` with the layer `attributes` and `id="<qid>"` unless `attributes.id` is given,
containing in this order: the grid `<line>`s; per series in `series` order its `<polyline>`s
(`line`), `<rect>`s (`bar`, in slot order) or `<line>`s (`reference`, in slot order); the frame
`<rect>` of the plot area, the y tick labels, the x tick labels and the title `<text>`.
Lines, polylines, reference marks and the frame have `fill="none" stroke="black"` presentation
attributes, bars `fill="black"`: the default look, overridden by any CSS rule of their class
(set `fill`, `stroke`, `stroke-width` etc. in the layer `css`). A dashed series has
`stroke-dasharray`. Texts have `text-anchor` attributes (`end`
for the y labels, `middle` for the x labels and the title); fonts come from CSS or `attributes`.

### 15.1 Layer keys

| Key | Type | Default | Description |
|---|---|---|---|
| `x` | number | `0` | Left edge of the chart. |
| `y` | number | `0` | Top edge of the chart. |
| `width` | number | `0` | Width of the chart. The plot area inside the margins must have a positive width and height, else throws. |
| `height` | number | `0` | Height of the chart. |
| `margins` | object | `{}` | Insets of the plot area, see `margins`. |
| `location` | object | required | The location of all series, a table location (4.2): `name`, `display`, `longitude`, `latitude`, `tz`. The time zone is looked up by coordinates when a (querydata) series uses `localtime: "station"` and `tz` is not given. |
| `location.fmisid` | int | none | Chart only (the other layers throw on it as an unknown key). The observation station of the observation series, a positive int, else throws. Required when any series has an observation producer, else throws `Chart layer: an observation series needs location.fmisid`. Querydata series read at `longitude` and `latitude`, so the station and the data point may differ. |
| `period` | object | `{}` | The days and slots of the chart, see `period`. |
| `series` | array of object | required | Non-empty array of series, see `series[]`, else throws. |
| `x_axis` | object | `{}` | The slot labels, see `x_axis`. |
| `y_axis` | object | `{}` | The value axis and its labels, see `y_axis`. |
| `grid` | object | none | Horizontal grid lines at the y ticks across the plot area, see `grid`. Omitted: no grid. |
| `frame` | object | `{}` | The frame of the plot area, see `frame`. The frame is always drawn; hide it with CSS. |
| `title` | object | none | A text centred below the plot area, see `title`. Omitted: no title. |

The generic `producer` key is the default producer of the series, a generic `origintime` selects
the origin time of the data of every series. Unknown keys in `margins`,
`period`, `period.from`, `period.to`, `series`, `x_axis`, `y_axis`, `grid`, `frame`, `title`,
`location` (reported as `locations`) and `aggregate` throw `Table layer: unknown setting '<key>'
in <context>`. A nested block that is not an object throws.

### `margins`

| Key | Type | Default | Description |
|---|---|---|---|
| `left` | number | `12` | Room for the y tick labels. |
| `right` | number | `2` | |
| `top` | number | `2` | |
| `bottom` | number | `8` | Room for the x tick labels and the title. |

### `period`

| Key | Type | Default | Description |
|---|---|---|---|
| `from` | string or object | `"month_start"` | `"month_start"` (the first day of the month of the product day) or an object `{"day": N, "months": M, "month_start": B}` with the keys below, else throws. |
| `to` | object | `{"day": 0}` | An object `{"day": N, "months": M}` with the keys below, the last day of the period; a string throws, `month_start` throws. A `from.day` greater than `to.day` with equal `months` throws; a period of more than 367 days throws at render. |
| `from.day`, `to.day` | int | `0` | Days from the (month shifted) product day, within ±366, else throws. |
| `from.months`, `to.months` | int | `0` | The product day shifted by M whole calendar months, within ±12, else throws; the day of the month is clamped to the last day of the target month (31.3. one month back is 28.2.). `{"months": -1}` is the same date one month ago, 24.10. for the product day 24.11. |
| `from.month_start` | bool | `false` | The first day of the month that many `months` away: `{"month_start": true, "months": -11}` is 1.12. for the product day 21.11. Then shifted by `day`. Needed by a monthly observation chart (`rrmon` is stamped on the first of the month). |
| `step` | string | `"day"` | The slots: `day` (one per day) or `month` (one per calendar month, the days of the month within the period), else throws. `month` needs an `aggregate` in every series, else throws. |

### `series[]`

| Key | Type | Default | Description |
|---|---|---|---|
| `type` | string | required | `line` (a polyline through the slot values), `bar` (a `<rect>` per slot from 0 to the value) or `reference` (a horizontal `<line>` per slot at the value, e.g. the normals), else throws; a missing `type` throws `chart series needs a 'type'`. |
| `producer` | string | layer producer | The querydata of the series, else the layer `producer`, else the plugin default model. An observation station type makes it an observation series (needs `location.fmisid`). |
| `parameter` | string | required | The parameter, e.g. `Temperature`, `NormalMaxTemperatureF50`; for an observation series the observation engine parameter name of that station type: e.g. `MaximumTemperature`, `MinimumTemperature`, `rrmon` for `opendata_daily`; `tmax`, `tmin`, `tday`, `rrday` for `daily`. Not available in querydata throws at render; an observation name the station type does not know gives an empty series and a logged warning ("Chart observations: no values"). |
| `hour` | int | `12` | The hour of each day, 0-23, else throws. Without `aggregate` the value at this hour; with it the window is resolved on the local day of this hour (and from it with `relative`). Ignored by observation series. |
| `localtime` | string | by the page `compat` | The local time mode of `hour` and of the aggregate window (9.1): `utc`, `product`, `station` or `legacy`, else throws. Ignored by observation series (the UTC date of the time stamp is used). |
| `aggregate` | object | none | Time aggregation over a window of each day, the table cell `aggregate` block (9.2), e.g. `{"function": "max", "hours": [8, 19]}`. Climatology: `years` reads the same day of the given year. Its `function` also combines the daily values of a month slot, and its `allow_missing` lets a slot skip missing days (see above). Required with `period.step: "month"`. An observation series accepts only `function` and `allow_missing` (the values are already daily or monthly, `hours` is not needed), any other key throws; e.g. `{"function": "sum", "allow_missing": true}` for `rrmon` month slots. |
| `class` | string | `"series"` | CSS class of the `<polyline>`s, `<rect>`s or reference `<line>`s. Bars default to `fill="black"` and lines to `fill="none" stroke="black"` presentation attributes, which any CSS rule of the class overrides. |
| `dash` | array of number | none | `stroke-dasharray` of the line or reference mark, e.g. `[2, 1]`. Not a non-empty array of non-negative numbers throws. |
| `width` | number | `0.8` | `bar` and `reference`: the width as a fraction of the slot, in (0, 1], else throws. Given on a `line` series throws. |
| `offset` | number | `0` | `bar` and `reference`: the shift of the bar centre from the slot centre as a fraction of the slot, in [-1, 1], else throws, e.g. `-0.2` and `0.2` for two side by side series of width 0.4. Given on a `line` series throws. |
| `min_value` | number | none | A finite number, else throws. Daily values below it are raised to it before the days of a slot are combined: with `0`, trace precipitation (`-1` in FMI data) counts as 0, so a day slot of trace precipitation has no bar and the axis does not go below 0. |

### `x_axis`

| Key | Type | Default | Description |
|---|---|---|---|
| `format` | string | `"%-d"` | Time format (9.4) of the slot labels, in the layer language: the first day of the slot at 12:00 in `press.tz`, e.g. `"%~b"` = `Tammi` for month slots. |
| `every` | int | `5` | A label on every N-th slot, starting from the first slot of the period. Less than 1 throws. |
| `class` | string | `"x_axis"` | CSS class of the labels. |
| `dy` | number | `4` | Baseline of the labels below the plot area. |

### `y_axis`

| Key | Type | Default | Description |
|---|---|---|---|
| `max_ticks` | int | `6` | The most ticks (and labels) of the axis, at least 3 (two ticks cannot cover values on both sides of 0), else throws. |
| `label_every` | int | `1` | A label on every N-th tick starting from the lowest, so `2` labels the ticks -10, 0, 10 of -10, -5, 0, 5, 10 (as the matplotlib graphs). The grid lines are drawn at every tick. Less than 1 throws. |
| `format` | object | `{}` | Number format of the tick labels (9.3) with the page defaults (`zero_sign`, `decimal_separator`). Without an explicit `precision` the decimals of the tick step are used (step 5: 0 decimals, 0.5: 1, 0.25: 2), so labels never repeat. |
| `class` | string | `"y_axis"` | CSS class of the labels. |
| `dx` | number | `-1.5` | Offset of the label anchor (its right end) from the left edge of the plot area. |
| `dy` | number | `1.5` | Offset of the label baseline from the tick, about half the font size centres the label. |

### `grid`

| Key | Type | Default | Description |
|---|---|---|---|
| `class` | string | `"grid"` | CSS class of the grid `<line>`s. |

### `frame`

| Key | Type | Default | Description |
|---|---|---|---|
| `class` | string | `"frame"` | CSS class of the frame `<rect>`. |

### `title`

| Key | Type | Default | Description |
|---|---|---|---|
| `text` | string or object | none | The title, or per language `{"fi": "...", "sv": "..."}`: the layer language (with the tag fallback of 9.4), then the plugin's default language, else empty. Exactly one of `text` and `format` is required, else throws. |
| `format` | string | none | Time format (9.4) of the last day of the period (the product day when the period ends on it) in the layer language, e.g. `"%~B %Y"` = `Elokuu 2008`. |
| `range_format` | string | none | Needs `format`, else throws. When the first and the last day of the period format differently with `range_format`, the title is `range_format` of the first day, the literal ` - `, then `format` of the last day: `"range_format": "%~B"` with `"format": "%~B %Y"` gives `Lokakuu - Marraskuu 2026` for 24.10.-23.11. and `Marraskuu 2026` for 1.11.-23.11.; `"%Y"` and `"%Y"` give `2025 - 2026` for a period over a year change. |
| `class` | string | `"title"` | CSS class of the title. |
| `dy` | number | `0` | Baseline of the title from the bottom edge of the chart (`y + height`), negative is up. |

### 15.2 Example

Test product `press_chart_lines` (Helsinki 1.-14.8.2008, product day 14.8., `press.tz`
`Europe/Helsinki`; the forecast data starts on 4.8. 12 UTC, so the first days are missing):

```json
{ "qid": "fractiles", "layer_type": "chart", "css": "press/chart.css",
  "producer": "ecmwf_eurooppa_pinta", "time": "2008-08-14T12:00:00Z",
  "x": 0, "y": 0, "width": 240, "height": 150,
  "margins": { "left": 24, "right": 4, "top": 4, "bottom": 22 },
  "location": { "name": "Helsinki", "longitude": 24.94, "latitude": 60.17 },
  "period": { "from": "month_start", "to": { "day": 0 } },
  "series": [
    { "type": "line", "parameter": "Temperature", "class": "tmax",
      "aggregate": { "function": "max", "hours": [8, 19], "allow_missing": true } },
    { "type": "line", "parameter": "Temperature", "class": "tmin",
      "aggregate": { "function": "min", "hours": [-6, 6], "allow_missing": true } },
    { "type": "line", "producer": "climate_tmax", "parameter": "NormalMaxTemperatureF50",
      "class": "normalmax", "dash": [2, 1],
      "aggregate": { "function": "max", "hours": [0, 23], "years": [2001, 2001] } } ],
  "x_axis": { "format": "%-d", "every": 2, "dy": 9 },
  "y_axis": { "max_ticks": 6, "format": { "minus": "−" }, "dx": -3, "dy": 3 },
  "grid": { "class": "grid" },
  "title": { "format": "%~B %Y", "dy": -2 } }
```

with the CSS

```css
.tmax { stroke: #ed1c24; stroke-width: 2; }
.tmin { stroke: #00aeef; stroke-width: 2; }
.normalmax { stroke: #ed1c24; stroke-width: 0.5; }
.grid { stroke: #b0b0b0; stroke-width: 0.3; }
```

draws three lines (11, 10 and 14 days), y labels 10, 15, 20, 25, x labels 1, 3, ..., 13 and the
title `Elokuu 2008`. A second chart of the product (2.-4.8., only 4.8. has data) shows a single day
as a dot and y labels `14.0` ... `17.5` with the decimals of the step 0.5. The production fractile
graph is 1.575 x 1 in (113 x 72 pt) with font size 4, axes line width 0.5 and grid line width 0.3;
the normal mean is dashed (`#DE2D92`).

### 15.3 Example: precipitation bars

Test product `press_chart_bars` (Helsinki, product day 31.12.2007, `press.tz` `Europe/Helsinki`;
`press_precipitation` is synthetic daily `Precipitation24h` of 2007 at 06 UTC with 17.10.
missing, `press_precipitation_normal` daily normals of 2001):

```json
{ "qid": "year", "layer_type": "chart", "css": "press/chartbars.css",
  "time": "2007-12-31T12:00:00Z",
  "x": 0, "y": 0, "width": 240, "height": 150,
  "margins": { "left": 24, "right": 4, "top": 4, "bottom": 22 },
  "location": { "name": "Helsinki", "longitude": 24.94, "latitude": 60.17 },
  "period": { "from": { "day": -364 }, "to": { "day": 0 }, "step": "month" },
  "series": [
    { "type": "bar", "producer": "press_precipitation", "parameter": "Precipitation24h",
      "class": "rain", "aggregate": { "function": "sum", "hours": [0, 23] } },
    { "type": "reference", "producer": "press_precipitation_normal",
      "parameter": "Precipitation24h", "class": "normal", "localtime": "utc",
      "aggregate": { "function": "sum", "hours": [0, 23], "years": [2001, 2001] } } ],
  "x_axis": { "format": "%~b", "every": 1, "dy": 9 },
  "y_axis": { "max_ticks": 6, "dx": -3, "dy": 3 },
  "grid": { "class": "grid" },
  "title": { "format": "%Y", "dy": -2 } }
```

with the CSS `.rain { fill: #1bb31b; }` and `.normal { stroke: #000000; stroke-width: 1; }`
draws 11 monthly bars (October has a missing day and no `allow_missing`, so no bar), 12 normal
marks, y labels 0 ... 80 and x labels `Tammi` ... `Joulu`. A second chart of the product shows the
daily ECMWF precipitation of 1.-14.8.2008 as two side by side bar series, daytime
`{"function": "sum", "hours": [8, 19]}` with `"width": 0.4, "offset": -0.2` and night
`[-6, 6]` with `"offset": 0.2`. The production year graph is 1.8 x 0.8 in with bars of 0.9
slots (`"width": 0.9`), colour `#1BB31B`, font size 4 and grid line width 0.3.

## 16. Editor metadata `template`

Top-level key of the product JSON, written by the editor (Slayer) for the template customiser. The renderer ignores it: it is not validated and not in the product hash. Its format is owned by Slayer. Labels and keys must not start with `json:` or `ref:`, because the JSON preprocessing runs over the whole product.

| Key | Type | Default | Description |
|---|---|---|---|
| `title` | string | none | Template name shown in the customiser. |
| `description` | string | none | What the template is for. |
| `thumbnail` | string | none | Picture of the page, a path relative to the customer directory. |
| `fields` | array of object | `[]` | The settings the customiser shows, in this order, see `fields[]`. |
| `from` | string | none | Set on a product made from a template: the template file it was made from. Such a product keeps its `fields` for the customiser but is not listed as a template itself. |

#### `fields[]`

| Key | Type | Default | Description |
|---|---|---|---|
| `label` | string | required | Text shown for the field. |
| `qid` | string | none | The layer or view whose setting this is. Omitted: the product root. |
| `key` | string | required | Dotted path inside that node; numbers are array indexes, e.g. `press.page.width`, `cells.0.parameter`, `locations`. A whole `locations` array is edited as a location list. |

## 17. Minimal products and layers

What the editor writes for "New press product" and "Add layer", so that a fresh product or layer
renders instead of failing. Data layers need a producer with data (the product `producer`, the
layer `producer` or the plugin default); in a preview a producer without data is the most likely
error.

### 17.1 Minimal product

A page-only press product needs no projection (test product `press_page.json`). The page size
comes from `press.page` in `mm` or `pt`; do not set the product level `width`/`height` (throws) and
do not use the projection `xsize`/`ysize` for the page. Layer coordinates are page points from the
top left corner of the trim. A projection belongs only to views that draw maps; such a view carries
its own `projection` with `xsize`/`ysize`.

```json
{ "title": "New product", "language": "fi",
  "press": { "tz": "Europe/Helsinki",
             "page": { "width": 210, "height": 297, "unit": "mm", "bleed": 3, "crop_marks": true } },
  "views": [ { "qid": "page", "layers": [
      { "qid": "paper", "layer_type": "tag", "tag": "rect",
        "attributes": { "x": 0, "y": 0, "width": 595.2756, "height": 841.8898, "fill": "white" } } ] } ] }
```

The paper is a `tag` `rect` of the trim size in points (mm × 72 / 25.4); negative coordinates draw
into the bleed.

### 17.2 Minimal layer of each press type

| Layer | Required for a fresh layer | Suggested starting values |
|---|---|---|
| `textblock` | exactly one of `text`, `source` | `text: {"fi": "Teksti"}`, `width: 100`, `attributes: {"font-family": "Roboto", "font-size": "10px"}` |
| `timetext` | nothing | defaults: `kind: "valid"`, `day: 0`, `hour: 12`, `format: "%A %-d.%-m."` (needs the producer for `valid`) |
| `image` | `symbol`, `x`, `y`, `width` and/or `height` | an existing symbol of the customer |
| `table` | `locations` (each with `longitude`, `latitude`), `times`, `geometry` (`row_height`, `column_width` > 0), `cells` | one location (Helsinki 24.94, 60.17), `times: {"days": [0], "hours": [12]}`, `geometry: {"row_height": 12, "column_width": 40}`, `cells: [{"type": "number", "parameter": "Temperature"}]` |
| `pointgrid` | `locations` (each with `longitude`, `latitude`), `cells`, a place per location | as `table`, with `place` lon/lat = the data point |
| `extreme` | `parameter`, `function` (`max`/`min`), the candidates (section 13) | `Temperature`, `max` |
| `centres` | `parameter`; `high` and/or `low`, each with exactly one of `text`, `symbol` | `Pressure`, `high: {"text": "H"}`, `low: {"text": "L"}` |
| `chart` | `location`, non-empty `series` (each with `parameter`), `title` with `text` or `format`; observation series also `location.fmisid` | one querydata `line` series of `Temperature` |
| `tag` group | `tag: "g"` with `layers`; `tags[].tag` for tag arrays | `{"tag": "g", "layers": []}` |
| `group` | nothing | `{"layer_type": "group", "x": 0, "y": 0, "layers": []}` (8.3) |
| `weathermap` | at least one of `background`, `contours`, `overlay`, `towns`; `area` + `width` + `height` for contours, overlay and projected towns | see 17.3 |
| `superblock` | `definition` (an existing `superblocks/<name>.json`) | see 17.3 |
| `repeat` | `qid`, `layers`, one of `times` and `count` | `{"layer_type": "repeat", "count": 1, "layers": []}` with a qid; see 17.3 |

### 17.3 Minimal blocks and superblocks

The names below exist in wms-conf: `areas/finland.json` and
`symbols/converted/symbols/FMI/Weather/Classic/mapping.json` in `dali/resources/` (found from any
customer, section 3), `layers/shapes/finland.json` in the `press` customer. The superblock
example needs a definition `superblocks/mappanel.json` of your own (8.6).

`group` (8.3):

```json
{ "qid": "panel", "layer_type": "group", "x": 100, "y": 50, "layers": [] }
```

`weathermap` (8.5), a symbol map: towns projected through the area, symbols of the set mapping, the
default `show` (symbol and temperature) at 12 UTC of the product day:

```json
{ "qid": "map1", "layer_type": "weathermap", "x": 20, "y": 30, "width": 200, "height": 300,
  "producer": "pal_skandinavia", "area": "finland",
  "symbols": "converted/symbols/FMI/Weather/Classic",
  "towns": [ { "name": "Helsinki", "longitude": 24.94, "latitude": 60.17 },
             { "name": "Oulu", "longitude": 25.47, "latitude": 65.01 } ],
  "at": { "day": 0, "hour": 12, "localtime": "utc" },
  "attributes": { "font-family": "Roboto", "font-size": "10px", "text-anchor": "middle" } }
```

With a hand-placed artwork instead of an area: `"background": {"symbol": "<symbol>"}` and towns with
`"place": {"x": 100, "y": 120}`.

`weathermap`, a contour map: temperature isobands of the include file, smoothed as shape2ps:

```json
{ "qid": "cmap", "layer_type": "weathermap", "x": 20, "y": 350, "width": 200, "height": 300,
  "area": "finland",
  "contours": [ { "parameter": "Temperature", "producer": "pal_skandinavia",
                  "isobands": "json:isobands/temperature.json", "smoothing": "shape2ps" } ] }
```

`weathermap`, contours and town items in one block: both parts above together (`contours` and
`towns`, with the `symbols` and `at` of the first example); the contours are drawn first.

With masks: contours and town items only inside the Finnish land area (`shapes/finland.json`),
and a snow symbol only where it freezes:

```json
{ "qid": "mask1", "layer_type": "weathermap", "x": 20, "y": 30, "width": 200, "height": 300,
  "producer": "pal_skandinavia", "area": "finland", "inside": "json:shapes/finland.json",
  "contours": [ { "parameter": "Temperature", "isobands": "json:isobands/temperature.json" } ],
  "symbols": "converted/symbols/FMI/Weather/Classic",
  "towns": [ { "name": "Oulu", "longitude": 25.47, "latitude": 65.01 } ],
  "items": [ { "type": "symbol", "parameter": "WeatherSymbol3",
               "intersect": { "parameter": "Temperature", "hilimit": 0 } },
             { "type": "number", "parameter": "Temperature" } ],
  "at": { "day": 0, "hour": 12, "localtime": "utc" } }
```

`superblock` (8.6), the titled map panel of the definition `superblocks/mappanel.json`:

```json
{ "qid": "day2", "layer_type": "superblock", "definition": "mappanel", "x": 230, "y": 10,
  "settings": { "day": 1 } }
```

`repeat` (8.9): a strip of four weekday headers 8 hours apart, 60 points apart in a row:

```json
{ "qid": "heads", "layer_type": "repeat", "x": 20, "y": 10,
  "times": [ { "from": { "day": 1, "hour": 6, "localtime": "utc" }, "every": 8, "count": 4 } ],
  "grid": { "dx": 60 },
  "layers": [ { "qid": "head", "layer_type": "timetext", "day": 1, "hour": 6, "hour_tz": "UTC",
                "format": "%a %H", "attributes": { "font-family": "Roboto", "font-size": "10px" } } ] }
```

Position-only copies (three dots in a column, the last one moved by hand):

```json
{ "qid": "dots", "layer_type": "repeat", "x": 20, "y": 20, "count": 3,
  "grid": { "columns": 1, "dy": 20 },
  "copies": [ {}, {}, { "x": 30, "y": 40 } ],
  "layers": [ { "qid": "dot", "tag": "circle", "attributes": { "cx": "4", "cy": "4", "r": "3" } } ] }
```

Nested repeats (8.9): a row of three days, each a column of the hours 06, 12 and 18:

```json
{ "qid": "days", "layer_type": "repeat", "x": 20, "y": 20,
  "times": [ { "days": [1, 2, 3], "hour": 6, "localtime": "utc" } ],
  "grid": { "dx": 80 },
  "layers": [
    { "qid": "hours", "layer_type": "repeat",
      "times": [ { "from": { "day": 1, "hour": 6 }, "every": 6, "count": 3, "localtime": "utc" } ],
      "grid": { "columns": 1, "dy": 20 },
      "layers": [ { "qid": "t", "layer_type": "timetext", "day": 1, "hour": 6, "hour_tz": "UTC",
                    "format": "%a %H", "attributes": { "font-family": "Roboto", "font-size": "10px" } } ] } ] }
```

## 18. Showcase test products (experimental)

The server tests include eight press pages that exist only to show what the press layers can do. They
are **experimental test material, not models for production**: every newspaper and place-specific design
in them is invented, several imitate art movements on purpose, and their styles are exaggerated to a degree
no real paper would print. What they test is what is *possible* (layouts, colours, symbols, repeats and
data-driven texts far from the usual weather page), not how a customer product should look. Products for
real customers are configured with them, not from them.

All eight are in the test customer of the plugin (`test/dali/customers/test/`), rendered by the test
suite from the 2008 test data, and generated by the scripts beside the tests
(`test/make_press_art_products.py`, `test/make_press_tartan_sombrero.py`,
`test/make_press_sanomat_products.py`). The symbols are drawn for the tests; the only font is Roboto.

Five pages in the manner of modern art movements (`make_press_art_products.py`):

- `press_art_destijl`, A3 portrait: a forecast table as a De Stijl composition: 80 small `weathermap`
  blocks in a grid of black bars and primary colours, with `timetext` headings.
- `press_art_popart`, A3 landscape: one map six times in loud colours by a `repeat` over the days,
  with an `extreme`.
- `press_art_opart`, 300 × 300 mm: isotherms as an optical pattern: `weathermap` blocks with
  isoband scales of their own (`art_op_*`).
- `press_art_constructivist`, A3 portrait: a poster of diagonals in red, black and cream: rotated
  groups, a map with pressure `centres`, a `table` and a `timetext`.
- `press_art_cubist`, A3 landscape: a map broken into facets, one day in each, by a `repeat`, with a
  `textblock` and a `table`.

A fictional holiday page (`make_press_tartan_sombrero.py`):

- `press_tartan_sombrero`, A3 landscape: a forecast for Scottish tourists travelling to Barcelona: Great
  Britain top left, regional maps of Scotland, Spain and Catalonia, `repeat`s over days and places,
  `extreme`s, pressure `centres` and a `textblock`.

Two invented local papers at the opposite ends of thrift (`make_press_sanomat_products.py`):

- `press_laihian_sanomat`, 75 × 165.75 mm: the one-ink weather box of a paper that saves on
  everything: a small map, tables, a `chart`, an `extreme` and a short `textblock` in as little space
  as possible.
- `press_kauniaisten_sanomat`, 236.25 × 352.5 mm: the full weather page of a paper that saves on
  nothing: "weather in gold leaf" symbols, a map, four tables, two `extreme`s, a `chart` and three
  `textblock`s.

Laihia is the town of the Finnish jokes about thrift and Kauniainen the wealthiest town of the country;
neither paper exists, and neither page follows the design of a real one.

Request a page like any test product, for example
`/dali?customer=test&product=press_art_popart&time=200808051200` (as in `test/input/press_art_popart.get`).
