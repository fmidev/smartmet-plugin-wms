#!/bin/bash
# A Pacific view from 0 to 360 degrees of isobands inside Russia and the United States, and of
# the countries themselves. The map shapes must be moved around the globe like the data, or the
# eastern tip of Russia and the United States beyond the antimeridian (x > 360) are missing.
python3 - "$1" <<'PY'
import re, sys
svg = open(sys.argv[1]).read()
status = 0
for name, pattern in (("isobands", r'<path id="l1\.[^"]*"[^>]* d="([^"]*)"'),
                      ("countries", r'<path id="l2"[^>]* d="([^"]*)"')):
    xs = []
    for d in re.findall(pattern, svg):
        numbers = [float(v) for v in re.findall(r'-?\d+(?:\.\d+)?', d)]
        xs += numbers[0::2]
    if not xs:
        print(f"no {name} drawn")
        status = 1
    elif max(xs) < 500:
        print(f"the {name} end at x={max(xs)}, the United States are at x=470...590")
        status = 1
sys.exit(status)
PY
