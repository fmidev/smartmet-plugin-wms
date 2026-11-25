# Press text layout for all scripts (languages part 2) — design

Date: 2026-11-25. Status: draft for the user's approval. Follows
`2026-11-24-press-languages-design.md` (part 1, implemented: ICU names, `%{…}`, tags).

## Intent

Press pages must lay out correctly in the languages of SmartMet's export countries, not only show
the right month names: Arabic (right-to-left, joined letters, numbers inside RTL text), Thai and
other scripts without spaces between words, Chinese/Japanese, Devanagari. User decisions
(2026-11-25): full support now, tested in Arabic, Thai and Chinese; approach B below; the user
installs the CJK fonts (Noto Sans CJK is now present on the development host).

## Where the problem is

Only `textblock` lays text out itself: it measures words with Cairo's toy text API
(`wms/press/TextMeasure.cpp`), wraps greedily at spaces (`wms/press/TextWrap.cpp`) and, for
`justify`, writes each word at its own x. Everything else (tables, `timetext`, extreme texts, chart
labels) emits single strings with an SVG anchor, which the renderer shapes itself (librsvg 2.57
via pango; browsers in Slayer), so those already work. In `textblock` the toy API ignores shaping
and font fallback (wrong widths for Arabic, Devanagari, Thai), space-only breaking turns a Thai or
Chinese paragraph into one overflowing word, and per-word placement breaks right-to-left and mixed
(bidi) order.

## Goals

1. `textblock` wraps, aligns and justifies Arabic, Thai and Chinese correctly (and by the same
   rules any script ICU and pango support: Hebrew, Persian, Urdu, Devanagari, Lao, Khmer, Myanmar,
   Japanese, Korean, Cyrillic, …).
2. What is measured is what is drawn: widths come from the same shaping engine and font fallback
   (pango + fontconfig) librsvg uses.
3. The SVG needs no bidi or justification work from the renderer: every piece has its own
   position and direction, so librsvg, browsers and the PDF converter give the same result.
4. fi/sv/en output byte-identical (memory rule: no existing output changes).

## Non-goals

- Layers other than `textblock` (their single strings are already shaped by the renderer; an
  author can set the SVG `direction` attribute through `attributes` for RTL anchors).
