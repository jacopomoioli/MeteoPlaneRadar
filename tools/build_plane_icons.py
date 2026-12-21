#!/usr/bin/env python3
"""Convert tar1090 marker paths into RGB-independent coverage masks and a web legend.

Usage: python tools/build_plane_icons.py markers.js > MeteoPlaneRadar/PlaneIconData.h
The host build requires CairoSVG and Pillow.
"""

import argparse
from io import BytesIO
from pathlib import Path
import math
import re

import cairosvg
from PIL import Image, ImageFilter, ImageOps


TAR1090_REV = "5d59b1ba2c5e30eb23f1161940367b7767f10ad5"
MASK_SCALE = 2
LEGEND_CELL = 42

# Native IDs, tar1090 shape names (or local fallbacks), and longest dimension
# in pixels on the radar. The same order is used by the legend sprite.
ICONS = (
    ("PI_GENERIC", "arrow", 25),
    ("PI_LIGHT", "cessna", 23),
    ("PI_TWINPROP", "twin_large", 28),
    ("PI_BIZJET", "jet_swept", 25),
    ("PI_REGIONAL", "jet_nonswept", 27),
    ("PI_NARROW", "airliner", 30),
    ("PI_WIDE", "heavy_2e", 33),
    ("PI_QUAD", "heavy_4e", 35),
    ("PI_MILTRANS", "c130", 32),
    ("PI_FREIGHTER", "c17", 35),
    ("PI_FIGHTER", "hi_perf", 26),
    ("PI_HELI", "helicopter", 28),
    ("PI_TILTROTOR", "v22_fast", 28),
    ("PI_GLIDER", "glider", 27),
    ("PI_BALLOON", "balloon", 19),
    ("PI_DRONE", "quadrotor", 24),
    ("PI_A319", "a319", 28),
    ("PI_A320", "a320", 30),
    ("PI_A321", "a321", 32),
    ("PI_B737", "b737", 28),
    ("PI_B738", "b738", 30),
    ("PI_B739", "b739", 32),
    ("PI_A330", "a332", 33),
    ("PI_A350", "a359", 34),
    ("PI_A380", "a380", 36),
    ("PI_UNKNOWN_TRACK", "directionless", 15),
)

LOCAL = {
    "arrow": ('-15 -15 30 30', '<path d="M0 -12L3 -1 13 8 3 5 3 7 0 12 -3 7 -3 5 -13 8 -3 -1Z"/>'),
    "quadrotor": ('-12 -12 24 24', '<path d="M-7 -7L7 7M-7 7L7 -7" stroke="white" stroke-width="1.7"/>'
                  '<rect x="-2.5" y="-2.5" width="5" height="5"/>'
                  + ''.join(f'<circle cx="{x}" cy="{y}" r="3" fill="none" stroke="white" stroke-width="1.5"/>'
                            for x in (-7, 7) for y in (-7, 7))),
    "directionless": ('-9 -9 18 18', '<circle r="6.5" fill="none" stroke="white" stroke-width="1.2"/>'
                      '<circle r="2"/>'),
}


def shape_markup(shapes, name):
    if name in LOCAL:
        return LOCAL[name]
    record = re.search(rf"^    ['\"]{re.escape(name)}['\"]\s*:\s*\{{(.*?)^    \}},",
                       shapes, re.M | re.S)
    if not record:
        raise ValueError(f"Marker missing: {name}")
    record = record[1]
    fields = dict((key, value) for key, _, value in re.findall(
        r"^\s*(viewBox|path|transform)\s*:\s*(['\"])(.*?)\2,?\s*$", record, re.M))
    if "viewBox" not in fields or "path" not in fields:
        raise ValueError(f"Unsupported marker format: {name}")
    transform = fields.get("transform", "")
    return fields["viewBox"], f'<path transform="{transform}" d="{fields["path"]}"/>'


