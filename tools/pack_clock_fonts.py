#!/usr/bin/env python3
"""Losslessly pack the raw 4-bit glyph arrays in a generated ClockFonts.h."""

import argparse
import re
from pathlib import Path


MARKER = "// Glyph bitmaps packed by tools/pack_clock_fonts.py."
FLAG = 0x80000000
FONT = re.compile(
    r"(static const uint8_t (?P<name>FONT_\w+)_bits\[\] PROGMEM = \{\n)"
    r"(?P<bits>.*?)"
    r"(\};\nstatic const AAGlyph (?P=name)_glyphs\[\] PROGMEM = \{\n)"
    r"(?P<glyphs>.*?)(\};)",
    re.S,
)
GLYPH = re.compile(r"\{(\d+),(0x[0-9a-fA-F]+),(\d+),(\d+),(-?\d+),(-?\d+),(\d+)\}")


def pack_runs(data):
    """Emit literal or repeated packets of up to 128 bytes."""
    packed = bytearray()
    literals = bytearray()

    def flush_literals():
        for start in range(0, len(literals), 128):
            chunk = literals[start:start + 128]
            packed.append(len(chunk) - 1)
            packed.extend(chunk)
        literals.clear()

    i = 0
    while i < len(data):
        end = i + 1
        while end < len(data) and end - i < 128 and data[end] == data[i]:
            end += 1
        if end - i >= 3:
            flush_literals()
            packed.extend((0x80 | (end - i - 1), data[i]))
        else:
            literals.extend(data[i:end])
            if len(literals) >= 128:
                flush_literals()
        i = end
    flush_literals()
    return packed


def pack_font(match):
    original = bytes(int(value, 16) for value in re.findall(r"0x[0-9a-fA-F]{2}", match["bits"]))
    packed = bytearray()

    def pack_glyph(glyph):
        offset, _, width, height, *_ = glyph.groups()
        start = int(offset)
        length = (int(width) * int(height) + 1) // 2
        bitmap = original[start:start + length]
        if len(bitmap) != length:
            raise ValueError(f"{match['name']} has a glyph outside its bitmap")
        encoded = pack_runs(bitmap)
        use_runs = len(encoded) < length
        new_offset = len(packed)
        packed.extend(encoded if use_runs else bitmap)
        offset_text = f"0x{new_offset | FLAG:08x}" if use_runs else str(new_offset)
        return "{" + offset_text + "," + ",".join(glyph.groups()[1:]) + "}"

    glyphs, count = GLYPH.subn(pack_glyph, match["glyphs"])
    if count != match["glyphs"].count("{") or count == 0:
        raise ValueError(f"Unrecognized glyph table for {match['name']}")
    rows = "".join(
        "  " + ",".join(f"0x{value:02x}" for value in packed[i:i + 24]) + ",\n"
        for i in range(0, len(packed), 24)
    )
    return match[1] + rows + match[4] + glyphs + match[6]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="generated header with raw glyph bitmaps")
    parser.add_argument("output", type=Path, help="header to write")
    args = parser.parse_args()
    source = args.input.read_text()
    if MARKER in source:
        parser.error("input already contains packed glyph bitmaps")
    try:
        packed, count = FONT.subn(pack_font, source)
        if count == 0 or count != source.count("_glyphs[] PROGMEM"):
            raise ValueError("could not recognize every font table")
    except ValueError as error:
        parser.error(str(error))
    args.output.write_text(MARKER + "\n" + packed)


if __name__ == "__main__":
    main()
