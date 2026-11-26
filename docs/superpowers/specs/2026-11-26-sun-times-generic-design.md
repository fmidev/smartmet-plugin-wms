# Generic sun times (any number of towns, anywhere on Earth) — short design

Date: 2026-11-26. User: the sun-times superblock must be generic and work for any location on
Earth. The Slayer draft (`superblocks/sun_times.json`, four fixed towns, fixed column x positions,
times in the product zone, one `polar` text) is the starting point.

## Gaps

1. Superblocks have no repetition: the town count and the column positions are fixed.
2. `timetext` sunrise/sunset print in the product zone (or a fixed `tz`); a town elsewhere needs
   its own local zone (tables already look zones up from coordinates for `localtime: "station"`).
3. One `polar` text cannot tell polar day from polar night (both hemispheres, either season).

## Design

1. **Superblock `repeat`** on a part:
   `{"repeat": {"over": "$towns", "as": "town", "dx": "$step", "dy": 0}, ...part...}` instantiates
   the part once per element of an `array` parameter; inside it `$town.<field>` /
   `${town.<field>}` substitute the element's members and `$town_index` the 0-based index; copy
   *i* is translated by `(i·dx, i·dy)`; part qids get `.<i>` (`sun.sunrise.2`). Unknown members
   throw; an empty array draws nothing. No other expressions.
2. **`timetext` `tz: "location"`**: the zone is looked up from `longitude`/`latitude` (the same
   lookup as table `localtime: "station"`); the date of the sun times is that local date. Explicit
   zone names work as today.
3. **`polar_day` / `polar_night`** texts (string or per-language object; default `polar`, which
   stays as today's fallback): sunrise/sunset on a date when the sun stays above / below the horizon
   all day, decided from the sun elevation at local noon (works in both hemispheres).
4. **`superblocks/sun_times.json`** in wms-conf (press customer), generic: parameters `title`,
   `day`, `format` (default `%{Hm}`, the language's own time style; `%-H:%M` etc. allowed),
   `towns` (array of `{name, longitude, latitude}`, any length), `step` (column spacing), `font`,
   sizes, `polar_day`, `polar_night`; the rule width follows `step` × count via an explicit
   `width` parameter (no arithmetic).
5. **Converter** (optional, after 1–4): qdpress `#SunTime` segments of one section → one
   `sun_times` instance with the section's towns.

All new keys are opt-in; existing output and hashes are unchanged. Documented in
`docs/press-layers.md` (5, 8.6) for Slayer.

## Verification

Unit tests (repeat substitution and qids, zone lookup, polar day/night in both hemispheres);
server tests: towns in Helsinki, Utsjoki (polar night), Longyearbyen, Tokyo, Ushuaia (summer
sun) and Honolulu, checked against Fmi::Astronomy in each local zone; the converted products
render the same times as before for their Finnish towns.
