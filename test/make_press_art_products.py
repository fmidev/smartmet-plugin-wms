#!/usr/bin/env python3
"""Generates five fictional press pages in the manner of modern art movements.

Usage: make_press_art_products.py <dali customer directory> [product ...]

  press_art_destijl         a forecast table as a De Stijl composition
  press_art_popart          one map six times in loud colours
  press_art_opart           isotherms as an optical pattern
  press_art_constructivist  a poster of diagonals in red, black and cream
  press_art_cubist          a map broken into facets, one day in each

The pages are test material and demonstrations: nothing in them is a real newspaper's design.
Writes the products and their assets (areas/art_*.json, layers/isobands/art_*.{json,css},
layers/press/art_*.css) below the customer directory.
"""
import json
import math
import os
import random
import sys

OUT = sys.argv[1]
ONLY = sys.argv[2:]

MM = 72 / 25.4
FONT = "Roboto"
PRODUCER = "ecmwf_eurooppa_pinta"


def r2(v):
    return round(v, 2)


def write(path, text):
    path = os.path.join(OUT, path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)


def write_json(path, value, indent=4):
    write(path, json.dumps(value, indent=indent, ensure_ascii=False) + "\n")


# ---------------------------------------------------------------------- shared pieces


def scale(name, limits, colours):
    """An isoband colour scale layers/isobands/<name>.{json,css}: len(limits) + 1 colours."""
    assert len(colours) == len(limits) + 1
    edges = [None] + list(limits) + [None]
    bands, css = [], []
    for (lo, hi), colour in zip(zip(edges, edges[1:]), colours):
        tag = f"{'inf' if lo is None else lo}_{'inf' if hi is None else hi}".replace(".", "p")
        band = {"qid": f"{name}_{tag}"}
        if lo is not None:
            band["lolimit"] = lo
        if hi is not None:
            band["hilimit"] = hi
        band["attributes"] = {"class": f"{name}_{tag}"}
        bands.append(band)
        css.append(f".{name}_{tag} {{ stroke: none; fill: {colour}; }}")
    write_json(f"layers/isobands/{name}.json", bands)
    write(f"layers/isobands/{name}.css", "\n".join(css) + "\n")
    return f"json:isobands/{name}.json"


def area(name, title, crs, x1, y1, x2, y2):
    write_json(f"areas/{name}.json",
               {"title": title,
                "projection": {"crs": crs, "bboxcrs": crs, "x1": x1, "y1": y1, "x2": x2, "y2": y2}})
    return name


def land(*codes):
    """The land of the named countries (a short list: see the note in the Tartan Sombrero)."""
    return {"schema": "natural_earth", "table": "admin_0_countries",
            "where": "iso_a2 IN ({})".format(",".join(f"'{c}'" for c in codes))}


WEST_EUROPE = ("IS", "IE", "GB", "IM", "PT", "ES", "AD", "FR", "BE", "NL", "LU", "DE", "CH", "AT",
               "IT", "DK", "NO", "SE", "PL", "CZ", "SK", "HU", "SI", "HR", "BA", "RS", "ME", "AL",
               "MK", "GR", "BG", "RO", "MA", "DZ", "TN", "LI", "MC", "SM", "LT", "LV", "EE", "FI")


def europe_area():
    # ETRS89-LAEA, a square of 2600 km from Iberia to Poland
    return area("art_europe", "Western and Central Europe, ETRS89-LAEA",
                "EPSG:3035", 2450000, 1500000, 5050000, 4100000)


def at(day=0, hour=12):
    return {"day": day, "hour": hour, "localtime": "utc"}


def tag(qid, name, attributes, cdata=None):
    layer = {"qid": qid, "layer_type": "tag", "tag": name, "attributes": attributes}
    if cdata is not None:
        layer["cdata"] = cdata
    return layer


def text(qid, x, y, content, size, weight="bold", fill="black", anchor="start", **more):
    attributes = {"x": x, "y": y, "font-family": FONT, "font-size": f"{size}px",
                  "font-weight": weight, "fill": fill, "text-anchor": anchor}
    attributes.update({k.replace("_", "-"): v for k, v in more.items()})
    return tag(qid, "text", attributes, content)


def timetext(qid, x, y, fmt, size, day=0, weight="bold", fill="black", anchor="start", **more):
    attributes = {"font-family": FONT, "font-size": f"{size}px", "font-weight": weight,
                  "fill": fill, "text-anchor": anchor}
    attributes.update({k.replace("_", "-"): v for k, v in more.items()})
    return {"qid": qid, "layer_type": "timetext", "x": x, "y": y, "day": day, "hour": 12,
            "hour_tz": "UTC", "format": fmt, "language": "en", "attributes": attributes}


def product(title, width_mm, height_mm, layers, defs=None, bleed=3):
    p = {"title": title, "producer": PRODUCER, "language": "en",
         "press": {"tz": "UTC", "page": {"width": width_mm, "height": height_mm, "unit": "mm",
                                         "bleed": bleed, "crop_marks": bleed > 0}}}
    if defs:
        p["defs"] = {"layers": defs}
    p["views"] = [{"qid": "page", "layers": layers}]
    return p


