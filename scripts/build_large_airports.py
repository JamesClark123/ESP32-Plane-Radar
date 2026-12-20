#!/usr/bin/env python3
"""Build the airport + runway dataset from OurAirports.

Keeps large and medium airports in the United States (see AIRPORT_TYPES and
COUNTRIES). The output keeps its historical large_airports file names.
"""

from __future__ import annotations

import csv
import io
import re
import unicodedata
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT_H = ROOT / "include" / "data" / "large_airports.h"
OUT_CPP = ROOT / "src" / "data" / "large_airports_data.cpp"

AIRPORTS_URL = (
    "https://raw.githubusercontent.com/davidmegginson/ourairports-data/main/"
    "airports.csv"
)
RUNWAYS_URL = (
    "https://raw.githubusercontent.com/davidmegginson/ourairports-data/main/"
    "runways.csv"
)

# Airports kept in the catalog and runway overlay: OurAirports' large and
# medium airports, US only (iso_country "US", which excludes the territories:
# PR, GU, VI, MP, AS and UM have their own codes). "medium_airport" is a size
# class, not a service level: it includes military bases and other fields
# without scheduled passenger service, which still generate ADS-B traffic.
AIRPORT_TYPES = {"large_airport", "medium_airport"}
COUNTRIES = {"US"}


def fetch_csv(url: str) -> list[dict[str, str]]:
    with urllib.request.urlopen(url, timeout=60) as resp:
        text = resp.read().decode("utf-8")
    return list(csv.DictReader(io.StringIO(text)))


def coord_e7(s: str | None) -> int | None:
    if not s or not s.strip():
        return None
    return int(round(float(s) * 1e7))


def is_h_designator(s: str) -> bool:
    if not s or s[0] != "H":
        return False
    rest = s[1:]
    if not rest:
        return True
    if rest[0] in "-_":
        return True
    return rest.isdigit()


def is_helipad(row: dict[str, str]) -> bool:
    le = (row.get("le_ident") or "").strip().upper()
    he = (row.get("he_ident") or "").strip().upper()
    if not is_h_designator(le) and not is_h_designator(he):
        return False
    try:
        length_ft = int(row.get("length_ft") or 0)
    except ValueError:
        length_ft = 0
    if is_h_designator(le) and is_h_designator(he):
        return True
    return length_ft < 2500


NAME_MAX_LEN = 26

NAME_SUFFIXES = (
    " international airport",
    " regional airport",
    " airport",
    " airfield",
    " air base",
)

# Unicode dashes become "-" and other separators a space before ASCII folding,
# so "Aguenar – Hadj Bey Akhamok" doesn't fold to a double space and
# "Soummam–Abane Ramdane" doesn't fold to joined words.
DASH_CHARS = "\u2010\u2011\u2012\u2013\u2014\u2015\u2212"
SEPARATOR_CHARS = "\u00a0\u2009\u200a\u202f\u00b7\u2022\u2027"


def fold_to_ascii(raw: str) -> str:
    """ASCII-fold a name, keeping dashes and word breaks, single-spaced."""
    name = re.sub(f"[{DASH_CHARS}]", "-", raw or "")
    name = re.sub(f"[{SEPARATOR_CHARS}]", " ", name)
    name = unicodedata.normalize("NFKD", name)
    name = name.encode("ascii", "ignore").decode("ascii")
    return re.sub(r"\s+", " ", name).strip()


def drop_suffix(name: str) -> str:
    lowered = name.lower()
    for suffix in NAME_SUFFIXES:
        if lowered.endswith(suffix):
            return name[: len(name) - len(suffix)].rstrip(" ,-")
    return name


def drop_unbalanced_paren(name: str) -> str:
    """Remove a trailing "(..." segment whose closing parenthesis was cut off."""
    if name.count("(") <= name.count(")"):
        return name
    return name[: name.rindex("(")].rstrip(" ,-")


# Words that say nothing on their own once a truncation leaves them last
# ("Rhodes International Airport Diagoras" -> "Rhodes", not "Rhodes
# International").
DANGLING_WORDS = {
    "international", "intl", "airport", "regional", "air",
    # Connectors stranded by the cut ("Tenerife Norte-Ciudad de").
    "de", "da", "do", "del", "la", "of", "the", "and", "bin", "y", "e",
}


def drop_dangling_words(name: str) -> str:
    """Pop dangling last words, stripping separators before each check.

    Words break at " ", "/" and "-" as in truncate_on_word, so a cut that ends
    on a separator ("Podgorica Airport /") still exposes the word before it.
    """
    while True:
        name = name.rstrip(" ,-/")
        brk = max(name.rfind(" "), name.rfind("/"), name.rfind("-"))
        if brk <= 0 or name[brk + 1 :].lower() not in DANGLING_WORDS:
            return name
        name = name[:brk]


def truncate_on_word(name: str, max_len: int) -> str:
    """Cut to <= max_len on a word boundary (a single long word is hard-cut)."""
    if len(name) <= max_len:
        return name
    cut = name[: max_len + 1]
    # A word may also end at "/" or "-" ("Sao Paulo/Guarulhos-Govern...").
    brk = max(cut.rfind(" "), cut.rfind("/"), cut.rfind("-"))
    cut = cut[:brk] if brk > 0 else name[:max_len]
    return drop_dangling_words(drop_unbalanced_paren(cut.rstrip(" ,-")))


