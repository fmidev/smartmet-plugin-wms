#!/usr/bin/env python3
"""Generates the fictional press product 'The Tartan Sombrero' and its assets.

Usage: gen.py <dali customer directory>
Writes products/press_tartan_sombrero.json, layers/isobands/sombrero_temperature.{json,css},
layers/press/tartan_sombrero.css, areas/sombrero_*.json and symbols/weather/1_II/mapping.json.
"""
import json
import math
import os
import sys

from PIL import ImageFont

OUT = sys.argv[1]

MM = 72 / 25.4
W, H = 420 * MM, 297 * MM  # A3 landscape

INK = "#2b2140"
PAPER = "#f4ead5"
SEA = "#cfe1e4"
HEATHER = "#6d4f9c"
THISTLE = "#3f7f6b"
TERRACOTTA = "#c8553d"
SAFFRON = "#f2b134"
FONT = "Roboto"


def r2(v):
    return round(v, 2)


# ---------------------------------------------------------------------- fonts

_fonts = {}


def advance(text, size, face="Roboto-Black"):
    """Advance widths of the characters of a text in points."""
    if face not in _fonts:
        _fonts[face] = ImageFont.truetype(f"/usr/share/fonts/google-roboto/{face}.ttf", 1000)
    return [_fonts[face].getlength(c) * size / 1000 for c in text]


def curved_text(qid, text, size, point_at, face="Roboto-Black", weight="900", fill=INK,
                spacing=0.0, style=None):
    """Letters placed one by one along a curve: point_at(s) gives (x, y, angle in degrees) at the
    distance s from the start of the text. The text is centred on s = 0."""
    widths = advance(text, size, face)
    total = sum(widths) + spacing * (len(text) - 1)
    s = -total / 2
    tags = []
    for c, w in zip(text, widths):
        if c != " ":
            x, y, a = point_at(s + w / 2)
            tags.append({"tag": "text",
                         "attributes": {"transform": f"translate({r2(x)},{r2(y)}) rotate({r2(a)})"},
                         "cdata": c})
        s += w + spacing
    attributes = {"font-family": FONT, "font-size": f"{size}px", "font-weight": weight,
                  "text-anchor": "middle", "fill": fill}
    if style:
        attributes.update(style)
    return {"qid": qid, "layer_type": "tag", "attributes": attributes, "tags": tags}


def on_circle(cx, cy, radius, mid_angle, inside=False):
    """Text on a circle around cx,cy, centred at mid_angle (degrees, 0 = top, clockwise). With
    'inside' the letters stand on the inside of the circle (read along the bottom)."""

    def point_at(s):
        if inside:
            a = math.radians(mid_angle) - s / radius
            return (cx + radius * math.sin(a), cy - radius * math.cos(a), math.degrees(a) + 180)
        a = math.radians(mid_angle) + s / radius
        return (cx + radius * math.sin(a), cy - radius * math.cos(a), math.degrees(a))

    return point_at


# ---------------------------------------------------------------------- curves


def bezier(p0, p1, p2, p3, n=400):
    pts = []
    for i in range(n + 1):
        t = i / n
        u = 1 - t
        pts.append((u ** 3 * p0[0] + 3 * u * u * t * p1[0] + 3 * u * t * t * p2[0] + t ** 3 * p3[0],
                    u ** 3 * p0[1] + 3 * u * u * t * p1[1] + 3 * u * t * t * p2[1] + t ** 3 * p3[1]))
    return pts


def catmull_rom(p):
    """A smooth curve through the points: its dense polyline and its SVG path."""
    pts, d = [], f"M {p[0][0]},{p[0][1]}"
    for i in range(len(p) - 1):
        a, b = p[i], p[i + 1]
        before, after = p[max(i - 1, 0)], p[min(i + 2, len(p) - 1)]
        c1 = (a[0] + (b[0] - before[0]) / 6, a[1] + (b[1] - before[1]) / 6)
        c2 = (b[0] - (after[0] - a[0]) / 6, b[1] - (after[1] - a[1]) / 6)
        d += f" C {r2(c1[0])},{r2(c1[1])} {r2(c2[0])},{r2(c2[1])} {b[0]},{b[1]}"
        seg = bezier(a, c1, c2, b, 100)
        pts += seg if not pts else seg[1:]
    return pts, d


