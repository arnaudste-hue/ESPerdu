#!/usr/bin/env python3
"""
ESPerdu OS — GPX Track Validator, Waypoint & ClimbPro Inspector
===============================================================
Checks compatibility of Trailforks / Pinkbike / Komoot / Strava GPX exports
with ESPerdu's embedded parser, extracts <wpt> POIs, detects ClimbPro climbs,
and computes exact distance & hysteresis D+/D-.
"""

import argparse
import math
import os
import sys
import xml.etree.ElementTree as ET
from typing import Any


def haversine_m(lat1: float, lon1: float, lat2: float, lon2: float) -> float:
    r = 6371000.0
    dlat = math.radians(lat2 - lat1)
    dlon = math.radians(lon2 - lon1)
    a = (math.sin(dlat / 2) ** 2 +
         math.cos(math.radians(lat1)) * math.cos(math.radians(lat2)) * math.sin(dlon / 2) ** 2)
    return 2 * r * math.atan2(math.sqrt(a), math.sqrt(1 - a))


def detect_climbs(
    pts: list[tuple[float, float, float]],
    min_length_m: float = 300.0,
    min_gain_m: float = 25.0,
    min_avg_grade_pct: float = 3.0,
    max_drop_m: float = 20.0,
) -> list[dict[str, Any]]:
    """
    Detect sustained climbs (ClimbPro-style) from a sequence of (lat, lon, ele) points.

    Returns a list of dicts with:
      index, start_idx, end_idx, start_dist_m, end_dist_m,
      length_m, gain_m, avg_grade_pct, start_ele_m, peak_ele_m
    """
    if len(pts) < 2:
        return []

    cum_d = [0.0]
    for i in range(1, len(pts)):
        cum_d.append(cum_d[-1] + haversine_m(pts[i - 1][0], pts[i - 1][1], pts[i][0], pts[i][1]))

    climbs: list[dict[str, Any]] = []
    start_idx = 0
    peak_idx = 0
    peak_ele = pts[0][2]
    low_ele = pts[0][2]
    low_idx = 0

    def maybe_record(s_idx: int, p_idx: int) -> None:
        if p_idx <= s_idx:
            return
        length_m = cum_d[p_idx] - cum_d[s_idx]
        gain_m = pts[p_idx][2] - pts[s_idx][2]
        if length_m <= 0.0:
            return
        avg_grade = (gain_m / length_m) * 100.0
        if length_m >= min_length_m and gain_m >= min_gain_m and avg_grade >= min_avg_grade_pct:
            climbs.append({
                "index": len(climbs) + 1,
                "start_idx": s_idx,
                "end_idx": p_idx,
                "start_dist_m": round(cum_d[s_idx], 1),
                "end_dist_m": round(cum_d[p_idx], 1),
                "length_m": round(length_m, 1),
                "gain_m": round(gain_m, 1),
                "avg_grade_pct": round(avg_grade, 1),
                "start_ele_m": round(pts[s_idx][2], 1),
                "peak_ele_m": round(pts[p_idx][2], 1),
            })

    for i in range(1, len(pts)):
        ele = pts[i][2]
        if ele < low_ele:
            low_ele = ele
            low_idx = i

        if ele > peak_ele:
            # If we hadn't started climbing meaningfully yet, anchor start at the lowest point seen
            if peak_idx == start_idx and low_idx > start_idx:
                start_idx = low_idx
            peak_ele = ele
            peak_idx = i
        elif (peak_ele - ele) >= max_drop_m:
            # Significant descent after a peak -> finalize candidate climb
            maybe_record(start_idx, peak_idx)
            start_idx = i
            peak_idx = i
            peak_ele = ele
            low_idx = i
            low_ele = ele

    # Finalize any trailing climb at the end of the track
    maybe_record(start_idx, peak_idx)
    return climbs


