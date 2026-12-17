#!/bin/bash
# OGC API Tiles requires a tileset to link to the definition of its tile matrix set with the
# relation tiling-scheme, also when the set has a registered URI
python3 - "$1" <<'PY'
import json, sys
doc = json.load(open(sys.argv[1]))
tilesets = doc["tilesets"] if "tilesets" in doc else [doc]
status = 0
rel = "http://www.opengis.net/def/rel/ogc/1.0/tiling-scheme"
for ts in tilesets:
    tms = ts.get("tileMatrixSetId")
    hrefs = [l["href"] for l in ts.get("links", []) if l.get("rel") == rel]
    if len(hrefs) != 1 or not hrefs[0].endswith("/tileMatrixSets/" + str(tms)):
        print(f"tileset {tms}: tiling-scheme links {hrefs}")
        status = 1
if not tilesets:
    print("no tilesets")
    status = 1
sys.exit(status)
PY
