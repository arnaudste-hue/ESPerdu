#!/usr/bin/env python3
"""
ESPerdu OS — Offline AMOLED Map Tile Builder
============================================
Downloads OpenStreetMap / OpenTopoMap / CyclOSM tiles for a GPX track or
bounding box, applies a high-contrast AMOLED dark-mode transform, and writes
raw byte-swapped RGB565 `.bin` tiles ready to copy onto the MicroSD card:

    SD:/maps/{z}/{x}/{y}.bin   (256x256 RGB565 big-endian, 131072 bytes/tile)

Usage:
    python tile_builder.py --gpx trail.gpx --zooms 13,14,15 --out ./sd_card
    python tile_builder.py --bbox 48.05,6.80,48.12,6.90 --zooms 14,15 --style opentopo
"""

import argparse
import math
import os
import struct
import sys
import time
import urllib.request
import xml.etree.ElementTree as ET
from io import BytesIO

try:
    from PIL import Image, ImageOps, ImageEnhance
except ImportError:
    print("ERROR: Pillow is required. Install with: pip install pillow", file=sys.stderr)
    sys.exit(1)

TILE_PROVIDERS = {
    "osm": "https://tile.openstreetmap.org/{z}/{x}/{y}.png",
    "opentopo": "https://a.tile.opentopomap.org/{z}/{x}/{y}.png",
    "cyclosm": "https://a.tile-cyclosm.openstreetmap.fr/cyclosm/{z}/{x}/{y}.png",
}


def latlon_to_tile(lat: float, lon: float, zoom: int) -> tuple[int, int]:
    lat = max(-85.05112878, min(85.05112878, lat))
    n = 2 ** zoom
    x = int((lon + 180.0) / 360.0 * n)
    lat_rad = math.radians(lat)
    y = int((1.0 - math.log(math.tan(lat_rad) + 1.0 / math.cos(lat_rad)) / math.pi) / 2.0 * n)
    return x, y


def bbox_from_gpx(gpx_path: str, pad_km: float = 1.0) -> tuple[float, float, float, float]:
    tree = ET.parse(gpx_path)
    root = tree.getroot()
    lats, lons = [], []
    for elem in root.iter():
        if elem.tag.endswith("trkpt") or elem.tag.endswith("rtept"):
            lat = elem.attrib.get("lat")
            lon = elem.attrib.get("lon")
            if lat and lon:
                lats.append(float(lat))
                lons.append(float(lon))
    if not lats:
        raise ValueError(f"No trackpoints found in {gpx_path}")
    pad_lat = pad_km / 111.0
    avg_lat = (min(lats) + max(lats)) / 2.0
    pad_lon = pad_km / (111.0 * max(0.2, math.cos(math.radians(avg_lat))))
    return min(lats) - pad_lat, min(lons) - pad_lon, max(lats) + pad_lat, max(lons) + pad_lon


def apply_amoled_dark_theme(img: Image.Image) -> Image.Image:
    """
    Convert a standard daylight OSM/Topo tile into an AMOLED-optimized dark tile:
    - Deep near-black background (#080A0A) to save AMOLED current
    - Crisp muted contour lines, trails, and roads so the neon-green GPX trace pops
    """
    rgb = img.convert("RGB")
    inv = ImageOps.invert(rgb)
    # Slightly desaturate & deepen blacks for AMOLED power savings
    inv = ImageEnhance.Color(inv).enhance(0.55)
    inv = ImageEnhance.Contrast(inv).enhance(1.25)
    inv = ImageEnhance.Brightness(inv).enhance(0.68)

    # Crush very dark greys (<18) to pure AMOLED black (#000000)
    lut = [0 if i < 18 else i for i in range(256)]
    return inv.point(lut * 3)


def image_to_rgb565_swapped(img: Image.Image) -> bytes:
    """Pack 256x256 RGB image into byte-swapped RGB565 matching LV_COLOR_16_SWAP=1."""
    if img.size != (256, 256):
        img = img.resize((256, 256), Image.Resampling.BILINEAR)
    pixels = list(img.get_flattened_data() if hasattr(img, "get_flattened_data") else img.getdata())
    out = bytearray(256 * 256 * 2)
    idx = 0
    for r, g, b in pixels:
        c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        # Big-endian (byte-swapped for ESP32-S3 QSPI DMA)
        out[idx] = (c >> 8) & 0xFF
        out[idx + 1] = c & 0xFF
        idx += 2
    return bytes(out)


