#!/usr/bin/env python3
"""
ESPerdu OS — GPX Track Validator & Stats Inspector
==================================================
Checks compatibility of Trailforks / Pinkbike / Komoot / Strava GPX exports
with ESPerdu's embedded parser and computes exact distance & hysteresis D+/D-.
"""

import argparse
import math
import os
import sys
import xml.etree.ElementTree as ET


def haversine_m(lat1: float, lon1: float, lat2: float, lon2: float) -> float:
    r = 6371000.0
    dlat = math.radians(lat2 - lat1)
    dlon = math.radians(lon2 - lon1)
    a = (math.sin(dlat / 2) ** 2 +
         math.cos(math.radians(lat1)) * math.cos(math.radians(lat2)) * math.sin(dlon / 2) ** 2)
    return 2 * r * math.atan2(math.sqrt(a), math.sqrt(1 - a))


def validate_gpx(path: str) -> int:
    if not os.path.exists(path):
        print(f"ERROR: File not found: {path}", file=sys.stderr)
        return 1

    size_kb = os.path.getsize(path) / 1024.0
    tree = ET.parse(path)
    root = tree.getroot()

    name = os.path.basename(path)
    pts = []
    missing_ele = 0

    for elem in root.iter():
        if elem.tag.endswith("name") and elem.text and name == os.path.basename(path):
            name = elem.text.strip()
        elif elem.tag.endswith("trkpt"):
            lat = float(elem.attrib["lat"])
            lon = float(elem.attrib["lon"])
            ele = None
            for child in elem:
                if child.tag.endswith("ele") and child.text:
                    ele = float(child.text.strip())
                    break
            if ele is None:
                missing_ele += 1
                ele = 0.0
            pts.append((lat, lon, ele))

    if len(pts) < 2:
        print("FAIL: Less than 2 <trkpt> elements found.", file=sys.stderr)
        return 2

    # Decimate at 4m exactly like ESPerdu firmware
    decimated = [pts[0]]
    for p in pts[1:]:
        if haversine_m(decimated[-1][0], decimated[-1][1], p[0], p[1]) >= 4.0:
            decimated.append(p)

    dist_m = 0.0
    dplus = 0.0
    dminus = 0.0
    ref_ele = decimated[0][2]
    eles = [p[2] for p in decimated]

    for i in range(1, len(decimated)):
        dist_m += haversine_m(decimated[i - 1][0], decimated[i - 1][1],
                              decimated[i][0], decimated[i][1])
        de = decimated[i][2] - ref_ele
        if de >= 2.5:
            dplus += de
            ref_ele = decimated[i][2]
        elif de <= -2.5:
            dminus += -de
            ref_ele = decimated[i][2]

    psram_kb = (len(decimated) * 24) / 1024.0

    print(f"=== ESPerdu GPX Report: {name} ===")
    print(f"File size       : {size_kb:.1f} KB")
    print(f"Raw points      : {len(pts)}")
    print(f"Decimated (4m)  : {len(decimated)} pts (~{psram_kb:.1f} KB PSRAM)")
    print(f"Distance        : {dist_m / 1000.0:.2f} km")
    print(f"Elevation gain  : D+ {dplus:.0f} m | D- {dminus:.0f} m")
    print(f"Altitude range  : {min(eles):.0f} m .. {max(eles):.0f} m")
    if missing_ele:
        print(f"WARNING         : {missing_ele} trackpoints had no <ele> tag!")
    if size_kb > 2048:
        print("WARNING         : File exceeds 2 MB firmware loader cap; simplify GPX first.")
        return 1
    print("STATUS          : OK — Ready for ESPerdu SD:/gpx/")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Validate GPX files for ESPerdu OS")
    parser.add_argument("gpx", help="Path to .gpx file")
    args = parser.parse_args()
    return validate_gpx(args.gpx)


if __name__ == "__main__":
    raise SystemExit(main())
