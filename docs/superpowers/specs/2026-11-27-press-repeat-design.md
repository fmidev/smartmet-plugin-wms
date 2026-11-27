# Press `repeat` layer (copies over times and positions) — short design

Date: 2026-11-27. Approved by the user ("Approved, converter now").

## Why

Converted products repeat the same layers per time step and position (~2,800 layers in 52 of 56 products:
fixed symbols, weekday/hour headers, whole weather maps, Iisalmi's 2×2 Finland grid). Editing a town list, a
style or an area means editing every copy. The user: "the important thing is to avoid repeat editing of
locations and other settings that remain static in the product over time steps"; times must be listable in
several ways that are not mutually exclusive (at least fixed steps, and day offsets plus the hour), and
generators must be easy to modify afterwards; grids of layers must be supported.

## Approaches

- **A. `repeat` layer with a `times` list of generator entries (chosen).** The generators are the JSON itself,
  so changing "every 8 h" to 6 h is one field; forms concatenate.
- B. Explicit per-copy `steps` only, generators in the editor (Slayer's outline): easy for Dali, but the
  generator is lost once written, so "modify afterwards" means regenerating the list.
- C. Extend the superblock `repeat`: it iterates parameter arrays inside definitions, not times in products;
  kept as it is.

## Design

```json
{ "layer_type": "repeat", "qid": "finland_days", "x": 8, "y": 152,
  "times": [ { "from": { "day": 1, "hour": 14, "localtime": "product" }, "every": 8, "count": 4 },
             { "days": [2, 3, 4], "hour": 15 },
             { "day": 5, "hour": 12 } ],
  "grid": { "columns": 2, "dx": 69.5, "dy": 113.2 },
  "copies": [ {}, { "set": { "map.contours.0.isobands": "json:isobands/converted/SuomiLammot4_AL.json" } } ],
  "layers": [ { "qid": "map", "layer_type": "weathermap", "...": "..." },
              { "qid": "day", "layer_type": "timetext", "...": "..." } ] }
```

- `repeat` derives from GroupLayer (always a `<g>`, its `x`/`y`/attributes); the copies are built as inner
  layers in `init`, like blocks.
- **`times`** (array, optional): entries expand in order and concatenate:
  - `{from: {day, hour, ...}, every: <hours > 0>, count: <int ≥ 1>}` — fixed steps;
  - `{days: [int...], hour: <int>}` — day offsets at one hour;
  - `{day, hour}` — one time.
  Each entry may carry `localtime` (`utc`/`product`/as `at`) and `hour_tz` like `at` (9.7); unknown keys
  throw. The order of the list is the order of the copies (Iisalmi 2×2 drawn day 1, 4, 3, 2 =
  `{days: [1, 4, 3, 2], hour: 12}`).
- **Time of a copy**: the inner layers' times are written for copy 0. Copy *i* shifts every time inside it by
  Δᵢ = time(i) − time(0), measured in wall-clock hours of the entries' zone; relative inner times (`at`,
  timetext `day`/`hour`, `times[].at`, contour `at`, ...) are shifted in their own convention (day/hour
  normalised, the local hour kept across DST), an absolute `time` by the real duration. Layers without a time
  are copied unchanged. Without `times`, `count` (int ≥ 1) gives position-only copies.
- **Placement**: copy *i* at `grid` column i % columns, row ⌊i / columns⌋ (offsets `dx`, `dy`); `copies[i].x`
  / `.y` replace it. No grid and no x/y: all copies at the origin.
- **`copies`** (array, optional, by index; shorter than the copy count is fine, longer throws): `x`, `y`,
  `set` = overrides `"<inner qid>.<dotted key path>": value` (array indices as numbers); an unknown qid or a
  path that does not exist in the copy throws.
- **Names**: every qid in copy *i* gets `.<i>` (`finland_days.map.2`), and ids of SVG definitions (clip paths,
  generated ids) are unique per copy.
- Hash: the layer hash covers `times`, `grid`, `copies`, `count` and the inner layers. Without `repeat`
  layers nothing changes.
- Contract: `docs/press-layers.md` new section (layer `repeat`), section 17 minimal example; Slayer adds the
  editor (generator rows editable, resulting times shown).

## Converter

qdpress repeated content becomes `repeat` layers: segment time series (`TimeSeries`, the `times` of
weathermaps), `NewFileMoving`/`NewImageMoving` copies (e.g. the 2×2 Finland maps with per-copy isoband
files), repeated fixed symbols and timetext headers. Only where the copies differ in time, position and the
overrides above. Every converted page must render the same SVG as before apart from qids/ids (verify with
the text/symbol comparison and an SVG diff with ids normalised); products whose render changes are not
folded and get a report note.

## Verification

Unit tests (time expansion of every form and their concatenation, DST and day roll, shift of every inner time
key, grid/x/y, set paths and errors, qid/id suffixes); server tests (Iisalmi-like 2×2, a strip with 8 h steps,
position-only dots); full reconversion of the 56 products with render equality.
