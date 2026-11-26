# Editor suggestions — design

Date: 2026-11-26. User decisions: suggestions live in the editor (Slayer); **Dali provides no
analytics** — it only renders as today. Order **C → A → B**. Smoothing advice is labelled
**"printed style"** (it reproduces the familiar qdpress/shape2ps look; it is not a measure of
accuracy against the true field).

Owners: Slayer (press-editor session) builds the UI and analyses; this side (WMS/dalipress)
provides the knowledge base contents (`docs/editor/suggestions-knowledge.json`) and keeps the
rendered SVG analysable (`data-qid` on every layer, block and part; `qidattributes=1`).

## Principles

- **Nothing pops up.** A **"Suggestions" button** in one fixed place (the right end of the product
  view toolbar, beside the preview controls) appears only when there are suggestions; its slot
  stays reserved so nothing shifts. Noticeable but calm: a soft accent colour and a small count
  badge, no animation, no sound. Clicking it opens a panel listing the suggestions grouped by
  layer/block; each has a ready edit shown through the existing "Preview…" refactoring dialog and
  can be dismissed (for the browser session). Never applied automatically.
- Every suggestion states its **basis**: `printed style` (measured against qdpress/shape2ps
  output), `convention` (common practice in the products), `computed` (derived from the data or
  the rendering), `heuristic` (a rule of thumb). No suggestion claims statistical accuracy.
- **When checks run**: C (rules) and A (analysis of the already rendered preview) are cheap and
  need no extra server requests; they run quietly after each preview render (debounced, idle
  time) and only decide whether the button appears. B (probe renders) costs extra Dali requests and
  runs only from inside the panel ("Check data coverage…", "Check for lost extremes…").

## C — knowledge and rules (no measurements)

1. **Parameter-aware smoothing presets** in the Smoothing panel, from the knowledge base:
   - Temperature and pressure on model grids: box grid smoother sized from the grid cell (rule
     of `docs/press-layers.md` 9.8) + Bezier `{accuracy 2, maxdepth 8}`. Basis: printed style
     (Europe temperature 2.6 → 0.3 px mean distance to shape2ps; pressure 0.8 → 0.3 px).
   - Finnish temperature maps on the pal grid: Bezier only (shape2ps used no grid smoother;
     1.06 px either way).
   - Precipitation sums: no grid smoothing (it moved the contours away from the printed style);
     Bezier optional (+0.1 px).
   - Other parameters: the existing generic presets, basis `heuristic`.
2. **Smoothing size for this grid**: the box radius/passes computed with rule 9.8 from the
   producer's grid cell (area preset `grid.cell_m`, or the gridding/producer metadata Slayer
   already reads) and the view's metres per pixel.
3. **Isoline intervals**: pressure 5 hPa (convention of the converted maps; 4 hPa is also common),
   temperature 2 or 5 °C; label `convention`.
4. **Colour scale editor**:
   - *Densify*: split every band (or a selected range) into 2–4, limits evenly spaced, colours by
     the existing palette interpolation, CSS classes generated with the scale's naming pattern.
   - *Readability*: neighbouring bands with a small colour difference (CIEDE2000 < 5), poor
     separation under deuteranopia/protanopia simulation, non-monotonic lightness in a
     sequential scale.
   - *Press*: colours missing from the customer's CMYK palette (`press.palette`) or outside the
     CMYK gamut of the ICC profile; temperature scales with a band edge at 0 °C (convention of all
     converted temperature scales, 5 °C bands).
   - *Usage*: "commonly used with this parameter" — the scales the customer's products use for the
     same parameter, ranked by count (Slayer scans the checkout; no server involvement).

## A — analysis of the preview SVG in the browser

Slayer already shows the rendered SVG with `data-qid`. Analyses on the DOM:

1. **Overlaps**: bounding boxes (`getBBox` in screen space) of symbols (`<use>`), numbers and texts;
   a uniform grid index finds intersecting pairs; grouped by the layer/block qid. Suggestion:
   thinning (pointgrid/weathermap towns), a smaller `scale`, or offsets. **Fonts**: the browser
   must load the same font files the server uses (Slayer serves the customer's fonts via
   `@font-face`); until then text overlaps are marked "approximate".
2. **Text overflow**: text boxes against the cell (table qids), the textblock box or its `shape`
   polygon. Suggestion: smaller `font-size`, wider column, hyphenation (`hyphenate: "qdpress"`)
   for Finnish/Swedish narrow columns.
3. **Jaggedness**: for each isoband/isoline (and weathermap contour part) the path `d` data:
   vertices per 100 px of length, mean absolute turning angle per px, and the ratio of the path
   length to the length after a 5-point moving average. Thresholds calibrated on the converted
   partials (unsmoothed vs printed-style settings, `tmp/smooth` experiment data). Suggestion: the
   printed-style setting for the parameter (C1/C2).
4. **Speckles**: count and total area of polygons smaller than N px² (e.g. 20 px²) per band.
   Suggestion: a median or morphology grid smoother (C presets) or a minimum area.

## B — probe renders (normal Dali requests, temporary product variants)

1. **Data coverage of a scale**: render the layer's parameter with ~40 narrow test bands spanning
   a wide range; band areas in the probe SVG form a histogram of the field in the view.
   Suggestions: extend an open end, add bands where most of the area falls, or densify there.
2. **Over-smoothing**: render the layer with and without its smoother; bands that shrink by more
   than a threshold or vanish (small warm cores, precipitation maxima) indicate lost extremes.
   Suggestion: a smaller radius or Savitzky-Golay.
3. **Other sizes**: jaggedness checked on a probe at another output size or scale.

Probes are never saved; at most two extra renders per check, started only from the panel.

## Not in scope

Analytics in Dali; data statistics from other SmartMet services; accuracy claims (would need a
separate experiment against unsmoothed or observed data).
