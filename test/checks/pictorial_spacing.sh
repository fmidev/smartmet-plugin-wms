#!/bin/bash
# As pictorial_tiles, for two tiles side by side and a lattice whose cells do not begin at the
# nodes of the data: a wave train in a cell on the shared edge needs data from beyond the edge
# of its cell, and both tiles must have read it.
exec python3 "$(dirname "$0")/pictorial_tile_pair.py" "$1" 256 10 100 west:0:0 east:256:0
