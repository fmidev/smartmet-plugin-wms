#!/bin/bash
# Grid cells next to the antipode of the center of EPSG:3035, where the map of the globe ends
# and the cells are stretched into slivers. Some of them are folded over their neighbours: they
# have the orientation opposite to the grid, and the contour engine does not use them. The
# grid layer must not draw them either, which the image comparison cannot see since the
# neighbours draw the same edges.
python3 - "$1" <<'PY'
import re, sys
svg = open(sys.argv[1]).read()
width = float(re.search(r'<svg width="([\d.]+)"', svg).group(1))
height = float(re.search(r'height="([\d.]+)"', svg).group(1))
d = re.search(r'<path id="g"[^>]* d="([^"]*)"', svg).group(1)

def cross(o, a, b):
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])

normal = 0
folded = []
for sp in re.findall(r'M[^M]*', d):
    nums = [float(v) for v in re.findall(r'-?\d+(?:\.\d+)?', sp)]
    pts = list(zip(nums[0::2], nums[1::2]))
    if len(pts) > 1 and pts[0] == pts[-1]:
        pts = pts[:-1]
    if len(pts) < 3:
        continue
    # Skip the cells cut by the edges of the map, and the slivers which the rounding of the
    # coordinates makes concave
    if any(x <= 0.1 or y <= 0.1 or x >= width - 0.1 or y >= height - 0.1 for x, y in pts):
        continue
    turns = [cross(pts[k], pts[(k + 1) % len(pts)], pts[(k + 2) % len(pts)])
             for k in range(len(pts))]
    if any(t > 0 for t in turns) and any(t < 0 for t in turns):
        continue
    # The rings go east and then north, counterclockwise in world coordinates, which is a
    # negative signed area in SVG coordinates where the y-axis points down
    area = sum(pts[k][0] * pts[(k + 1) % len(pts)][1] - pts[(k + 1) % len(pts)][0] * pts[k][1]
               for k in range(len(pts))) / 2
    if area < 0:
        normal += 1
    elif area > 0:
        folded.append(pts)
if normal == 0:
    print("no whole cells drawn")
    sys.exit(1)
if folded:
    print(f"{len(folded)} folded cells drawn, the first one at {folded[0]}")
    sys.exit(1)
PY
