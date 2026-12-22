#!/bin/bash
# Two adjoining tiles of the ETRS-TM35FIN tile matrix side by side. Their shared edge is half
# a pixel from the nearest pixel of the lattice of the drawings, on different sides of the
# origin of the coordinates: both must still place the drawings the same way.
exec python3 "$(dirname "$0")/pictorial_tile_pair.py" "$1" 256 10 1 west:0:0 east:256:0
