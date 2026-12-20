#!/usr/bin/env python3
"""
ESPerdu Kiroule Live Relay Server
=================================
Self-hosted, zero-cloud group tracking, SOS relay & Enduro Race leaderboard
linking connected ESPerdu GPS devices over Wi-Fi / 4G hotspot + Live Web Map.

Endpoints:
  GET  /api/health
  POST /api/kiroule/beacon            -> ESP32-S3 posts telemetry, receives group peers
  GET  /api/kiroule/group/{group_id}  -> Snapshot of active riders, pings & SOS
  POST /api/kiroule/ping              -> Quick group message ("Pause au col", "Crevaison")
  POST /api/race/split                -> Submit Enduro Spéciale chrono split
  GET  /api/race/{group_id}           -> Sorted Race leaderboard
  WS   /ws/{group_id}                 -> Real-time WebSocket stream for web/live.html
"""

import asyncio
import json
import math
import os
import time
import urllib.request
from typing import Any

PEER_TTL_S = int(os.environ.get("ESPERDU_PEER_TTL_S", "600"))   # 10 min default
SOS_WEBHOOK_URL = os.environ.get("SOS_WEBHOOK_URL", "").strip()


def haversine_m(lat1: float, lon1: float, lat2: float, lon2: float) -> float:
    r = 6371000.0
    dlat = math.radians(lat2 - lat1)
    dlon = math.radians(lon2 - lon1)
    a = (math.sin(dlat / 2) ** 2 +
         math.cos(math.radians(lat1)) * math.cos(math.radians(lat2)) * math.sin(dlon / 2) ** 2)
    return 2.0 * r * math.atan2(math.sqrt(a), math.sqrt(max(0.0, 1.0 - a)))


class RelayStore:
    """In-memory TTL group store (zero DB overhead, deterministic & unit-testable)."""

    def __init__(self, ttl_s: int = PEER_TTL_S):
        self.ttl_s = ttl_s
        self.groups: dict[str, dict[str, dict[str, Any]]] = {}
        self.pings: dict[str, list[dict[str, Any]]] = {}
        self.splits: dict[str, list[dict[str, Any]]] = {}
        self.sos_notified: set[tuple[str, str]] = set()

    @staticmethod
    def norm_group(gid: str) -> str:
        clean = "".join(c for c in (gid or "4846").upper() if c.isalnum() or c in "-_")
        return clean[:16] or "4846"

    def prune(self, group_id: str, now: float | None = None) -> None:
        now = now if now is not None else time.time()
        grp = self.groups.get(group_id)
        if not grp:
            return
        expired = [k for k, v in grp.items() if (now - v["ts"]) > self.ttl_s]
        for k in expired:
            del grp[k]
            self.sos_notified.discard((group_id, k))

    def upsert_beacon(self, data: dict[str, Any], now: float | None = None) -> tuple[list[dict[str, Any]], bool]:
        now = now if now is not None else time.time()
        gid = self.norm_group(str(data.get("group_id", "4846")))
        callsign = str(data.get("callsign", "RIDER")).strip()[:15] or "RIDER"
        sos = bool(data.get("sos", False))

        grp = self.groups.setdefault(gid, {})
        self.prune(gid, now)

        entry = {
            "callsign": callsign,
            "lat": float(data.get("lat", 0.0)),
            "lon": float(data.get("lon", 0.0)),
            "alt_m": float(data.get("alt_m", 0.0)),
            "speed_kmh": float(data.get("speed_kmh", 0.0)),
            "hr_bpm": int(data.get("hr_bpm", 0)),
            "batt_pct": int(data.get("batt_pct", 100)),
            "ebike_pct": int(data.get("ebike_pct", 0)),
            "bike": str(data.get("bike", ""))[:24],
            "sos": sos,
            "ts": now,
        }
        grp[callsign] = entry

        # Detect newly triggered SOS for webhook notification
        new_sos = False
        if sos and (gid, callsign) not in self.sos_notified:
            self.sos_notified.add((gid, callsign))
            new_sos = True
        elif not sos:
            self.sos_notified.discard((gid, callsign))

        # Build peer list for this rider (excluding self, with computed distance)
        peers = []
        for cs, p in grp.items():
            if cs == callsign:
                continue
            dist_m = haversine_m(entry["lat"], entry["lon"], p["lat"], p["lon"])
            peers.append({
                "callsign": cs,
                "lat": p["lat"],
                "lon": p["lon"],
                "alt_m": p["alt_m"],
                "speed_kmh": p["speed_kmh"],
                "hr_bpm": p["hr_bpm"],
                "batt_pct": p["batt_pct"],
                "ebike_pct": p["ebike_pct"],
                "sos": p["sos"],
                "dist_m": round(dist_m, 1),
                "age_s": round(max(0.0, now - p["ts"]), 1),
            })
        peers.sort(key=lambda x: x["dist_m"])
        return peers, new_sos

    def get_group_snapshot(self, group_id: str, now: float | None = None) -> dict[str, Any]:
        now = now if now is not None else time.time()
        gid = self.norm_group(group_id)
        self.prune(gid, now)
        riders = []
        for p in self.groups.get(gid, {}).values():
            item = dict(p)
            item["age_s"] = round(max(0.0, now - p["ts"]), 1)
            riders.append(item)
        riders.sort(key=lambda x: (not x["sos"], x["callsign"]))
        return {
            "group_id": gid,
            "count": len(riders),
            "sos_active": any(r["sos"] for r in riders),
            "riders": riders,
            "pings": self.pings.get(gid, [])[-10:],
            "splits": self.splits.get(gid, [])[:20],
        }

    def add_ping(self, group_id: str, callsign: str, message: str) -> dict[str, Any]:
        gid = self.norm_group(group_id)
        item = {
            "callsign": callsign[:15] or "RIDER",
            "message": message[:120],
            "ts": time.time(),
        }
        lst = self.pings.setdefault(gid, [])
        lst.append(item)
        if len(lst) > 25:
            del lst[:-25]
        return item

    def add_race_split(self, group_id: str, callsign: str, segment: str, elapsed_ms: int) -> list[dict[str, Any]]:
        gid = self.norm_group(group_id)
        lst = self.splits.setdefault(gid, [])
        lst.append({
            "callsign": callsign[:15] or "RIDER",
            "segment": segment[:32] or "Speciale",
            "elapsed_ms": int(elapsed_ms),
            "ts": time.time(),
        })
        lst.sort(key=lambda x: x["elapsed_ms"])
        del lst[30:]
        return lst


