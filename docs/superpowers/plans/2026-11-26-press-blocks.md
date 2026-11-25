# Press blocks and superblocks Implementation Plan

> **For agentic workers:** one implementer does all tasks (user: minimize agents); the controller
> verifies; one review at the end. Slayer (the editor) is built by the press-editor session.

**Spec (binding):** `docs/superpowers/specs/2026-11-26-press-blocks-design.md`.

## Global Constraints

- Repos on `dalipress`, local commits only, NEVER push: WMS
  (`~/hub/brainstorm/plugins/wms/.claude/worktrees/dalipress`), press converter
  (`~/hub/press/.claude/worktrees/dalipress`), wms-conf (`~/hub/wms-conf/.claude/worktrees/dalipress`).
- Stage named files; plain bash/zsh syntax; never kill processes by name; scratch
  `<scratch>/blocks/`; no package installs.
- Products not using `group`/blocks/superblocks render byte-identically (all existing WMS tests).
  Converted products may change (user: grouping matters more than exact equality) but the qdpress
  agreement must not drop (texts 12036 equal / 81 differing; symbols 8025 / 108; verify.py).
- `docs/press-layers.md` is the Slayer contract: every new key in Key | Type | Default | Description
  tables plus a minimal example of each block and superblock in section 17. After each docs commit
  that changes the contract, note it in the report (the controller tells Slayer).
- Run server tests with `make -C test test-dali DALI_TESTS="..."` (starts Redis) or the full
  `make -C test test`; known non-press failures: topojson wind_speed_1, full_global_osm_* (no OSM
  data).

## Tasks

1. **GroupLayer `<g>`.** Always emit `<g>` with `attributes` (incl. `transform`) and optional `x`/`y`
   (translate); qid on the element; hash includes the new keys only when set. Unit/server tests:
   nested groups, qid marking at each level, condition on outer/inner. Docs: `group` section.
2. **Customer files.** Parsers for `areas/<name>.json` and `symbols/<set>/mapping.json` (path rules
   as other customer files, contents in the hash). Tests incl. errors.
3. **`weathermap` block** (derives from GroupLayer, builds inner layers in `init`): background
   symbol or map, towns placed or projected through `area`, items/`show`, symbols via mapping,
   `times`. Server test: equal rendering to the equivalent hand-written group+image+pointgrid.
4. **`contourmap` block:** inner view with area projection and xsize/ysize from width/height,
   isobands/isolines, time_aggregate, smoothing `shape2ps` per docs 9.8 (cell size from the area's
   `grid.cell_m`), overlay. Server test against an equivalent hand-written view.
5. **`superblock`:** definition loading, declared parameter checking (types, choices, min/max,
   unknown settings throw naming superblock+setting), `$name`/`${name}` substitution, part qids
   `<qid>.<part>`, hash with definition contents. Unit + server tests.
6. **Docs:** sections for group, weathermap, contourmap, superblock, area presets, symbol mappings;
   section 17 minimal examples. Commit.
7. **Converter:** `group` instead of `tag` `"g"`; weathermap for artwork+pointgrid station maps
   (write `mapping.json` once per symbol set and area presets for map families); contourmap for
   live partial views; superblock definitions for repeated segment structures within a product or
   across a family (KSML template products), one-offs stay groups. `make test`; plain qdpress
   PostScript byte-identical.
8. **Reconvert and verify:** all 56 products; bench render; verify.py agreement not lower; report
   layer counts before/after and which products use which blocks/superblocks; commit wms-conf.

## Review Focus

1. Existing products with `tag` groups or no groups: byte-identical.
2. weathermap with towns lacking `place` and no `area` → clear error, not a silent empty map.
3. superblock parameter substitution never touches keys, only values; `$name` inside arrays and
   nested objects; a missing parameter with no default throws.
4. contourmap smoothing rule equals docs 9.8 numbers for the converted partials.
5. qids unique after expansion (two instances of the same superblock on one page).

## Report

In the reply (report files may be refused): commits per repo per task, tests, agreement numbers,
layer counts, rulings, contract changes for Slayer.
