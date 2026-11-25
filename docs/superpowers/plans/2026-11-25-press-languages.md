# Press languages (part 1: JSON translations + ICU) Implementation Plan

> **For agentic workers:** one implementer does all tasks (user: minimize agents); the controller
> verifies; one review at the end. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Press layers format times in any language ICU has data for, keep fi/sv/en output
byte-identical from the compiled-in tables, and gain the `%{skeleton}` token, calendar/digit tag
extensions, `press.names` overrides, number `locale`, and BCP 47 fallback of translation objects.

**Architecture:** `wms/press/TimeFormat` becomes a name provider + formatter: fi/sv/en (by the
tag's language subtag) use today's tables and capitalisation code unchanged; other languages read
ICU `DateFormatSymbols` (cached per tag); `press.names` overrides apply on top of either. The
`%{…}` token uses ICU `DateTimePatternGenerator` + `SimpleDateFormat` for every language.
Number `locale` uses ICU `DecimalFormatSymbols`. Callers pass a small context instead of a bare
language string.

**Tech stack:** C++17, ICU 74 (`icu-i18n`, `icu-uc`), Boost.Test (`test/unit/test_press_timeformat.cpp`,
`test_press_numberformat.cpp`), Dali server tests + `test/checks/*.sh`.

**Spec:** `docs/superpowers/specs/2026-11-24-press-languages-design.md` (binding; read it first).

## Global Constraints

- Repo WMS only (branch `dalipress`, worktree `~/hub/brainstorm/plugins/wms/.claude/worktrees/dalipress`);
  local commits only, never push; stage named files; never kill processes by name; scratch under
  `<scratch>/lang/`.
- fi/sv/en: names and `^`/`~` from the existing tables/code, never ICU. Every existing test output
  byte-identical (`make -C test test`, known failure `grid_function_zero` only); the converter and
  wms-conf unchanged.
- `docs/press-layers.md` is the Slayer contract: Key | Type | Default | Description rows, choices
  "else throws".
- ICU objects are created once per tag and shared thread-safely (the server renders in parallel).

## Review Focus

1. A tag like `sv-FI`, `SV`, `en-GB` must use the fi/sv/en tables (not ICU): test `tag_uses_table`.
2. A language ICU has no data for (`xx`, `qaa`) throws a clear error, never silently root-locale
   English: test `unknown_language_throws`.
3. `%{…}` with the layer zone: the formatted fields are the local time the other tokens print
   (e.g. 2026-11-23 23:30 UTC in Europe/Helsinki → 24th): test `skeleton_local_time`.
4. Concurrent first use of a new language from several threads: no crash/race (cache under a
   mutex or `std::call_once`): test `icu_cache_threads` (8 threads, `ru`).
5. `press.names` given as a file: editing the file changes the product hash: test in the press
   block unit tests.

---

### Task 1: Language tags and the name provider

**Files:** `wms/press/TimeFormat.{h,cpp}` (or a new `wms/press/Locale.{h,cpp}` for tag handling),
`Makefile` (`REQUIRES` add `icu-i18n icu-uc`), `smartmet-plugin-wms.spec` (BuildRequires
`libicu-devel`, Requires `libicu`), `test/unit/test_press_timeformat.cpp`.

**Interfaces (produces):**
- `std::string canonicalTag(const std::string& theTag)`: BCP 47 parse via `Locale::forLanguageTag`,
  throws on syntax error.
- `std::vector<std::string> tagFallbacks(const std::string& theTag)`: exact canonical tag, then
  trailing subtags dropped, extensions removed (`sv-FI` → `{"sv-FI","sv"}`).
- `struct NameOverrides` (per tag: optional `weekdays`, `weekdays_abbr`, `months`, `months_abbr`,
  `months_in_date`), `NameOverrides parseNameOverrides(const Json::Value&)` (throws on wrong
  length, non-string, unknown key).
- `struct TimeLocale { std::string tag; const NameOverridesMap* overrides = nullptr; }`.
- `std::string formatTime(const Fmi::LocalDateTime&, const std::string& theFormat, const TimeLocale&)`;
  keep the old `(…, const std::string& theLanguage)` overload delegating to it.

- [ ] Tests first: `tables_unchanged` (fi/sv/en every token and flag equals today's output for
  all 7 weekdays and 12 months), `tag_uses_table` (`sv-FI`, `SV`, `en-GB`), `ru_names` (`%A`
  `понедельник`-style stand-alone, `%#B` November → `ноября`, `%b`), `turkish_upper` (`tr`,
  `%^A` of a day containing `i` gives `İ`), `unknown_language_throws`, `overrides_apply`
  (ru `months_abbr` override; fi override replacing `%b`), `overrides_invalid` (11 months throws).
- [ ] Implement; fi/sv/en path is the existing code verbatim. ICU path: `DateFormatSymbols` with
  STANDALONE WIDE/ABBREVIATED weekdays (ICU order Sunday first → Monday first), STANDALONE
  WIDE/ABBREVIATED months, FORMAT WIDE months for `%#B`; data check: reject when ICU reports
  `U_USING_DEFAULT_WARNING` for the language. Case: `UnicodeString::toUpper(locale)`, first
  grapheme via `BreakIterator::createCharacterInstance`.
- [ ] Run unit tests + `make -C test test`; commit `press: language tags and ICU names for other languages`.

### Task 2: `%{skeleton}` token, calendars and digits

**Files:** `wms/press/TimeFormat.cpp`, test file as above.

- [ ] Tests: `skeleton_fi_sv_en_ru` (`%{MMMMd}` on 2026-11-23: `23. marraskuuta`, `23 november`,
  `November 23`, `23 ноября`), `skeleton_flags` (`%~{EEEE}` in fi → `Maanantai`),
  `skeleton_buddhist` (`th-u-ca-buddhist`, `%{y}` → `2569`), `skeleton_arab_digits`
  (`ar-u-nu-arab`, `%{d}` → `٢٣`), `skeleton_local_time` (Review Focus 3), `skeleton_invalid`
  (`%{` unterminated and a skeleton with a non-pattern letter throw), `icu_cache_threads`.
- [ ] Implement: `DateTimePatternGenerator::getBestPattern`; format the local fields by setting
  an ICU calendar in zone UTC to the LocalDateTime's local wall-clock fields and formatting with
  `SimpleDateFormat` in UTC; the tag (with its `-u-` extensions) is the ICU locale. Cache the
  generator per tag.
- [ ] Run tests; commit `press: %{skeleton} time token with ICU patterns`.

### Task 3: Wiring: callers, press block, translations, numbers

**Files:** callers of `formatTime` (`TimeTextLayer`, `TableModel`, `TableLayer`, `ExtremeText`,
`ChartLayer`, `ChartModel`), the press block parser (where `zero_sign`/`decimal_separator` are
read), `NumberFormat.{h,cpp}`, the press translation lookup used by `textblock`, `timetext`,
`tags[].cdata`, `display`, `names` (find via `translate(` / `displayName` in `wms/press`),
language validation sites (docs 4.8 `language`, 5), `docs/press-layers.md`.

- [ ] `press.names` (object or customer-relative path, same path rules as `settings`; file
  contents in the product hash) and `press.number_locale` (bool, default false) in the press block;
  number format key `locale` (bool, default the press `number_locale`): decimal separator, minus and
  digits from ICU `DecimalFormatSymbols` of the layer tag (`-u-nu-` honoured); explicit
  `decimal_separator`/`minus` win.
- [ ] Translation objects in press layers: lookup by `tagFallbacks(layer language)`, then the
  plugin default language, then `default`. Generic Dali text code untouched (wrap in press code).
- [ ] Language validation: any tag accepted by Task 1 (replace "fi, sv, en else throws").
- [ ] Server test products: `press_timetext_ru` (`%A %-d. %#B` and `%{MMMMd}`),
  `press_timetext_buddhist`, `press_table_number_locale` (`ar-u-nu-arab`, `locale: true`),
  `press_textblock_region` (`sv-FI` picks the `sv` text), `press_names_override` (file form);
  `test/checks/press_languages.sh` asserting the exact texts in the SVGs. Regenerate
  `dali_getcapabilities` expected output if it lists products.
- [ ] Docs: section 3 rows `names`, `number_locale`; 9.3 row `locale`; 9.4 rewritten per the spec
  (fi/sv/en tables, other languages ICU, `%{…}`, flags, tags and extensions); every "fi, sv, en"
  language row updated.
- [ ] Run unit tests + `make -C test test` (existing outputs byte-identical); commit
  `press: ICU languages in layers, names overrides, number locale`.

### Task 4: Verification

- [ ] Reconvert nothing; render 5 converted products on the bench (incl. the 4 `sv` ones) and
  confirm byte-identical SVG with the renders before Task 1 (build the pre-Task-1 plugin in
  scratch or render before starting).
- [ ] Report to `<scratch>/lang/report.md`: commits, test results,
  rulings, contract changes for Slayer.