def analyze_gpx_xml(xml_text: str, default_name: str = "trace.gpx", size_kb: float | None = None) -> dict[str, Any]:
    """Parse GPX XML text and return full ESPerdu compatibility stats, waypoints, and climbs."""
    root = ET.fromstring(xml_text)

    name = default_name
    for trk in root.iter():
        if trk.tag.endswith("trk") or trk.tag.endswith("rte"):
            for child in trk:
                if child.tag.endswith("name") and child.text and child.text.strip():
                    name = child.text.strip()
                    break
            if name != default_name:
                break

    pts: list[tuple[float, float, float]] = []
    waypoints: list[dict[str, Any]] = []
    missing_ele = 0

    for elem in root.iter():
        tag = elem.tag
        if tag.endswith("wpt"):
            lat_s = elem.attrib.get("lat")
            lon_s = elem.attrib.get("lon")
            if lat_s is not None and lon_s is not None:
                wpt: dict[str, Any] = {
                    "lat": float(lat_s),
                    "lon": float(lon_s),
                    "name": "",
                    "sym": "",
                    "type": "",
                    "ele": None,
                }
                for child in elem:
                    if child.tag.endswith("name") and child.text:
                        wpt["name"] = child.text.strip()
                    elif child.tag.endswith("sym") and child.text:
                        wpt["sym"] = child.text.strip()
                    elif child.tag.endswith("type") and child.text:
                        wpt["type"] = child.text.strip()
                    elif child.tag.endswith("ele") and child.text:
                        try:
                            wpt["ele"] = float(child.text.strip())
                        except ValueError:
                            pass
                waypoints.append(wpt)
        elif tag.endswith("trkpt") or tag.endswith("rtept"):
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
        raise ValueError("Less than 2 <trkpt>/<rtept> elements found.")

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
    climbs = detect_climbs(decimated)

    return {
        "name": name,
        "size_kb": size_kb if size_kb is not None else len(xml_text.encode("utf-8")) / 1024.0,
        "raw_points": len(pts),
        "decimated_points": len(decimated),
        "psram_kb": psram_kb,
        "distance_m": dist_m,
        "dplus_m": dplus,
        "dminus_m": dminus,
        "min_ele_m": min(eles),
        "max_ele_m": max(eles),
        "missing_ele": missing_ele,
        "waypoints": waypoints,
        "waypoint_count": len(waypoints),
        "climbs": climbs,
    }


def analyze_gpx(path: str) -> dict[str, Any]:
    """Load and analyze a GPX file from disk."""
    size_kb = os.path.getsize(path) / 1024.0
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        xml_text = f.read()
    return analyze_gpx_xml(xml_text, default_name=os.path.basename(path), size_kb=size_kb)


def format_report(info: dict[str, Any]) -> str:
    """Format an analysis dict into a human-readable ESPerdu GPX report."""
    lines = [
        f"=== ESPerdu GPX Report: {info['name']} ===",
        f"File size       : {info['size_kb']:.1f} KB",
        f"Raw points      : {info['raw_points']}",
        f"Decimated (4m)  : {info['decimated_points']} pts (~{info['psram_kb']:.1f} KB PSRAM)",
        f"Distance        : {info['distance_m'] / 1000.0:.2f} km",
        f"Elevation gain  : D+ {info['dplus_m']:.0f} m | D- {info['dminus_m']:.0f} m",
        f"Altitude range  : {info['min_ele_m']:.0f} m .. {info['max_ele_m']:.0f} m",
        f"Waypoints (<wpt>): {info['waypoint_count']}",
        f"Climbs detected : {len(info['climbs'])}",
    ]
    for c in info["climbs"]:
        lines.append(
            f"  Climb #{c['index']}      : {c['length_m'] / 1000.0:.2f} km | "
            f"D+ {c['gain_m']:.0f} m | moy {c['avg_grade_pct']:.1f}% "
            f"({c['start_ele_m']:.0f}m -> {c['peak_ele_m']:.0f}m)"
        )
    if info["missing_ele"]:
        lines.append(f"WARNING         : {info['missing_ele']} trackpoints had no <ele> tag!")
    if info["size_kb"] > 2048:
        lines.append("WARNING         : File exceeds 2 MB firmware loader cap; simplify GPX first.")
    else:
        lines.append("STATUS          : OK — Ready for ESPerdu SD:/gpx/")
    return "\n".join(lines)


def validate_gpx(path: str) -> int:
    if not os.path.exists(path):
        print(f"ERROR: File not found: {path}", file=sys.stderr)
        return 1

    try:
        info = analyze_gpx(path)
    except ValueError as exc:
        print(f"FAIL: {exc}", file=sys.stderr)
        return 2
    except ET.ParseError as exc:
        print(f"FAIL: Invalid GPX XML: {exc}", file=sys.stderr)
        return 2

    print(format_report(info))
    if info["size_kb"] > 2048:
        return 1
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Validate GPX files for ESPerdu OS")
    parser.add_argument("gpx", help="Path to .gpx file")
    args = parser.parse_args()
    return validate_gpx(args.gpx)


if __name__ == "__main__":
    raise SystemExit(main())
