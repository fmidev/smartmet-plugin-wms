#!/usr/bin/env python3
"""Generates two fictional local newspaper weather pages.

Usage: make_press_sanomat_products.py <dali customer directory> [product ...]

  press_laihian_sanomat      a one-ink weather box of a paper that saves on everything
  press_kauniaisten_sanomat  a full weather page of a paper that saves on nothing

Laihia is the town of the Finnish jokes about thrift, Kauniainen (Grankulla) the wealthiest town
of the country. Both papers are invented, and neither page follows the design of a real one: they
are test material and training examples of realistic press products (a map with towns, tables of
days and hours, texts chosen by the data, a chart, sun times, extremes, an own symbol set).

Writes the products and their assets (areas/<paper>_*.json, layers/isobands/kauniainen_*.{json,css},
layers/press/<paper>.css, symbols/<paper>/*) below the customer directory.
"""
import json
import math
import os
import sys

OUT = sys.argv[1]
ONLY = sys.argv[2:]

MM = 72 / 25.4
FONT = "Roboto"
LOCAL = "pal_skandinavia"          # hourly, four days, Scandinavia
EUROPE = "ecmwf_eurooppa_pinta"    # three-hourly, ten days, Europe
TZ = "Europe/Helsinki"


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
        tag_ = f"{'inf' if lo is None else lo}_{'inf' if hi is None else hi}".replace(".", "p")
        band = {"qid": f"{name}_{tag_}"}
        if lo is not None:
            band["lolimit"] = lo
        if hi is not None:
            band["hilimit"] = hi
        band["attributes"] = {"class": f"{name}_{tag_}"}
        bands.append(band)
        css.append(f".{name}_{tag_} {{ stroke: none; fill: {colour}; }}")
    write_json(f"layers/isobands/{name}.json", bands)
    write(f"layers/isobands/{name}.css", "\n".join(css) + "\n")
    return f"json:isobands/{name}.json"


def area(name, title, crs, x1, y1, x2, y2):
    write_json(f"areas/{name}.json",
               {"title": title,
                "projection": {"crs": crs, "bboxcrs": crs, "x1": x1, "y1": y1, "x2": x2, "y2": y2}})
    return name


def land(*codes):
    return {"schema": "natural_earth", "table": "admin_0_countries",
            "where": "iso_a2 IN ({})".format(",".join(f"'{c}'" for c in codes))}


def at(day=0, hour=15):
    return {"day": day, "hour": hour, "localtime": "product"}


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


def line(qid, x1, y1, x2, y2, stroke="black", width=0.5, **more):
    attributes = {"d": f"M {r2(x1)},{r2(y1)} L {r2(x2)},{r2(y2)}", "fill": "none",
                  "stroke": stroke, "stroke-width": width}
    attributes.update({k.replace("_", "-"): v for k, v in more.items()})
    return tag(qid, "path", attributes)


def timetext(qid, x, y, fmt, size, day=0, hour=12, weight="bold", fill="black", anchor="start",
             language="en", kind=None, place=None, **more):
    attributes = {"font-family": FONT, "font-size": f"{size}px", "font-weight": weight,
                  "fill": fill, "text-anchor": anchor}
    attributes.update({k.replace("_", "-"): v for k, v in more.items()})
    layer = {"qid": qid, "layer_type": "timetext", "x": x, "y": y, "day": day, "format": fmt,
             "language": language, "attributes": attributes}
    if kind:
        layer["kind"] = kind
        layer["longitude"], layer["latitude"] = place
    else:
        layer["hour"] = hour
    return layer


def textblock(qid, x, y, width, content, size, weight="normal", fill="black", align="left",
              line_height=None, **more):
    attributes = {"font-family": FONT, "font-size": f"{size}px", "font-weight": weight,
                  "fill": fill}
    attributes.update({k.replace("_", "-"): v for k, v in more.items()})
    layer = {"qid": qid, "layer_type": "textblock", "x": x, "y": y, "width": width,
             "language": "en", "text": {"en": content}, "align": align, "attributes": attributes}
    if line_height:
        layer["line_height"] = line_height
    return layer


SCALE = 0.75    # both pages are drawn at full size and printed at three quarters of it


def product(title, width_mm, height_mm, layers, defs=None, bleed=0):
    """The page at SCALE: the layouts below are in the points of the full size page."""
    page = {"width": r2(width_mm * SCALE), "height": r2(height_mm * SCALE), "unit": "mm"}
    if SCALE != 1:
        layers = [{"qid": "sheet", "layer_type": "group",
                   "attributes": {"transform": f"scale({SCALE})"}, "layers": layers}]
    if bleed:
        page.update({"bleed": bleed, "crop_marks": True})
    p = {"title": title, "producer": LOCAL, "language": "en",
         "press": {"tz": TZ, "page": page}}
    if defs:
        p["defs"] = {"layers": defs}
    p["views"] = [{"qid": "page", "layers": layers}]
    return p


PLACES = {
    "Laihia": (22.01, 62.98), "Vaasa": (21.62, 63.10), "Seinäjoki": (22.84, 62.79),
    "Kokkola": (23.13, 63.84), "Pori": (21.80, 61.49), "Tampere": (23.76, 61.50),
    "Jyväskylä": (25.75, 62.24), "Kauhajoki": (22.18, 62.43), "Kauniainen": (24.73, 60.21),
    "Helsinki": (24.94, 60.17), "Hanko": (22.97, 59.83), "Turku": (22.27, 60.45),
    "Porvoo": (25.66, 60.39), "Lahti": (25.66, 60.98), "Hämeenlinna": (24.46, 61.00),
    "Kotka": (26.95, 60.47), "Tallinn": (24.75, 59.44), "Naantali": (22.03, 60.47),
    "Levi": (24.81, 67.80), "Stockholm": (18.07, 59.33), "London": (-0.12, 51.50),
    "Nice": (7.26, 43.70), "Marbella": (-4.88, 36.51), "St. Moritz": (9.84, 46.50),
    "Mariehamn": (19.94, 60.10), "Tervajoki": (22.17, 63.00), "Vähäkyrö": (22.10, 63.06),
    "Isokyrö": (22.33, 63.00), "Jurva": (21.98, 62.68), "Raippaluoto": (21.43, 63.22)}


def km(name, home="Laihia"):
    """Kilometres as the crow flies from home, the cheapest way to travel."""
    (lon1, lat1), (lon2, lat2) = PLACES[home], PLACES[name]
    a, b = math.radians(lat1), math.radians(lat2)
    c = (math.sin((b - a) / 2) ** 2
         + math.cos(a) * math.cos(b) * math.sin(math.radians(lon2 - lon1) / 2) ** 2)
    return round(2 * 6371 * math.asin(math.sqrt(c)))


def place(name, display=None):
    lon, lat = PLACES[name]
    p = {"name": display or name, "longitude": lon, "latitude": lat}
    return p


def town(name, dx=0, dy=0):
    t = place(name)
    if dx or dy:
        t["place"] = {"dx": dx, "dy": dy}
    return t