def lengths(pts):
    acc = [0.0]
    for a, b in zip(pts, pts[1:]):
        acc.append(acc[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    return acc


def at_length(pts, acc, s):
    s = max(0.0, min(acc[-1], s))
    for i in range(1, len(acc)):
        if acc[i] >= s:
            f = (s - acc[i - 1]) / (acc[i] - acc[i - 1] or 1)
            x = pts[i - 1][0] + f * (pts[i][0] - pts[i - 1][0])
            y = pts[i - 1][1] + f * (pts[i][1] - pts[i - 1][1])
            a = math.degrees(math.atan2(pts[i][1] - pts[i - 1][1], pts[i][0] - pts[i - 1][0]))
            return x, y, a
    return pts[-1][0], pts[-1][1], 0.0


# ---------------------------------------------------------------------- the temperature scale

LIMITS = list(range(6, 40, 2))  # bands: below 6, 6-8, ..., 36-38, 38 and above
RAMP = [(4, "#5b4b8a"), (10, "#4f8f86"), (15, "#9dbb6a"), (20, "#f3df8a"), (25, "#f2b134"),
        (31, "#d8663c"), (38, "#8f2d3a")]


def ramp(v):
    def rgb(c):
        return [int(c[i:i + 2], 16) for i in (1, 3, 5)]

    if v <= RAMP[0][0]:
        return RAMP[0][1]
    for (v0, c0), (v1, c1) in zip(RAMP, RAMP[1:]):
        if v <= v1:
            f = (v - v0) / (v1 - v0)
            return "#" + "".join(f"{round(a + f * (b - a)):02x}" for a, b in zip(rgb(c0), rgb(c1)))
    return RAMP[-1][1]


def write_isobands():
    bands, css = [], []
    edges = [None] + LIMITS + [None]
    for lo, hi in zip(edges, edges[1:]):
        name = f"{'inf' if lo is None else lo}_{'inf' if hi is None else hi}"
        band = {"qid": f"sombrero_t_{name}"}
        if lo is not None:
            band["lolimit"] = lo
        if hi is not None:
            band["hilimit"] = hi
        band["attributes"] = {"class": f"Sombrero_T_{name}"}
        bands.append(band)
        mid = (lo if lo is not None else hi - 2) + 1 if lo is not None or hi is not None else 0
        css.append(f".Sombrero_T_{name} {{ stroke: none; fill: {ramp(mid)}; }}")
    d = os.path.join(OUT, "layers/isobands")
    with open(os.path.join(d, "sombrero_temperature.json"), "w") as f:
        json.dump(bands, f, indent=4)
        f.write("\n")
    with open(os.path.join(d, "sombrero_temperature.css"), "w") as f:
        f.write("\n".join(css) + "\n")


CSS = f"""\
.scot {{ fill: {HEATHER}; }}
.spain {{ fill: {TERRACOTTA}; }}
.temp {{ font-weight: bold; fill: {INK}; }}
.town {{ fill: {INK}; font-style: italic; }}
.high {{ fill: {TERRACOTTA}; font-weight: 900; }}
.low {{ fill: {HEATHER}; font-weight: 900; }}
.centrevalue {{ font-size: 9px; font-weight: bold; fill: {INK}; }}
.missing {{ fill: #9a8f80; }}
"""

SYMBOLS = [1, 2, 3, 21, 22, 23, 31, 32, 33, 41, 42, 43, 51, 52, 53, 61, 62, 63, 64, 71, 72, 73,
           81, 82, 83]


def write_assets():
    write_isobands()
    d = os.path.join(OUT, "layers/press")
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, "tartan_sombrero.css"), "w") as f:
        f.write(CSS)
    with open(os.path.join(OUT, "symbols/weather/1_II/mapping.json"), "w") as f:
        json.dump({"title": "WeatherSymbol3 to the day symbols of the set",
                   "parameter": "WeatherSymbol3", "scale": 0.3,
                   "values": {str(v): str(v) for v in SYMBOLS}}, f, indent=4)
        f.write("\n")


# ---------------------------------------------------------------------- map pieces

BNG = "EPSG:27700"   # British National Grid
UTM30 = "EPSG:25830"  # Spain
UTM31 = "EPSG:25831"  # Catalonia



def countries(*codes):
    """The land of the named countries. The list is kept short: the mask of an isoband is
    reprojected to the map, and far away countries do not survive a transverse Mercator."""
    return {"schema": "natural_earth", "table": "admin_0_countries",
            "where": "iso_a2 IN ({})".format(",".join(f"'{c}'" for c in codes))}


PROVINCES = {"schema": "natural_earth", "table": "admin_states_provinces_lines"}
NOON = {"day": 0, "hour": 12, "localtime": "utc"}
CSSFILE = "press/tartan_sombrero.css"


AREAS = {}


def area(name, title, crs, x1, y1, x2, y2):
    """An area preset areas/<name>.json; the maps refer to it by name."""
    AREAS[name] = {"title": title,
                   "projection": {"crs": crs, "bboxcrs": crs, "x1": x1, "y1": y1, "x2": x2, "y2": y2}}
    return name


def write_areas():
    d = os.path.join(OUT, "areas")
    os.makedirs(d, exist_ok=True)
    for name, preset in AREAS.items():
        with open(os.path.join(d, name + ".json"), "w") as f:
            json.dump(preset, f, indent=4)
            f.write("\n")


def town(name, lon, lat, dx=0, dy=0):
    t = {"name": name, "longitude": lon, "latitude": lat}
    if dx or dy:
        t["place"] = {"dx": dx, "dy": dy}
    return t


