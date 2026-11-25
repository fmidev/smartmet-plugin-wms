# Press text layout for all scripts Implementation Plan

> **For agentic workers:** one implementer does all tasks (user: minimize agents); the controller
> verifies; one review at the end. Steps use checkbox (`- [ ]`) syntax.

**Goal:** `textblock` lays out Arabic, Thai and Chinese (and any script ICU and pango support)
correctly through a new `"unicode"` layout path, while fi/sv/en keep today's `"classic"` path
byte-identical.

**Architecture:** New pure module `wms/press/UnicodeLayout.{h,cpp}`: ICU line-break segments, a
pango measurer, greedy wrap over segments, ICU bidi visual order per line, justification, and
emission of positioned `<tspan>` pieces. `TextBlockLayer` chooses the path from `layout` (default
by language) and calls either the existing classic code or the new module. Line width is a
per-line value inside the module (callback `lineSpan(lineIndex) -> {x0, x1}`) so the follow-up
`shape` polygons plug in without restructuring.

**Tech stack:** C++17, ICU (`BreakIterator`, `ubidi`), pango + pangocairo + fontconfig, Boost.Test,
Dali server tests + `test/checks/*.sh`.

**Spec:** `docs/superpowers/specs/2026-11-25-press-text-layout-design.md` (binding; read first).

## Global Constraints

- Repo WMS only (branch `dalipress`, worktree `~/hub/brainstorm/plugins/wms/.claude/worktrees/dalipress`);
  local commits only, never push; stage named files; never kill processes by name; scratch under
  `<scratch>/layout/`.
- Classic path untouched: every existing test output and the bench renders of converted products
  byte-identical (prove before/after as in the languages work).
- `docs/press-layers.md` section 6 is the Slayer contract (Key | Type | Default | Description).
- Pango use is thread-safe under parallel rendering.
- Test fonts: Droid Arabic Kufi, Droid Sans Thai, Noto Sans CJK SC (installed on this host).

## Review Focus

1. Mixed bidi line: Arabic words with `25` and a Latin word inside: visual order of pieces and each
   piece's `direction`; digits not reversed: test `bidi_mixed_line`.
2. A Thai paragraph without spaces wraps into several lines all within `width` (re-measured with
   the same measurer): test `thai_wraps_within_width`.
3. `direction: "auto"` with one Arabic and one English paragraph: the first is right-aligned
   (`start`), the second left: test `auto_direction_per_paragraph`.
4. Justify with no spaces (Chinese): the extra width spread over segment gaps; the last line of a
   paragraph start-aligned: test `justify_cjk_gaps`.
5. 8 threads measuring simultaneously with different fonts: no crash and equal results: test
   `pango_measure_threads`.

---

### Task 1: Segments, bidi and wrapping (pure, with an injected measurer)

**Files:** create `wms/press/UnicodeLayout.{h,cpp}`; test `test/unit/test_press_unicodelayout.cpp`
(+ unit Makefile entry if needed).

**Interfaces (produces):**
- `struct Segment { std::string text; std::string trailing_spaces; };`
- `std::vector<Segment> lineBreakSegments(const std::string& theParagraph, const std::string& theTag);`
- `enum class Direction { Auto, Ltr, Rtl };`
- `struct Piece { std::string text; double x; bool rtl; };` (`x` = anchor edge: left for ltr,
  right for rtl)
- `struct LaidLine { std::vector<Piece> pieces; };`
- `using Measure = std::function<double(const std::string&)>;`
- `using LineSpan = std::function<std::pair<double,double>(std::size_t theLine)>;`
- `std::vector<LaidLine> layoutParagraph(const std::string& theParagraph, const std::string& theTag,
  Direction theDirection, const std::string& theAlign /* start|left|right|justify */,
  const LineSpan& theSpan, const Measure& theMeasure, std::size_t theFirstLine);`
  (paragraph-level direction resolved inside; returns lines in order)

