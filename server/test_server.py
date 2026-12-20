#!/usr/bin/env python3
"""Unit tests for ESPerdu Kiroule Live Relay Server (RelayStore)."""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(__file__))
from app import RelayStore


class TestKirouleRelayStore(unittest.TestCase):
    def test_group_beacon_exchange_and_isolation(self):
        st = RelayStore(ttl_s=60)
        peers_a, sos_a = st.upsert_beacon({
            "group_id": "hfr42", "callsign": "ARNO",
            "lat": 48.0793, "lon": 6.8453, "alt_m": 315, "speed_kmh": 24.5, "hr_bpm": 152
        }, now=1000.0)
        self.assertEqual(len(peers_a), 0)
        self.assertFalse(sos_a)

        # Rider B joins same group ~150m away
        peers_b, _ = st.upsert_beacon({
            "group_id": "HFR42", "callsign": "TOM",
            "lat": 48.0805, "lon": 6.8460, "alt_m": 330, "speed_kmh": 21.0, "hr_bpm": 148
        }, now=1005.0)
        self.assertEqual(len(peers_b), 1)
        self.assertEqual(peers_b[0]["callsign"], "ARNO")
        self.assertGreater(peers_b[0]["dist_m"], 100.0)
        self.assertLess(peers_b[0]["dist_m"], 200.0)

        # Rider C in different group should NOT see HFR42 riders
        peers_c, _ = st.upsert_beacon({
            "group_id": "OTHER", "callsign": "MAX",
            "lat": 48.0793, "lon": 6.8453
        }, now=1006.0)
        self.assertEqual(len(peers_c), 0)

    def test_sos_alert_and_deduplication(self):
        st = RelayStore(ttl_s=60)
        _, new_sos_1 = st.upsert_beacon({
            "group_id": "4846", "callsign": "ARNO",
            "lat": 48.08, "lon": 6.84, "sos": True
        }, now=1000.0)
        self.assertTrue(new_sos_1)

        # Second SOS beacon from same rider should not spam webhook
        _, new_sos_2 = st.upsert_beacon({
            "group_id": "4846", "callsign": "ARNO",
            "lat": 48.08, "lon": 6.84, "sos": True
        }, now=1010.0)
        self.assertFalse(new_sos_2)
        snap = st.get_group_snapshot("4846", now=1012.0)
        self.assertTrue(snap["sos_active"])

    def test_ttl_expiration(self):
        st = RelayStore(ttl_s=30)
        st.upsert_beacon({"group_id": "4846", "callsign": "OLD", "lat": 48.0, "lon": 6.8}, now=100.0)
        snap = st.get_group_snapshot("4846", now=150.0)
        self.assertEqual(snap["count"], 0)

    def test_race_leaderboard_sorting(self):
        st = RelayStore()
        st.add_race_split("4846", "TOM", "DH-1", 142500)
        st.add_race_split("4846", "ARNO", "DH-1", 138200)
        board = st.add_race_split("4846", "LUC", "DH-1", 149000)
        self.assertEqual([r["callsign"] for r in board], ["ARNO", "TOM", "LUC"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