# WeatherSymbol3 of the data to the seven drawings of a set
WEATHER = {1: "sun", 2: "partly", 3: "cloud", 21: "shower", 22: "shower", 23: "shower",
           31: "rain", 32: "rain", 33: "rain", 41: "snow", 42: "snow", 43: "snow",
           51: "snow", 52: "snow", 53: "snow", 61: "thunder", 62: "thunder", 63: "thunder",
           64: "thunder", 71: "shower", 72: "shower", 73: "shower", 81: "rain", 82: "rain",
           83: "rain", 91: "fog", 92: "fog"}

CLOUD = ("M -8,6 h 15 a 4.5,4.5 0 0 0 0.8,-8.9 a 6.5,6.5 0 0 0 -12.3,-1.3 "
         "a 5.7,5.7 0 0 0 -3.5,10.2 Z")


def symbol_set(name, title, sun, cloud, drop, bolt, scale_=1.0):
    """Writes symbols/<name>/{sun,partly,cloud,shower,rain,thunder,snow,fog,arrow} and the
    mapping of WeatherSymbol3 to them. sun, cloud, drop and bolt are SVG presentation attributes."""

    def el(tag_, style, **attrs):
        a = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in {**attrs, **style}.items())
        return f"<{tag_} {a}/>"

    def the_sun(transform=""):
        rays = " ".join(
            f"M {r2(7.6 * math.cos(a))},{r2(7.6 * math.sin(a))} "
            f"L {r2(10.6 * math.cos(a))},{r2(10.6 * math.sin(a))}"
            for a in (i * math.pi / 4 for i in range(8)))
        ray_style = {"fill": "none", "stroke": sun.get("stroke", "black"),
                     "stroke-width": sun.get("stroke-width", "1.2"), "stroke-linecap": "round"}
        return (f'<g transform="{transform}">' + el("circle", sun, cx=0, cy=0, r=5.2)
                + el("path", ray_style, d=rays) + "</g>")

    def the_cloud(transform=""):
        return f'<g transform="{transform}">' + el("path", cloud, d=CLOUD) + "</g>"

    def drops(xs, y=8.5):
        d = " ".join(f"M {x},{y} l -1.6,4" for x in xs)
        return el("path", drop, d=d)

    def flakes(xs, y=10.5):
        d = " ".join(f"M {x - 1.6},{y} h 3.2 M {x},{y - 1.6} v 3.2" for x in xs)
        return el("path", drop, d=d)

    drawings = {
        "sun": the_sun(),
        "partly": the_sun("translate(-4.5,-4) scale(0.72)") + the_cloud("translate(2,2) scale(0.86)"),
        "cloud": the_cloud(),
        "shower": (the_sun("translate(-4.5,-6) scale(0.66)")
                   + the_cloud("translate(2,-1) scale(0.82)") + drops([-1, 4])),
        "rain": the_cloud("translate(0,-3)") + drops([-4.5, 0, 4.5], 5.5),
        "thunder": (the_cloud("translate(0,-3)")
                    + el("path", bolt, d="M 1.5,3.5 l -4,5.5 h 3 l -1.5,4.5 l 5,-6.5 h -3 l 1.5,-3.5 Z")),
        "snow": the_cloud("translate(0,-3)") + flakes([-4.5, 0, 4.5], 8),
        "fog": el("path", drop, d="M -9,-4 h 18 M -6,0 h 15 M -9,4 h 18"),
        "arrow": el("path", bolt, d="M 0,5 L -2.6,-0.5 h 1.7 v -4.5 h 1.8 v 4.5 h 1.7 Z")}
    for key, body in drawings.items():
        ident = f"{name}_{key}"
        write(f"symbols/{name}/{key}",
              f'<symbol id="{ident}" overflow="visible">{body}</symbol>\n')
    write_json(f"symbols/{name}/mapping.json",
               {"title": title, "parameter": "WeatherSymbol3", "scale": scale_,
                "values": {str(k): v for k, v in WEATHER.items()}})
    return name


def weather_symbols(set_name):
    """The cell `symbols` array of a set (tables cannot name a set, maps can)."""
    return [{"value": k, "symbol": f"{set_name}/{v}"} for k, v in WEATHER.items()]


def day_max():
    return {"function": "max", "hours": [0, 23], "allow_missing": True}


def day_min():
    return {"function": "min", "hours": [0, 23], "allow_missing": True}


def day_sum():
    return {"function": "sum", "hours": [0, 23], "allow_missing": True}


# ---------------------------------------------------------------------- Laihian Sanomat


