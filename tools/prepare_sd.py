#!/usr/bin/env python3
"""
ESPerdu OS — MicroSD Card Starter Pack Builder
==============================================
Prepares a clean FAT32 MicroSD directory structure with default /config.json,
sample GPX track, and empty /maps & /tracks folders.

Usage:
    python tools/prepare_sd.py --out E:/
    python tools/prepare_sd.py --out ./sd_card --callsign HFR-ARNO --hr-max 188
"""

import argparse
import json
import os
import shutil


def main() -> int:
    parser = argparse.ArgumentParser(description="Prepare a ready-to-use ESPerdu MicroSD card")
    parser.add_argument("--out", required=True, help="Target SD card root or local staging folder")
    parser.add_argument("--callsign", default="HFR-RIDER", help="Rider callsign (LoRa/Kiroule)")
    parser.add_argument("--hr-max", type=int, default=190, help="Max heart rate (BPM) for 5-zone calculation")
    parser.add_argument("--wifi-ssid", default="ESPerdu-Sync", help="Wi-Fi Sync AP SSID")
    parser.add_argument("--wifi-pass", default="esperdu2026", help="Wi-Fi Sync AP password (>= 8 chars)")
    args = parser.parse_args()

    for sub in ("gpx", "tracks", "maps"):
        os.makedirs(os.path.join(args.out, sub), exist_ok=True)

    cfg = {
        "rider_callsign": args.callsign[:15],
        "hr_max_bpm": args.hr_max,
        "hr_alert_bpm": int(args.hr_max * 0.92),
        "brightness": 215,
        "auto_brightness": True,
        "buzzer_enabled": True,
        "crash_detect_enabled": True,
        "heading_up_map": True,
        "default_zoom": 15,
        "power_profile": 1,
        "auto_sleep_s": 0,
        "wifi_ssid": args.wifi_ssid,
        "wifi_pass": args.wifi_pass,
        "default_gpx": "/gpx/bois_du_cerf_demo.gpx",
        "ebike_provider": "auto",
        "tz_offset_hours": 1,
    }

    cfg_path = os.path.join(args.out, "config.json")
    with open(cfg_path, "w", encoding="utf-8") as f:
        json.dump(cfg, f, indent=2)

    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    sample_gpx = os.path.join(repo_root, "examples", "bois_du_cerf_demo.gpx")
    if os.path.exists(sample_gpx):
        shutil.copy2(sample_gpx, os.path.join(args.out, "gpx", "bois_du_cerf_demo.gpx"))

    print(f"ESPerdu MicroSD starter pack created at: {os.path.abspath(args.out)}")
    print("  - /config.json")
    print("  - /gpx/bois_du_cerf_demo.gpx")
    print("  - /maps/   (populate with tools/tile_builder.py)")
    print("  - /tracks/ (recorded rides will appear here)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
