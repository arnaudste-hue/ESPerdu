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
        info = gpx_validator.analyze_gpx(sample)
        self.assertEqual(info["waypoint_count"], 0)
        self.assertEqual(len(info["climbs"]), 1)
        climb = info["climbs"][0]
        self.assertGreater(climb["length_m"], 500.0)
        self.assertAlmostEqual(climb["gain_m"], 253.0, delta=2.0)
        self.assertGreater(climb["avg_grade_pct"], 5.0)

    def test_gpx_waypoints_and_multi_climbs(self):
        # Synthetic GPX with 2 <wpt> POIs before <trk> and 2 distinct climbs separated by descent
        pts_xml = []
        lat = 48.0000
        # Climb 1: 0 -> 500m (~550m horiz, +60m gain -> ~10.8%)
        for i in range(6):
            pts_xml.append(f'<trkpt lat="{lat + i * 0.001:.6f}" lon="6.800000"><ele>{200 + i * 12:.1f}</ele></trkpt>')
        # Descent: drop 45m (> 20m max_drop_m)
        for i in range(1, 5):
            pts_xml.append(f'<trkpt lat="{lat + (5 + i) * 0.001:.6f}" lon="6.800000"><ele>{260 - i * 12:.1f}</ele></trkpt>')
        # Climb 2: +80m over ~660m
        for i in range(1, 7):
            pts_xml.append(f'<trkpt lat="{lat + (9 + i) * 0.001:.6f}" lon="6.800000"><ele>{212 + i * 14:.1f}</ele></trkpt>')

        xml = (
            '<?xml version="1.0" encoding="UTF-8"?>\n'
            '<gpx version="1.1" xmlns="http://www.topografix.com/GPX/1/1">\n'
            '  <wpt lat="48.002000" lon="6.800000"><ele>224.0</ele><name>Source Fraiche</name><sym>Water</sym><type>Eau</type></wpt>\n'
            '  <wpt lat="48.005000" lon="6.800000"><ele>260.0</ele><name>Col Nord</name><sym>Summit</sym><type>Sommet</type></wpt>\n'
            '  <trk><name>Boucle Double Cote</name><trkseg>\n'
            + "\n".join(pts_xml)
            + "\n  </trkseg></trk>\n</gpx>\n"
        )
        info = gpx_validator.analyze_gpx_xml(xml)
        self.assertEqual(info["name"], "Boucle Double Cote")
        self.assertEqual(info["waypoint_count"], 2)
        self.assertEqual(info["waypoints"][0]["name"], "Source Fraiche")
        self.assertEqual(info["waypoints"][1]["type"], "Sommet")
        self.assertEqual(len(info["climbs"]), 2)
        self.assertAlmostEqual(info["climbs"][0]["gain_m"], 60.0, delta=1.0)
        self.assertAlmostEqual(info["climbs"][1]["gain_m"], 84.0, delta=1.0)
        report = gpx_validator.format_report(info)
        self.assertIn("Waypoints (<wpt>): 2", report)
        self.assertIn("Climbs detected : 2", report)

    def test_detect_climbs_flat_track(self):
        flat = [(48.0 + i * 0.001, 6.8, 300.0 + (i % 2) * 1.0) for i in range(10)]
        self.assertEqual(gpx_validator.detect_climbs(flat), [])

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

    def test_desktop_custom_screens_and_fit_inspector(self):
        import struct, tempfile
        desktop_dir = os.path.join(os.path.dirname(__file__), "..", "desktop")
        if desktop_dir not in sys.path:
            sys.path.insert(0, desktop_dir)
        import esperdu_manager

        self.assertEqual(len(esperdu_manager.CUSTOM_METRICS), 28)
        self.assertEqual(esperdu_manager.CUSTOM_METRICS[24], "Temps Tour (Lap)")
        self.assertEqual(esperdu_manager.CUSTOM_METRICS[25], "Distance Tour")
        self.assertEqual(esperdu_manager.CUSTOM_METRICS[26], "Braquet Di2/AXS")
        self.assertEqual(esperdu_manager.CUSTOM_METRICS[27], "Reste Côte ClimbPro")
        defaults = esperdu_manager.default_custom_screens()
        self.assertEqual(len(defaults["pages"]), 3)
        for p in defaults["pages"]:
            self.assertIn(p["layout"], (0, 1, 2))
            self.assertEqual(len(p["fields"]), 6)

        with tempfile.TemporaryDirectory() as tmp:
            fit_path = os.path.join(tmp, "ride_test.fit")
            # Minimal valid 14-byte ANT+ FIT header: size=14, proto=0x20 (2.0), profile=2132 (21.32), data_size=128, sig='.FIT', crc=0
            hdr = struct.pack("<BBHI4sH", 14, 0x20, 2132, 128, b".FIT", 0)
            with open(fit_path, "wb") as f:
                f.write(hdr + b"\x00" * 128)
            info = esperdu_manager.inspect_fit_file(fit_path)
            self.assertTrue(info["valid_fit"])
            self.assertEqual(info["protocol_version"], "2.0")
            self.assertEqual(info["profile_version"], "21.32")
            self.assertEqual(info["data_size"], 128)


if __name__ == "__main__":
    unittest.main(verbosity=2)
