#!/bin/bash
# The contourmap with smoothing "shape2ps" must draw the isobands of the hand-written isoband
# layer with the box smoother (radius 1, passes 3: the rule of docs 9.8 for the 3.2 pixel grid
# cell of this area) and the Bezier filter.
a=$(grep -o 'id="cm\.isobands\.[^"]*" d="[^"]*"' "$1" | sed -e 's/id="cm\.isobands\./id="/' | sort)
b=$(grep -o 'id="cmref_isobands\.[^"]*" d="[^"]*"' "$1" | sed -e 's/id="cmref_isobands\./id="/' | sort)
if [[ -z "$a" || "$a" != "$b" ]]; then
    echo "the contourmap differs from the hand-written isoband layer"
    exit 1
fi
exit 0
