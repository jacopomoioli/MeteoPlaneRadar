#!/usr/bin/env python3
"""Build AirlineData.h from the local VRS airlines.csv and Commons logos.

Install Pillow with FreeType support and CairoSVG in the host Python
environment. Pass the CSV and the directory of Commons images listed below,
then redirect stdout to AirlineData.h. Save PNG thumbnails of SVGs with the
original name plus ".png" (for example, "Finnair_Logo.svg.png").
"""

import argparse
import base64
import csv
import hashlib
from io import BytesIO
import json
from pathlib import Path
import re
import unicodedata
from urllib.parse import quote

import cairosvg
from PIL import Image, ImageDraw, ImageFont


# Each tuple lists operators sharing a brand and the corresponding Commons file.
LOGOS = (
    ("AAL", "American_Airlines_wordmark_(2013).svg"),
    ("ACA", "Air_Canada_2017.svg"),
    ("AEE", "Aegean_Airlines_Logo_2020.svg"),
    ("AFR", "Air_France_Logo.svg"),
    ("AHY", "Azerbaijan_Airlines_logo.svg"),
    ("AIC", "Air_India_2023.svg"),
    ("ANA", "All_Nippon_Airways_Logo.svg"),
    ("ASA", "Alaska_Airlines_logo_with_tagline.svg"),
    ("AUA", "Austrian_Airlines_Logo_2018.svg"),
    ("AZU", "Logo_da_Azul_Linhas_Aéreas_Brasileiras.svg"),
    ("BAW", "British_Airways.svg"),
    ("BCS DHK DHX", "DHL_Logo.svg"),
    ("BTI", "AirBaltic_Logo.svg"),
    ("CPA", "Cathay_Pacific_Ltd._logo.svg"),
    ("DAL", "Delta_logo.svg"),
    ("DLA", "Air_Dolomiti_logo.svg"),
    ("DLH GEC", "Lufthansa_Logo_2018_crane.svg"),
    ("EIN", "Aer_Lingus_2022_logo.svg"),
    ("EJU EZS EZY", "EasyJet_logo.svg"),
    ("ETD", "Etihad-airways-logo.svg"),
    ("ETH", "Ethiopian_Airlines_Logo.svg"),
    ("EVA", "Logo_EVA_Air.svg"),
    ("EWG EWL", "Eurowings_Logo.svg"),
    ("EXS", "Jet2Logo.svg"),
    ("FDB", "Fly_Dubai_logo_2010_03.svg"),
    ("FIN", "Finnair_Logo.svg"),
    ("GFA", "Gulf_Air_2018_wordmark.svg"),
    ("GIA", "Garuda_Indonesia_wordmark_logo.svg"),
    ("HVN", "Vietnam_Airlines_2015_wordmark.svg"),
    ("IBE", "Logotipo_de_Iberia.svg"),
    ("IBS", "Iberia_Express.svg"),
    ("IGO", "IndiGo_Airlines_logo.svg"),
    ("ITY", "ITA_Airways_Logo.svg"),
    ("JAL", "Japan_Airlines_Wordmark_(2011).svg"),
    ("JBU", "JetBlue_Airways_Logo.svg"),
    ("KAL", "Korean_Air_2025.svg"),
    ("KLM KLC", "KLM_logo.svg"),
    ("KNE", "Flynas_Logo.svg"),
    ("KQA", "Kenya_Airways_Logo.svg"),
    ("KZR", "Air_Astana_Logo.jpg"),
    ("LAN TAM LPE", "Latam-logo_-v_(Indigo).svg"),
    ("LDA", "Lauda_Europe_logo.svg"),
    ("LOT", "LOT_Polish_Airlines_wordmark.svg"),
    ("LVL", "Level.svg"),
    ("MAY", "Logo_Malta_Air.png"),
    ("MSR", "Egyptair-Logo-2010.svg"),
    ("OCN", "Logo_Discover_Airlines.svg"),
    ("OMA", "Oman_Air_logo.png"),
    ("PGT", "Pegasus_Airlines_logo.svg"),
    ("QFA", "Qantas_wordmark_2016.svg"),
    ("QTR", "Qatar_Airways_logo.svg"),
    ("RAM", "Logo_Royal_Air_Maroc.svg"),
    ("RBA", "Royal_Brunei_Airlines_logo.svg"),
    ("ROU", "Air_Canada_Rouge_logo.svg"),
    ("RUK RYR", "Ryanair_wordmark.svg"),
    ("RWD", "RwandAir_Logotype.png"),
    ("SAS", "Scandinavian_Airlines_logo.svg"),
    ("SIA", "Singapore_Airlines_Logo.svg"),
    ("SJX", "Starlux_wordmark.svg"),
    ("SVA", "Saudia_wordmark_logo.svg"),
    ("SWR", "Swiss_International_Air_Lines_Logo_2011.svg"),
    ("SXS", "SunExpress_Logo.svg"),
    ("TAP", "TAP-Portugal-Logo.svg"),
    ("TGW", "Scoot_logo.svg"),
    ("THA", "Thai_Airways_logo.svg"),
    ("THY", "Turkish_Airlines_logo_2019_compact.svg"),
    ("TOM", "TUI_Logo_2016.svg"),
    ("TSC", "Air_Transat_logo.svg"),
    ("TVF", "Transavia_2025_logo.svg"),
    ("UAE", "Emirates_logo.svg"),
    ("UAL", "United_Airlines_wordmark.svg"),
    ("VIR", "Virgin_Atlantic_logo_2018.svg"),
    ("VLG", "Logo_Vueling.svg"),
    ("VOE", "Volotea.svg"),
    ("WJA", "WestJetLogo2018.svg"),
    ("WMT WUK WZZ", "Wizz_Air_logo_2015.svg"),
    ("XAX", "AirAsia_X_Logo.svg"),
)