def send_sos_webhook(group_id: str, data: dict[str, Any]) -> None:
    if not SOS_WEBHOOK_URL:
        return
    lat = data.get("lat", 0.0)
    lon = data.get("lon", 0.0)
    cs = data.get("callsign", "RIDER")
    alt = data.get("alt_m", 0.0)
    msg = (
        f"🚨 SOS CHUTE ESPerdu — {cs} (Groupe #{group_id})\n"
        f"Position : {lat:.5f}, {lon:.5f} (Alt {alt:.0f} m)\n"
        f"Carte : https://www.openstreetmap.org/?mlat={lat:.5f}&mlon={lon:.5f}#map=16/{lat:.5f}/{lon:.5f}"
    )
    body = json.dumps({"content": msg, "text": msg}).encode("utf-8")
    req = urllib.request.Request(
        SOS_WEBHOOK_URL,
        data=body,
        headers={"Content-Type": "application/json", "User-Agent": "ESPerdu-Relay/1.0"},
    )
    try:
        urllib.request.urlopen(req, timeout=5)
    except Exception:
        pass


# ---- FastAPI Application (loaded when running server) ----
store = RelayStore()
ws_clients: dict[str, set[Any]] = {}


def create_app():
    from fastapi import FastAPI, WebSocket, WebSocketDisconnect
    from fastapi.middleware.cors import CORSMiddleware
    from pydantic import BaseModel

    app = FastAPI(title="ESPerdu Kiroule Live Relay", version="1.0.0")
    app.add_middleware(
        CORSMiddleware,
        allow_origins=["*"],
        allow_methods=["*"],
        allow_headers=["*"],
    )

    class BeaconIn(BaseModel):
        group_id: str = "4846"
        callsign: str = "RIDER"
        lat: float
        lon: float
        alt_m: float = 0.0
        speed_kmh: float = 0.0
        hr_bpm: int = 0
        batt_pct: int = 100
        ebike_pct: int = 0
        bike: str = ""
        sos: bool = False

    class PingIn(BaseModel):
        group_id: str = "4846"
        callsign: str = "RIDER"
        message: str

    class SplitIn(BaseModel):
        group_id: str = "4846"
        callsign: str = "RIDER"
        segment: str = "Speciale"
        elapsed_ms: int

    async def broadcast_group(gid: str):
        conns = list(ws_clients.get(gid, set()))
        if not conns:
            return
        snap = store.get_group_snapshot(gid)
        dead = []
        for ws in conns:
            try:
                await ws.send_json(snap)
            except Exception:
                dead.append(ws)
        for ws in dead:
            ws_clients.get(gid, set()).discard(ws)

    @app.get("/api/health")
    def health():
        return {"status": "ok", "service": "esperdu-kiroule-relay", "active_groups": len(store.groups)}

    @app.post("/api/kiroule/beacon")
    async def post_beacon(b: BeaconIn):
        gid = store.norm_group(b.group_id)
        payload = b.model_dump()
        peers, new_sos = store.upsert_beacon(payload)
        if new_sos:
            asyncio.get_event_loop().run_in_executor(None, send_sos_webhook, gid, payload)
        await broadcast_group(gid)
        return {"ok": True, "group_id": gid, "peers": peers}

    @app.get("/api/kiroule/group/{group_id}")
    def get_group(group_id: str):
        return store.get_group_snapshot(group_id)

    @app.post("/api/kiroule/ping")
    async def post_ping(p: PingIn):
        gid = store.norm_group(p.group_id)
        item = store.add_ping(gid, p.callsign, p.message)
        await broadcast_group(gid)
        return {"ok": True, "ping": item}

    @app.post("/api/race/split")
    async def post_split(s: SplitIn):
        gid = store.norm_group(s.group_id)
        board = store.add_race_split(gid, s.callsign, s.segment, s.elapsed_ms)
        await broadcast_group(gid)
        return {"ok": True, "leaderboard": board}

    @app.get("/api/race/{group_id}")
    def get_race(group_id: str):
        gid = store.norm_group(group_id)
        return {"group_id": gid, "leaderboard": store.splits.get(gid, [])}

    @app.websocket("/ws/{group_id}")
    async def ws_group(ws: WebSocket, group_id: str):
        gid = store.norm_group(group_id)
        await ws.accept()
        ws_clients.setdefault(gid, set()).add(ws)
        try:
            await ws.send_json(store.get_group_snapshot(gid))
            while True:
                await ws.receive_text()
        except WebSocketDisconnect:
            ws_clients.get(gid, set()).discard(ws)

    return app


app = None
try:
    app = create_app()
except ImportError:
    pass