def laihia():
    """A weather box in one ink: everything a reader needs in a hundred millimetres, and a
    paper that counts every drop of ink."""
    WMM, HMM = 100, 221
    W, H = WMM * MM, HMM * MM
    M = 8                       # margin
    IW = W - 2 * M              # inner width
    css = "press/laihia.css"
    write("layers/press/laihia.css", "\n".join([
        ".name { font-weight: bold; fill: black; text-anchor: start; }",
        ".town { font-weight: bold; fill: black; text-anchor: middle; }",
        ".home { font-weight: 900; fill: black; text-anchor: middle; }",
        ".deg { font-weight: 900; fill: black; }",
        ".low { font-weight: normal; fill: black; }",
        ".hour { font-weight: bold; fill: black; text-anchor: end; }",
        ".head { font-weight: 900; fill: black; text-anchor: middle; }",
        ".day { font-weight: 900; fill: black; text-anchor: start; }",
        ".resort { font-weight: normal; fill: black; text-anchor: start; }",
        ".tip { font-weight: normal; fill: black; text-anchor: start; }",
        ".rule { stroke: black; stroke-width: 0.4; }",
        ".stripe { fill: none; }",
        ".tmax { stroke: black; stroke-width: 1.4; }",
        ".tmin { stroke: black; stroke-width: 0.7; }",
        ".grid { stroke: black; stroke-width: 0.2; stroke-dasharray: 1 1.5; }",
        ".frame { stroke: black; stroke-width: 0.5; }",
        ".x_axis, .y_axis { font-size: 5.5px; fill: black; }",
        ".isotherm { fill: none; stroke: black; stroke-width: 0.35; }"]) + "\n")
    ink = {"fill": "white", "stroke": "black", "stroke-width": "1.2", "stroke-linejoin": "round"}
    stroke = {"fill": "none", "stroke": "black", "stroke-width": "1.2", "stroke-linecap": "round"}
    sset = symbol_set("laihia", "Laihian Sanomat: weather drawn with one pen", ink, ink, stroke,
                      {"fill": "black", "stroke": "none"})
    region = area("laihia_region", "Ostrobothnia and its neighbours, ETRS-TM35FIN", "EPSG:3067",
                  150000, 6795000, 470000, 7115000)
    countries = land("FI", "SE")
    defs = [{"tag": "pattern", "attributes": {"id": "laihia_sea", "width": "3", "height": "3",
                                              "patternUnits": "userSpaceOnUse"},
             "layers": [{"tag": "circle", "attributes": {"cx": "1.5", "cy": "1.5", "r": "0.28",
                                                         "fill": "black"}}]}]

    def heading(qid, y, label, note=None):
        parts = [line(f"{qid}_rule", M, y - 8.5, W - M, y - 8.5, width=1.2),
                 text(qid, M, y, label, 7.5, weight="900", letter_spacing="0.6")]
        if note:
            parts.append(text(f"{qid}_note", W - M, y, note, 5.8, weight="normal", anchor="end",
                              font_style="italic"))
        return parts

    layers = [tag("paper", "rect", {"x": 0, "y": 0, "width": r2(W), "height": r2(H),
                                    "fill": "white"}),
              tag("box", "rect", {"x": 2, "y": 2, "width": r2(W - 4), "height": r2(H - 4),
                                  "fill": "none", "stroke": "black", "stroke-width": 0.5})]

    # the masthead: the name, and nothing that would cost extra
    layers.append({"qid": "masthead", "layer_type": "group", "layers": [
        line("masthead_top", M, 9, W - M, 9, width=3),
        text("masthead_name", M, 31, "LAIHIAN SANOMAT", 22.5, weight="900",
             letter_spacing="-0.2"),
        text("masthead_weather", W - M, 31, "WEATHER", 9, weight="900", anchor="end",
             letter_spacing="1"),
        timetext("masthead_date", M, 41, "%a %-d.%-m.%Y", 6.5),
        text("masthead_motto", W - M, 41, "The weather comes free with the paper.", 6.2,
             weight="normal", anchor="end", font_style="italic")]})

    # the map: isotherms are lines, since a filled map drinks ink
    MX, MY, MS = M, 50, 168
    towns = [town("Laihia"), town("Seinäjoki", dx=10, dy=8), town("Kokkola", dy=6),
             town("Pori", dx=12), town("Tampere"), town("Jyväskylä", dx=-14),
             town("Kauhajoki", dy=6)]
    layers.append({"qid": "region", "layer_type": "group", "x": MX, "y": MY, "layers": [
        tag("region_sea", "rect", {"x": 0, "y": 0, "width": MS, "height": MS,
                                   "fill": "url(#laihia_sea)"}),
        {"qid": "map", "layer_type": "weathermap", "width": MS, "height": MS, "css": css,
         "area": region, "symbols": sset,
         "attributes": {"font-family": FONT, "font-size": "7px", "text-anchor": "middle"},
         "background": {"map": dict(countries), "attributes": {"fill": "white", "stroke": "none"}},
         "contours": [{"qid": "isotherms", "parameter": "Temperature",
                       "isolines": [{"value": v} for v in range(0, 36)],
                       "isoline_attributes": {"class": "isotherm"}, "css": css,
                                              "at": at()}],
         "overlay": [{"map": dict(countries),
                      "attributes": {"fill": "none", "stroke": "black", "stroke-width": "0.9",
                                     "stroke-linejoin": "round"}}],
         "towns": towns,
         "items": [{"type": "symbol", "dx": 0, "dy": 0, "scale": 0.62},
                   {"type": "number", "parameter": "Temperature", "class": "deg", "dx": 13,
                    "dy": 3, "format": {"precision": 0, "suffix": "°"}},
                   {"type": "name", "class": "town", "dx": 0, "dy": -9}],
         "at": at()},
        tag("region_frame", "rect", {"x": 0, "y": 0, "width": MS, "height": MS, "fill": "none",
                                     "stroke": "black", "stroke-width": 0.8}),
        tag("region_note_plate", "rect", {"x": 0.4, "y": MS - 10, "width": 97, "height": 9.6,
                                          "fill": "white"}),
        text("region_note", 3, MS - 3.5, "3 pm. Isotherms left unfilled: ink.", 5.6,
             weight="normal", font_style="italic")]})

    # today in Laihia, every third hour (the hours between are free of charge)
    TX = MX + MS + 7
    TW = W - M - TX
    layers.append({"qid": "today", "layer_type": "group", "x": TX, "y": MY, "layers": [
        text("today_title", 0, 6.5, "LAIHIA TODAY", 7.5, weight="900", letter_spacing="0.6"),
        line("today_rule", 0, 10, TW, 10, width=1.2),
        {"qid": "today_table", "layer_type": "table", "css": css, "x": 0, "y": 11,
         "attributes": {"font-family": FONT, "font-size": "8.5px", "text-anchor": "end"},
         "locations": [place("Laihia")],
         "times": {"days": [0] * 6, "hours": [6, 9, 12, 15, 18, 21], "localtime": "product"},
         "geometry": {"row_height": 24.4, "column_width": r2(TW - 15),
                      "header_column_width": 15, "transpose": True},
         "row_header": {"format": "%-H", "class": "hour", "dx": 12, "dy": 15.5},
         "column_header": {"draw": False},
         "grid": {"horizontal": True, "vertical": False, "class": "rule"},
         "cells": [
             {"type": "symbol", "parameter": "WeatherSymbol3", "dx": 15, "dy": 12, "scale": 0.72,
              "symbols": weather_symbols(sset)},
             {"type": "number", "parameter": "Temperature", "class": "deg", "dx": 47, "dy": 15.5,
              "format": {"precision": 0, "suffix": "°"}},
             {"type": "symbol", "parameter": "WindSpeedMS", "dx": 56, "dy": 12.5,
              "symbols": [{"lolimit": 0, "symbol": f"{sset}/arrow"}],
              "rotate": {"parameter": "WindDirection"}},
             {"type": "number", "parameter": "WindSpeedMS", "class": "low", "dx": TW - 15,
              "dy": 15.5, "format": {"precision": 0}}]},
        text("today_note", TW, 165, "hour · sky · °C · wind m/s", 5.2, weight="normal",
             anchor="end", font_style="italic")]})

    # four days, five towns
    Y1 = MY + MS + 20
    names_w = 58
    cw = (IW - names_w) / 4
    layers += heading("days_title", Y1, "FOUR DAYS IN ONE PAPER",
                      "highs and lows; decimals cost extra")
    layers.append(
        {"qid": "days", "layer_type": "table", "css": css, "x": M, "y": Y1 + 3,
         "attributes": {"font-family": FONT, "font-size": "8.5px", "text-anchor": "end"},
         "locations": [place(n) for n in ("Laihia", "Vaasa", "Seinäjoki", "Kokkola", "Pori")],
         "times": {"days": [0, 1, 2, 3], "hour": 15, "localtime": "product"},
         "geometry": {"row_height": 17, "column_width": r2(cw), "header_column_width": names_w,
                      "header_row_height": 11},
         "row_header": {"class": "name", "dx": 1, "dy": 12},
         "column_header": {"format": "%^a", "class": "head", "dx": r2(cw / 2), "dy": 8.5},
         "grid": {"horizontal": True, "vertical": False, "class": "rule"},
         "cells": [
             {"type": "symbol", "parameter": "WeatherSymbol3", "dx": 12, "dy": 8.5, "scale": 0.6,
              "symbols": weather_symbols(sset)},
             {"type": "number", "parameter": "Temperature", "class": "deg", "dx": 37, "dy": 12,
              "format": {"precision": 0, "suffix": "°"}, "aggregate": day_max()},
             {"type": "number", "parameter": "Temperature", "class": "low", "dx": r2(cw - 2),
              "dy": 12, "format": {"precision": 0, "suffix": "°"}, "aggregate": day_min()}]})

    # the thrift forecast: advice chosen by the rain sum and the high of each day
    Y2 = Y1 + 3 + 11 + 5 * 17 + 19
    layers += heading("thrift_title", Y2, "THE THRIFT FORECAST", "for Laihia; the advice is free")
    layers.append(
        {"qid": "thrift", "layer_type": "table", "css": css, "x": M, "y": Y2 + 3,
         "attributes": {"font-family": FONT, "font-size": "6.8px"},
         "locations": [place("Laihia")],
         "times": {"days": [0, 1, 2, 3], "hour": 15, "localtime": "product"},
         "geometry": {"row_height": 10.5, "column_width": r2(IW - 20), "header_column_width": 20,
                      "transpose": True},
         "row_header": {"format": "%^a", "class": "day", "dx": 1, "dy": 7.8},
         "column_header": {"draw": False},
         "grid": {"horizontal": True, "vertical": False, "class": "rule"},
         "cells": [
             {"type": "text", "parameter": "Precipitation1h", "class": "tip", "dx": 0, "dy": 7.8,
              "aggregate": day_sum(),
              "texts": [{"hilimit": 0.3, "text": "Dry: laundry on the line."},
                        {"lolimit": 0.3, "hilimit": 3, "text": "Showers: barrels under the eaves."},
                        {"lolimit": 3, "text": "Rain: the garden is watered free."}]},
             {"type": "text", "parameter": "Temperature", "class": "tip", "dx": 126, "dy": 7.8,
              "aggregate": day_max(),
              "texts": [{"hilimit": 18, "text": "Cool: a second jumper, no firewood."},
                        {"lolimit": 18, "hilimit": 22, "text": "Mild: one jumper will do."},
                        {"lolimit": 22, "text": "Warm: the stove rests."}]}]})

    # nine days from the European model, the sun and the warmest place nearby
    # holiday destinations: none abroad, the distance as the crow flies
    YH = Y2 + 3 + 4 * 10.5 + 19
    resorts = [("Laihia", "Own yard"), ("Tervajoki", None), ("Vähäkyrö", None),
               ("Isokyrö", None), ("Vaasa", "Vaasa market square"), ("Jurva", None),
               ("Raippaluoto", "Raippaluoto, by the bridge")]
    layers += heading("resorts_title", YH, "HOLIDAY DESTINATIONS",
                      "as the crow flies; none abroad")
    layers.append(
        {"qid": "resorts", "layer_type": "table", "css": css, "x": M, "y": YH + 3,
         "attributes": {"font-family": FONT, "font-size": "7.5px", "text-anchor": "end"},
         "locations": [place(n, f"{d or n}, {km(n)} km") for n, d in resorts],
         "times": {"days": [0, 1, 2, 3], "hour": 15, "localtime": "product"},
         "geometry": {"row_height": 12.5, "column_width": r2((IW - 118) / 4),
                      "header_column_width": 118, "header_row_height": 10},
         "row_header": {"class": "resort", "dx": 1, "dy": 9.2},
         "column_header": {"format": "%^a", "class": "head", "dx": r2((IW - 118) / 8), "dy": 7.8},
         "grid": {"horizontal": True, "vertical": False, "class": "rule"},
         "cells": [
             {"type": "symbol", "parameter": "WeatherSymbol3", "dx": 11, "dy": 6.3, "scale": 0.46,
              "symbols": weather_symbols(sset)},
             {"type": "number", "parameter": "Temperature", "class": "deg", "dx": 33, "dy": 9.2,
              "format": {"precision": 0, "suffix": "°"}, "aggregate": day_max()}]})

    Y3 = YH + 3 + 10 + len(resorts) * 12.5 + 19
    layers += heading("long_title", Y3, "NINE DAYS FOR THE PRICE OF ONE")
    CW, CH = 150, 50
    laihia_xy = PLACES["Laihia"]
    layers.append(
        {"qid": "nine", "layer_type": "chart", "css": css, "producer": EUROPE,
         "x": M, "y": Y3 + 4, "width": CW, "height": CH,
         "attributes": {"font-family": FONT},
         "margins": {"left": 13, "right": 2, "top": 3, "bottom": 9},
         "location": place("Laihia"),
         "period": {"from": {"day": 0}, "to": {"day": 8}},
         "series": [
             {"type": "line", "parameter": "Temperature", "class": "tmax", "aggregate": day_max()},
             {"type": "line", "parameter": "Temperature", "class": "tmin", "dash": [2, 1.2],
              "aggregate": day_min()}],
         "x_axis": {"format": "%a", "every": 1, "dy": 7},
         "y_axis": {"max_ticks": 4, "dx": -2, "dy": 2, "format": {"suffix": "°"}},
         "grid": {"class": "grid"}})
    SX = M + CW + 8
    spots = [place(n) for n in ("Laihia", "Vaasa", "Seinäjoki", "Kokkola", "Pori", "Tampere",
                                "Jyväskylä", "Kauhajoki")]
    layers.append({"qid": "extras", "layer_type": "group", "x": SX, "y": Y3 + 4, "layers": [
        text("sun_label", 0, 8, "FREE DAYLIGHT", 6, weight="900", letter_spacing="0.5"),
        timetext("sun_up", 31, 19, "%-H.%M–", 10.5, kind="sunrise", place=laihia_xy, weight="900",
                 anchor="end"),
        timetext("sun_down", 32, 19, "%-H.%M", 10.5, kind="sunset", place=laihia_xy,
                 weight="900"),
        text("sun_note", 0, 26.5, "Lamps off between these.", 5.8, weight="normal",
             font_style="italic"),
        text("warm_label", 0, 37, "WARMEST NEARBY", 6, weight="900", letter_spacing="0.5"),
        {"qid": "warmest", "layer_type": "extreme", "parameter": "Temperature",
         "function": "max", "locations": spots, "at": at(), "aggregate": day_max(),
         "text": "{place} {value}°", "format": {"precision": 0}, "x": 0, "y": 46.5,
         "attributes": {"font-family": FONT, "font-size": "8.5px", "font-weight": "900"}}]})
    layers.append(text("nine_key", M + 13, Y3 + 4 + CH + 6.5,
                       "solid: high · dashed: low · Laihia", 5.2, weight="normal",
                       font_style="italic"))

    # the small print
    layers.append({"qid": "smallprint", "layer_type": "group", "layers": [
        line("cut", M, H - 21, W - M, H - 21, width=0.5, stroke_dasharray="3 2"),
        textblock("smallprint_text", M, H - 13.5, IW,
                  "Printed in one ink. Weekdays are abbreviated and decimals left out to save "
                  "it. Cut out and keep: the box is good until Friday, so the next three papers "
                  "need not be bought for the weather.", 5.6, line_height=6.6,
                  font_style="italic")]})
    return product("Laihian Sanomat: the weather box of a paper that saves on everything",
                   WMM, HMM, layers, defs)


