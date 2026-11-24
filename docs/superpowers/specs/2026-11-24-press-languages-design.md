# Press languages: JSON translations and ICU locale services — design

Date: 2026-11-24. Status: draft for the user's approval. Part 1 of 2; part 2 (text layout for
complex scripts: pango measuring, ICU line breaking, right-to-left, font fallback) gets its own
design after this one is implemented.

## Intent

SmartMet is installed in about 30 countries outside Finland (Caribbean, Pacific, Vietnam, Nepal,
Central Asia, East Africa, SADC; textgen already has dictionaries for 22 languages incl. ar, ja, ko,
zh, th, vi, sw, id, ru). Press products made with Dali and the Slayer press editor must be able to
print in the local language. Today the press layers know only `fi`, `sv` and `en` (hard-coded
weekday/month tables in `wms/press/TimeFormat.cpp`; any other language throws).

User decisions (2026-11-24):
- Texts written in a product JSON (titles, headers, units, footnotes, text cells, extreme templates,
  missing texts) carry all their translations in the JSON. JSON files are local. No .po files.
- Things the JSON authors expect to be automatic (weekday and month names etc.) come from ICU,
  together with the other services ICU provides.
- No translations of the editor GUI.
- Approach C (below); the layout work comes afterwards as a separate design.

## Goals

1. Any language ICU has locale data for works in every press layer that formats times
   (`timetext`, table/pointgrid headers and `time` cells, extreme `{time}`, chart axes and titles).
2. Today's time format tokens keep working and keep their output for `fi`, `sv`, `en`, from the
   existing compiled-in tables (all existing test outputs and converted products byte-identical,
   independent of the ICU version).
3. JSON authors can ask ICU for a language's own date order and punctuation without knowing it.
4. Opt-in ICU services: local calendars and digits, the language's number symbols.
5. House-style names are configurable in JSON for any language, per product or shared (optional).

## Non-goals

- Translating product texts automatically, .po files, GUI translation.
- Complex-script layout (shaping-aware measuring, line breaking without spaces, right-to-left,
  font fallback): part 2. Until then such languages render names correctly but layout may be off.
- Station names from the geonames engine's translations (possible later; JSON `display` stays the
  source).
- Changing generic (non-press) Dali layers.

## Anti-goals

- Any change in existing output without the JSON asking for it.
- Making JSON authors write locale knowledge (word order, case rules) that ICU already has.

## Approaches considered

- **A. ICU names behind today's tokens.** Compatible, but every new language needs its own format
  strings written by someone who knows its date conventions.
- **B. Replace the tokens with ICU patterns/skeletons.** Full ICU power, but rewrites the format
  contract: every product, the converter and the Slayer editor change, little gain in Finland.
- **C. A plus an optional ICU skeleton token and opt-in ICU services.** Chosen by the user: old
  products stay byte-identical; new-language products get correct dates without format knowledge.

## Design

### Languages

- The layer/product `language` (and `timetext.language`) is a BCP 47 tag: `fi`, `sv`, `en`, `ar`,
  `pt-BR`, `zh-Hant`, `sr-Latn`, … ICU Unicode extensions are allowed and are how the opt-in
  services are chosen: `th-u-ca-buddhist` (calendar), `ar-u-nu-arab` (digits), `ne-u-nu-deva`.
- Validation: the tag must parse (`Locale::forLanguageTag`) and ICU must have date data for its
  language (no fallback to the root locale); else throws, as an unknown language throws today.
- JSON translation objects (`{"fi": …, "sv": …, "default": …}`) in press layers are looked up with
  BCP 47 fallback: exact tag, then the tag with trailing subtags removed one at a time
  (`sv-FI` → `sv`; extensions are ignored for the lookup), then the plugin default language, then
  `default`. Tags without subtags behave exactly as today.

### Time format tokens (contract `docs/press-layers.md` 9.4)

**`fi`, `sv` and `en` keep today's compiled-in tables and capitalisation code as the authority**
(user decision 2026-11-24: the original press code author was a native Swedish speaker; `må` and
`jan` are deliberate newspaper style). ICU never supplies `%A %a %B %b %#B` or the `^`/`~` case
mapping for these three languages, so their output cannot change, also not on ICU upgrades.
A tag whose language subtag is `fi`, `sv` or `en` (e.g. `sv-FI`) uses the same table.

For every other language the tokens map to ICU date symbols of the language:

| Token | ICU symbols (languages other than fi/sv/en) |
|---|---|
| `%A` | weekdays, stand-alone, wide |
| `%a` | weekdays, stand-alone, abbreviated |
| `%B` | months, stand-alone, wide |
| `%#B` | months, format (in-date) context, wide: e.g. Russian genitive `ноября` (fi/sv/en: unchanged, Finnish partitive from the table) |
| `%b` | months, stand-alone, abbreviated |
| `%d %m %H %M %Y %y` | unchanged: Gregorian fields, ASCII digits, as today |