def paper(width, height, fill, bleed=3):
    b = bleed * MM
    return tag("paper", "path", {"d": f"M {r2(-b)},{r2(-b)} h {r2(width + 2 * b)} "
                                      f"v {r2(height + 2 * b)} h {r2(-width - 2 * b)} Z",
                                 "fill": fill})


CITIES = {
    "Reykjavik": (-21.94, 64.15), "Glasgow": (-4.25, 55.86), "Dublin": (-6.26, 53.35),
    "Hamburg": (9.99, 53.55), "London": (-0.12, 51.50), "Paris": (2.35, 48.86),
    "Munich": (11.58, 48.14), "Vienna": (16.37, 48.21), "Milan": (9.19, 45.46),
    "Bordeaux": (-0.58, 44.84), "Barcelona": (2.17, 41.39), "Rome": (12.50, 41.90),
    "Madrid": (-3.70, 40.42), "Lisbon": (-9.14, 38.72), "Seville": (-5.98, 37.39),
    "Warsaw": (21.01, 52.23), "Copenhagen": (12.57, 55.68), "Oslo": (10.75, 59.91)}


def town(name, dx=0, dy=0, place=None):
    lon, lat = CITIES[name]
    t = {"name": name, "longitude": lon, "latitude": lat}
    if place:
        t["place"] = {"x": place[0], "y": place[1]}
    elif dx or dy:
        t["place"] = {"dx": dx, "dy": dy}
    return t


# ---------------------------------------------------------------------- 1. De Stijl


def destijl():
    """A table of towns and days as a composition of rectangles: the colour of a block is the
    temperature of that town on that day, a tiny map of one colour drawn at the town."""
    W, H = 297 * MM, 420 * MM
    BAR = 7
    BLACK, WHITE = "#111111", "#f7f5ee"
    colours = scale("art_destijl", [13, 18, 23, 28],
                    ["#1d3f94", "#d9d8d0", WHITE, "#f6d32b", "#d5281f"])
    css = "press/art_destijl.css"
    write("layers/press/art_destijl.css",
          ".degrees { font-weight: 900; fill: #111111; }\n"
          ".city { font-weight: 900; fill: #111111; letter-spacing: 1px; }\n")

    towns = ["Reykjavik", "Glasgow", "Hamburg", "London", "Paris", "Milan", "Barcelona", "Seville"]
    row_weights = [1.0, 1.25, 0.8, 1.5, 1.0, 0.85, 1.35, 1.15]
    col_weights = [1.7, 1.25, 1.0, 0.8, 0.65]
    name_w, head_h = 172.0, 150.0
    days = len(col_weights)

    def spans(start, total, weights):
        free = total - BAR * len(weights)
        unit = free / sum(weights)
        out, p = [], start
        for w in weights:
            p += BAR
            out.append((p, w * unit))
            p += w * unit
        return out

    cols = spans(name_w, W - name_w, col_weights)
    rows = spans(head_h, H - head_h, row_weights)

    layers = [paper(W, H, BLACK)]
    # the heading: a white block, a red square and the date
    layers.append({"qid": "heading", "layer_type": "group", "layers": [
        tag("heading_white", "rect", {"x": 0, "y": 0, "width": r2(W - 150 - BAR),
                                      "height": head_h, "fill": WHITE}),
        tag("heading_red", "rect", {"x": r2(W - 150), "y": 0, "width": 150, "height": head_h,
                                    "fill": "#d5281f"}),
        text("heading_title", 22, 62, "COMPOSITION WITH WEATHER", 40, weight="900", fill=BLACK,
             letter_spacing="1"),
        text("heading_sub", 24, 92, "in red, yellow and blue: five days, eight towns, noon",
             15, weight="normal", fill=BLACK),
        timetext("heading_date", 24, 128, "%A %-d %B %Y", 17, fill=BLACK),
        text("heading_no", r2(W - 75), 104, "N° 5", 54, weight="900", fill=WHITE, anchor="middle")]})

    # the weekdays stand in the first row of blocks; the names in the white column
    names = []
    for (y, h), name in zip(rows, towns):
        names.append(tag(f"name_{name.lower()}_block", "rect",
                         {"x": 0, "y": r2(y), "width": name_w, "height": r2(h), "fill": WHITE}))
        names.append(text(f"name_{name.lower()}", 16, r2(y + h / 2 + 7), name.upper(), 19,
                          weight="900", fill=BLACK, letter_spacing="1"))
    layers.append({"qid": "names", "layer_type": "group", "layers": names})

    blocks = []
    for ci, (x, w) in enumerate(cols):
        for (y, h), name in zip(rows, towns):
            lon, lat = CITIES[name]
            qid = f"{name.lower()}_d{ci}"
            inner = [
                {"qid": f"{qid}_colour", "layer_type": "weathermap", "width": r2(w),
                 "height": r2(h), "clip": False,
                 "area": {"projection": {"crs": "EPSG:4326", "bboxcrs": "EPSG:4326",
                                         "x1": round(lon - 0.001, 3), "y1": round(lat - 0.001, 3),
                                         "x2": round(lon + 0.001, 3), "y2": round(lat + 0.001, 3)}},
                 "contours": [{"parameter": "Temperature", "isobands": colours,
                               "at": at(ci)}]},
                tag(f"{qid}_plate", "rect", {"x": r2(w - 50), "y": r2(h - 34), "width": 50,
                                             "height": 34, "fill": WHITE}),
                tag(f"{qid}_plate_edge", "path", {"d": f"M {r2(w - 50)},{r2(h)} v -34 h 50",
                                                  "fill": "none", "stroke": BLACK,
                                                  "stroke-width": 4}),
                {"qid": f"{qid}_degrees", "layer_type": "weathermap", "css": css,
                 "attributes": {"font-family": FONT, "font-size": "20px", "text-anchor": "middle"},
                 "towns": [town(name, place=(r2(w - 24), r2(h - 9)))],
                 "items": [{"type": "number", "parameter": "Temperature", "class": "degrees",
                            "dx": 0, "dy": 0, "format": {"precision": 0}}],
                 "at": at(ci)}]
            if name == towns[0]:
                inner.append(tag(f"{qid}_weekday_plate", "rect",
                                 {"x": 0, "y": 0, "width": 58, "height": 32, "fill": WHITE}))
                inner.append(tag(f"{qid}_weekday_edge", "path",
                                 {"d": "M 58,0 v 32 h -58", "fill": "none", "stroke": BLACK,
                                  "stroke-width": 4}))
                inner.append(timetext(f"{qid}_weekday", 9, 23, "%a", 18, day=ci, weight="900",
                                      fill=BLACK, letter_spacing="1"))
            blocks.append({"qid": qid, "layer_type": "group", "x": r2(x), "y": r2(y),
                           "layers": inner})
    layers.append({"qid": "blocks", "layer_type": "group", "layers": blocks})

    # the key, bottom left over the names column
    return product("Composition with Weather: a forecast table in the manner of De Stijl",
                   297, 420, layers)