# ---------------------------------------------------------------------- Kauniaisten Sanomat


def mix(a, b, t):
    pa = [int(a[i:i + 2], 16) for i in (1, 3, 5)]
    pb = [int(b[i:i + 2], 16) for i in (1, 3, 5)]
    return "#" + "".join(f"{round(x + (y - x) * t):02x}" for x, y in zip(pa, pb))


def ramp(stops, n):
    """n colours along the given stops."""
    out = []
    for i in range(n):
        t = i / (n - 1) * (len(stops) - 1)
        k = min(int(t), len(stops) - 2)
        out.append(mix(stops[k], stops[k + 1], t - k))
    return out


def kauniainen():
    """A full weather page on which nothing has been spared: a shade for every degree, isobars
    in gold, temperatures to the decimal and the weekdays in three languages."""
    WMM, HMM = 315, 470
    W, H = WMM * MM, HMM * MM
    GREEN, IVORY, GOLD, DEEP = "#12352b", "#f8f3e6", "#a8842c", "#0b241d"
    PALE, SEA, WINE = "#e6c877", "#dfe8e6", "#7a2331"
    L, R = 44.0, W - 44.0
    CW = R - L
    css = "press/kauniainen.css"
    write("layers/press/kauniainen.css", "\n".join([
        f".name {{ font-weight: 300; fill: {GREEN}; text-anchor: start; letter-spacing: 0.4px; }}",
        f".town {{ font-weight: 500; fill: {GREEN}; text-anchor: middle; letter-spacing: 0.6px; }}",
        f".deg {{ font-weight: 500; fill: {GREEN}; }}",
        f".soft {{ font-weight: 300; fill: {GREEN}; }}",
        f".hour {{ font-weight: 300; fill: {GREEN}; text-anchor: end; }}",
        f".head {{ font-weight: 500; fill: {GOLD}; text-anchor: middle; letter-spacing: 2px; }}",
        f".tip {{ font-weight: 300; font-style: italic; fill: {GREEN}; text-anchor: middle; }}",
        f".rule {{ stroke: {GOLD}; stroke-width: 0.4; }}",
        f".stripe {{ fill: #f1e9d3; }}",
        f".week_day {{ font-weight: 500; fill: {PALE}; text-anchor: middle; letter-spacing: 2.5px; "
        "font-size: 10px; }",
        f".week_sv {{ font-weight: 300; font-style: italic; fill: {IVORY}; text-anchor: middle; "
        "font-size: 9px; }",
        f".week_high {{ font-weight: 300; fill: {IVORY}; text-anchor: middle; font-size: 25px; }}",
        f".week_low {{ font-weight: 300; fill: {PALE}; text-anchor: middle; font-size: 11px; }}",
        f".week_rule {{ stroke: {GOLD}; stroke-width: 0.5; }}",
        f".tmax {{ stroke: {WINE}; stroke-width: 1.6; }}",
        f".tmin {{ stroke: {GREEN}; stroke-width: 1.2; }}",
        f".grid {{ stroke: {GOLD}; stroke-width: 0.3; }}",
        f".frame {{ stroke: {GOLD}; stroke-width: 0.8; }}",
        f".x_axis, .y_axis {{ font-size: 7.5px; font-weight: 300; fill: {GREEN}; }}",
        f".isobar {{ fill: none; stroke: {GOLD}; stroke-width: 0.9; }}"]) + "\n")
    sset = symbol_set(
        "kauniainen", "Kauniaisten Sanomat: weather in gold leaf",
        {"fill": "#e9bf4f", "stroke": "#9a7420", "stroke-width": "0.8"},
        {"fill": "#fffdf7", "stroke": GREEN, "stroke-width": "0.9", "stroke-linejoin": "round"},
        {"fill": "none", "stroke": "#3d7f9c", "stroke-width": "1.1", "stroke-linecap": "round"},
        {"fill": WINE, "stroke": "none"})
    write("symbols/kauniainen/plate",
          '<symbol id="kauniainen_plate" overflow="visible"><rect x="-18" y="-9" width="36" '
          f'height="17" rx="8.5" fill="{IVORY}" fill-opacity="0.9" stroke="{GOLD}" '
          'stroke-width="0.5"/></symbol>\n')
    coast = area("kauniainen_coast", "The south coast of Finland, ETRS-TM35FIN", "EPSG:3067",
                 180000, 6540000, 560000, 6870700)
    countries = land("FI", "EE", "SE", "RU")
    degrees = list(range(8, 27))
    shades = scale("kauniainen_temperature", degrees,
                   ramp(["#c9dccf", "#e4ead2", "#f6efd3", "#f3d7a8", "#e6ad8a", "#cf8473"],
                        len(degrees) + 1))
    defs = [
        {"tag": "linearGradient", "attributes": {"id": "kauniainen_gold", "x1": "0", "y1": "0",
                                                 "x2": "1", "y2": "1"},
         "layers": [{"tag": "stop", "attributes": {"offset": o, "stop-color": c}}
                    for o, c in (("0", "#8c6a1c"), ("0.3", "#e9d28a"), ("0.55", "#b58d2f"),
                                 ("0.8", "#f3e2a6"), ("1", "#8c6a1c"))]},
        {"tag": "pattern", "attributes": {"id": "kauniainen_waves", "width": "14", "height": "6",
                                          "patternUnits": "userSpaceOnUse"},
         "layers": [{"tag": "path", "attributes": {"d": "M 0,3 q 3.5,-2.4 7,0 t 7,0",
                                                   "fill": "none", "stroke": "#c3d3d2",
                                                   "stroke-width": "0.5"}}]}]
    here = PLACES["Kauniainen"]

    def diamond(qid, x, y, s=3.2, fill=GOLD):
        return tag(qid, "path", {"d": f"M {r2(x - s)},{r2(y)} L {r2(x)},{r2(y - s)} "
                                      f"L {r2(x + s)},{r2(y)} L {r2(x)},{r2(y + s)} Z",
                                 "fill": fill})

    def section(qid, x, y, width, label, fill=GREEN, rule=GOLD, size=9.5):
        """A centred heading in spaced capitals between two hairlines and diamonds."""
        half = (len(label) * (size * 0.64 + 3.2)) / 2 + 14
        mid = x + width / 2
        return {"qid": qid, "layer_type": "group", "layers": [
            text(f"{qid}_text", r2(mid), y, label, size, weight="500", fill=fill, anchor="middle",
                 letter_spacing="3.2"),
            line(f"{qid}_left", x, y - 3.2, mid - half, y - 3.2, stroke=rule, width=0.6),
            line(f"{qid}_right", mid + half, y - 3.2, x + width, y - 3.2, stroke=rule, width=0.6),
            diamond(f"{qid}_d1", mid - half + 6, y - 3.2, 2.2, rule),
            diamond(f"{qid}_d2", mid + half - 6, y - 3.2, 2.2, rule)]}

    b = 3 * MM / SCALE
    layers = [
        tag("paper", "path", {"d": f"M {r2(-b)},{r2(-b)} h {r2(W + 2 * b)} v {r2(H + 2 * b)} "
                                   f"h {r2(-W - 2 * b)} Z", "fill": IVORY}),
        tag("frame_outer", "rect", {"x": 20, "y": 20, "width": r2(W - 40), "height": r2(H - 40),
                                    "fill": "none", "stroke": GOLD, "stroke-width": 1.6}),
        tag("frame_inner", "rect", {"x": 25, "y": 25, "width": r2(W - 50), "height": r2(H - 50),
                                    "fill": "none", "stroke": GOLD, "stroke-width": 0.5})]
    for i, (cx, cy) in enumerate(((22.5, 22.5), (W - 22.5, 22.5), (22.5, H - 22.5),
                                  (W - 22.5, H - 22.5))):
        layers.append(diamond(f"frame_corner_{i}", r2(cx), r2(cy), 6.5, GREEN))
        layers.append(diamond(f"frame_corner_gold_{i}", r2(cx), r2(cy), 3.2, PALE))

    # the masthead
    MID = W / 2
    layers.append({"qid": "masthead", "layer_type": "group", "layers": [
        text("masthead_left", L, 53, "THE WEATHER SUPPLEMENT", 7.5, weight="500", fill=GOLD,
             letter_spacing="2.6"),
        text("masthead_right", R, 53, "PRINTED IN FIVE COLOURS, ONE OF THEM GOLD", 7.5,
             weight="500", fill=GOLD, anchor="end", letter_spacing="2.6"),
        tag("crest", "circle", {"cx": r2(MID), "cy": 50, "r": 15, "fill": GREEN,
                                "stroke": GOLD, "stroke-width": 1.4}),
        tag("crest_ring", "circle", {"cx": r2(MID), "cy": 50, "r": 12, "fill": "none",
                                     "stroke": PALE, "stroke-width": 0.4}),
        text("crest_letters", r2(MID + 0.8), 54.4, "KS", 12, weight="300", fill=PALE,
             anchor="middle", letter_spacing="1.6"),
        text("masthead_name", r2(MID + 3.5), 121, "KAUNIAISTEN SANOMAT", 54, weight="300",
             fill=GREEN, anchor="middle", letter_spacing="7"),
        line("masthead_rule_l", L, 141, MID - 16, 141, stroke=GOLD, width=0.8),
        line("masthead_rule_r", MID + 16, 141, R, 141, stroke=GOLD, width=0.8),
        diamond("masthead_diamond", r2(MID), 141, 4.5),
        diamond("masthead_diamond_l", r2(MID - 11), 141, 2),
        diamond("masthead_diamond_r", r2(MID + 11), 141, 2),
        timetext("masthead_fi", L, 160, "%^A %-d. %^#B %Y", 9, weight="300", fill=GREEN,
                 language="fi", letter_spacing="2.4"),
        timetext("masthead_en", r2(MID), 160, "%^A %-d %^B %Y", 9, weight="500", fill=GREEN,
                 anchor="middle", letter_spacing="2.4"),
        timetext("masthead_sv", R, 160, "%^A %-d %^B %Y", 9, weight="300", fill=GREEN,
                 language="sv", anchor="end", letter_spacing="2.4"),
        line("masthead_base_1", L, 171, R, 171, stroke=GREEN, width=1.4),
        line("masthead_base_2", L, 174, R, 174, stroke=GREEN, width=0.4)]})

    # the map of the coast: a shade for every degree, isobars in gold
    MX, MY, MW, MH = L, 192, 540, 470
    towns = [town("Kauniainen", dx=-30, dy=-16), town("Hanko"), town("Turku"), town("Porvoo", dx=14),
             town("Lahti"), town("Hämeenlinna"), town("Kotka"), town("Tallinn"),
             town("Tampere", dy=10)]
    layers.append({"qid": "coast", "layer_type": "group", "x": MX, "y": MY, "layers": [
        tag("coast_sea", "rect", {"x": 0, "y": 0, "width": MW, "height": MH, "fill": SEA}),
        tag("coast_waves", "rect", {"x": 0, "y": 0, "width": MW, "height": MH,
                                    "fill": "url(#kauniainen_waves)"}),
        {"qid": "map", "layer_type": "weathermap", "width": MW, "height": MH, "css": css,
         "area": coast, "symbols": sset,
         "attributes": {"font-family": FONT, "font-size": "11px", "text-anchor": "middle"},
         "contours": [
             {"qid": "shades", "parameter": "Temperature", "isobands": shades,
              "inside": dict(countries), "at": at()},
             {"qid": "isobars", "parameter": "Pressure",
              "isolines": [{"value": v} for v in range(980, 1050)],
              "isoline_attributes": {"class": "isobar"}, "css": css, "at": at()}],
         "overlay": [{"map": dict(countries),
                      "attributes": {"fill": "none", "stroke": GREEN, "stroke-width": "0.8",
                                     "stroke-linejoin": "round"}}],
         "towns": towns,
         "items": [{"type": "symbol", "dx": 0, "dy": 0, "scale": 1.25},
                   {"type": "symbol", "parameter": "Temperature", "dx": 0, "dy": 26,
                    "symbols": [{"lolimit": -100, "symbol": f"{sset}/plate"}]},
                   {"type": "number", "parameter": "Temperature", "class": "deg", "dx": 0,
                    "dy": 30, "format": {"precision": 1, "suffix": "°"}},
                   {"type": "name", "class": "town", "dx": 0, "dy": -19},
                   {"type": "wind", "dx": 27, "dy": 0, "scale": 1.5,
                    "symbols": [{"lolimit": 0, "symbol": f"{sset}/arrow"}]}],
         "at": at()},
        tag("coast_frame", "rect", {"x": 0, "y": 0, "width": MW, "height": MH, "fill": "none",
                                    "stroke": GOLD, "stroke-width": 1.6}),
        tag("coast_frame_inner", "rect", {"x": 4, "y": 4, "width": MW - 8, "height": MH - 8,
                                          "fill": "none", "stroke": GOLD, "stroke-width": 0.4}),
        {"qid": "cartouche", "layer_type": "group", "x": 16, "y": MH - 64, "layers": [
            tag("cartouche_plate", "rect", {"x": 0, "y": 0, "width": 232, "height": 48,
                                            "fill": IVORY, "stroke": GOLD, "stroke-width": 0.8}),
            text("cartouche_title", 116, 19, "THE COAST AT THREE O'CLOCK", 9.5, weight="500",
                 fill=GREEN, anchor="middle", letter_spacing="2.4"),
            text("cartouche_note", 116, 34, "a shade for every degree · isobars in gold, "
                 "one to the hectopascal", 6.8, weight="300", fill=GREEN, anchor="middle",
                 font_style="italic")]}]})

    # the day by the hour
    HX = MX + MW + 24
    HW = R - HX
    layers.append(section("hours_title", HX, MY + 9, HW, "BY THE HOUR"))
    layers.append(
        {"qid": "hours", "layer_type": "table", "css": css, "x": HX, "y": MY + 20,
         "attributes": {"font-family": FONT, "font-size": "12px", "text-anchor": "end"},
         "locations": [place("Kauniainen")],
         "times": {"days": [0] * 8, "hours": [7, 9, 11, 13, 15, 17, 19, 21],
                   "localtime": "product"},
         "geometry": {"row_height": 30, "column_width": r2(HW - 44), "header_column_width": 44,
                      "transpose": True},
         "row_header": {"format": "%-H.%M", "class": "hour", "dx": 38, "dy": 19.5},
         "column_header": {"draw": False},
         "stripes": {"every": 2, "offset": 0, "class": "stripe"},
         "cells": [
             {"type": "symbol", "parameter": "WeatherSymbol3", "dx": 22, "dy": 15, "scale": 1.05,
              "symbols": weather_symbols(sset)},
             {"type": "number", "parameter": "Temperature", "class": "deg", "dx": 73, "dy": 19.5,
              "format": {"precision": 1, "suffix": "°"}},
             {"type": "symbol", "parameter": "WindSpeedMS", "dx": 87, "dy": 15, "scale": 1.5,
              "symbols": [{"lolimit": 0, "symbol": f"{sset}/arrow"}],
              "rotate": {"parameter": "WindDirection"}},
             {"type": "number", "parameter": "WindSpeedMS", "class": "soft", "dx": 153,
              "dy": 19.5, "format": {"precision": 1, "suffix": " m/s"}},
             {"type": "number", "parameter": "PoP", "class": "soft", "dx": r2(HW - 50),
              "dy": 19.5, "format": {"precision": 0, "suffix": " %"}}]})
    layers.append(text("hours_note", r2(HX + HW / 2), MY + 20 + 240 + 13,
                       "Kauniainen · hour · sky · temperature · wind · chance of rain", 7, weight="300",
                       fill=GREEN, anchor="middle", font_style="italic"))

    SY = MY + 306
    layers.append(section("sun_title", HX, SY, HW, "THE SUN ATTENDS"))
    layers.append({"qid": "sun", "layer_type": "group", "x": r2(HX + HW / 2), "y": SY, "layers": [
        timetext("sun_up", -12, 40, "%-H.%M", 30, kind="sunrise", place=here, weight="300",
                 fill=GREEN, anchor="end"),
        line("sun_dash", -7, 30, 7, 30, stroke=GOLD, width=1),
        timetext("sun_down", 12, 40, "%-H.%M", 30, kind="sunset", place=here, weight="300",
                 fill=GREEN),
        text("sun_note", 0, 56, "at Kauniainen, cloud permitting", 7.5, weight="300", fill=GREEN,
             anchor="middle", font_style="italic")]})

    EY = SY + 84
    spots = [place(n) for n in ("Kauniainen", "Helsinki", "Hanko", "Turku", "Porvoo", "Lahti",
                                "Hämeenlinna", "Kotka", "Tampere", "Naantali")]

    def extreme(qid, y, function, label):
        return {"qid": qid, "layer_type": "extreme", "parameter": "Temperature",
                "function": function, "locations": spots, "at": at(),
                "aggregate": day_max() if function == "max" else day_min(),
                "text": label + " {place}, {value}°",
                "format": {"precision": 1}, "x": r2(HX + HW / 2), "y": y,
                "attributes": {"font-family": FONT, "font-size": "11px", "font-weight": "300",
                               "fill": GREEN, "text-anchor": "middle"}}

    layers.append(section("extremes_title", HX, EY, HW, "OF NOTE TODAY"))
    layers.append(extreme("warmest", EY + 22, "max", "Warmest:"))
    layers.append(extreme("coolest", EY + 40, "min", "Coolest:"))
    layers.append(textblock("extremes_note", HX + 6, EY + 60, HW - 12,
                            "Readers at their summer residences will find them under The Other "
                            "Addresses, below.", 7.5, weight="300", fill=GREEN, line_height=10,
                            font_style="italic"))

    # the week ahead, on green
    WY, WH = MY + MH + 22, 172
    cw = CW / 7
    layers.append({"qid": "week", "layer_type": "group", "x": L, "y": WY, "layers": [
        tag("week_ground", "rect", {"x": 0, "y": 0, "width": r2(CW), "height": WH,
                                    "fill": GREEN}),
        tag("week_edge", "rect", {"x": 4, "y": 4, "width": r2(CW - 8), "height": WH - 8,
                                  "fill": "none", "stroke": GOLD, "stroke-width": 0.6}),
        section("week_title", 30, 23, CW - 60, "THE WEEK AHEAD · VIIKON SÄÄ · VECKANS VÄDER",
                fill=PALE, rule=GOLD),
        {"qid": "week_table", "layer_type": "table", "css": css, "producer": EUROPE,
         "language": "fi", "x": 0, "y": 30,
         "attributes": {"font-family": FONT, "font-size": "11px"},
         "locations": [place("Kauniainen")],
         "times": {"days": [0, 1, 2, 3, 4, 5, 6], "hour": 15, "localtime": "product"},
         "geometry": {"row_height": 112, "column_width": r2(cw), "header_row_height": 22},
         "column_header": {"format": "%^A", "class": "week_day", "dx": r2(cw / 2), "dy": 18},
         "row_header": {"draw": False},
         "grid": {"vertical": True, "horizontal": False, "class": "week_rule"},
         "cells": [
             {"type": "time", "format": "%A", "language": "sv", "class": "week_sv",
              "dx": r2(cw / 2), "dy": 10},
             {"type": "symbol", "parameter": "WeatherSymbol3", "dx": r2(cw / 2), "dy": 42,
              "scale": 2.0, "symbols": weather_symbols(sset)},
             {"type": "number", "parameter": "Temperature", "class": "week_high",
              "dx": r2(cw / 2 + 4), "dy": 91, "format": {"precision": 1, "suffix": "°"},
              "aggregate": day_max()},
             {"type": "number", "parameter": "Temperature", "class": "week_low",
              "dx": r2(cw / 2 + 2), "dy": 106, "format": {"precision": 1, "suffix": "°",
                                                          "prefix": "night "},
              "aggregate": day_min()}]}]})

    # the other addresses, and the engagements of the day
    AY = WY + WH + 34
    AW = 440
    layers.append(section("addresses_title", L, AY, AW, "THE OTHER ADDRESSES"))
    addresses = [("Hanko", "Hanko · the villa"), ("Mariehamn", "Mariehamn · the boat"),
                 ("Levi", "Levi · the cabin"), ("Stockholm", "Stockholm · the opera"),
                 ("London", "London · the office"), ("St. Moritz", "St. Moritz · the chalet"),
                 ("Nice", "Nice · the apartment"), ("Marbella", "Marbella · the links")]
    acw = (AW - 150) / 5
    layers.append(
        {"qid": "addresses", "layer_type": "table", "css": css, "producer": EUROPE,
         "x": L, "y": AY + 8,
         "attributes": {"font-family": FONT, "font-size": "11px", "text-anchor": "end"},
         "locations": [place(n, d) for n, d in addresses],
         "times": {"days": [0, 1, 2, 3, 4], "hour": 15, "localtime": "product"},
         "geometry": {"row_height": 23, "column_width": r2(acw), "header_column_width": 150,
                      "header_row_height": 20},
         "row_header": {"class": "name", "dx": 6, "dy": 15.5},
         "column_header": {"format": "%^a", "class": "head", "dx": r2(acw / 2), "dy": 13},
         "stripes": {"every": 2, "offset": 0, "class": "stripe"},
         "cells": [
             {"type": "symbol", "parameter": "WeatherSymbol3", "dx": 15, "dy": 11.5,
              "scale": 0.8, "symbols": weather_symbols(sset)},
             {"type": "number", "parameter": "Temperature", "class": "deg", "dx": r2(acw - 5),
              "dy": 15.5, "format": {"precision": 0, "suffix": "°"}, "aggregate": day_max()}]})

    GX = L + AW + 30
    GW = R - GX
    gcw = (GW - 44) / 4
    layers.append(section("engagements_title", GX, AY, GW, "THE ENGAGEMENTS"))
    pursuits = [("Kauniainen", "TERRACE"), ("Kauniainen", "TENNIS"), ("Hanko", "YACHT"),
                ("Kauniainen", "GARDEN")]

    def advice(column, parameter, texts, aggregate=None):
        cell = {"type": "text", "parameter": parameter, "class": "tip", "dx": r2(gcw / 2),
                "dy": 21, "active_columns": [column],
                "texts": [dict(zip(("lolimit", "hilimit", "text"), t)) for t in texts]}
        for entry in cell["texts"]:
            for key in ("lolimit", "hilimit"):
                if entry[key] is None:
                    del entry[key]
        if aggregate:
            cell["aggregate"] = aggregate
        return cell

    layers.append(
        {"qid": "engagements", "layer_type": "table", "css": css, "x": GX, "y": AY + 8,
         "attributes": {"font-family": FONT, "font-size": "8.2px"},
         "locations": [place(n, d) for n, d in pursuits],
         "times": {"days": [0, 1, 2, 3], "hour": 15, "localtime": "product"},
         "geometry": {"row_height": 34, "column_width": r2(gcw), "header_column_width": 44,
                      "header_row_height": 20, "transpose": True},
         "row_header": {"format": "%^a", "class": "head", "dx": 22, "dy": 21},
         "column_header": {"class": "head", "dx": r2(gcw / 2), "dy": 13},
         "stripes": {"every": 2, "offset": 0, "class": "stripe"},
         "cells": [
             advice(0, "Temperature", [(None, 17, "A shawl is advised"),
                                       (17, 20, "Luncheon outdoors"),
                                       (20, None, "Rosé, with parasol")], day_max()),
             advice(1, "Precipitation1h", [(None, 0.3, "Clay courts dry"),
                                           (0.3, None, "The indoor hall")], day_sum()),
             advice(2, "WindSpeedMS", [(None, 3, "Motor, regrettably"), (3, 8, "Full sail"),
                                       (8, None, "A reef in the main")]),
             advice(3, "Precipitation1h", [(None, 1, "Sprinklers at six"),
                                           (1, None, "Nature obliges")], day_sum())]})
    layers.append(textblock("engagements_note", GX + 6, AY + 8 + 20 + 4 * 34 + 16, GW - 12,
                            "Chosen each day from the forecast: the terrace by the day's high, "
                            "the court and the garden by its rain, the yacht by the afternoon "
                            "wind off Hanko.", 7.5, weight="300", fill=GREEN, line_height=10,
                            font_style="italic"))

    # ten days, and the colophon
    CY = AY + 8 + 20 + 8 * 23 + 38
    layers.append(section("ten_title", L, CY, AW, "TEN DAYS, TO THE DECIMAL"))
    layers.append(
        {"qid": "ten", "layer_type": "chart", "css": css, "producer": EUROPE,
         "x": L, "y": CY + 10, "width": AW, "height": 112,
         "attributes": {"font-family": FONT},
         "margins": {"left": 34, "right": 6, "top": 6, "bottom": 16},
         "location": place("Kauniainen"),
         "period": {"from": {"day": 0}, "to": {"day": 9}},
         "series": [
             {"type": "line", "parameter": "Temperature", "class": "tmax", "aggregate": day_max()},
             {"type": "line", "parameter": "Temperature", "class": "tmin",
              "aggregate": day_min()}],
         "x_axis": {"format": "%a %-d.", "every": 1, "dy": 11},
         "y_axis": {"max_ticks": 6, "dx": -5, "dy": 2.6,
                    "format": {"precision": 1, "suffix": "°"}},
         "grid": {"class": "grid"}})
    layers.append(text("ten_key", r2(L + AW / 2), CY + 10 + 112 + 11,
                       "Kauniainen · in claret the day's high, in green the night's low", 7.5,
                       weight="300", fill=GREEN, anchor="middle", font_style="italic"))
    layers.append(section("colophon_title", GX, CY, GW, "COLOPHON"))
    layers.append(textblock(
        "colophon", GX + 6, CY + 26, GW - 12,
        "No expense has been spared on this page. Temperatures are given to the decimal, the "
        "isobars are drawn in gold, the weekdays appear in three languages and every degree "
        "has been given a shade of its own.\n\n"
        "Readers who require a second decimal are asked to apply to the editor in writing.\n\n"
        "The weather itself, we are pleased to report, remains the same for everyone.",
        9.2, weight="300", fill=GREEN, align="justify", line_height=13.5))
    layers.append(text("footer", r2(MID), r2(H - 37),
                       "KAUNIAISTEN SANOMAT · GRANKULLA · A FICTIONAL NEWSPAPER, FOR TESTING AND "
                       "TRAINING", 6.5, weight="500", fill=GOLD, anchor="middle",
                       letter_spacing="2.4"))
    return product("Kauniaisten Sanomat: the weather page of a paper that saves on nothing",
                   WMM, HMM, layers, defs, bleed=3)


PRODUCTS = {"press_laihian_sanomat": laihia, "press_kauniaisten_sanomat": kauniainen}

for name, build in PRODUCTS.items():
    if ONLY and name not in ONLY:
        continue
    write_json(f"products/{name}.json", build(), indent=1)
