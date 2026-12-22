#!/usr/bin/env python3
"""Compare the pictorial drawings of adjoining tiles drawn as the views of one product.

usage: pictorial_tile_pair.py RESULT SIZE SHARED LINES NAME:X:Y NAME:X:Y...

RESULT is the SVG of the product and SIZE the width and the height of a tile in pixels. Each
tile is given by the prefix of the identifiers of its pictorial layers, NAME_waves and
NAME_wind, and by the place of its view in the image. The tiles must share at least SHARED
lines and each of them must draw at least LINES lines, or the test is not testing anything.

A drawing which reaches over a shared edge is drawn by both tiles, and the two must print the
same numbers for it, or the drawing is broken at the edge when the tiles are shown side by
side. The image comparison allows small displacements, so the numbers are compared here.
"""
import re
import sys
import xml.etree.ElementTree as ET

root = ET.parse(sys.argv[1]).getroot()
size = 10 * int(sys.argv[2])  # everything is in tenths of pixels
min_shared = int(sys.argv[3])
min_lines = int(sys.argv[4])


def subpaths(prefix, dx, dy):
    """The subpaths of the pictorial layers of a view, moved to the place of the view."""
    ret = set()
    for elem in root.iter():
        if elem.get("id") not in (prefix + "_waves", prefix + "_wind"):
            continue
        for path in elem.iter():
            for sub in (path.get("d") or "").split("M")[1:]:
                v = [round(10 * float(n)) for n in re.findall(r"-?\d+(?:\.\d+)?", sub)]
                ret.add(tuple((v[k] + dx, v[k + 1] + dy) for k in range(0, len(v) - 1, 2)))
    return ret


tiles = []
for arg in sys.argv[5:]:
    name, x, y = arg.split(":")
    tiles.append((name, 10 * int(x), 10 * int(y), subpaths(name, 10 * int(x), 10 * int(y))))

status = 0
for name, _, _, lines in tiles:
    if len(lines) < min_lines:
        print(f"the {name} tile draws {len(lines)} lines, the test expects at least {min_lines}")
        status = 1

for name, _, _, mine in tiles:
    for other, left, top, theirs in tiles:
        if other == name:
            continue
        for sub in sorted(mine - theirs):
            if any(left < x < left + size and top < y < top + size for x, y in sub):
                print(f"only the {name} tile draws the line starting at "
                      f"({sub[0][0] / 10}, {sub[0][1] / 10}), which reaches into the {other} tile")
                status = 1

shared = len(set.intersection(*(lines for _, _, _, lines in tiles)))
if shared < min_shared:
    print(f"only {shared} lines are shared by the tiles, the test expects at least {min_shared}")
    status = 1
sys.exit(status)
