#!/bin/bash
# Two adjoining tiles, one above the other, drawn as two views of one product: the drawings
# which reach over the shared edge must be the same in both.
exec python3 "$(dirname "$0")/pictorial_tile_pair.py" "$1" 256 10 1 north:0:0 south:0:256
