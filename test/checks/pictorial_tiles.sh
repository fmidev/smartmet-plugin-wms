#!/bin/bash
# Two adjoining tiles drawn as two views of one product. A drawing which reaches over the
# shared edge is drawn by both tiles, and the two must print the same numbers for it, or the
# drawing is broken at the edge when the tiles are shown side by side. The image comparison
# allows small displacements, so the numbers are compared here.
python3 - "$1" <<'PY'
import re, sys
import xml.etree.ElementTree as ET

size = 256  # the tiles are this high, the southern one is below the northern one

root = ET.parse(sys.argv[1]).getroot()

def subpaths(prefix, dy):
    """The subpaths of the pictorial layers of a view in tenths of pixels, moved by dy."""
    ret = set()
    for elem in root.iter():
        if elem.get("id") not in (prefix + "_waves", prefix + "_wind"):
            continue
        for path in elem.iter():
            for sub in (path.get("d") or "").split("M")[1:]:
                v = [round(10 * float(n)) for n in re.findall(r"-?\d+(?:\.\d+)?", sub)]
                ret.add(tuple((v[k], v[k + 1] + 10 * dy) for k in range(0, len(v) - 1, 2)))
    return ret

north = subpaths("north", 0)
south = subpaths("south", size)
status = 0
if not north or not south:
    print("no drawings in one of the tiles")
    status = 1
edge = 10 * size
for name, mine, other, beyond in (("north", north, south, lambda y: y > edge),
                                  ("south", south, north, lambda y: y < edge)):
    for sub in sorted(mine - other):
        if any(beyond(y) for _, y in sub):
            print(f"only the {name} tile draws the line starting at "
                  f"({sub[0][0] / 10}, {sub[0][1] / 10}), which reaches over the shared edge")
            status = 1
shared = len(north & south)
if shared < 10:
    print(f"only {shared} lines are shared by the tiles, the test should have at least 10")
    status = 1
sys.exit(status)
PY