def weathermap(qid, width, height, the_area, land, towns, accent, symbol_scale, font_size,
               names=True, isobars=False, border_width=0.35):
    contours = [{"qid": "temperature", "parameter": "Temperature",
                 "isobands": "json:isobands/sombrero_temperature.json",
                 "inside": dict(land), "at": dict(NOON)}]
    if isobars:
        contours.append({"qid": "isobars", "parameter": "Pressure",
                         "isolines": [{"value": v} for v in range(980, 1040, 2)],
                         "isoline_attributes": {"fill": "none", "stroke": INK,
                                                "stroke-width": "0.7", "stroke-opacity": "0.7"},
                         "at": dict(NOON)})
    items = [{"type": "symbol", "parameter": "WeatherSymbol3", "scale": symbol_scale,
              "dx": 0, "dy": -font_size * 0.9},
             {"type": "number", "parameter": "Temperature", "class": "temp",
              "dx": 0, "dy": font_size * 1.25, "format": {"precision": 0, "suffix": "°"}}]
    if names:
        items.append({"type": "name", "class": "town", "dx": 0, "dy": font_size * 2.3})
    return {
        "qid": qid, "layer_type": "weathermap", "width": width, "height": height, "clip": False,
        "css": CSSFILE,
        "attributes": {"font-family": FONT, "font-size": f"{font_size}px", "text-anchor": "middle"},
        "area": the_area,
        "background": {"map": dict(land), "attributes": {"fill": "#e9e2cf", "stroke": "none"}},
        "contours": contours,
        "overlay": [
            {"map": dict(PROVINCES),
             "attributes": {"fill": "none", "stroke": INK, "stroke-width": str(border_width),
                            "stroke-opacity": "0.5", "stroke-dasharray": "2,1.2"}},
            {"map": dict(land),
             "attributes": {"fill": "none", "stroke": accent, "stroke-width": str(border_width * 3),
                            "stroke-linejoin": "round"}}],
        "symbols": "weather/1_II",
        "towns": towns,
        "items": items,
        "at": dict(NOON)}


def porthole_repeat(qid, the_area, land, towns, accent, positions, tz):
    """A chain of round maps, one per day, each smaller than the previous one. 'positions' are
    (x, y, scale) of the centres; the template porthole has the radius R."""
    R = PORTHOLE
    copies = [{"x": r2(x - R * s), "y": r2(y - R * s),
               "set": {"porthole.attributes.transform": f"scale({s})"}} for x, y, s in positions]
    template = {
        "qid": "porthole", "layer_type": "group", "attributes": {"transform": "scale(1)"},
        "layers": [
            {"qid": "sea", "layer_type": "tag", "tag": "circle",
             "attributes": {"cx": R, "cy": R, "r": R, "fill": SEA}},
            {"qid": "glass", "layer_type": "group",
             "attributes": {"clip-path": "url(#sombrero_porthole)"},
             "layers": [weathermap("map", 2 * R, 2 * R, the_area, land, towns, accent, 0.26, 8,
                                   names=True, border_width=0.3)]},
            {"qid": "rim", "layer_type": "tag", "tag": "circle",
             "attributes": {"cx": R, "cy": R, "r": R, "fill": "none", "stroke": accent,
                            "stroke-width": 4}},
            {"qid": "rim_inner", "layer_type": "tag", "tag": "circle",
             "attributes": {"cx": R, "cy": R, "r": R - 3.5, "fill": "none", "stroke": PAPER,
                            "stroke-width": 1}},
            {"qid": "plate", "layer_type": "tag", "tag": "rect",
             "attributes": {"x": R - 32, "y": 2 * R - 8, "width": 64, "height": 16, "rx": 8,
                            "fill": accent}},
            {"qid": "day", "layer_type": "timetext", "x": R, "y": 2 * R + 3.5, "day": 0, "hour": 12,
             "hour_tz": "UTC", "tz": tz, "format": "%a %-d %b", "language": "en",
             "attributes": {"font-family": FONT, "font-size": "10px", "font-weight": "bold",
                            "text-anchor": "middle", "fill": PAPER}}]}
    return {"qid": qid, "layer_type": "repeat",
            "times": [{"days": list(range(len(positions))), "hour": 12, "localtime": "utc"}],
            "copies": copies, "layers": [template]}


PORTHOLE = 54  # radius of the largest porthole

# ---------------------------------------------------------------------- the page


