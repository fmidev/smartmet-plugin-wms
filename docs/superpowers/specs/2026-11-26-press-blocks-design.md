# Press blocks and superblocks — design

Date: 2026-11-26. Status: draft for the user's approval.

## Intent

Press products — new ones made in Slayer and converted old ones — are written in JSON as
higher-level concepts a newspaper meteorologist recognises (weather maps, contour maps, tables,
meteograms) instead of ~100 low-level layers per product. User decisions (2026-11-25):

- **Blocks** are server (C++) layer types; the WMS plugin expands each into the existing low-level
  layers as its inner layers.
- **Superblocks** are JSON elements: local definition files that compose blocks (and time texts,
  images, text blocks) with a layout and a few exposed settings. New combinations need no code.
  Example: a titled map panel (time text + weathermap + legend) is a superblock; a plain
  `weathermap` block has no title or legend.
- Converted products need not render exactly as today's converted output; grouping items into
  meaningful blocks matters more (small standardisation differences are acceptable).
- `GroupLayer` (`layer_type: "group"`) always writes a `<g>`; it becomes the one container for
  press groups, blocks and superblocks (replacing `tag` `"g"` in press products).
- Slayer (press-editor session) builds "Add block" and one form per block from the key sets here,
  and a form per superblock from its declared parameters. WMS owns the JSON design.

## Today

56 converted products, 5932 layers: 2495 `tag` `"g"` groups, 1577 `image`, 754 `timetext`, 552
`pointgrid`, 270 `extreme`, 183 `table`, 73 `textblock`, 28 `chart`. A weather map is a group with
a background artwork `image` and one `pointgrid` per time whose towns are hand-placed
(`place: {x, y}`) and whose cells repeat the 26-entry WeatherSymbol3 → symbol table. A contour map
is a view with its own projection that includes a partial view file (`layers/partials/*.json`).

## Goals

1. `GroupLayer` writes `<g>` with `attributes` (incl. `transform`) and optional `x`/`y`
   translate; its `qid` marks that element.
2. Two new block layer types, `weathermap` and `contourmap`, each a `Layer` whose `init` builds its
   inner layers (existing classes via `LayerFactory`) from block keys; `generate` wraps them in one
   `<g>` with the block's qid. Existing `table`, `chart`, `extreme`, `textblock`, `timetext` and
   `image` are already block level and are declared blocks unchanged.
3. Customer-local reusable data: area presets (`areas/<name>.json`) and symbol-set mappings
   (`symbols/<set>/mapping.json`), so blocks name them instead of repeating them.
4. A `superblock` layer type that loads a definition (`superblocks/<name>.json`), checks and
   substitutes its declared parameters, and places its parts at `x`/`y`.
5. The converter writes products with groups, blocks and (where a structure repeats) superblocks.
6. Products not using the new types render as before (existing tests, hand-made products).

## Non-goals

- Changing the low-level layers' behaviour; blocks only compose them.
- Exact equality of reconverted products with today's converted output.
- Meteogram presets, new chart features (later, if wanted).

## Approaches (chosen)

- Blocks: C++ layer subclasses building existing layers as inner layers (chosen) vs. drawing
  directly (rejected: duplicates map/pointgrid/table logic) vs. rewriting product JSON (rejected:
  the product would no longer be block level).
- Superblocks: a `superblock` layer type with typed, declared parameters (chosen) vs. textual
  `json:` includes with parameters (rejected: no type checks, no form metadata, poor errors).

## Design

### Common block keys

| Key | Type | Default | Description |
|---|---|---|---|
| `qid` | string | none | Identity; inner layers get `<qid>.<part>` qids. |
| `x`, `y` | number | `0`, `0` | Top-left corner in the parent's coordinates (page points). |
| `width`, `height` | number | required for map blocks | Size in page points. |
| `producer`, `at`, `language`, `condition`, `attributes`, `css` | | | As for other layers; inherited by the inner layers. |

### `weathermap`

| Key | Type | Default | Description |
|---|---|---|---|
| `area` | string or object | none | Area preset name (`areas/<name>.json`) or an inline `projection`. Needed for towns given only by coordinates and for a `map` background. |
| `background` | object | none | `{"symbol": "<artwork>"}` (image stretched to the block) or `{"map": {schema, table, …}, "attributes": {…}}` (drawn in `area`). |
| `towns` | array | required | `{name, display?, longitude, latitude, place?}`; `place: {x, y}` is a hand-placed position in block coordinates, else the town is projected through `area`; `dx`/`dy` fine-tune. |
| `items` | array | from `show` | What is drawn at each town: `{type: "symbol" \| "number" \| "text" \| "wind", parameter, symbols?, format?, dx, dy, class, scale}` (the pointgrid cell types). |
| `show` | array of string | `["symbol", "temperature"]` | Shortcut when `items` is absent: `symbol` = WeatherSymbol3 with `symbols`, `temperature` = Temperature number below it, `wind` = WindSpeedMS/WindDirection arrow. |
| `symbols` | string | none | Symbol set name; its `mapping.json` gives value → symbol for `symbol` items. |
| `times` | array of `at` | one (`at`) | Several times draw one pointgrid each (qdpress segments with several steps), offset by `dx`/`dy` per time if given. |