def write_emap_pack(path: str, tiles: list[tuple[int, int, int, bytes]]) -> None:
    """Write a single-file sorted .emap binary pack readable directly by ESPerdu OS."""
    tiles_sorted = sorted(tiles, key=lambda t: (t[0], t[1], t[2]))
    count = len(tiles_sorted)
    data_offset0 = 16 + count * 16
    with open(path, "wb") as f:
        # 16-byte header: magic="EMAP", version=1, flags=0, count, reserved=0
        f.write(struct.pack("<4sHHII", b"EMAP", 1, 0, count, 0))
        # Sorted 16-byte index entries
        for i, (z, tx, ty, _) in enumerate(tiles_sorted):
            f.write(struct.pack("<B3siiI", z, b"\x00\x00\x00", tx, ty, data_offset0 + i * 131072))
        # Raw RGB565 swapped tile payloads
        for _, _, _, raw in tiles_sorted:
            f.write(raw)


def download_tile(url: str) -> Image.Image:
    req = urllib.request.Request(
        url,
        headers={"User-Agent": "ESPerdu-TileBuilder/1.0 (+https://rcztracker.duckdns.org/esperdu/)"}
    )
    with urllib.request.urlopen(req, timeout=15) as resp:
        return Image.open(BytesIO(resp.read()))


def main() -> int:
    parser = argparse.ArgumentParser(description="ESPerdu OS Offline AMOLED Map Tile Builder")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--gpx", help="Path to GPX file to compute bounding box from")
    group.add_argument("--bbox", help="Bounding box: min_lat,min_lon,max_lat,max_lon")
    parser.add_argument("--pad-km", type=float, default=1.5, help="Padding around GPX bbox in km (default: 1.5)")
    parser.add_argument("--zooms", default="13,14,15", help="Comma-separated zoom levels (default: 13,14,15)")
    parser.add_argument("--style", choices=TILE_PROVIDERS.keys(), default="opentopo", help="Tile source")
    parser.add_argument("--out", default="./sd_card", help="Output directory (creates maps/{z}/{x}/{y}.bin)")
    parser.add_argument("--delay", type=float, default=0.25, help="Delay between HTTP requests in seconds")
    parser.add_argument("--preview", action="store_true", help="Also save dark PNG preview of first tile")
    parser.add_argument("--dry-run", action="store_true", help="Only count tiles & estimate SD size")
    args = parser.parse_args()

    if args.gpx:
        min_lat, min_lon, max_lat, max_lon = bbox_from_gpx(args.gpx, args.pad_km)
    else:
        parts = [float(x.strip()) for x in args.bbox.split(",")]
        if len(parts) != 4:
            print("ERROR: --bbox must be min_lat,min_lon,max_lat,max_lon", file=sys.stderr)
            return 1
        min_lat, min_lon, max_lat, max_lon = parts

    zooms = [int(z.strip()) for z in args.zooms.split(",") if z.strip()]
    tile_jobs = []
    for z in zooms:
        x0, y1 = latlon_to_tile(min_lat, min_lon, z)
        x1, y0 = latlon_to_tile(max_lat, max_lon, z)
        for tx in range(min(x0, x1), max(x0, x1) + 1):
            for ty in range(min(y0, y1), max(y0, y1) + 1):
                tile_jobs.append((z, tx, ty))

    est_mb = (len(tile_jobs) * 131072) / (1024 * 1024)
    print(f"BBox   : ({min_lat:.4f}, {min_lon:.4f}) -> ({max_lat:.4f}, {max_lon:.4f})")
    print(f"Style  : {args.style} | Zooms: {zooms}")
    print(f"Tiles  : {len(tile_jobs)} (~{est_mb:.1f} MB on MicroSD)")

    if args.dry_run:
        return 0

    url_tpl = TILE_PROVIDERS[args.style]
    preview_saved = False
    ok_count = 0

    for i, (z, tx, ty) in enumerate(tile_jobs, 1):
        out_dir = os.path.join(args.out, "maps", str(z), str(tx))
        out_path = os.path.join(out_dir, f"{ty}.bin")
        if os.path.exists(out_path):
            ok_count += 1
            continue

        os.makedirs(out_dir, exist_ok=True)
        url = url_tpl.format(z=z, x=tx, y=ty)
        try:
            img = download_tile(url)
            dark = apply_amoled_dark_theme(img)
            raw = image_to_rgb565_swapped(dark)
            with open(out_path, "wb") as f:
                f.write(raw)
            if args.preview and not preview_saved:
                dark.save(os.path.join(args.out, "preview_dark_tile.png"))
                preview_saved = True
            ok_count += 1
            print(f"[{i}/{len(tile_jobs)}] Saved {out_path}")
        except Exception as exc:
            print(f"[{i}/{len(tile_jobs)}] WARN failed {url}: {exc}", file=sys.stderr)
        time.sleep(args.delay)

    print(f"Done: {ok_count}/{len(tile_jobs)} tiles ready in {os.path.join(args.out, 'maps')}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
