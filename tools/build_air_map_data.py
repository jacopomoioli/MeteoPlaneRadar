#!/usr/bin/env python3
"""Build the aircraft radar's offline map layers from local public data files.

Pass Natural Earth's ne_10m_lakes.geojson and ne_10m_lakes_europe.geojson,
followed by OurAirports' airports.csv and runways.csv. Redirect stdout to
MeteoPlaneRadar/EuAirMapData.h.
"""

import argparse
import csv
import hashlib
import json
from pathlib import Path
import re


# Match the fixed-point coordinates used by EuMapData.h.
LON_ORIGIN, LAT_ORIGIN, SCALE = -32.0, 34.0, 0.0011
UINT16_MAX = 65535
LON_MAX, LAT_MAX = LON_ORIGIN + UINT16_MAX * SCALE, 73.0
TOLERANCE = 0.002
COUNTRIES = set("AT BE BG HR CY CZ DK EE FI FR DE GR HU IE IT LV LT LU MT NL PL PT RO SK SI ES SE GB CH NO".split())
AIRPORT_TIERS = {"large_airport": 1, "medium_airport": 2, "small_airport": 3}


def bounds(points):
    xs, ys = zip(*points)
    return min(xs), min(ys), max(xs), max(ys)


def quantize(lon, lat):
    x, y = round((lon - LON_ORIGIN) / SCALE), round((lat - LAT_ORIGIN) / SCALE)
    assert 0 <= x <= UINT16_MAX and 0 <= y <= UINT16_MAX
    return x, y


def simplify(points):
    """Douglas–Peucker simplification, retaining both endpoints."""
    (x0, y0), (x1, y1) = points[0], points[-1]
    dx, dy = x1 - x0, y1 - y0
    length_sq = dx * dx + dy * dy
    farthest = TOLERANCE * TOLERANCE
    split = None
    for i, (x, y) in enumerate(points[1:-1], 1):
        fraction = ((x - x0) * dx + (y - y0) * dy) / length_sq if length_sq else 0
        fraction = min(1, max(0, fraction))
        distance_sq = (x - x0 - fraction * dx) ** 2 + (y - y0 - fraction * dy) ** 2
        if distance_sq > farthest:
            farthest, split = distance_sq, i
    if split is None:
        return [points[0], points[-1]]
    return simplify(points[:split + 1])[:-1] + simplify(points[split:])


def overlaps_lake(a, b):
    # A shared identifier alone is insufficient. In the global data, the
    # outline tagged as Lake Como is geographically Lake Maggiore.
    aw, as_, ae, an = a
    bw, bs, be, bn = b
    overlap = max(0, min(ae, be) - max(aw, bw)) * max(0, min(an, bn) - max(as_, bs))
    return overlap > 0.6 * max((ae - aw) * (an - as_), (be - bw) * (bn - bs))


def lakes(paths):
    seen = {}
    for path in paths:
        for feature in json.loads(path.read_bytes())["features"]:
            geometry = feature["geometry"]
            polygons = geometry["coordinates"]
            if geometry["type"] == "Polygon":
                polygons = [polygons]
            lake_id = feature["properties"].get("wikidataid")
            for polygon in polygons:
                west, south, east, north = box = bounds(polygon[0])
                if not (LON_ORIGIN <= west < east <= LON_MAX and LAT_ORIGIN <= south < north <= LAT_MAX):
                    continue
                if lake_id and any(overlaps_lake(box, other) for other in seen.get(lake_id, [])):
                    continue
                for ring in polygon:
                    packed = []
                    for point in simplify(ring):
                        coordinate = quantize(*point)
                        if not packed or packed[-1] != coordinate:
                            packed.append(coordinate)
                    if len(set(packed)) >= 3:
                        assert packed[0] == packed[-1]
                        yield packed
                if lake_id:
                    seen.setdefault(lake_id, []).append(box)