def make_mask(shapes, name, size):
    viewbox, markup = shape_markup(shapes, name)
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="320" height="320" '
           f'viewBox="{viewbox}" fill="white">{markup}</svg>')
    raw = cairosvg.svg2png(bytestring=svg.encode())
    fill = Image.open(BytesIO(raw)).convert("RGBA").getchannel("A")
    bounds = fill.getbbox()
    if bounds is None:
        raise ValueError(f"Empty marker: {name}")
    fill = fill.crop(bounds)
    scale = size * MASK_SCALE / max(fill.size)
    fill = fill.resize(tuple(max(1, round(d * scale)) for d in fill.size), Image.Resampling.LANCZOS)
    fill = ImageOps.expand(fill, 3)
    outline = fill.filter(ImageFilter.MaxFilter(5))
    center_x, center_y = fill.width / 2, fill.height / 2
    radius = max(math.hypot(i % fill.width + .5 - center_x, i // fill.width + .5 - center_y)
                 for i, pixel in enumerate(outline.getdata()) if pixel >= 9)
    return fill, outline, math.ceil((radius + 1) / MASK_SCALE)


def add_to_legend(legend, row, fill, outline):
    icon = Image.new("RGBA", fill.size, "#0a1119")
    icon.putalpha(outline)
    foreground = Image.new("RGBA", fill.size, "#e8edf4")
    foreground.putalpha(fill)
    icon.alpha_composite(foreground)
    icon = icon.resize(tuple(round(d / MASK_SCALE) for d in fill.size), Image.Resampling.LANCZOS)
    legend.alpha_composite(icon, ((LEGEND_CELL - icon.width) // 2,
                                  row * LEGEND_CELL + (LEGEND_CELL - icon.height) // 2))


def print_bytes(data):
    for i in range(0, len(data), 16):
        print("  " + ", ".join(f"0x{value:02x}" for value in data[i:i+16]) + ",")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("markers", type=Path)
    src = parser.parse_args().markers.read_text()
    shapes = src.split("let shapes = {", 1)[1].split("\n};", 1)[0]
    legend = Image.new("RGBA", (LEGEND_CELL, LEGEND_CELL * len(ICONS)))
    pixels = bytearray()
    records = []
    for row, (kind, shape, size) in enumerate(ICONS):
        fill, outline, radius = make_mask(shapes, shape, size)
        records.append((kind, shape, len(pixels), fill.width, fill.height, radius))
        pixels.extend(((o + 8) // 17 << 4) | ((f + 8) // 17)
                      for f, o in zip(fill.getdata(), outline.getdata()))
        add_to_legend(legend, row, fill, outline)

    print("// Generated by tools/build_plane_icons.py.\n"
          f"// Artwork from https://github.com/wiedehopf/tar1090/blob/{TAR1090_REV}/html/markers.js\n"
          "// Conversions include rescaling and a display outline. C-130 artwork by Peter Lowden.\n"
          "#pragma once\n\n"
          "struct PlaneIconMask {\n"
          "  uint32_t offset;\n"
          "  uint8_t width, height, radius;\n"
          "};\n\n"
          f"static constexpr int PLANE_ICON_MASK_SCALE = {MASK_SCALE};\n"
          "static constexpr PlaneIconMask PLANE_ICON_MASKS[] = {")
    for kind, shape, offset, width, height, radius in records:
        print(f"  {{{offset}, {width}, {height}, {radius}}},  // {kind}: {shape}")
    print("};\n")
    for i, (kind, *_) in enumerate(records):
        print(f'static_assert({kind} == {i}, "Plane icon mask order mismatch");')
    print("\n// Each byte stores outline coverage in the high nibble and fill in the low.\n"
          "static constexpr uint8_t PLANE_ICON_PIXELS[] = {")
    print_bytes(pixels)
    print("};\n\nstatic constexpr uint8_t PLANE_ICON_LEGEND[] = {")
    png = BytesIO()
    legend.save(png, format="PNG", optimize=True)
    print_bytes(png.getvalue())
    print("};")


if __name__ == "__main__":
    main()