Expands to: `group` (translate x, y) → background `image` or map view → `pointgrid` per time.

### `contourmap`

| Key | Type | Default | Description |
|---|---|---|---|
| `area` | string or object | required | Area preset or inline projection; `xsize`/`ysize` = `width`/`height`. |
| `parameter` | string | required | Contoured parameter. |
| `isobands` | string or array | none | A colour scale file (`isobands/<name>.json`, existing Dali convention) or inline isobands; with CSS classes. |
| `isolines` | array | none | Isolines with optional labels. |
| `time_aggregate` | object | none | As the isoband layer key (e.g. a 72-hour sum). |
| `smoothing` | string or object | `"none"` | `"shape2ps"` applies the rule of section 9.8 (box smoother from the area's grid cell size + Bezier); or explicit `{smoother, filter}`. |
| `overlay` | array | none | Map layers drawn on top (coast, borders): `{map: {…}, attributes}`. |

Expands to: `group` (translate x, y, clip to the block) → view with projection → isoband/isoline →
overlay map layers.

### Area presets: `areas/<name>.json` (customer directory)

`{"projection": {crs, bboxcrs, cx, cy, resolution | x1, y1, x2, y2}, "grid": {"producer": "…",
"cell_m": 7490}}`; `xsize`/`ysize` come from the block. `grid.cell_m` feeds `smoothing: shape2ps`.

### Symbol-set mappings: `symbols/<set>/mapping.json`

`{"parameter": "WeatherSymbol3", "values": {"1": "symbol_1", …, "64": "symbol_63"},
"night": {…}?, "scale": 0.15?}`; symbol names relative to the set directory. Missing-file
substitutes (as `symbol_64` → `symbol_63`) live here.

### `superblock`

Instance: `{"layer_type": "superblock", "qid": "day2", "definition": "mappanel", "x": 30, "y": 400,
"settings": {"day": 2, "area": "finland"}}`.

Definition `superblocks/<name>.json`:

```json
{ "title": "Map panel", "description": "Day title, weather map, legend",
  "parameters": {
    "day":  { "type": "int", "default": 1, "label": "Day" },
    "area": { "type": "string", "default": "finland", "label": "Area" } },
  "width": 200, "height": 260,
  "layers": [
    { "qid": "title", "layer_type": "timetext", "x": 0, "y": 12, "day": "$day", "format": "%A %-d.%-m." },
    { "qid": "map", "layer_type": "weathermap", "x": 0, "y": 20, "width": 200, "height": 220,
      "area": "$area", "symbols": "fmi_classic", "at": { "day": "$day", "hour": 12 } },
    { "qid": "legend", "layer_type": "image", "symbol": "legends/symbols", "x": 0, "y": 245, "width": 200 } ] }
```

- Parameter types: `int`, `number`, `string`, `bool`, `object`, with `default`, `label`, optional
  `choices`/`min`/`max`. Unknown settings or wrong types throw at init naming the superblock and
  the setting.
- Substitution: a JSON string exactly `"$name"` becomes the typed value; `${name}` inside a longer
  string is textual. No expressions.
- The instance renders as `group` (translate x, y) → the parts; part qids become `<qid>.<part>`.
- Definitions are found in the customer directory (like `json:` includes); the instance's hash
  includes the definition's contents and the settings.

### Converter

- Every qdpress segment/object group becomes a `group` (was `tag` `"g"`).
- A group of background artwork + pointgrid(s) over hand-placed stations becomes a `weathermap`
  (towns with `place`, `symbols` = the set whose `mapping.json` the converter writes once per set).
- A live partial view becomes a `contourmap` (area preset per partial family, `smoothing:
  "shape2ps"` where the partial had the box smoother).
- Superblocks: the converter writes a definition when the same segment structure (same block types
  and relative layout) repeats within a product or across a family (e.g. the KSML template
  products); instances carry the differing settings. One-off structures stay plain groups.
- Expected differences from today's converted output are recorded per product; texts and symbols
  are compared with qdpress as before (the agreement must not drop).

## Contract for Slayer

`docs/press-layers.md` gets sections for `group` (press use), `weathermap`, `contourmap`,
`superblock` (instance + definition format), area presets and symbol mappings, plus a minimal
example of each in section 17. Slayer builds "Add block" from these and superblock forms from
`parameters`.

## Verification

- Unit tests: GroupLayer `<g>` emission and qid marking; superblock parameter checking and
  substitution; mapping/area file parsing.
- Server tests: one product per block and per superblock; a weathermap equal (rendered) to the
  equivalent hand-written group + image + pointgrid.
- Converter: all 56 products reconverted; qdpress agreement not lower than today (texts 12036
  equal / 81 differing; symbols 8025 / 108); layer count reduction reported.

## Left to the builder

Class layout (shared base for map blocks), exact error texts, how `times` offsets are expressed,
the converter's structure-equality test for superblocks.

## Calls made by the author (for the user to check)

1. `table`, `chart`, `extreme`, `textblock`, `timetext`, `image` count as blocks as they are; only
   `weathermap` and `contourmap` are new C++ blocks.
2. Area presets and symbol mappings are customer-local JSON files.
3. Superblock substitution is whole-value `$name` or textual `${name}`, no expressions.
4. The converter creates superblocks only for repeated structures; one-offs stay groups.
5. Block positions and sizes are page points; a contour map's view uses them as `xsize`/`ysize`.

## Amendment 2026-11-26: one `map` block (user decision)

A map often needs contours and symbols on top of each other (map + contours + symbols +
temperatures). **One `map` block replaces `weathermap` and `contourmap`;** a plain symbol map or a
plain contour map is the same block with a part left out.

| Key | Type | Default | Description |
|---|---|---|---|
| `x`, `y`, `width`, `height` | number | `0`, `0`, required, required | Placement and size in page points. |
| `area` | string or object | none | Area preset name or inline `projection`. Required when there are `contours`, a `map` background or towns without `place`; missing then throws at init. |
| `background` | object | none | `{"symbol": "<artwork>"}` or `{"map": {schema, table, …}, "attributes": {…}}`. |
| `contours` | array | none | Contour layers drawn in list order, see below. |
| `overlay` | array | none | Map layers drawn over the contours (coast, borders): `{map: {…}, attributes}`. |
| `towns` | array | none | As in the former weathermap: `{name, display?, longitude, latitude, place?{x, y}, dx, dy}`. |
| `items` | array | from `show` | What is drawn at each town (former weathermap `items`). |
| `show` | array of string | `["symbol", "temperature"]` when `towns` is given | Shortcut when `items` is absent; symbols are drawn before numbers. |
| `symbols` | string | none | Symbol set path (`symbols/<set>/mapping.json`). |
| `times` | array of `at` | one (`at`) | Several times of the town items, one pointgrid each. |

One `contours[]` entry:

| Key | Type | Default | Description |
|---|---|---|---|
| `qid` | string | `contour<i>` | Part name: the part's qid is `<map qid>.<qid>`. |
| `parameter` | string | required | Contoured parameter. |
| `producer`, `at` | | the block's | Data and time of this entry. |
| `isobands` | string or array | none | `"json:isobands/<name>.json"` or inline isobands. |
| `isolines` | array | none | Isolines with optional labels. |
| `time_aggregate` | object | none | As the isoband layer key. |
| `smoothing` | string or object | `"none"` | `"none"`, `"shape2ps"` (docs 9.8, cell size from the area's `grid.cell_m`) or `{smoother, filter}`. |
| `attributes`, `css` | | none | Styling of this entry's layers. |

At least one of `isobands` and `isolines` per entry, else throws.

Drawing order inside the block's `<g>`: background, contours (list order), overlay, town items
(symbols, then numbers/texts/wind in `items` order). Part qids: `<qid>.background`,
`<qid>.<contour qid>`, `<qid>.overlay<i>`, `<qid>.towns` (`<qid>.towns<i>` per time). The
converter writes `map` for both former block kinds.

**Naming correction (2026-11-26):** the merged block is `layer_type: "weathermap"`, not `map`:
`map` is the existing GIS MapLayer (used by products and by the block's own `background.map` and
`overlay[].map`). Read "`map` block" in the amendment above as the `weathermap` block, which now
also takes `contours` and `overlay`; `contourmap` is removed.

## Amendment 2026-11-26: masks (user decision)

Masks such as "only over the Finnish land and sea area" or "only where Temperature < 0", using
Dali's existing `inside`/`outside` (a Map) and `intersect` (an Intersection or a list), as on
isoband/isoline and the Positions of symbol/number/arrow layers (docs/reference.md).

- **Block-wide:** `weathermap` takes optional `inside` and `outside` (a Map). They apply to the
  contours (passed to every isoband/isoline) and to the town items (towns whose position is
  outside the mask draw no items). Not to the background, not to `overlay` (coast and border lines
  stay complete). A per-part mask is combined with the block-wide one (both must hold).
- **Per contour:** each `contours[]` entry takes `inside`, `outside`, `intersect`, passed to its
  isoband/isoline layers.
- **Per town item:** each `items[]` entry takes `inside`, `outside` (by the town's
  longitude/latitude) and `intersect` (evaluated with the item's data at the town's data point and
  time, e.g. a snow symbol only where `{"parameter": "Temperature", "hilimit": 0}`). This is a new
  opt-in feature of the press `pointgrid` cell (the same three keys on any pointgrid cell), which
  the block uses; documented with pointgrid.
- **Named shapes:** a Map in a file `layers/shapes/<name>.json` in the customer directory (or
  `dali/resources/layers/shapes/`), referenced with Dali's existing include form
  `"json:shapes/<name>.json"` wherever a Map is accepted. No new name syntax. wms-conf gets a real
  `shapes/finland.json` (Finnish land and sea area) for the examples and Slayer's list.
