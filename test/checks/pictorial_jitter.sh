#!/bin/bash
# The two views of the product draw the same storm: the pictures at the places of their cells
# (jitter 0) and moved by the offsets of the cells (the default jitter). Both views must draw
# the pictures, and the moved ones must stand elsewhere. If the setting were not read, or the
# default did not move anything, the views would be equal.
exec python3 - "$1" <<'EOF'
import re
import sys
import xml.etree.ElementTree as ET

root = ET.parse(sys.argv[1]).getroot()


def subpaths(name):
    """The subpaths of a layer in tenths of pixels."""
    ret = []
    for elem in root.iter():
        if elem.get("id") != name:
            continue
        for path in elem.iter():
            for sub in (path.get("d") or "").split("M")[1:]:
                ret.append(tuple(round(10 * float(n)) for n in re.findall(r"-?\d+(?:\.\d+)?", sub)))
    return ret


failures = []
for subject in ("waves", "wind"):
    plain = subpaths("plain_" + subject)
    moved = subpaths("moved_" + subject)
    same = len(set(plain) & set(moved))
    counts = (f"{subject}: {len(plain)} lines at their places, {len(moved)} lines with the "
              f"offsets, {same} of them where they were")
    if len(plain) < 40 or len(moved) < 40:
        failures.append(counts + ": too few lines to tell")
    elif 5 * same > len(moved):
        failures.append(counts + ": the pictures were not moved")
for failure in failures:
    print(failure)
sys.exit(1 if failures else 0)
EOF
