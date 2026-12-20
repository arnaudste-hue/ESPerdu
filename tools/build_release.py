#!/usr/bin/env python3
"""
ESPerdu OS — Release & OTA Publisher (GitHub Releases + Web Flasher + latest.json)
==================================================================================
Collects compiled binaries for all 5 PlatformIO environments and updates:
  1. release/<version>/*.bin + SHA256SUMS.txt
  2. web/firmware/<env>/{bootloader,partitions,firmware}.bin + latest.json
  3. deploy_esperdu/web/firmware/ (exact mirror for rcztracker.duckdns.org/esperdu/)

Usage:
    python tools/build_release.py --version 1.0.0-rc1
"""

import argparse
import hashlib
import json
import os
import shutil
import sys

TARGETS = [
    ("esperdu_slim",      "Version A · Slim HFR"),
    ("esperdu_slim_demo", "Mode Demo (Carte Nue)"),
    ("esperdu_enduro",    "Version B · Enduro Armor"),
    ("esperdu_ultraraid", "Version C · Ultra-Raid LoRa"),
    ("esperdu_round",     "Version D · Top-Cap Round 1.75\""),
]

BASE_PUBLIC_URL = "https://rcztracker.duckdns.org/esperdu/firmware"


def sha256_file(path: str) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description="Package ESPerdu firmware binaries for release & OTA")
    parser.add_argument("--version", default="1.0.0-rc1", help="Release version string (e.g. 1.0.0-rc1)")
    parser.add_argument("--out", default="release", help="Base release output directory")
    args = parser.parse_args()

    ver = args.version.lstrip("v")
    repo_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    build_root = os.path.join(repo_root, "firmware", ".pio", "build")
    rel_dir = os.path.join(repo_root, args.out, f"v{ver}")
    web_fw_dir = os.path.join(repo_root, "web", "firmware")
    os.makedirs(rel_dir, exist_ok=True)
    os.makedirs(web_fw_dir, exist_ok=True)

    checksums = []
    latest_manifest = {
        "version": ver,
        "notes": "ESPerdu OS — Garage Multi-Velos, Alerte Chute/ICE, TBT, Kiroule ESP-NOW/LoRa, OTA Wi-Fi & SD.",
        "targets": {},
    }
    packaged = 0

    for env, label in TARGETS:
        bdir = os.path.join(build_root, env)
        fw_src = os.path.join(bdir, "firmware.bin")
        if not os.path.exists(fw_src):
            print(f"WARN: Missing {fw_src} (run pio run -e {env} first)", file=sys.stderr)
            continue

        # 1. Release archive copy
        fw_name = f"{env}_v{ver}.bin"
        fw_dst = os.path.join(rel_dir, fw_name)
        shutil.copy2(fw_src, fw_dst)
        size_bytes = os.path.getsize(fw_dst)
        digest = sha256_file(fw_dst)
        checksums.append(f"{digest}  {fw_name}")

        # 2. Web Flasher & Online OTA copy
        vdir = os.path.join(web_fw_dir, env)
        os.makedirs(vdir, exist_ok=True)
        for fn in ("bootloader.bin", "partitions.bin", "firmware.bin"):
            src = os.path.join(bdir, fn)
            if os.path.exists(src):
                shutil.copy2(src, os.path.join(vdir, fn))

        latest_manifest["targets"][env] = {
            "label": label,
            "url": f"{BASE_PUBLIC_URL}/{env}/firmware.bin",
            "size": size_bytes,
            "sha256": digest,
        }
        packaged += 1
        print(f"Packaged {fw_name:<36} ({size_bytes / 1024.0:7.1f} KB)  sha256={digest[:12]}...")

    if packaged == 0:
        print("ERROR: No compiled binaries found.", file=sys.stderr)
        return 1

    with open(os.path.join(rel_dir, "SHA256SUMS.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(checksums) + "\n")

    latest_path = os.path.join(web_fw_dir, "latest.json")
    with open(latest_path, "w", encoding="utf-8") as f:
        json.dump(latest_manifest, f, indent=2)

    # 3. Mirror web/firmware/ & web/install.html -> deploy_esperdu/web/
    deploy_fw = os.path.join(repo_root, "deploy_esperdu", "web", "firmware")
    if os.path.exists(deploy_fw):
        shutil.rmtree(deploy_fw)
    shutil.copytree(web_fw_dir, deploy_fw)
    shutil.copy2(
        os.path.join(repo_root, "web", "install.html"),
        os.path.join(repo_root, "deploy_esperdu", "web", "install.html"),
    )

    print(f"\nRelease + OTA manifest ready ({packaged}/{len(TARGETS)} targets):")
    print(f"  - {rel_dir}")
    print(f"  - {latest_path}")
    print(f"  - Mirrored to deploy_esperdu/web/firmware/")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
