# Moving the press products and server tests into a private module — design

Date: 2026-12-01. Status: approved decisions 1–5; inventory (phase 1) running.

## Why

For commercial reasons the press (newspaper) products and everything that shows them must not be public:
the products, their graphics (symbols, artwork, fonts), and the server tests with their expected outputs.
The press *features* of the Dali renderer (the press layers, blocks, repeat, centres, ...) stay in the public
WMS plugin; only their customer-specific use and its tests move.

## Decisions (user, 2026-12-01)

1. The C++ unit tests of the press code (`test/unit/test_press_*.cpp`, `press_cmyk_tool`,
   `press_aggregate_tool`) stay in WMS: they link the plugin's objects and use synthetic data only.
2. The scope covers all press products: the WMS press server tests and their assets, the wms-conf press
   customer (converted products, hand-written press products, symbols, artwork, templates, superblocks), and
   any newspaper-specific material in docs and design documents.
3. Hosting: most likely github.fmi.fi (private).

4. Two separate private repositories (user, 2026-12-01): the server tests and the production press
   configuration.
5. Production deploys Dali configuration as a git checkout (no RPM).

## Approaches

- A. One private repository with both the configuration and the tests: one place to keep in step, but
  mixes deployable configuration with test material.
- **B. Two private repositories (chosen):** `smartmet-dali-press-tests` (server tests) and
  `smartmet-dali-press-conf` (the production press customer; names provisional). Deployable
  configuration stays separate from tests.
- C. Keep the tests in WMS behind a build flag: rejected, the files would still be public.

## Design (B)

### Test repository `smartmet-dali-press-tests`

- Own `PluginTest` / `TestRunner` harness (copied from WMS `test/`, generic Spine plugin loading) and engine
  configuration (querydata, geonames, observation, contour; no grid engine, no Redis).
- The plugin is chosen at run time: `make test` loads the installed
  `/usr/share/smartmet/plugins/wms.so`; `make test WMS_SO=<path>` loads a local build (e.g.
  `~/hub/brainstorm/plugins/wms/wms.so`). The same switch selects the matching engines if needed.
- The press server tests move: `input/press_*.get`, `output/press_*.get`, `checks/press_*.sh` (incl. the
  qpdf CMYK check), and the test customer's press products and assets (products `press_*`, `layers/press`,
  `press/`, press palettes, mappings, superblocks, symbols) — as a separate test customer instead of files in
  WMS's shared `test` customer.
- Test data: the shared `smartmet-test-data` / `smartmet-test-db` packages where they already hold the
  producers; press-only producers (precipitation sums, records, climate, ...) move into the module if they
  are not in those packages.
- Expected outputs are versioned against plugin releases (branch or tag per WMS release).
- CI on github.fmi.fi: installs (or builds) smartmet-plugin-wms and runs `make test`; also triggered by WMS
  changes or nightly, because WMS's own CI no longer exercises press output.

### Configuration repository `smartmet-dali-press-conf`

- Holds the press customer as its repository root: products, converted products, symbols, artwork, fonts
  if any, templates, superblocks, areas/shapes, layers (the current wms-conf `dali/customers/press/`).
- Deployment (git checkout, no RPM): the WMS plugin reads Dali customers from one `root` directory
  (`<root>/customers/<name>/`), so the press repository is checked out as `dali/customers/press` inside
  the wms-conf checkout; wms-conf ignores that path (`.gitignore`). No plugin change is needed. (A symlink
  to a checkout elsewhere works the same.)
- wms-conf keeps no press customer.
- The test repository does not need this one: its server tests use their own neutral test customer. An
  optional extra target may render the real products from a local checkout of the configuration repository.

### WMS (public)

- Remove the moved server tests and assets; split shared assets of the `test` customer (duplicate into the
  module what both need); update expected outputs that list all products (e.g. `dali_getcapabilities`).
- Docs: `docs/press-layers.md` stays as the feature contract with neutral examples (no newspaper or
  product names); newspaper-specific design documents and reports move to the private repository or are
  scrubbed.
- Unit tests stay (decision 1).

### Other repositories

- Press converter (`qdpress -J`): its tests and reports are checked in the inventory; fixtures from
  production definitions or newspaper names move or are neutralised.
- Slayer: templates live in the press customer (they move with it); Slayer code, tests and help are checked
  for newspaper names and product fixtures.

### History

Nothing on the `dalipress` branches is pushed. Before any push, the branches of WMS, wms-conf, the converter
and Slayer are restructured so that moved files never appear in their public history (the private repository
gets the full history of what moved). After a push this would require rewriting public history.

## Phases

1. Inventory (read-only): every file the press tests and products touch, classified press-only / shared /
   commercially sensitive, across WMS, wms-conf, the converter and Slayer.
2. Create the two private repositories (local first); move the tests and the press customer; the module passes against a local
   `wms.so` and against the installed plugin.
3. Remove from WMS and wms-conf; split shared assets; neutralise docs; CI trigger.
4. Restructure the unpushed branches so the public history never contains the moved files.

## Open

- Final repository names and confirmation of github.fmi.fi.
- Creating the two repositories on github.fmi.fi is the user's (or an administrator's) action; until then
  they are local repositories under `~/hub`.