def longest_runways(path):
    result = {}
    with path.open(encoding="utf-8-sig", newline="") as stream:
        for row in csv.DictReader(stream):
            if row["closed"] == "1":
                continue
            try:
                length = int(row["length_ft"])
                ends = [(float(row[f"{end}_longitude_deg"]), float(row[f"{end}_latitude_deg"]))
                        for end in ("le", "he")]
            except ValueError:
                continue
            if length <= 0 or not all(LON_ORIGIN <= lon <= LON_MAX and LAT_ORIGIN <= lat <= LAT_MAX
                                     for lon, lat in ends):
                continue
            ident = row["airport_ident"]
            if ident not in result or length > result[ident][0]:
                result[ident] = (length, *quantize(*ends[0]), *quantize(*ends[1]))
    return result


def airports(path, runways):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        entries = []
        for row in csv.DictReader(stream):
            tier = AIRPORT_TIERS.get(row["type"])
            code = row["icao_code"]
            if tier is None or row["iso_country"] not in COUNTRIES or not re.fullmatch(r"[A-Z]{4}", code):
                continue
            lon, lat = float(row["longitude_deg"]), float(row["latitude_deg"])
            if LON_ORIGIN <= lon <= LON_MAX and LAT_ORIGIN <= lat <= LAT_MAX:
                # When nearby fields compete for a label, prefer scheduled
                # service and then an IATA-assigned airport within each tier.
                iata = row["iata_code"]
                if not re.fullmatch(r"[A-Z]{3}", iata):
                    iata = ""
                entries.append((tier, row["scheduled_service"] != "yes", not iata,
                                code, iata, *quantize(lon, lat),
                                runways.get(row["ident"], (0, 0, 0, 0, 0))[1:]))
    assert len({code for _, _, _, code, _, _, _, _ in entries}) == len(entries), "Duplicate ICAO codes"
    return sorted(entries)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("lakes", type=Path)
    parser.add_argument("europe_lakes", type=Path)
    parser.add_argument("airports", type=Path)
    parser.add_argument("runways", type=Path)
    args = parser.parse_args()
    rings = list(lakes([args.lakes, args.europe_lakes]))
    features = airports(args.airports, longest_runways(args.runways))
    assert rings and features and sum(map(len, rings)) <= UINT16_MAX
    print("""// Generated by tools/build_air_map_data.py.
// Lakes: Natural Earth 1:10m v5.1.2, global and European supplement (public domain).
//       https://www.naturalearthdata.com/downloads/10m-physical-vectors/10m-lakes/
// Airports: OurAirports (public domain), EU, UK, Switzerland and Norway.
//           https://ourairports.com/data/""")
    print(f"// airports.csv SHA-256: {hashlib.sha256(args.airports.read_bytes()).hexdigest()}")
    print(f"// runways.csv SHA-256: {hashlib.sha256(args.runways.read_bytes()).hexdigest()}")
    print("""
#pragma once
#include <stdint.h>

// Coordinates share the fixed-point encoding in EuMapData.h.
struct EuLakeRing {
  uint16_t start, count, west, south, east, north;
};

static constexpr uint16_t EU_LAKE_POINTS[][2] = {""")
    for ring in rings:
        records = [f"{{{x},{y}}}" for x, y in ring]
        for i in range(0, len(records), 8):
            print("  " + ", ".join(records[i:i + 8]) + ",")
    print("};\n\nstatic constexpr EuLakeRing EU_LAKE_RINGS[] = {")
    offset = 0
    for ring in rings:
        record = (offset, len(ring), *bounds(ring))
        print("  {" + ", ".join(map(str, record)) + "},")
        offset += len(ring)
    print("""};

// Tier 1 is large, 2 medium and 3 small.
struct EuAirport {
  uint16_t lon, lat;
  char icao[5];
  char iata[4];
  uint8_t tier;
  uint16_t runwayLon1, runwayLat1, runwayLon2, runwayLat2;
};

static constexpr EuAirport EU_AIRPORTS[] = {""")
    for tier, _, _, code, iata, lon, lat, runway in features:
        ends = ", ".join(map(str, runway))
        print(f'  {{{lon}, {lat}, "{code}", "{iata}", {tier}, {ends}}},')
    print("};")


if __name__ == "__main__":
    main()
