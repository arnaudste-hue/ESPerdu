#!/usr/bin/env python3
"""Automated unit tests for ESPerdu companion tools (tile_builder & gpx_validator)."""

import os
import sys
import unittest
from PIL import Image

sys.path.insert(0, os.path.dirname(__file__))
import tile_builder
import gpx_validator


class TestESPerduTools(unittest.TestCase):
    def test_latlon_to_tile_vosges(self):
        # Vosges trailhead (48.0793, 6.8453) at zoom 15
        x, y = tile_builder.latlon_to_tile(48.0793, 6.8453, 15)
        self.assertEqual(x, 17007)
        self.assertEqual(y, 11379)

    def test_amoled_dark_transform_and_rgb565_size(self):
        # White daylight background should invert to near-black AMOLED pixels
        white = Image.new("RGB", (256, 256), (255, 255, 255))
        dark = tile_builder.apply_amoled_dark_theme(white)
        self.assertEqual(dark.getpixel((128, 128)), (0, 0, 0))

        raw = tile_builder.image_to_rgb565_swapped(dark)
        self.assertEqual(len(raw), 256 * 256 * 2)
        self.assertEqual(raw[:4], b"\x00\x00\x00\x00")

    def test_rgb565_red_big_endian_packing(self):
        # Pure red (255, 0, 0) -> RGB565 = 0xF800 -> big-endian bytes 0xF8, 0x00
        red = Image.new("RGB", (256, 256), (255, 0, 0))
        raw = tile_builder.image_to_rgb565_swapped(red)
        self.assertEqual(raw[0], 0xF8)
        self.assertEqual(raw[1], 0x00)

    def test_haversine_known_distance(self):
        # 1 degree of latitude is ~111.195 km
        d = gpx_validator.haversine_m(48.0, 6.8, 49.0, 6.8)
        self.assertAlmostEqual(d, 111195.0, delta=250.0)

    def test_sample_gpx_validation(self):
        sample = os.path.join(os.path.dirname(__file__), "..", "examples", "bois_du_cerf_demo.gpx")
        rc = gpx_validator.validate_gpx(sample)
        self.assertEqual(rc, 0)

    def test_prepare_sd_starter_pack(self):
        import json, subprocess, tempfile
        with tempfile.TemporaryDirectory() as tmp:
            script = os.path.join(os.path.dirname(__file__), "prepare_sd.py")
            res = subprocess.run(
                [sys.executable, script, "--out", tmp, "--callsign", "TEST-MTB", "--hr-max", "185"],
                capture_output=True, text=True, check=True
            )
            self.assertIn("starter pack created", res.stdout)
            cfg_path = os.path.join(tmp, "config.json")
            self.assertTrue(os.path.exists(cfg_path))
            with open(cfg_path, encoding="utf-8") as f:
                cfg = json.load(f)
            self.assertEqual(cfg["rider_callsign"], "TEST-MTB")
            self.assertEqual(cfg["hr_max_bpm"], 185)
            self.assertTrue(os.path.exists(os.path.join(tmp, "gpx", "bois_du_cerf_demo.gpx")))
            self.assertTrue(os.path.isdir(os.path.join(tmp, "maps")))
            self.assertTrue(os.path.isdir(os.path.join(tmp, "tracks")))

    def test_emap_binary_pack_format(self):
        import struct, tempfile
        fake_tile = b"\x00\x00" * (256 * 256)
        with tempfile.TemporaryDirectory() as tmp:
            p = os.path.join(tmp, "test.emap")
            tile_builder.write_emap_pack(p, [(15, 17008, 11379, fake_tile), (15, 17007, 11379, fake_tile)])
            with open(p, "rb") as f:
                data = f.read()
            magic, ver, flags, count, _ = struct.unpack("<4sHHII", data[:16])
            self.assertEqual(magic, b"EMAP")
            self.assertEqual(ver, 1)
            self.assertEqual(count, 2)
            # Verify sorted order (17007 before 17008)
            z0, _, x0, y0, off0 = struct.unpack("<B3siiI", data[16:32])
            self.assertEqual((z0, x0, y0, off0), (15, 17007, 11379, 48))
            self.assertEqual(len(data), 16 + 2 * 16 + 2 * 131072)


if __name__ == "__main__":
    unittest.main(verbosity=2)