# ---------------------------------------------------------------------- 2. Pop art


def popart():
    """One map of Europe six times, a day in each, every one in its own loud palette."""
    W, H = 420 * MM, 297 * MM
    europe = europe_area()
    countries = land(*WEST_EUROPE)
    limits = [14, 19, 24, 29]
    palettes = [
        ("#00b7eb", ["#3a0ca3", "#f72585", "#ff9e00", "#ffee32", "#ffffff"]),
        ("#ffee32", ["#06d6a0", "#118ab2", "#ef476f", "#7209b7", "#ff9e00"]),
        ("#f72585", ["#ffffff", "#ffee32", "#00b7eb", "#3a0ca3", "#ff9e00"]),
        ("#06d6a0", ["#ffee32", "#ff9e00", "#f72585", "#3a0ca3", "#00b7eb"]),
        ("#ff9e00", ["#06d6a0", "#3a0ca3", "#00b7eb", "#ffffff", "#f72585"]),
        ("#3a0ca3", ["#00b7eb", "#06d6a0", "#ffee32", "#ff9e00", "#f72585"])]
    scales = [scale(f"art_pop_{i + 1}", limits, c) for i, (_, c) in enumerate(palettes)]
    css = "press/art_popart.css"
    write("layers/press/art_popart.css",
          ".degrees { font-weight: 900; fill: #111111; }\n"
          ".pow { font-weight: 900; font-style: italic; fill: #111111; }\n")

    PW, PH = 352, 318
    X0, Y0, GAP = 40, 150, 26
    defs = [
        {"tag": "pattern", "attributes": {"id": "art_pop_dots", "width": "7", "height": "7",
                                          "patternUnits": "userSpaceOnUse",
                                          "patternTransform": "rotate(45)"},
         "layers": [{"tag": "circle", "attributes": {"cx": "3.5", "cy": "3.5", "r": "2.1",
                                                     "fill": "#111111"}}]},
        {"tag": "pattern", "attributes": {"id": "art_pop_title_dots", "width": "12",
                                          "height": "12", "patternUnits": "userSpaceOnUse",
                                          "patternTransform": "rotate(45)"},
         "layers": [{"tag": "circle", "attributes": {"cx": "6", "cy": "6", "r": "3.4",
                                                     "fill": "#f72585"}}]},
        {"tag": "clipPath", "attributes": {"id": "art_pop_panel"},
         "layers": [{"tag": "rect", "attributes": {"x": "0", "y": "0", "width": str(PW),
                                                   "height": str(PH)}}]}]

    towns = [town("Glasgow"), town("London"), town("Paris"), town("Hamburg"), town("Vienna"),
             town("Milan"), town("Madrid"), town("Rome")]
    spots = [{"name": n, "longitude": CITIES[n][0], "latitude": CITIES[n][1]} for n in CITIES]
    panel = {
        "qid": "panel", "layer_type": "group", "layers": [
            tag("shadow", "rect", {"x": 9, "y": 9, "width": PW, "height": PH, "fill": "#111111"}),
            tag("sea", "rect", {"x": 0, "y": 0, "width": PW, "height": PH,
                                "fill": palettes[0][0]}),
            {"qid": "screen", "layer_type": "group",
             "attributes": {"clip-path": "url(#art_pop_panel)"},
             "layers": [
                 {"qid": "map", "layer_type": "weathermap", "width": PW, "height": PW,
                  "y": -18, "clip": False, "css": css,
                  "attributes": {"font-family": FONT, "font-size": "15px",
                                 "text-anchor": "middle"},
                  "area": europe,
                  "contours": [
                      {"qid": "heat", "parameter": "Temperature", "isobands": scales[0],
                       "inside": dict(countries), "at": at()},
                      {"qid": "cloud", "parameter": "TotalCloudCover",
                       "isobands": [{"qid": "art_pop_cloud", "lolimit": 70}],
                       "isoband_attributes": {"fill": "url(#art_pop_dots)", "stroke": "none"},
                       "inside": dict(countries), "at": at()}],
                  "overlay": [{"map": dict(countries),
                               "attributes": {"fill": "none", "stroke": "#111111",
                                              "stroke-width": "2.2",
                                              "stroke-linejoin": "round"}}],
                  "towns": towns,
                  "items": [{"type": "symbol", "parameter": "Temperature", "dx": 0, "dy": 0,
                             "scale": 1, "symbols": [{"lolimit": -100, "symbol": "art/badge"}]},
                            {"type": "number", "parameter": "Temperature", "class": "degrees",
                             "dx": 0, "dy": 6, "format": {"precision": 0}}],
                  "at": at()}]},
            tag("frame", "rect", {"x": 0, "y": 0, "width": PW, "height": PH, "fill": "none",
                                  "stroke": "#111111", "stroke-width": 5}),
            tag("caption", "path", {"d": "M -8,-12 h 132 v 34 h -132 Z",
                                    "fill": "#ffee32", "stroke": "#111111", "stroke-width": 3,
                                    "transform": "rotate(-3)"}),
            timetext("day", 58, 12, "%A", 19, weight="900", fill="#111111", anchor="middle",
                     font_style="italic", transform="rotate(-3)"),
            tag("bubble", "path",
                {"d": f"M {PW - 214},{PH - 44} h 222 v 34 h -150 l -22,16 l 4,-16 h -54 Z",
                 "fill": "#ffffff", "stroke": "#111111", "stroke-width": 3,
                 "stroke-linejoin": "round"}),
            {"qid": "pow", "layer_type": "extreme", "parameter": "Temperature",
             "function": "max", "locations": spots, "at": at(),
             "aggregate": {"function": "max", "hours": [0, 23], "allow_missing": True},
             "text": "{place}: {value}°!", "format": {"precision": 0}, "css": css,
             "class": "pow", "x": PW - 103, "y": PH - 21,
             "attributes": {"font-family": FONT, "font-size": "16px", "text-anchor": "middle"}}]}
    copies = []
    for i in range(6):
        copies.append({"x": X0 + (i % 3) * (PW + GAP), "y": Y0 + (i // 3) * (PH + GAP),
                       "set": {"sea.attributes.fill": palettes[i][0],
                               "map.contours.0.isobands": scales[i]}})
    layers = [
        paper(W, H, "#ffffff"),
        tag("title_dots", "rect", {"x": 0, "y": 0, "width": r2(W), "height": 128,
                                   "fill": "url(#art_pop_title_dots)"}),
        tag("title_band", "path", {"d": f"M 26,24 L {r2(W - 40)},14 L {r2(W - 26)},112 L 40,120 Z",
                                   "fill": "#ffee32", "stroke": "#111111", "stroke-width": 5,
                                   "stroke-linejoin": "round"}),
        text("title", 62, 96, "WEATHER! WEATHER! WEATHER!", 68, weight="900", fill="#111111",
             font_style="italic", letter_spacing="1"),
        text("subtitle", r2(W / 2), r2(H - 10), "SIX DAYS AT NOON · THE HOTTEST SPOT IN THE BUBBLE "
             "· DOTS MEAN CLOUD", 12, weight="900", fill="#111111", anchor="middle",
             letter_spacing="2"),
        {"qid": "panels", "layer_type": "repeat",
         "times": [{"days": [0, 1, 2, 3, 4, 5], "hour": 12, "localtime": "utc"}],
         "copies": copies, "layers": [panel]}]
    write("symbols/art/badge",
          '<symbol id="art_badge" overflow="visible">'
          '<circle cx="0" cy="0" r="14" fill="#ffffff" stroke="#111111" stroke-width="2.5"/>'
          '</symbol>\n')
    return product("Weather! Weather! Weather! Six days in the manner of pop art",
                   420, 297, layers, defs)


# ---------------------------------------------------------------------- 3. Op art


def opart():
    """Isotherms one degree apart in black and white; inside the discs the same field in
    negative, or the pressure."""
    W = H = 300 * MM
    europe = europe_area()
    countries = land(*WEST_EUROPE)
    RED = "#e4002b"
    black, white = "#0b0b0b", "#fbfbf7"
    steps = list(range(2, 44))
    positive = scale("art_op_positive", steps, [black if i % 2 else white
                                                for i in range(len(steps) + 1)])
    negative = scale("art_op_negative", steps, [white if i % 2 else black
                                                for i in range(len(steps) + 1)])
    hpa = list(range(990, 1036, 1))
    pressure = scale("art_op_pressure", hpa, [RED if i % 2 else white
                                              for i in range(len(hpa) + 1)])
    css = "press/art_opart.css"
    write("layers/press/art_opart.css", ".degrees { font-weight: 900; fill: #fbfbf7; }\n")
    S = r2(W)
    discs = [("lens", 0.36 * W, 0.40 * W, 0.24 * W, negative, "Temperature"),
             ("eye", 0.73 * W, 0.70 * W, 0.15 * W, pressure, "Pressure")]
    defs = [{"tag": "clipPath", "attributes": {"id": f"art_op_{n}"},
             "layers": [{"tag": "circle", "attributes": {"cx": str(r2(cx)), "cy": str(r2(cy)),
                                                         "r": str(r2(rr))}}]}
            for n, cx, cy, rr, _, _ in discs]

    def field(qid, isobands, parameter="Temperature"):
        return {"qid": qid, "layer_type": "weathermap", "width": S, "height": S, "clip": False,
                "area": europe,
                "contours": [{"parameter": parameter, "isobands": isobands, "at": at()}]}

    towns = ["Glasgow", "London", "Paris", "Hamburg", "Vienna", "Milan", "Madrid", "Rome",
             "Lisbon"]
    layers = [paper(W, H, white), field("field", positive)]
    for n, cx, cy, rr, isobands, parameter in discs:
        layers.append({"qid": n, "layer_type": "group",
                       "attributes": {"clip-path": f"url(#art_op_{n})"},
                       "layers": [field(f"{n}_field", isobands, parameter)]})
    layers.append({"qid": "coast", "layer_type": "weathermap", "width": S, "height": S,
                   "clip": False, "area": europe,
                   "overlay": [{"map": dict(countries),
                                "attributes": {"fill": "none", "stroke": RED,
                                               "stroke-width": "1.6",
                                               "stroke-linejoin": "round"}}]})
    layers.append({"qid": "towns", "layer_type": "weathermap", "width": S, "height": S,
                   "clip": False, "area": europe, "css": css,
                   "attributes": {"font-family": FONT, "font-size": "15px",
                                  "text-anchor": "middle"},
                   "symbols": [{"lolimit": -100, "symbol": "art/disc"}],
                   "towns": [town(t) for t in towns],
                   "items": [{"type": "symbol", "parameter": "Temperature", "dx": 0, "dy": 0,
                              "scale": 1, "symbols": [{"lolimit": -100, "symbol": "art/disc"}]},
                             {"type": "number", "parameter": "Temperature", "class": "degrees",
                              "dx": 0, "dy": 5.5, "format": {"precision": 0}}],
                   "at": at()})
    layers.append({"qid": "label", "layer_type": "group", "x": 28, "y": r2(H - 86), "layers": [
        tag("label_plate", "rect", {"x": 0, "y": 0, "width": 318, "height": 60, "fill": white,
                                    "stroke": black, "stroke-width": 3}),
        text("label_title", 14, 26, "ISOTHERMS, VIBRATING", 22, weight="900", fill=black,
             letter_spacing="2"),
        timetext("label_date", 14, 46, "one band per degree · %-d %B %Y, %H UTC", 11.5,
                 weight="normal", fill=black)]})
    write("symbols/art/disc",
          '<symbol id="art_disc" overflow="visible">'
          '<circle cx="0" cy="0" r="13" fill="#e4002b" stroke="#fbfbf7" stroke-width="2"/>'
          '</symbol>\n')
    return product("Isotherms, Vibrating: a temperature map in the manner of op art",
                   300, 300, layers, defs)


# ---------------------------------------------------------------------- 4. Constructivist


def constructivist():
    """A poster: a red disc of weather, a black diagonal, a wedge and a tilted table."""
    W, H = 297 * MM, 420 * MM
    europe = europe_area()
    countries = land(*WEST_EUROPE)
    RED, BLACK, CREAM = "#c8102e", "#141414", "#efe6d0"
    heat = scale("art_constructivist", [16, 22, 28], [CREAM, "#eccdb4", "#e39a84", "#5a0b18"])
    css = "press/art_constructivist.css"
    write("layers/press/art_constructivist.css",
          f".head {{ font-weight: 900; fill: {CREAM}; text-anchor: middle; }}\n"
          f".name {{ font-weight: 900; fill: {BLACK}; text-anchor: start; letter-spacing: 1px; }}\n"
          f".deg {{ font-weight: 900; fill: {BLACK}; }}\n"
          f".hot {{ fill: {RED}; }}\n"
          f".stripe {{ fill: #e2d6ba; }}\n"
          f".rule {{ stroke: {BLACK}; stroke-width: 2; }}\n"
          f".high {{ font-weight: 900; fill: {BLACK}; }}\n"
          f".low {{ font-weight: 900; fill: {CREAM}; }}\n")
    R = 262
    CX, CY = 512, 452
    defs = [{"tag": "clipPath", "attributes": {"id": "art_constructivist_disc"},
             "layers": [{"tag": "circle", "attributes": {"cx": str(R), "cy": str(R),
                                                         "r": str(R)}}]}]
    projection = {"crs": "EPSG:3035", "bboxcrs": "EPSG:3035", "x1": 2450000, "y1": 1500000,
                  "x2": 5050000, "y2": 4100000, "xsize": 2 * R, "ysize": 2 * R}
    table_towns = ["Glasgow", "London", "Hamburg", "Paris", "Vienna", "Milan", "Madrid", "Rome"]
    layers = [
        paper(W, H, CREAM),
        # the wedge enters from the left edge and points into the disc
        tag("wedge", "path", {"d": f"M -20,250 L {CX - 60},{CY + 30} L -20,610 Z", "fill": BLACK}),
        {"qid": "disc", "layer_type": "group", "x": CX - R, "y": CY - R, "layers": [
            tag("disc_ground", "circle", {"cx": R, "cy": R, "r": R, "fill": RED}),
            {"qid": "disc_glass", "layer_type": "group",
             "attributes": {"clip-path": "url(#art_constructivist_disc)"},
             "layers": [
                 {"qid": "disc_map", "layer_type": "weathermap", "width": 2 * R,
                  "height": 2 * R, "clip": False, "area": europe,
                  "background": {"map": dict(countries),
                                 "attributes": {"fill": CREAM, "stroke": "none"}},
                  "contours": [
                      {"qid": "heat", "parameter": "Temperature", "isobands": heat,
                       "inside": dict(countries), "at": at()},
                      {"qid": "isobars", "parameter": "Pressure",
                       "isolines": [{"value": v} for v in range(990, 1040, 2)],
                       "isoline_attributes": {"fill": "none", "stroke": BLACK,
                                              "stroke-width": "1.1"},
                       "at": at()}],
                  "overlay": [{"map": dict(countries),
                               "attributes": {"fill": "none", "stroke": BLACK,
                                              "stroke-width": "1.4",
                                              "stroke-linejoin": "round"}}]},
                 {"qid": "disc_centres", "layer_type": "centres", "parameter": "Pressure",
                  "projection": projection, "css": css, "at": at(), "radius": 14,
                  "min_prominence": 6,
                  "high": {"text": "H", "class": "high"}, "low": {"text": "L", "class": "low"},
                  "attributes": {"font-family": FONT, "font-size": "40px",
                                 "text-anchor": "middle"}}]},
            tag("disc_rim", "circle", {"cx": R, "cy": R, "r": R, "fill": "none", "stroke": BLACK,
                                       "stroke-width": 7})]},
        # the diagonal with the slogan
        {"qid": "diagonal", "layer_type": "group", "x": -40, "y": 866,
         "attributes": {"transform": "rotate(-24)"},
         "layers": [
             tag("diagonal_bar", "rect", {"x": 0, "y": 0, "width": 1100, "height": 96,
                                          "fill": BLACK}),
             tag("diagonal_red", "rect", {"x": 0, "y": 104, "width": 1100, "height": 14,
                                          "fill": RED}),
             text("slogan", 104, 68, "FORWARD TO THE WEEKEND!", 50, weight="900", fill=CREAM,
                  letter_spacing="2")]},
        # the title, upright and enormous
        {"qid": "title", "layer_type": "group", "x": 44, "y": 60, "layers": [
            text("title_1", 0, 76, "WEATHER", 104, weight="900", fill=RED, letter_spacing="2"),
            text("title_2", 4, 124, "FOR ALL · AT NOON", 25, weight="900",
                 fill=BLACK, letter_spacing="3"),
            timetext("title_date", 4, 156, "%-d. %-m. %Y", 25, weight="900", fill=BLACK,
                     letter_spacing="3")]},
        # the table, tilted against the diagonal
        {"qid": "ledger", "layer_type": "group", "x": 158, "y": 866,
         "attributes": {"transform": "rotate(4)"},
         "layers": [
             tag("ledger_head", "rect", {"x": 0, "y": 0, "width": 470, "height": 34,
                                         "fill": BLACK}),
             {"qid": "ledger_table", "layer_type": "table", "css": css,
              "attributes": {"font-family": FONT, "font-size": "19px", "text-anchor": "end"},
              "x": 0, "y": 0,
              "locations": [{"name": n.upper(), "longitude": CITIES[n][0],
                             "latitude": CITIES[n][1]} for n in table_towns],
              "times": {"days": [0, 1, 2, 3, 4], "hour": 12, "localtime": "utc"},
              "geometry": {"row_height": 28, "column_width": 62, "header_column_width": 160,
                           "header_row_height": 34},
              "row_header": {"class": "name", "dx": 10, "dy": 21},
              "column_header": {"format": "%a", "class": "head", "dx": 31, "dy": 24},
              "stripes": {"every": 2, "offset": 0, "class": "stripe"},
              "grid": {"vertical": False, "horizontal": True, "class": "rule"},
              "cells": [{"type": "number", "parameter": "Temperature", "class": "deg", "dx": 50,
                         "dy": 21, "format": {"precision": 0},
                         "classes": [{"lolimit": 28, "class": "hot"}],
                         "aggregate": {"function": "max", "hours": [0, 23],
                                       "allow_missing": True}}]},
             text("ledger_note", 0, 282, "DAY'S HIGHS, CELSIUS · RED MEANS 28 AND OVER", 11.5,
                  weight="900", fill=BLACK, letter_spacing="2")]},
        tag("corner_bar", "rect", {"x": r2(W - 74), "y": 60, "width": 30, "height": 150,
                                   "fill": BLACK}),
        tag("corner_square", "rect", {"x": r2(W - 74), "y": 222, "width": 30, "height": 30,
                                      "fill": RED})]
    return product("Weather for All: a poster in the manner of the constructivists",
                   297, 420, layers, defs)


# ---------------------------------------------------------------------- 5. Cubist


def split(polygon, rng, depth):
    """Cuts a convex polygon into facets with random lines."""
    if depth == 0:
        return [polygon]
    cx = sum(p[0] for p in polygon) / len(polygon)
    cy = sum(p[1] for p in polygon) / len(polygon)
    a = rng.uniform(0, math.pi)
    px, py = cx + rng.uniform(-30, 30), cy + rng.uniform(-30, 30)
    nx, ny = math.cos(a), math.sin(a)
    left, right = [], []
    n = len(polygon)
    for i in range(n):
        p, q = polygon[i], polygon[(i + 1) % n]
        sp = (p[0] - px) * nx + (p[1] - py) * ny
        sq = (q[0] - px) * nx + (q[1] - py) * ny
        (left if sp >= 0 else right).append(p)
        if sp * sq < 0:
            t = sp / (sp - sq)
            cut = (p[0] + t * (q[0] - p[0]), p[1] + t * (q[1] - p[1]))
            left.append(cut)
            right.append(cut)
    if len(left) < 3 or len(right) < 3:
        return [polygon]
    return split(left, rng, depth - 1) + split(right, rng, depth - 1)


def cubist():
    """The map of Europe cut into facets: each shows another day, a little turned, in one of
    three sombre palettes."""
    W, H = 420 * MM, 297 * MM
    europe = europe_area()
    countries = land(*WEST_EUROPE)
    INK = "#2a2420"
    limits = [14, 18, 22, 26, 30]
    palettes = [["#5c6b73", "#8a9a9c", "#c2b8a3", "#c9a66b", "#a8703a", "#6e4423"],
                ["#3f4e4f", "#6b7f6c", "#a3a380", "#d6c79b", "#b98b5e", "#7a4b34"],
                ["#4a4e69", "#7d7f93", "#b7b1a6", "#d9c5a0", "#c08552", "#7f5539"]]
    seas = ["#d8d2c2", "#cfd3cc", "#d6cfc7"]
    scales = [scale(f"art_cubist_{i + 1}", limits, p) for i, p in enumerate(palettes)]
    css = "press/art_cubist.css"
    write("layers/press/art_cubist.css",
          f".deg {{ font-weight: 900; fill: {INK}; }}\n"
          f".name {{ font-style: italic; fill: {INK}; text-anchor: start; }}\n"
          f".head {{ font-weight: 900; fill: {INK}; text-anchor: middle; }}\n"
          f".rule {{ stroke: {INK}; stroke-width: 0.8; }}\n")

    S = 720          # the map square
    MX, MY = 60, 60
    rng = random.Random(1907)
    facets = split([(0, 0), (S, 0), (S, S), (0, S)], rng, 3)
    facets.sort(key=lambda f: (round(sum(p[1] for p in f) / len(f) / 200),
                               sum(p[0] for p in f) / len(f)))
    defs, copies, edges, labels = [], [], [], []
    for i, f in enumerate(facets):
        points = " ".join(f"{r2(x)},{r2(y)}" for x, y in f)
        defs.append({"tag": "clipPath", "attributes": {"id": f"art_cubist_facet_{i}"},
                     "layers": [{"tag": "polygon", "attributes": {"points": points}}]})
        cx = sum(p[0] for p in f) / len(f)
        cy = sum(p[1] for p in f) / len(f)
        turn = rng.uniform(-7, 7)
        grow = rng.uniform(1.0, 1.12)
        copies.append({"set": {
            "facet.attributes.clip-path": f"url(#art_cubist_facet_{i})",
            "tilt.attributes.transform":
                f"translate({r2(cx)},{r2(cy)}) rotate({r2(turn)}) scale({r2(grow)}) "
                f"translate({r2(-cx)},{r2(-cy)})",
            "sea.attributes.fill": seas[i % 3],
            "map.contours.0.isobands": scales[i % 3],
            "weekday.x": r2(cx), "weekday.y": r2(cy + 6),
            "weekday.attributes.transform": f"rotate({r2(-turn * 2)} {r2(cx)} {r2(cy)})"}})
        edges.append({"tag": "polygon", "attributes": {"points": points}})
    towns = [town("Glasgow"), town("London"), town("Paris"), town("Hamburg"), town("Vienna"),
             town("Milan"), town("Madrid"), town("Rome"), town("Lisbon"), town("Warsaw"),
             town("Bordeaux"), town("Copenhagen")]
    facet = {"qid": "facet", "layer_type": "group",
             "attributes": {"clip-path": "url(#art_cubist_facet_0)"},
             "layers": [
                 {"qid": "tilt", "layer_type": "group",
                  "attributes": {"transform": "rotate(0)"},
                  "layers": [
                      tag("sea", "path", {"d": f"M -80,-80 h {S + 160} v {S + 160} h {-S - 160} Z",
                                          "fill": seas[0]}),
                      {"qid": "map", "layer_type": "weathermap", "width": S, "height": S,
                       "clip": False, "css": css, "area": europe,
                       "attributes": {"font-family": FONT, "font-size": "13px",
                                      "text-anchor": "middle"},
                       "contours": [{"qid": "heat", "parameter": "Temperature",
                                     "isobands": scales[0], "inside": dict(countries),
                                     "at": at()}],
                       "overlay": [{"map": dict(countries),
                                    "attributes": {"fill": "none", "stroke": INK,
                                                   "stroke-width": "0.9",
                                                   "stroke-linejoin": "round"}}],
                       "towns": towns,
                       "items": [{"type": "number", "parameter": "Temperature", "class": "deg",
                                  "dx": 0, "dy": 4, "format": {"precision": 0}}],
                       "at": at()}]},
                 timetext("weekday", 0, 0, "%A", 30, weight="900", fill=INK, anchor="middle",
                          fill_opacity="0.34", letter_spacing="3", transform="rotate(0)")]}
    n = len(facets)
    table_towns = ["Glasgow", "London", "Hamburg", "Paris", "Vienna", "Milan", "Madrid", "Rome"]
    TX = MX + S + 50
    layers = [
        paper(W, H, "#e9e2d2"),
        {"qid": "canvas", "layer_type": "group", "x": MX, "y": MY, "layers": [
            {"qid": "facets", "layer_type": "repeat",
             "times": [{"days": list(range(n)), "hour": 12, "localtime": "utc"}],
             "copies": copies, "layers": [facet]},
            {"qid": "leading", "layer_type": "tag",
             "attributes": {"fill": "none", "stroke": INK, "stroke-width": 3,
                            "stroke-linejoin": "round"},
             "tags": edges},
            tag("canvas_frame", "rect", {"x": 0, "y": 0, "width": S, "height": S, "fill": "none",
                                         "stroke": INK, "stroke-width": 6})]},
        {"qid": "side", "layer_type": "group", "x": TX, "y": MY, "layers": [
            text("side_title_1", 0, 44, "A WEEK,", 46, weight="900", fill=INK),
            text("side_title_2", 0, 92, "SEEN FROM", 46, weight="900", fill=INK),
            text("side_title_3", 0, 140, "ALL SIDES", 46, weight="900", fill="#a8703a"),
            {"qid": "side_text", "layer_type": "textblock", "x": 0, "y": 174, "width": 300,
             "language": "en",
             "text": {"en": "Each facet of the map is another day: read them from the top left "
                            "as the weekdays say. Where two facets meet, two days meet; the "
                            "numbers are noon temperatures."},
             "attributes": {"font-family": FONT, "font-size": "12px", "font-style": "italic",
                            "fill": INK}},
            {"qid": "side_tilt", "layer_type": "group", "x": 6, "y": 290,
             "attributes": {"transform": "rotate(-3)"},
             "layers": [
                 {"qid": "side_table", "layer_type": "table", "css": css,
                  "attributes": {"font-family": FONT, "font-size": "13px", "text-anchor": "end"},
                  "x": 0, "y": 0,
                  "locations": [{"name": t, "longitude": CITIES[t][0], "latitude": CITIES[t][1]}
                                for t in table_towns],
                  "times": {"days": list(range(min(n, 6))), "hour": 12, "localtime": "utc"},
                  "geometry": {"row_height": 26, "column_width": 34, "header_column_width": 92,
                               "header_row_height": 26},
                  "row_header": {"class": "name", "dx": 0, "dy": 18},
                  "column_header": {"format": "%a", "class": "head", "dx": 17, "dy": 18},
                  "grid": {"vertical": False, "horizontal": True, "class": "rule"},
                  "cells": [{"type": "number", "parameter": "Temperature", "class": "deg",
                             "dx": 28, "dy": 18, "format": {"precision": 0}}]}]},
            timetext("side_date", 0, 590, "from %A %-d %B %Y", 13, weight="900", fill=INK,
                     letter_spacing="1"),
            text("side_note", 0, 610, "in three sombre palettes, cut with a seeded dice",
                 10.5, weight="normal", fill=INK, font_style="italic")]}]
    return product("A Week, Seen from All Sides: a map in the manner of the cubists",
                   420, 297, layers, defs)


PRODUCTS = {"press_art_destijl": destijl, "press_art_popart": popart, "press_art_opart": opart,
            "press_art_constructivist": constructivist, "press_art_cubist": cubist}

for name, build in PRODUCTS.items():
    if ONLY and name not in ONLY:
        continue
    write_json(f"products/{name}.json", build(), indent=1)