# Use a plain ICAO badge when no suitable source artwork is available.
CODE_BADGES = (
    "AYN",  # FlyArystan
    "CAL",  # China Airlines
    "CHH",  # Hainan Airlines
    "CSN",  # China Southern Airlines
    "MAS",  # Malaysia Airlines
    "MAU",  # Air Mauritius
    "RJA",  # Royal Jordanian Airlines
)

NAME_OVERRIDES = {
    "BCS": "European Air Transport Leipzig",
    "LDA": "Lauda Europe",  # LDA now belongs to the Maltese operator.
    "LPE": "LATAM Airlines Peru",
    "SWR": "Swiss International Air Lines",
    "TAM": "LATAM Airlines Brasil",
}

# Show the shared brand above its ICAO designators in the web gallery.
BRAND_NAMES = {
    "BCS": "DHL",
    "EJU": "easyJet",
    "LAN": "LATAM Airlines",
    "RUK": "Ryanair",
    "WMT": "Wizz Air",
}


def operator_names(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        names = {}
        ambiguous = set()
        for row in csv.DictReader(stream):
            code = row["ICAO"].strip().upper()
            if not re.fullmatch(r"[A-Z]{3}", code):
                continue
            name = NAME_OVERRIDES.get(code, row["Name"].strip())
            name = name.translate(str.maketrans("ŁłØøĐđ’–", "LlOoDd'-"))
            name = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode()
            name = " ".join(name.split())
            if not name:
                continue
            if code in names and names[code] != name:
                ambiguous.add(code)
            names[code] = name
        return {code: name if len(name) <= 46 else name[:43].rstrip() + "..."
                for code, name in names.items() if code not in ambiguous}


def logo_bitmap(path):
    source = path
    if path.suffix == ".svg":
        if path.is_file():
            source = BytesIO(cairosvg.svg2png(url=str(path), output_width=600))
        else:
            source = path.with_suffix(".svg.png")
    with Image.open(source) as original:
        image = original.convert("RGBA")
    bounds = image.getchannel("A").getbbox()
    if bounds is None:
        raise ValueError(f"Empty logo in {path}")
    image = image.crop(bounds)
    image.thumbnail((54, 15), Image.Resampling.LANCZOS)
    badge = Image.new("RGBA", (image.width + 4, image.height + 4), "#e8eef4")
    badge.alpha_composite(image, (2, 2))
    return badge.convert("RGB")


def code_bitmap(code):
    font = ImageFont.load_default(size=12)
    left, top, right, bottom = font.getbbox(code)
    badge = Image.new("RGB", (right - left + 6, 15), "#e8eef4")
    y = (badge.height - (bottom - top)) // 2 - top
    ImageDraw.Draw(badge).text((3 - left, y), code, font=font, fill="#192d40")
    return badge


def web_gallery(badges, names):
    columns = 8
    cell_width = max(badge.width for _, badge in badges)
    cell_height = max(badge.height for _, badge in badges)
    rows = (len(badges) + columns - 1) // columns
    sprite = Image.new("RGBA", (cell_width * columns, cell_height * rows))
    entries = []
    for index, (codes, badge) in enumerate(badges):
        x = index % columns * cell_width
        y = index // columns * cell_height
        sprite.paste(badge, (x + (cell_width - badge.width) // 2, y + (cell_height - badge.height) // 2))
        primary = codes.split()[0]
        entries.append({"name": BRAND_NAMES.get(primary, names[primary]),
                        "codes": " ".join(sorted(codes.split())), "x": x, "y": y})
    png = BytesIO()
    # A shared palette keeps the one-shot web response small.
    indexed = sprite.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    indexed.save(png, format="PNG", optimize=True)
    return {
        "width": sprite.width, "height": sprite.height,
        "cellWidth": cell_width, "cellHeight": cell_height,
        "image": "data:image/png;base64," + base64.b64encode(png.getvalue()).decode("ascii"),
        "entries": sorted(entries, key=lambda entry: entry["name"].casefold()),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("airlines", type=Path)
    parser.add_argument("logos", type=Path)
    args = parser.parse_args()

    names = operator_names(args.airlines)
    badges = LOGOS + tuple((code, None) for code in CODE_BADGES)
    logo_index = {}
    for index, (codes, _) in enumerate(badges, 1):
        for code in codes.split():
            if code in logo_index:
                raise ValueError(f"Multiple badges for operator: {code}")
            logo_index[code] = index
    if len(badges) > 255:  # AirlineOperator.logoIndex is an eight-bit, 1-based index.
        raise ValueError("Airline badge table exceeds 255 entries")
    missing = logo_index.keys() - names.keys()
    if missing:
        raise ValueError(f"Badge has no corresponding operator: {sorted(missing)}")

    print("// Generated by tools/build_airline_data.py. Do not edit by hand.")
    print("// Operator codes and names: Virtual Radar Server standing data (CC0-1.0).")
    print("// https://github.com/vradarserver/standing-data/tree/main/airlines/schema-01")
    print(f"// airlines.csv SHA-256: {hashlib.sha256(args.airlines.read_bytes()).hexdigest()}")
    print("// Logos: Wikimedia Commons (see source links below and credits in README.md).")
    print("// Plain ICAO badges mark airlines without suitable artwork.\n")
    print("#pragma once\n")

    logos = []
    gallery = []
    for codes, filename in badges:
        primary = codes.split()[0]
        symbol = f"LOGO_{primary}"
        if filename is None:
            badge = code_bitmap(primary)
            print(f"// {codes} - plain ICAO code")
        else:
            badge = logo_bitmap(args.logos / filename)
            print(f"// {codes} - https://commons.wikimedia.org/wiki/File:{quote(filename)}")
        logos.append((symbol, badge.width, badge.height))
        gallery.append((codes, badge))
        print(f"static constexpr uint16_t {symbol}[] = {{")
        pixels = [f"0x{((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3):04x}"
                  for r, g, b in badge.getdata()]
        for i in range(0, len(pixels), 12):
            print("  " + ", ".join(pixels[i:i + 12]) + ",")
        print("};\n")

    print("static constexpr AirlineLogo AIRLINE_LOGOS[] = {")
    for symbol, width, height in logos:
        print(f"  {{{symbol}, {width}, {height}}},")
    print("};\n")

    print("static constexpr AirlineOperator AIRLINE_OPERATORS[] = {")
    for code, name in sorted(names.items()):
        print(f'  {{{json.dumps(name)}, operatorKey("{code}"), {logo_index.get(code, 0)}}},')
    print("};")

    print('\n// Web gallery metadata and one PNG sprite, served directly from flash.')
    print('static constexpr char AIRLINE_WEB_GALLERY[] =')
    print('R"gallery(' + json.dumps(web_gallery(gallery, names), separators=(",", ":")) + ')gallery";')


if __name__ == "__main__":
    main()