- Hyphenation, vertical text, mirroring whole page layouts (positions are the JSON author's).
- Bundling fonts; fonts are a deployment requirement.

## Approaches considered (user picked B)

- **A. Pango lays out the whole paragraph** — least own code, but pango's justification stretches
  inside runs, which plain SVG text cannot express, and its breaking rules differ from ours.
- **B. ICU rules, pango widths, our own wrapping** — chosen. ICU (already a dependency) for line
  break opportunities and bidi; pango for widths; the existing greedy wrap and paragraph rules.
- **C. Text as outlines** — exact everywhere but no longer text (no editing in Slayer, no PDF
  search, larger files).

## Design

### Which path

New `textblock` key `layout`: `"classic"` (today's code: toy measuring, space wrapping) or
`"unicode"` (this design). Default (changed 2026-11-25, controller ruling): `"unicode"` when the text has a
character whose ICU script is not Latin, Greek, Cyrillic, Common or Inherited, or a strong
right-to-left character, else `"classic"`. Other values throw. Existing products are Latin script, so nothing
changes unless a product asks.

### Unicode path

1. **Paragraphs:** as today, plus the newline rule of the fix wave (see press-layers.md section 6; blank line = paragraph break, single newline =
   space, blank runs collapse, leading/trailing blank lines dropped).
2. **Direction:** new key `direction`: `"auto"` (default: per paragraph, from the first strong
   character, ICU `UBIDI_DEFAULT_LTR`), `"ltr"`, `"rtl"`; else throws.
3. **Break opportunities:** ICU `BreakIterator::createLineInstance(locale)` of the layer tag
   (UAX #14 with ICU's dictionaries for Thai, Lao, Khmer, Myanmar, CJK). Segments = text between
   consecutive opportunities, trailing spaces belonging to the segment before them.
4. **Measuring:** pango (`PangoCairoFontMap`, fontconfig fallback) with the layer font family,
   size, style and weight; the width of a segment is its logical advance without trailing spaces;
   spaces are measured separately. Thread-safe (the server renders in parallel): per-thread font
   map/context or a mutex; the choice is the builder's.
5. **Wrapping:** greedy as today, over segments instead of words: a segment that does not fit
   starts a new line; a segment wider than the box gets a line of its own (no character-level
   splitting in this design).
6. **Line order:** ICU `ubidi` on each line with the paragraph level gives the visual runs; within
   a run the segments keep their logical text. Each output piece is one run-segment.
7. **Alignment:** `align` gains `"start"` (left for LTR paragraphs, right for RTL) and `"right"`;
   `"left"`, `"justify"` stay. Default `"start"` (equals today's `"left"` for LTR, so the classic
   path is unaffected). `justify`: every line but the last of a paragraph is filled to `width`;
   the missing width goes evenly to the spaces of the line, or, when the line has no spaces (Thai,
   Chinese), evenly to the gaps between its segments; the last line is start-aligned.
8. **Output:** `<g>` with one `<text y>` per line, each piece a
   `<tspan x direction unicode-bidi="bidi-override">text</tspan>`; `direction` is the run's,
   `x` the piece's anchor edge in that direction (left edge for `ltr`, right edge for `rtl`; the
   builder sets `text-anchor="start"` explicitly). `bidi-override` stops renderers from reordering
   again. The box spans `x .. x + width` for both directions.
9. **Line height:** `line_height` as today; the default is 1.2 × (ascent + descent) of the pango
   font metrics for the layer font and the paragraph language (Thai and Arabic marks need more
   than "Ag").

### Fonts and deployment

Fonts are resolved by fontconfig on the server for measuring, and by the renderer for drawing; both
must see the same fonts. Deployment requirement for production servers and test images: fonts for
the scripts used (tests use Droid Arabic Kufi, Droid Sans Thai, Noto Sans CJK SC). The plugin spec
gets the test font packages as test requirements; CircleCI images need them too.

### Contract (`docs/press-layers.md` section 6)

New rows `layout`, `direction`; `align` gains `start` and `right`, default `start`; a Unicode path
subsection; the measuring paragraph names pango for the unicode path. Slayer is told.

### Tests

- Unit: segmenting Thai (no spaces) and Chinese at ICU opportunities; bidi visual order of an
  Arabic line with a number and a Latin word; justify distribution with and without spaces;
  `start` = right for RTL; layout default by language; invalid `layout`/`direction`/`align` throw;
  pango measuring thread safety (8 threads).
- Server products: `press_textblock_arabic` (RTL, justify, a number inside), `press_textblock_thai`
  (wrap without spaces, justify), `press_textblock_chinese` (wrap, justify), `press_textblock_mixed`
  (`direction: "auto"` per paragraph: one Arabic, one English); `test/checks/press_textblock_scripts.sh`
  asserts line counts, piece order/direction and that no line exceeds the width (re-measured).
- Byte-identity: all existing tests; the converted products on the bench before/after.

## Follow-ups (decided 2026-11-25, not in this design)

- **qdpress paragraph fidelity for converted products** (next, its own design): `textblock`
  `shape` polygons (qdpress `AreaPath`: per line the polygon's intersections with the text line give
  the start and end x; fill as much as fits, next line), qdpress hyphenation (Finnish rule, also
  used for Swedish), first-line indent, tolerance. Both layout paths must accept per-line start/end
  x, so this design keeps line width a per-line value internally.
- Hyphenation for other languages with libhyphen patterns; **in the future, Finnish support for
  libhyphen** (user note).

## Left to the builder

Pango context/font map sharing strategy, segment data structures, exact error texts, how widths
of trailing spaces are kept apart from segment widths.

## Calls made by the author (for the user to check)

- Default path chosen by the script of the text (Latin/Greek/Cyrillic classic), with `layout` to override either way.
- No splitting of over-long segments (a Chinese line always breaks between characters anyway;
  an over-long Latin/Arabic word overflows as today).
- Justification of space-less lines spreads over segment gaps (simple, renderer-independent);
  no Arabic kashida stretching.
- The box is `x .. x+width` in both directions (RTL paragraphs align to `x+width`).
