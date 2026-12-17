#!/bin/bash
# The tile matrix set of EPSG:4326 has the tiles of WorldCRS84Quad, but it is not that set: the
# CRS of WorldCRS84Quad and of the scale set GoogleCRS84Quad is CRS84, whose axes are longitude
# first. The set must not claim to be either, and urn:ogc:def:wkss:OGC:1.0:CRS84 is no scale set.
python3 - "$1" <<'PY'
import json, sys
doc = json.load(open(sys.argv[1]))
status = 0
crs84 = "http://www.opengis.net/def/crs/OGC/1.3/CRS84"
if doc.get("crs") != "http://www.opengis.net/def/crs/EPSG/0/4326":
    print(f"unexpected crs {doc.get('crs')}")
    status = 1
if "WorldCRS84Quad" in doc.get("uri", "") and doc.get("crs") != crs84:
    print(f"uri {doc['uri']} with crs {doc.get('crs')}")
    status = 1
known = ["GlobalCRS84Scale", "GlobalCRS84Pixel", "GoogleCRS84Quad", "GoogleMapsCompatible"]
wkss = doc.get("wellKnownScaleSet")
if wkss is not None:
    if wkss not in ["http://www.opengis.net/def/wkss/OGC/1.0/" + k for k in known]:
        print(f"unknown well-known scale set {wkss}")
        status = 1
    elif "CRS84" in wkss and doc.get("crs") != crs84:
        print(f"well-known scale set {wkss} with crs {doc.get('crs')}")
        status = 1
sys.exit(status)
PY