def short_ascii_name(raw: str) -> str:
    """Display name: ASCII-folded, common suffixes dropped, <= NAME_MAX_LEN."""
    name = drop_suffix(fold_to_ascii(raw))
    name = truncate_on_word(name, NAME_MAX_LEN)
    return name.replace("\\", " ").replace('"', "'")


def build_dataset() -> tuple[
    list[tuple[str, str, int, int]],
    list[tuple[int, int, int, int, int, int]],
]:
    airports = fetch_csv(AIRPORTS_URL)
    runways = fetch_csv(RUNWAYS_URL)

    large_idents: dict[str, tuple[str, int, int]] = {}
    for a in airports:
        if a.get("type") not in AIRPORT_TYPES:
            continue
        if a.get("iso_country") not in COUNTRIES:
            continue
        ident = (a.get("ident") or "").strip()
        if len(ident) != 4:
            continue
        lat = coord_e7(a.get("latitude_deg"))
        lon = coord_e7(a.get("longitude_deg"))
        if lat is None or lon is None:
            continue
        large_idents[ident] = (short_ascii_name(a.get("name") or ""), lat, lon)

    airport_rows = sorted(
        (ident, name, lat, lon)
        for ident, (name, lat, lon) in large_idents.items()
    )
    airport_index = {
        ident: idx for idx, (ident, _, _, _) in enumerate(airport_rows)
    }

    segments: list[tuple[int, int, int, int, int, int]] = []
    for r in runways:
        if r.get("closed") == "1":
            continue
        airport = (r.get("airport_ident") or "").strip()
        if airport not in airport_index:
            continue
        if is_helipad(r):
            continue
        try:
            length_ft = int(r.get("length_ft") or 0)
        except ValueError:
            continue
        if length_ft <= 0:
            continue
        le_lat = coord_e7(r.get("le_latitude_deg"))
        le_lon = coord_e7(r.get("le_longitude_deg"))
        he_lat = coord_e7(r.get("he_latitude_deg"))
        he_lon = coord_e7(r.get("he_longitude_deg"))
        if None in (le_lat, le_lon, he_lat, he_lon):
            continue
        length_m = int(round(length_ft * 0.3048))
        segments.append(
            (
                airport_index[airport],
                le_lat,
                le_lon,
                he_lat,
                he_lon,
                length_m,
            )
        )

    segments.sort(key=lambda row: (row[0], -row[5]))
    return airport_rows, segments


def render_header(airport_count: int, segment_count: int) -> str:
    return "\n".join(
        [
            "// Generated by scripts/build_large_airports.py — do not edit.",
            "#pragma once",
            "",
            "#include <cstddef>",
            "#include <cstdint>",
            "",
            "namespace data::large_airports {",
            "",
            "struct Airport {",
            "  char ident[5];",
            "  /** Short display name (ASCII, may be empty). */",
            "  char name[27];",
            "  int32_t lat_e7;",
            "  int32_t lon_e7;",
            "};",
            "",
            "struct Runway {",
            "  uint16_t airport_idx;",
            "  int32_t le_lat_e7;",
            "  int32_t le_lon_e7;",
            "  int32_t he_lat_e7;",
            "  int32_t he_lon_e7;",
            "  uint16_t length_m;",
            "};",
            "",
            f"constexpr size_t kAirportCount = {airport_count};",
            f"constexpr size_t kRunwayCount = {segment_count};",
            "",
            "extern const Airport kAirports[];",
            "extern const Runway kRunways[];",
            "",
            "}  // namespace data::large_airports",
            "",
        ]
    )


def render_cpp(
    airport_rows: list[tuple[str, str, int, int]],
    segments: list[tuple[int, int, int, int, int, int]],
) -> str:
    lines = [
        "// Generated by scripts/build_large_airports.py — do not edit.",
        '#include "data/large_airports.h"',
        "",
        "namespace data::large_airports {",
        "",
        "const Airport kAirports[] = {",
    ]
    for ident, name, lat, lon in airport_rows:
        lines.append(f'  {{"{ident}", "{name}", {lat}, {lon}}},')
    lines += [
        "};",
        "",
        "const Runway kRunways[] = {",
    ]
    for airport_idx, le_lat, le_lon, he_lat, he_lon, length_m in segments:
        lines.append(
            f"  {{{airport_idx}, {le_lat}, {le_lon}, {he_lat}, {he_lon}, {length_m}}},"
        )
    lines += [
        "};",
        "",
        "}  // namespace data::large_airports",
        "",
    ]
    return "\n".join(lines)


def main() -> int:
    airport_rows, segments = build_dataset()
    header = render_header(len(airport_rows), len(segments))
    cpp = render_cpp(airport_rows, segments)

    OUT_H.parent.mkdir(parents=True, exist_ok=True)
    OUT_CPP.parent.mkdir(parents=True, exist_ok=True)
    OUT_H.write_text(header, encoding="utf-8")
    OUT_CPP.write_text(cpp, encoding="utf-8")
    print(
        f"wrote {OUT_H.name} + {OUT_CPP.name} "
        f"({len(segments)} segments, {len(airport_rows)} airports)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