def build():
    layers = []
    defs = []

    # --- paper and bleed
    B = 3 * MM
    # a path, not a rect: Dali reads negative x/y attributes of a tag as "from the right/bottom"
    layers.append({"qid": "paper", "layer_type": "tag", "tag": "path",
                   "attributes": {"d": f"M {r2(-B)},{r2(-B)} h {r2(W + 2 * B)} v {r2(H + 2 * B)} "
                                       f"h {r2(-W - 2 * B)} Z", "fill": PAPER}})

    # --- the flight path: an S from the top left to the bottom right
    P = [(366, 222), (520, 172), (664, 226), (684, 345), (560, 432), (428, 520), (520, 628),
         (680, 652), (770, 640)]
    path, d = catmull_rom(P)
    acc = lengths(path)
    layers.append({"qid": "flightpath", "layer_type": "tag", "tag": "path",
                   "attributes": {"d": d, "fill": "none", "stroke": INK, "stroke-width": 1.6,
                                  "stroke-dasharray": "1,7", "stroke-linecap": "round"}})

    # --- Great Britain, tilted
    GW, GH = 300, 400
    defs.append({"tag": "clipPath", "attributes": {"id": "sombrero_gb_clip"},
                 "layers": [{"tag": "rect", "attributes": {"x": "0", "y": "0", "width": str(GW),
                                                          "height": str(GH), "rx": "36"}}]})
    gb_towns = [town("Inverness", -4.22, 57.48), town("Aberdeen", -2.10, 57.15, dx=8),
                town("Glasgow", -4.25, 55.86, dx=-16, dy=6), town("Edinburgh", -3.19, 55.95, dx=18, dy=-4),
                town("Belfast", -5.93, 54.60), town("Newcastle", -1.61, 54.98, dx=6),
                town("Manchester", -2.24, 53.48), town("Birmingham", -1.90, 52.48, dy=4),
                town("Cardiff", -3.18, 51.48, dx=-6), town("London", -0.12, 51.50, dx=6),
                town("Plymouth", -4.14, 50.37, dy=-6)]
    gb_area = area("sombrero_britain", "Great Britain and Ireland, British National Grid",
                   BNG, -265000, -45000, 715000, 1262000)
    gb_projection = dict(AREAS[gb_area]["projection"], xsize=GW, ysize=GH)
    layers.append({
        "qid": "britain", "layer_type": "group", "x": 46, "y": 48,
        "attributes": {"transform": f"rotate(-5 {GW / 2} {GH / 2})"},
        "layers": [
            {"qid": "britain_shadow", "layer_type": "tag", "tag": "rect",
             "attributes": {"x": 7, "y": 9, "width": GW, "height": GH, "rx": 36, "fill": INK,
                            "fill-opacity": 0.25}},
            {"qid": "britain_sea", "layer_type": "tag", "tag": "rect",
             "attributes": {"x": 0, "y": 0, "width": GW, "height": GH, "rx": 36, "fill": SEA}},
            {"qid": "britain_glass", "layer_type": "group",
             "attributes": {"clip-path": "url(#sombrero_gb_clip)"},
             "layers": [
                 weathermap("britain_map", GW, GH, gb_area,
                            countries("GB", "IE", "IM", "FR", "BE", "NL"), gb_towns, HEATHER, 0.3, 10,
                            isobars=True),
                 {"qid": "britain_centres", "layer_type": "centres", "parameter": "Pressure",
                  "projection": gb_projection, "css": CSSFILE,
                  "at": dict(NOON), "radius": 6, "min_prominence": 3,
                  "high": {"text": "H", "class": "high"},
                  "low": {"text": "L", "class": "low"},
                  "value": {"format": {"precision": 0}, "dy": 10, "class": "centrevalue"},
                  "attributes": {"font-family": FONT, "font-size": "22px",
                                 "text-anchor": "middle"}}]},
            {"qid": "britain_frame", "layer_type": "tag", "tag": "rect",
             "attributes": {"x": 0, "y": 0, "width": GW, "height": GH, "rx": 36, "fill": "none",
                            "stroke": HEATHER, "stroke-width": 5}},
            {"qid": "britain_title", "layer_type": "tag", "tag": "text",
             "attributes": {"x": 26, "y": 44, "font-family": FONT, "font-size": "20px",
                            "font-weight": "900", "fill": HEATHER,                             "letter-spacing": "2"},
             "css": CSSFILE, "cdata": "GREAT BRITAIN"},
            {"qid": "britain_time", "layer_type": "timetext", "x": 27, "y": 58, "day": 0,
             "hour": 12, "hour_tz": "UTC", "format": "%A %-d %B, %H:%M", "language": "en",
             "attributes": {"font-family": FONT, "font-size": "9px", "fill": INK}}]})

    # --- Spain, tilted the other way
    SW, SH = 390, 300
    defs.append({"tag": "clipPath", "attributes": {"id": "sombrero_spain_clip"},
                 "layers": [{"tag": "ellipse", "attributes": {"cx": str(SW / 2), "cy": str(SH / 2),
                                                             "rx": str(SW / 2), "ry": str(SH / 2)}}]})
    es_towns = [town("Barcelona", 2.17, 41.39, dx=4), town("Madrid", -3.70, 40.42),
                town("Bilbao", -2.93, 43.26), town("Vigo", -8.72, 42.24, dx=10),
                town("Zaragoza", -0.88, 41.65), town("Valencia", -0.38, 39.47, dx=4),
                town("Seville", -5.98, 37.39), town("Málaga", -4.42, 36.72, dx=8, dy=4),
                town("Palma", 2.65, 39.57)]
    es_area = area("sombrero_spain", "Spain, ETRS89 / UTM zone 30N",
                   UTM30, -130000, 3925000, 1165000, 4921000)
    SX, SY = 764, 506
    layers.append({
        "qid": "spain", "layer_type": "group", "x": SX, "y": SY,
        "attributes": {"transform": f"rotate(4 {SW / 2} {SH / 2})"},
        "layers": [
            {"qid": "spain_shadow", "layer_type": "tag", "tag": "ellipse",
             "attributes": {"cx": SW / 2 + 7, "cy": SH / 2 + 9, "rx": SW / 2, "ry": SH / 2,
                            "fill": INK, "fill-opacity": 0.25}},
            {"qid": "spain_sea", "layer_type": "tag", "tag": "ellipse",
             "attributes": {"cx": SW / 2, "cy": SH / 2, "rx": SW / 2, "ry": SH / 2, "fill": SEA}},
            {"qid": "spain_glass", "layer_type": "group",
             "attributes": {"clip-path": "url(#sombrero_spain_clip)"},
             "layers": [weathermap("spain_map", SW, SH, es_area,
                                   countries("ES", "PT", "FR", "AD", "MA", "DZ"), es_towns,
                                   TERRACOTTA, 0.3, 10)]},
            {"qid": "spain_frame", "layer_type": "tag", "tag": "ellipse",
             "attributes": {"cx": SW / 2, "cy": SH / 2, "rx": SW / 2, "ry": SH / 2, "fill": "none",
                            "stroke": TERRACOTTA, "stroke-width": 5}},
            curved_text("spain_title", "ESPAÑA  ·  SPAIN", 20,
                        on_circle(SW / 2, SH - 253, 253 + 21, 180, inside=True),
                        fill=TERRACOTTA, spacing=2)]})

    # --- the portholes along the flight path: Scotland from the start, Catalonia from the end
    scales = [1.0, 0.86, 0.73, 0.62, 0.52]
    R = PORTHOLE

    def chain(start, direction):
        out, s = [], start
        for k in scales:
            s += direction * R * k
            x, y, _ = at_length(path, acc, s)
            out.append((r2(x), r2(y), k))
            s += direction * (R * k + 13 * k + 3)
        return out, s

    scot_towns = [town("Inverness", -4.22, 57.48), town("Aberdeen", -2.10, 57.15, dx=-4),
                  town("Oban", -5.47, 56.41), town("Glasgow", -4.25, 55.86, dx=-6, dy=6),
                  town("Edinburgh", -3.19, 55.95, dx=14, dy=-4)]
    cat_towns = [town("Girona", 2.82, 41.98), town("Lleida", 0.62, 41.62),
                 town("Barcelona", 2.17, 41.39, dx=4), town("Tarragona", 1.25, 41.12, dy=4),
                 town("Vielha", 0.80, 42.70), town("Tortosa", 0.52, 40.81)]
    scot_chain, scot_end = chain(14, 1)
    cat_chain, cat_end = chain(acc[-1] - 12, -1)
    layers.append(porthole_repeat("scotland_days", area("sombrero_scotland", "Scotland, British National Grid",
                                       BNG, 40000, 525000, 480000, 965000),
                                  countries("GB", "IE", "IM"), scot_towns, HEATHER, scot_chain,
                                  "Europe/London"))
    layers.append(porthole_repeat("catalonia_days",
                                  area("sombrero_catalonia", "Catalonia, ETRS89 / UTM zone 31N",
                                       UTM31, 235000, 4470000, 555000, 4790000),
                                  countries("ES", "FR", "AD"), cat_towns, TERRACOTTA, cat_chain,
                                  "Europe/Madrid"))

    # labels of the chains, set along the path outside the portholes
    def along(offset, side):
        def point_at(s):
            x, y, a = at_length(path, acc, offset + s)
            n = math.radians(a - 90)
            return (x + side * math.cos(n), y + side * math.sin(n), a)
        return point_at

    layers.append(curved_text("scotland_label", "SCOTLAND, DAY BY DAY", 12, along(215, 58),
                              fill=HEATHER, spacing=1.5))
    layers.append(curved_text("catalonia_label", "CATALUNYA, DAY BY DAY", 12,
                              along(acc[-1] - 205, -66), fill=TERRACOTTA, spacing=1.5))

    # a paper plane in the middle of the path
    px, py, pa = at_length(path, acc, (scot_end + cat_end) / 2)
    layers.append({"qid": "plane", "layer_type": "tag", "tag": "path",
                   "attributes": {"d": "M 16,0 L -12,-10 L -6,0 L -12,10 Z",
                                  "transform": f"translate({r2(px)},{r2(py)}) rotate({r2(pa)})",
                                  "fill": SAFFRON, "stroke": INK, "stroke-width": 1.2,
                                  "stroke-linejoin": "round"}})

    # --- masthead, arched like a brim
    MCX, MCY, MR = 560, 640, 590
    layers.append(curved_text("masthead", "THE TARTAN SOMBRERO", 37, on_circle(MCX, MCY, MR, -1),
                              spacing=2.5))
    layers.append(curved_text("strapline", "Frae the Clyde tae the Costa  ·  the holiday weather gazette",
                              11.5, on_circle(MCX, MCY, MR - 19, -1), face="Roboto-Italic",
                              weight="normal", fill=TERRACOTTA, spacing=0.6,
                              style={"font-style": "italic"}))

    # --- the dial: a day in Barcelona (outer ring) and Glasgow (inner ring), 3 hours apart
    DX, DY, RX, RY = 975, 205, 172, 128
    hours_utc = list(range(0, 24, 3))
    dial_copies = []
    for h in hours_utc:
        local = (h + 2) % 24  # Europe/Madrid in summer
        a = math.radians(local / 24 * 360 + 180)  # noon at the top, midnight at the bottom
        ox, oy = DX + RX * math.sin(a), DY - RY * math.cos(a)
        ix, iy = DX + 0.56 * RX * math.sin(a), DY - 0.56 * RY * math.cos(a)
        lx, ly = DX + 1.24 * RX * math.sin(a), DY - 1.24 * RY * math.cos(a)
        dial_copies.append({"x": r2(ox), "y": r2(oy),
                            "set": {"stop.towns.1.place.x": r2(ix - ox),
                                    "stop.towns.1.place.y": r2(iy - oy),
                                    "hour.x": r2(lx - ox), "hour.y": r2(ly - oy + 4)}})
    # night side of the dial: from sunset (21) to sunrise (7) Barcelona time
    def dial_point(local, f=1.0):
        a = math.radians(local / 24 * 360 + 180)
        return DX + f * RX * math.sin(a), DY - f * RY * math.cos(a)

    n0, n1 = dial_point(21, 1.12), dial_point(7, 1.12)
    layers.append({"qid": "dial", "layer_type": "group", "layers": [
        {"qid": "dial_face", "layer_type": "tag", "tag": "ellipse",
         "attributes": {"cx": DX, "cy": DY, "rx": r2(RX * 1.12), "ry": r2(RY * 1.12),
                        "fill": "#fbf5e6", "stroke": SAFFRON, "stroke-width": 3}},
        {"qid": "dial_night", "layer_type": "tag", "tag": "path",
         "attributes": {"d": "M {},{} A {},{} 0 0 1 {},{}".format(
             r2(n0[0]), r2(n0[1]), r2(RX * 1.12), r2(RY * 1.12), r2(n1[0]), r2(n1[1])),
             "fill": "none", "stroke": INK, "stroke-width": 9}},
        {"qid": "dial_inner", "layer_type": "tag", "tag": "ellipse",
         "attributes": {"cx": DX, "cy": DY, "rx": r2(RX * 0.56), "ry": r2(RY * 0.56),
                        "fill": "none", "stroke": HEATHER, "stroke-width": 1,
                        "stroke-dasharray": "3,3"}},
        {"qid": "dial_outer", "layer_type": "tag", "tag": "ellipse",
         "attributes": {"cx": DX, "cy": DY, "rx": RX, "ry": RY, "fill": "none",
                        "stroke": TERRACOTTA, "stroke-width": 1, "stroke-dasharray": "3,3"}},
        {"qid": "dial_stops", "layer_type": "repeat",
         "times": [{"from": {"day": 1, "hour": 0}, "every": 3, "count": 8, "localtime": "utc"}],
         "copies": dial_copies,
         "layers": [
             {"qid": "disc", "layer_type": "tag", "tags": [
                 {"tag": "circle", "attributes": {"cx": 0, "cy": -2, "r": 19, "fill": "#fbf5e6",
                                                  "stroke": TERRACOTTA, "stroke-width": 1.5}}]},
             {"qid": "stop", "layer_type": "weathermap", "css": CSSFILE,
              "attributes": {"font-family": FONT, "font-size": "10px", "text-anchor": "middle"},
              "symbols": "weather/1_II",
              "towns": [
                  {"name": "Barcelona", "longitude": 2.17, "latitude": 41.39,
                   "place": {"x": 0, "y": 0}},
                  {"name": "Glasgow", "longitude": -4.25, "latitude": 55.86,
                   "place": {"x": 0, "y": 40}}],
              "items": [
                  {"type": "symbol", "parameter": "WeatherSymbol3", "scale": 0.3, "dx": 0,
                   "dy": -7, "active_rows": [0]},
                  {"type": "number", "parameter": "Temperature", "class": "temp spain", "dx": 0,
                   "dy": 13, "format": {"precision": 0, "suffix": "°"}, "active_rows": [0]},
                  {"type": "symbol", "parameter": "WeatherSymbol3", "scale": 0.2, "dx": 0,
                   "dy": -5, "active_rows": [1]},
                  {"type": "number", "parameter": "Temperature", "class": "temp scot",
                   "dx": 0, "dy": 10, "format": {"precision": 0, "suffix": "°"},
                   "active_rows": [1]}],
              "at": {"day": 1, "hour": 0, "localtime": "utc"}},
             {"qid": "hour", "layer_type": "timetext", "x": 0, "y": -30, "day": 1, "hour": 0,
              "hour_tz": "UTC", "tz": "Europe/Madrid", "format": "%H", "language": "en",
              "attributes": {"font-family": FONT, "font-size": "11px", "font-weight": "900",
                             "text-anchor": "middle", "fill": INK}}]},
        {"qid": "dial_title", "layer_type": "tag",
         "attributes": {"font-family": FONT, "text-anchor": "middle"},
         "tags": [
             {"tag": "text", "attributes": {"x": DX, "y": DY - 12, "font-size": "9px",
                                            "fill": INK, "letter-spacing": "1"},
              "cdata": "TOMORROW ROUND THE CLOCK"},
             {"tag": "text", "attributes": {"x": DX, "y": DY + 4, "font-size": "13px",
                                            "font-weight": "900", "fill": TERRACOTTA},
              "cdata": "BARCELONA"},
             {"tag": "text", "attributes": {"x": DX, "y": DY + 17, "font-size": "9.5px",
                                            "font-weight": "bold", "fill": HEATHER},
              "cdata": "inner ring: Glasgow"}]},
        curved_text("dial_caption", "SPANISH TIME  ·  NOON ON TOP, MIDNIGHT BELOW", 9,
                    on_circle(DX, DY - 262, 262 + RY * 1.12 + 34, 180, inside=True), fill=INK,
                    spacing=1.2, face="Roboto-Bold", weight="bold")]})

    # sun times under the dial
    def sun(qid, kind, x, y, lon, lat, tz, fill, prefix):
        return {"qid": qid, "layer_type": "timetext", "kind": kind, "x": x, "y": y, "day": 1,
                "longitude": lon, "latitude": lat, "tz": tz, "format": f"{prefix} %H:%M",
                "language": "en",
                "attributes": {"font-family": FONT, "font-size": "10px", "font-weight": "bold",
                               "text-anchor": "middle", "fill": fill}}

    layers.append({"qid": "suntimes", "layer_type": "group", "x": DX, "y": DY + RY * 1.12 + 62,
                   "layers": [
                       sun("sun_bcn_up", "sunrise", -62, 0, 2.17, 41.39, "Europe/Madrid",
                           TERRACOTTA, "Barcelona sun up"),
                       sun("sun_bcn_down", "sunset", 62, 0, 2.17, 41.39, "Europe/Madrid",
                           TERRACOTTA, "down"),
                       sun("sun_gla_up", "sunrise", -62, 14, -4.25, 55.86, "Europe/London",
                           HEATHER, "Glasgow sun up"),
                       sun("sun_gla_down", "sunset", 62, 14, -4.25, 55.86, "Europe/London",
                           HEATHER, "down")]})

    # --- the snail: the long view, nine days winding inwards and shrinking
    CX, CY = 196, 664
    N = 9
    spiral = []
    for i in range(481):
        f = i / 480
        ang = math.radians(-165 + f * 480)
        rad = 100 - 84 * f
        spiral.append((CX + rad * math.cos(ang), CY + rad * math.sin(ang)))
    sacc = lengths(spiral)
    # the stops are spaced by their own size
    sizes = [1.0 - 0.07 * i for i in range(N)]
    pos, s = [], 4.0
    for k in sizes:
        s += 34 * k
        pos.append(at_length(spiral, sacc, s))
        s += 34 * k + 2
    snail_copies = []
    for (x, y, _), k in zip(pos, sizes):
        snail_copies.append({"x": r2(x), "y": r2(y),
                             "set": {"shell.attributes.transform": f"scale({r2(k)})"}})
    end = at_length(spiral, sacc, s)
    shown = [p for p, l in zip(spiral, sacc) if l <= s]
    layers.append({"qid": "snail", "layer_type": "group", "layers": [
        {"qid": "snail_track", "layer_type": "tag", "tag": "path",
         "attributes": {"d": "M " + " L ".join(f"{r2(x)},{r2(y)}" for x, y in shown[::4]),
                        "fill": "none", "stroke": THISTLE, "stroke-width": 20,
                        "stroke-opacity": 0.16, "stroke-linecap": "round",
                        "stroke-linejoin": "round"}},
        {"qid": "snail_days", "layer_type": "repeat",
         "times": [{"days": list(range(N)), "hour": 12, "localtime": "utc"}],
         "copies": snail_copies,
         "layers": [{"qid": "shell", "layer_type": "group",
                     "attributes": {"transform": "scale(1)"},
                     "layers": [
                         {"qid": "pebble", "layer_type": "tag", "tag": "circle",
                          "attributes": {"cx": 0, "cy": 0, "r": 32, "fill": "#fbf5e6",
                                         "stroke": THISTLE, "stroke-width": 1.5}},
                         {"qid": "pair", "layer_type": "weathermap", "css": CSSFILE,
                          "attributes": {"font-family": FONT, "font-size": "11px",
                                         "text-anchor": "middle"},
                          "symbols": "weather/1_II",
                          "towns": [
                              {"name": "Glasgow", "longitude": -4.25, "latitude": 55.86,
                               "place": {"x": -13, "y": 3}},
                              {"name": "Barcelona", "longitude": 2.17, "latitude": 41.39,
                               "place": {"x": 13, "y": 3}}],
                          "items": [
                              {"type": "symbol", "parameter": "WeatherSymbol3", "scale": 0.2,
                               "dx": 0, "dy": -4},
                              {"type": "number", "parameter": "Temperature", "class": "temp scot",
                               "dx": 0, "dy": 14, "format": {"precision": 0},
                               "aggregate": {"function": "max", "hours": [0, 23],
                                             "allow_missing": True},
                               "active_rows": [0]},
                              {"type": "number", "parameter": "Temperature",
                               "class": "temp spain", "dx": 0, "dy": 14,
                               "format": {"precision": 0},
                               "aggregate": {"function": "max", "hours": [0, 23],
                                             "allow_missing": True},
                               "active_rows": [1]}],
                          "at": dict(NOON)},
                         {"qid": "weekday", "layer_type": "timetext", "x": 0, "y": -17, "day": 0,
                          "hour": 12, "hour_tz": "UTC", "format": "%a", "language": "en",
                          "attributes": {"font-family": FONT, "font-size": "8.5px",
                                         "font-weight": "900", "text-anchor": "middle",
                                         "fill": INK}}]}]},
        curved_text("snail_title", "THE LONG VIEW", 20, on_circle(CX, CY, 150, -40),
                    fill=THISTLE, spacing=2),
        curved_text("snail_caption", "the further we peer, the smaller we dare to print it  ·  "
                    "day's high in Glasgow and Barcelona",
                    9.5, on_circle(CX, CY, 146, 185, inside=True), fill=INK, spacing=0.6,
                    face="Roboto-Italic", weight="normal", style={"font-style": "italic"})]})

    # --- the verdict: extremes of the day and the packing advice
    spots_scot = [{"name": n, "longitude": lon, "latitude": lat} for n, lon, lat in (
        ("Inverness", -4.22, 57.48), ("Aberdeen", -2.10, 57.15), ("Oban", -5.47, 56.41),
        ("Dundee", -2.97, 56.46), ("Glasgow", -4.25, 55.86), ("Edinburgh", -3.19, 55.95),
        ("Dumfries", -3.61, 55.07), ("Stornoway", -6.39, 58.21))]
    spots_spain = [{"name": t["name"], "longitude": t["longitude"], "latitude": t["latitude"]}
                   for t in es_towns]
    day_max = {"function": "max", "hours": [0, 23], "allow_missing": True}

    def extreme(qid, y, function, locations, text, fill):
        return {"qid": qid, "layer_type": "extreme", "parameter": "Temperature",
                "function": function, "locations": locations, "at": dict(NOON),
                "aggregate": day_max, "text": text, "format": {"precision": 0}, "x": 0, "y": y,
                "attributes": {"font-family": FONT, "font-size": "10px", "font-weight": "bold",
                               "fill": fill}}

    layers.append({
        "qid": "verdict", "layer_type": "group", "x": 384, "y": 290,
        "attributes": {"transform": "rotate(-4)"},
        "layers": [
            {"qid": "ticket", "layer_type": "tag", "tag": "rect",
             "attributes": {"x": 0, "y": 0, "width": 212, "height": 130, "rx": 6,
                            "fill": "#fbf5e6", "stroke": INK, "stroke-width": 1,
                            "stroke-dasharray": "5,3"}},
            {"qid": "ticket_text", "layer_type": "group", "x": 14, "y": 22, "layers": [
            {"qid": "ticket_title", "layer_type": "tag", "tag": "text",
             "attributes": {"x": 0, "y": 0, "font-family": FONT, "font-size": "15px",
                            "font-weight": "900", "fill": INK, "letter-spacing": "1"},
             "cdata": "KILT OR SHORTS?"},
            extreme("scot_warmest", 20, "max", spots_scot,
                    "Scotland's warmest: {place} {value}°", HEATHER),
            extreme("scot_coolest", 34, "min", spots_scot,
                    "…and coolest: {place} {value}°", HEATHER),
            extreme("spain_warmest", 50, "max", spots_spain,
                    "Spain's furnace: {place} {value}°", TERRACOTTA),
            extreme("spain_coolest", 64, "min", spots_spain,
                    "Spain's fridge: {place} {value}°", TERRACOTTA),
            {"qid": "advice", "layer_type": "textblock", "x": 0, "y": 80, "width": 186,
             "language": "en",
             "text": {"en": "Brolly for the taxi to the airport, factor fifty for the other "
                            "end. Kilts fly well; mind the sea breeze on landing."},
             "attributes": {"font-family": FONT, "font-size": "9px", "font-style": "italic",
                            "fill": INK}}]}]})

    # --- a legend of the temperature colours, bent
    LX, LY, LR = 959, 930, 462
    legend = []
    vals = [5] + [v + 1 for v in LIMITS]
    for i, v in enumerate(vals):
        a0 = math.radians(-17 + i * 1.9)
        a1 = math.radians(-17 + (i + 1) * 1.9 + 0.08)
        pts = []
        for rr, aa in ((LR, a0), (LR, a1), (LR - 12, a1), (LR - 12, a0)):
            pts.append(f"{r2(LX + rr * math.sin(aa))},{r2(LY - rr * math.cos(aa))}")
        legend.append({"tag": "polygon", "attributes": {"points": " ".join(pts), "fill": ramp(v)}})
    for v in (10, 20, 30):
        i = vals.index(v + 1) if v + 1 in vals else 0
        aa = math.radians(-17 + i * 1.9)
        legend.append({"tag": "text",
                       "attributes": {"transform": "translate({},{}) rotate({})".format(
                           r2(LX + (LR + 4) * math.sin(aa)), r2(LY - (LR + 4) * math.cos(aa)),
                           r2(math.degrees(aa))), "font-size": "8px", "text-anchor": "middle",
                           "font-family": FONT, "fill": INK},
                       "cdata": f"{v}°"})
    layers.append({"qid": "legend", "layer_type": "tag", "tags": legend})

    # --- footer
    layers.append({"qid": "footer", "layer_type": "tag", "tag": "text",
                   "attributes": {"x": r2(W / 2), "y": r2(H - 12), "font-family": FONT,
                                  "font-size": "7.5px", "text-anchor": "middle", "fill": INK,
                                  "fill-opacity": 0.7},
                   "cdata": "A fictional test page. Any resemblance to a real newspaper, living "
                            "or folded, is purely coincidental."})

    defs.insert(0, {"tag": "clipPath", "attributes": {"id": "sombrero_porthole"},
                    "layers": [{"tag": "circle", "attributes": {"cx": str(PORTHOLE), "cy": str(PORTHOLE),
                                                                "r": str(PORTHOLE)}}]})

    return {
        "title": "The Tartan Sombrero: a fictional holiday weather page",
        "producer": "ecmwf_eurooppa_pinta",
        "language": "en",
        "press": {"tz": "Europe/London",
                  "page": {"width": 420, "height": 297, "unit": "mm", "bleed": 3,
                           "crop_marks": True}},
        "defs": {"layers": defs},
        "views": [{"qid": "page", "layers": layers}]}


write_assets()
product = build()
write_areas()
with open(os.path.join(OUT, "products/press_tartan_sombrero.json"), "w") as f:
    json.dump(product, f, indent=1, ensure_ascii=False)
    f.write("\n")