- [ ] Tests with a fake measurer (width = number of code points × 10): `thai_segments` (Thai
  sentence without spaces gives >1 segment), `cjk_segments` (每个字 breakable), `greedy_wrap`,
  `overlong_segment_own_line`, `bidi_mixed_line`, `rtl_start_is_right`, `justify_spaces`,
  `justify_cjk_gaps`, `last_line_start_aligned`, `auto_direction_per_paragraph` (via two calls).
- [ ] Implement with ICU `BreakIterator::createLineInstance(Locale)` and `ubidi_setPara` /
  `ubidi_setLine` / visual runs; segments split at run boundaries when a segment spans two runs.
- [ ] Commit `press: unicode layout core (ICU breaks, bidi, wrap, justify)`.

### Task 2: Pango measuring and line height

**Files:** `wms/press/UnicodeLayout.{h,cpp}` or `wms/press/PangoMeasure.{h,cpp}`; `Makefile`
`REQUIRES` add `pangocairo` (check the names accepted by makefile.inc); spec file
BuildRequires `pango-devel`, Requires `pango`, test requirements for the three font packages
(`google-droid-sans-fonts` or the package providing Droid Arabic Kufi / Droid Sans Thai, and
`google-noto-sans-cjk-fonts` or equivalent — check with `rpm -qf`).

**Interfaces (produces):**
- `double pangoWidth(const std::string& theText, const std::string& theFamily, double theSize,
  const std::string& theStyle, const std::string& theWeight, const std::string& theTag);`
- `double pangoLineHeight(const std::string& theFamily, double theSize, const std::string& theStyle,
  const std::string& theWeight, const std::string& theTag);` (1.2 × (ascent+descent))

- [ ] Tests: `pango_arabic_shaped` (width of a joined Arabic word < sum of its isolated letters),
  `pango_fallback` (family `Roboto` measuring Chinese gives > 0 and equals measuring with
  `Noto Sans CJK SC` within 0.5 px), `pango_measure_threads`.
- [ ] Commit `press: pango measuring for the unicode layout`.

### Task 3: textblock wiring, output, docs, server tests

**Files:** `wms/press/TextBlockLayer.{h,cpp}`, `docs/press-layers.md` section 6, test products
`test/dali/customers/test/products/press_textblock_{arabic,thai,chinese,mixed}.json`, inputs,
expected outputs, `test/checks/press_textblock_scripts.sh`.

- [ ] Keys: `layout` (`classic`|`unicode`, default by the layer tag's language subtag: fi/sv/en →
  classic), `direction` (`auto`|`ltr`|`rtl`, default auto; unicode only, throws with classic),
  `align` gains `start` (default) and `right` (`right` and `start` on the classic path: `start` =
  `left`; `right` on classic throws, so classic behaviour is unchanged); all in the hash only when
  not default.
- [ ] Output per spec §Design 8: `<text y>` per line with
  `<tspan x direction unicode-bidi="bidi-override" text-anchor="start">`; box `x .. x+width`.
- [ ] Server tests: four products (fonts named in Global Constraints); the check script asserts:
  line counts, each tspan's `direction`, RTL lines' last-piece right edge equals `x+width` within
  0.5 px for justified lines, no line wider than `width` (re-measured by the check with
  `pango-view` or a small helper if available; else the unit tests carry that assertion and the
  check asserts structure only).
- [ ] Docs: rows `layout`, `direction`, `align` values; a "Unicode layout" subsection; fonts as a
  deployment requirement.
- [ ] Run unit tests + `make -C test test` (only `grid_function_zero` may fail); bench renders of
  the converted products byte-identical before/after (render "before" first). Commit
  `press: textblock unicode layout for all scripts`.

### Task 4: Report

- [ ] `<scratch>/layout/report.md`: commits, test results,
  byte-identity evidence, PNG renders of the four new products (rsvg-convert) in the scratch dir,
  rulings, contract changes for Slayer.
