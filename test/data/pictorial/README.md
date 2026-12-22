# Test data for the pictorial weather symbols

`202612220000_pictorial.sqd` is one forecast time of the ECMWF open data: the run of
2026-12-22 00 UTC, step 72 h, valid at 2026-12-25 00 UTC (`time=202612250000`). A storm gives
gale force winds and waves of up to 10 metres within the area. The tests use it as the querydata
producer `pictorial`.

| Parameter | Unit | Source field |
|---|---|---|
| `Temperature` | °C | `2t`, 2 metre temperature |
| `Pressure` | hPa | `msl`, mean sea level pressure |
| `WindUMS`, `WindVMS` | m/s | `10u`, `10v`, 10 metre wind components |
| `SigWaveHeight` | m | `swh`, significant height of combined wind waves and swell |
| `WaveDirection` | degrees | `mwd`, mean wave direction, the direction the waves come from |
| `LandSeaMask` | 0–1 | `lsm`, the fraction of land |

The grid is 0.25 degrees, 281 × 109 points covering 48–75°N and 25°W–45°E. The wave parameters
are missing on land.

## Source and licence

Source: ECMWF open data, www.ecmwf.int.
Copyright © 2026 European Centre for Medium-Range Weather Forecasts (ECMWF).
The data is published under the Creative Commons Attribution 4.0 International licence
(CC BY 4.0), https://creativecommons.org/licenses/by/4.0/.
ECMWF does not accept any liability whatsoever for any error or omission in the data, their
availability, or for any loss or damage arising from their use.

The data has been modified: seven fields of one forecast step were cropped to Northern Europe,
converted to the units above and stored as querydata.

## How the file was made

Each GRIB file of the open data has an `.index` file that lists the byte offset and the length
of every field, so single fields can be fetched with a byte range:

```bash
base=https://data.ecmwf.int/forecasts/20261222/00z/ifs/0p25
curl -s $base/oper/20261222000000-72h-oper-fc.index    # _offset and _length of 2t, msl, 10u, 10v, lsm
curl -s $base/wave/20261222000000-72h-wave-fc.index    # _offset and _length of swh, mwd
curl -s -r <offset>-<offset+length-1> -o 2t.grib2 $base/oper/20261222000000-72h-oper-fc.grib2
# and the same for msl, 10u, 10v and lsm, and for swh and mwd of the wave file
```

The parameter table `params.conf`:

```
# GribID;SmartMetID;Name;Base;Scale;LevelType;LevelValue;InterpolationMethod
151;1;Pressure;0;0.01
167;4;Temperature;-273.15;1
165;23;WindUMS;0;1
166;24;WindVMS;0;1
140229;165;SigWaveHeight
140230;167;WaveDirection
172;281;LandSeaMask
```

Conversion and cropping. `gribtoqd` writes one file per level type, and `qdcombine` joins them
onto one surface level:

```bash
gribtoqd -d -c params.conf -G -25,48,45,75 -p 240,pictorial -o tmp.sqd \
  2t.grib2 msl.grib2 10u.grib2 10v.grib2 lsm.grib2 swh.grib2 mwd.grib2
qdcombine -l 5000,0 -p 240,pictorial -o 202612220000_pictorial.sqd tmp.sqd tmp.sqd_1 tmp.sqd_2
```