Flags for other languages: `^` = upper case with the language's rules (ICU `toUpper(locale)`;
e.g. Turkish dotted i); `~` = upper case of the first character (first grapheme, locale rules);
both no-ops for scripts without case. `-` unchanged. For fi/sv/en the flags work exactly as today.

(Checked with ICU 74 for the record: ICU's `sv` names differ from ours in `%a` (`mån`) and `%b`
(`jan.`); that is why the tables stay.)

New token `%{<skeleton>}` (all languages, fi/sv/en included): an ICU date skeleton (`MMMMd`, `yMMMMEEEEd`, `Hm`, `MMMy`, …). The
plugin asks ICU's `DateTimePatternGenerator` for the language's best pattern and formats the time
with it, e.g. `%{MMMMd}` → `23. marraskuuta` (fi), `23 november` (sv), `November 23` (en),
`23 ноября` (ru). Its output is always ICU style, also in fi/sv/en (`%{MMMd}` in `sv` gives
`23 nov.`); our own tokens remain the way to the house style. Only this token honours the calendar and digit extensions of the tag
(`th-u-ca-buddhist` → Buddhist year). The flags `^` and `~` apply to its whole output. Invalid
skeleton characters throw at init. The time formatted is the same local time the other tokens use
(the product/layer zone rules of 9.1 unchanged).

### House-style names: `press.names`

Optional new key of the `press` block, for any language (e.g. a newspaper wanting other Russian
abbreviations): an object, or a path (customer-relative, same rules as `settings`) to a JSON file
holding that object:

```json
"names": {
  "ru": { "months_abbr": ["янв","фев","мар","апр","май","июн","июл","авг","сен","окт","ноя","дек"] }
}
```

Keys per language tag: `weekdays`, `weekdays_abbr` (7, Monday first), `months`, `months_abbr`,
`months_in_date` (12). Each replaces the corresponding list (built-in table or ICU) for
`%A %a %B %b %#B`; not `%{…}`. Wrong lengths, non-strings and unknown keys throw. Lookup by the
same tag fallback as translations. When it is a path, the file contents are part of the product
hash. Nothing ships with it: no existing product or converter output gets the key.

### Numbers

New number format key `locale` (bool, default `false`; press block key `number_locale` sets the
default for all cells). When true, the decimal separator, minus sign and digits come from ICU's
number symbols of the layer language (with `-u-nu-` honoured); explicit `decimal_separator` /
`minus` still win. `zero_sign`, rounding and `whole_from` unchanged. Matching rules on the printed
text (`negative`) see the localised minus.

### Affected code and contract

- WMS: `wms/press/TimeFormat.{h,cpp}` (ICU names, skeleton token, overrides; per-locale ICU objects
  cached thread-safely), its callers only where they pass the language/overrides
  (`TimeTextLayer`, `TableModel`/`TableLayer`, `ExtremeText`, `ChartLayer`/`ChartModel`),
  `NumberFormat`, the press-block parser (`names`, `number_locale`), language validation sites
  (docs 4.8 `language`, 5), `Makefile` `REQUIRES += icu-i18n icu-uc`, the spec file
  (`libicu-devel` / `libicu`).
- Docs `docs/press-layers.md`: 3 (`names`, `number_locale`), 9.3 (`locale`), 9.4 rewritten
  (tokens → ICU, `%{…}`, flags, languages), the language rows that say "fi, sv, en, else throws".
  Slayer is told of the contract change.
- Converter (`~/hub/press`): no change.
- Tests: fi/sv/en token output identical to today (existing tests), ru `%A %a %B %b %#B`, the
  skeleton token in fi/sv/en/ru, Buddhist year, Arabic digits, tag fallback (`sv-FI` → `sv`
  table and texts), overrides validation and hashing, Turkish `^`; one server test product per new
  feature; all existing outputs unchanged.

### What changes for existing products

No output changes. Only: languages that threw now render; `%{` is no longer an unknown-token
error; in press layers a regional tag (`sv-FI`) finds the `sv` texts instead of the default
language (no product uses regional tags); language errors may be reported at init instead of
render and are worded differently.

## Left to the builder

- ICU object caching strategy, exact error messages, where the override parsing lives.
- How first-grapheme title-casing is implemented (BreakIterator or `u_strToTitle` with
  `U_TITLECASE_NO_LOWERCASE`).

## Builder-check calls (made by the author, for the user to check)

- For other languages `%a` maps to ICU *abbreviated* (`Mon`-like, not the two-letter *short*).
- Calendars and local digits apply to `%{…}` only; plain `%Y %d` stay Gregorian ASCII.
- Tag fallback applies to press layers' translation objects only, not to generic Dali text.
