#!/usr/bin/env python3
"""
ESPerdu Manager — Application Desktop PC (Windows) & Mac (macOS)
================================================================
Gestion USB-C complète de votre compteur GPS VTT/VAE ESPerdu :
  1. Détection automatique USB (COM / /dev/cu.usbmodem*) & Diagnostic I2C
  2. Mises à jour & Flash USB-C en 1 clic (en ligne latest.json ou .bin local)
  3. Éditeur Garage Vélos (Musculaire/VTTAE, PSI suspensions, bars pneus, entretien)
  4. Éditeur Écrans Perso (3 pages, layouts 2×2 / 2×3 / Hero 1+4, 28 métriques)
  5. Éditeur Alerte Chute, Fiche Médicale ICE & Réglages Locaux
  6. Gestion MicroSD, Import GPX par URL, Validation GPX, Inspection .FIT / /rides/
"""

import datetime
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse
import urllib.request
import tkinter as tk
from tkinter import ttk, filedialog, messagebox, scrolledtext

try:
    import serial
    import serial.tools.list_ports
    HAS_SERIAL = True
except ImportError:
    HAS_SERIAL = False

LATEST_JSON_URL = "https://rcztracker.duckdns.org/esperdu/firmware/latest.json"
REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS_DIR = os.path.join(REPO_ROOT, "tools")
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)

try:
    import gpx_validator
except ImportError:
    gpx_validator = None

VARIANTS = [
    ("esperdu_slim",      "Version A · Slim HFR (2,41\" · 2 boutons)"),
    ("esperdu_slim_demo", "Mode Démo · Carte Waveshare nue"),
    ("esperdu_enduro",    "Version B · Enduro Armor (4 boutons · 5 Hz)"),
    ("esperdu_ultraraid", "Version C · Ultra-Raid (LoRa 868 + ANT+)"),
    ("esperdu_round",     "Version D · Top-Cap Round (1,75\" rond)"),
]

# Exact 28 DataFieldId metrics matching firmware/src/core/custom_screens.h (0..27)
CUSTOM_METRICS = [
    "Vitesse (km/h)",
    "Vitesse Moy (km/h)",
    "Vitesse Max (km/h)",
    "Cardio (bpm)",
    "Zone FC",
    "Batterie VAE (%)",
    "Mode VAE",
    "Autonomie VAE (km)",
    "Cadence (rpm)",
    "Puissance (W)",
    "Altitude (m)",
    "Pente (%)",
    "D+ Session (m)",
    "D- Session (m)",
    "Reste D+ GPX (m)",
    "Distance (km)",
    "Chrono",
    "Heure RTC",
    "Température (°C)",
    "Batterie GPS (%)",
    "Sauts (nb)",
    "Meilleur Saut (m)",
    "Grit Trail (G)",
    "Delta Ghost PR (s)",
    "Temps Tour (Lap)",
    "Distance Tour",
    "Braquet Di2/AXS",
    "Reste Côte ClimbPro",
]

# Exact CustomLayout enum values matching firmware/src/core/custom_screens.h
CUSTOM_LAYOUTS = [
    (0, "4 Grands Champs (2×2)", 4),
    (1, "6 Champs (2×3)", 6),
    (2, "1 Grand + 4 Champs (Hero 1+4)", 5),
]

# AMOLED Dark Palette
BG = "#07090d"
CARD = "#10141d"
CARD2 = "#161c28"
BORDER = "#232c3d"
FG = "#e8edf5"
MUTED = "#94a3b8"
GREEN = "#22c55e"
CYAN = "#38bdf8"
ORANGE = "#f97316"
RED = "#ef4444"


def default_custom_screens() -> dict:
    """Return default 3-page custom screens matching firmware loadDefaults()."""
    return {
        "pages": [
            {
                "enabled": True,
                "title": "Enduro & Sauts",
                "layout": 2,
                "fields": [11, 12, 20, 21, 3, 5],
            },
            {
                "enabled": False,
                "title": "Perf & Watts",
                "layout": 1,
                "fields": [0, 1, 9, 8, 3, 16],
            },
            {
                "enabled": False,
                "title": "Raid VTTAE",
                "layout": 0,
                "fields": [5, 7, 14, 15, 18, 19],
            },
        ]
    }


def inspect_fit_file(path: str) -> dict:
    """Parse ANT+ FIT binary header and return basic metadata."""
    size = os.path.getsize(path)
    mtime = datetime.datetime.fromtimestamp(os.path.getmtime(path)).strftime("%Y-%m-%d %H:%M")
    info = {
        "name": os.path.basename(path),
        "path": path,
        "size_bytes": size,
        "modified": mtime,
        "valid_fit": False,
        "header_size": 0,
        "protocol_version": "",
        "profile_version": "",
        "data_size": 0,
    }
    if size < 12:
        return info
    with open(path, "rb") as f:
        hdr = f.read(14)
    if len(hdr) < 12:
        return info
    hdr_size, proto_ver, prof_ver, data_size, sig = struct.unpack("<BBHI4s", hdr[:12])
    info["header_size"] = hdr_size
    info["protocol_version"] = f"{proto_ver >> 4}.{proto_ver & 0x0F}"
    info["profile_version"] = f"{prof_ver // 100}.{prof_ver % 100:02d}"
    info["data_size"] = data_size
    info["valid_fit"] = (sig == b".FIT" and hdr_size in (12, 14))
    return info


class UsbDeviceClient:
    """Thread-safe USB-CDC protocol client talking to ESPerdu's UsbCli."""

    def __init__(self):
        self.port = None
        self.ser = None
        self.lock = threading.Lock()

    @staticmethod
    def list_ports():
        if not HAS_SERIAL:
            return []
        ports = []
        for p in serial.tools.list_ports.comports():
            desc = f"{p.device} — {p.description}"
            ports.append((p.device, desc))
        return ports

    def connect(self, port: str) -> tuple[bool, str]:
        if not HAS_SERIAL:
            return False, "Module pyserial manquant (pip install pyserial)"
        with self.lock:
            self.disconnect_unlocked()
            try:
                self.ser = serial.Serial(port, 115200, timeout=1.5)
                self.port = port
                time.sleep(0.15)
                self.ser.reset_input_buffer()
                ok, resp = self._send_unlocked("PING")
                if ok and resp.startswith("OK:ESPerdu:"):
                    return True, resp
                return True, f"Connecté sur {port} (mode série standard)"
            except Exception as exc:
                self.ser = None
                self.port = None
                return False, str(exc)

    def disconnect_unlocked(self):
        if self.ser:
            try:
                self.ser.close()
            except Exception:
                pass
        self.ser = None
        self.port = None

    def disconnect(self):
        with self.lock:
            self.disconnect_unlocked()

    def _send_unlocked(self, cmd: str, timeout: float = 2.5) -> tuple[bool, str]:
        if not self.ser or not self.ser.is_open:
            return False, "Non connecté"
        try:
            self.ser.reset_input_buffer()
            self.ser.write(f"ESPERDU:{cmd}\n".encode("utf-8"))
            self.ser.flush()
            deadline = time.time() + timeout
            while time.time() < deadline:
                raw = self.ser.readline().decode("utf-8", errors="ignore").strip()
                if raw.startswith("@@") and raw.endswith("@@"):
                    body = raw[2:-2]
                    if body.startswith("JSON:"):
                        return True, body[5:]
                    if body.startswith("OK:"):
                        return True, body
                    if body.startswith("ERR:"):
                        return False, body
            return False, "Timeout réponse ESPerdu (vérifiez que le firmware >= v1.0.0-rc1 est installé)"
        except Exception as exc:
            return False, str(exc)

    def command(self, cmd: str, timeout: float = 2.5) -> tuple[bool, str]:
        with self.lock:
            return self._send_unlocked(cmd, timeout)


class ESPerduManagerApp(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("ESPerdu Manager — PC & Mac USB Suite (v1.1.0)")
        self.geometry("1080x740")
        self.minsize(940, 640)
        self.configure(bg=BG)

        self.client = UsbDeviceClient()
        self.garage_data = {"active_idx": 0, "bikes": []}
        self.screens_data = default_custom_screens()
        self.current_screen_idx = 0
        self.config_data = {}
        self.latest_manifest = None
        self._loading_screen_ui = False

        self._configure_styles()
        self._build_header()
        self._build_tabs()
        self._load_screen_page_into_ui(0)
        self.refresh_ports()

    def _configure_styles(self):
        style = ttk.Style(self)
        style.theme_use("clam")
        style.configure("TNotebook", background=BG, borderwidth=0)
        style.configure("TNotebook.Tab", background=CARD, foreground=MUTED,
                        padding=[14, 8], font=("Segoe UI", 10, "bold"))
        style.map("TNotebook.Tab",
                  background=[("selected", CARD2)],
                  foreground=[("selected", GREEN)])
        style.configure("Dark.TFrame", background=BG)
        style.configure("Card.TFrame", background=CARD)
        style.configure("TLabel", background=CARD, foreground=FG, font=("Segoe UI", 10))
        style.configure("Muted.TLabel", background=CARD, foreground=MUTED, font=("Segoe UI", 9))
        style.configure("Title.TLabel", background=CARD, foreground=CYAN, font=("Segoe UI", 11, "bold"))

    def _build_header(self):
        hdr = tk.Frame(self, bg=CARD, height=62, highlightthickness=1, highlightbackground=BORDER)
        hdr.pack(fill="x", side="top")

        tk.Label(hdr, text="● ESPerdu Manager", bg=CARD, fg=GREEN,
                 font=("Segoe UI", 14, "bold")).pack(side="left", padx=16, pady=12)

        right = tk.Frame(hdr, bg=CARD)
        right.pack(side="right", padx=14)

        tk.Label(right, text="Port USB :", bg=CARD, fg=MUTED, font=("Segoe UI", 9)).pack(side="left", padx=(0, 6))
        self.port_var = tk.StringVar()
        self.port_combo = ttk.Combobox(right, textvariable=self.port_var, width=32, state="readonly")
        self.port_combo.pack(side="left", padx=4)

        tk.Button(right, text="↻", command=self.refresh_ports, bg=CARD2, fg=FG,
                  relief="flat", padx=8, pady=4, cursor="hand2").pack(side="left", padx=2)
        self.conn_btn = tk.Button(right, text="Connecter USB", command=self.toggle_connect,
                                  bg=GREEN, fg="#000", font=("Segoe UI", 9, "bold"),
                                  relief="flat", padx=12, pady=5, cursor="hand2")
        self.conn_btn.pack(side="left", padx=6)

        self.status_lbl = tk.Label(self, text="Déconnecté — Branchez votre ESPerdu en USB-C",
                                   bg="#0b0e15", fg=MUTED, anchor="w", padx=16, pady=5,
                                   font=("Segoe UI", 9))
        self.status_lbl.pack(fill="x", side="bottom")

    def _build_tabs(self):
        self.nb = ttk.Notebook(self)
        self.nb.pack(fill="both", expand=True, padx=12, pady=10)

        self.tab_diag = ttk.Frame(self.nb, style="Dark.TFrame")
        self.tab_ota = ttk.Frame(self.nb, style="Dark.TFrame")
        self.tab_garage = ttk.Frame(self.nb, style="Dark.TFrame")
        self.tab_screens = ttk.Frame(self.nb, style="Dark.TFrame")
        self.tab_ice = ttk.Frame(self.nb, style="Dark.TFrame")
        self.tab_maps = ttk.Frame(self.nb, style="Dark.TFrame")

        self.nb.add(self.tab_diag, text=" 🔌 Appareil & Diagnostic ")
        self.nb.add(self.tab_ota, text=" ⚡ Flash & Mises à jour ")
        self.nb.add(self.tab_garage, text=" 🚲 Garage Vélos ")
        self.nb.add(self.tab_screens, text=" 📊 Écrans Perso ")
        self.nb.add(self.tab_ice, text=" 🛟 Chute / ICE & Réglages ")
        self.nb.add(self.tab_maps, text=" 🗺️ Cartes & GPX ")

        self._build_diag_tab()
        self._build_ota_tab()
        self._build_garage_tab()
        self._build_screens_tab()
        self._build_ice_tab()
        self._build_maps_tab()

    def _make_btn(self, parent, text, cmd, bg=GREEN, fg="#000"):
        return tk.Button(parent, text=text, command=cmd, bg=bg, fg=fg,
                         font=("Segoe UI", 9, "bold"), relief="flat",
                         padx=12, pady=6, cursor="hand2")

    # ---- TAB 1: DEVICE & DIAGNOSTIC ----
    def _build_diag_tab(self):
        top = tk.Frame(self.tab_diag, bg=CARD, padx=14, pady=12, highlightthickness=1, highlightbackground=BORDER)
        top.pack(fill="x", pady=(0, 10))
        tk.Label(top, text="Contrôles USB Temps Réel", bg=CARD, fg=CYAN, font=("Segoe UI", 11, "bold")).pack(anchor="w")

        row = tk.Frame(top, bg=CARD)
        row.pack(fill="x", pady=8)
        self._make_btn(row, "🔍 Scanner Bus I2C & Diagnostic", self.run_diag, bg=CYAN).pack(side="left", padx=(0, 8))
        self._make_btn(row, "🚨 Tester Alerte Chute / ICE", self.trigger_crash_test, bg=RED, fg="#fff").pack(side="left", padx=4)
        self._make_btn(row, "🔄 Redémarrer ESPerdu", self.reboot_device, bg=ORANGE, fg="#000").pack(side="left", padx=4)

        self.diag_text = scrolledtext.ScrolledText(
            self.tab_diag, bg="#090c12", fg="#cbd5e1", insertbackground="#fff",
            font=("Consolas", 10), relief="flat", padx=10, pady=10
        )
        self.diag_text.pack(fill="both", expand=True)
        self.diag_text.insert("end", "Branchez votre ESPerdu en USB-C puis cliquez sur « Connecter USB ».\n")

    # ---- TAB 2: FLASH & UPDATES ----
    def _build_ota_tab(self):
        box = tk.Frame(self.tab_ota, bg=CARD, padx=16, pady=14, highlightthickness=1, highlightbackground=BORDER)
        box.pack(fill="x", pady=(0, 10))

        tk.Label(box, text="Installation & Mise à jour Firmware (USB-C via esptool)", bg=CARD, fg=CYAN,
                 font=("Segoe UI", 11, "bold")).pack(anchor="w")
        tk.Label(box, text="Télécharge automatiquement la dernière release depuis rcztracker.duckdns.org ou flashe un .bin local.",
                 bg=CARD, fg=MUTED, font=("Segoe UI", 9)).pack(anchor="w", pady=(2, 10))

        vrow = tk.Frame(box, bg=CARD)
        vrow.pack(fill="x", pady=4)
        tk.Label(vrow, text="Variante ESPerdu :", bg=CARD, fg=FG).pack(side="left", padx=(0, 8))
        self.variant_var = tk.StringVar(value=VARIANTS[0][1])
        self.variant_combo = ttk.Combobox(vrow, textvariable=self.variant_var,
                                          values=[v[1] for v in VARIANTS], width=46, state="readonly")
        self.variant_combo.pack(side="left")

        brow = tk.Frame(box, bg=CARD)
        brow.pack(fill="x", pady=12)
        self._make_btn(brow, "☁️ Vérifier dernière version en ligne", self.check_online_update, bg=CYAN).pack(side="left", padx=(0, 8))
        self._make_btn(brow, "⚡ Flasher Dernière Version (USB)", self.flash_online_or_local, bg=GREEN).pack(side="left", padx=4)
        self._make_btn(brow, "📂 Flasher un .bin local...", self.flash_custom_bin, bg=CARD2, fg=FG).pack(side="left", padx=4)

        self.ota_log = scrolledtext.ScrolledText(
            self.tab_ota, bg="#090c12", fg="#86efac", font=("Consolas", 9), relief="flat", padx=10, pady=10
        )
        self.ota_log.pack(fill="both", expand=True)

    # ---- TAB 3: BIKE GARAGE ----
    def _build_garage_tab(self):
        bar = tk.Frame(self.tab_garage, bg=CARD, padx=14, pady=10, highlightthickness=1, highlightbackground=BORDER)
        bar.pack(fill="x", pady=(0, 10))
        tk.Label(bar, text="Garage Multi-Vélos (Personnalisation, PSI Suspensions & Entretien)",
                 bg=CARD, fg=CYAN, font=("Segoe UI", 11, "bold")).pack(side="left")
        self._make_btn(bar, "💾 Sauvegarder sur ESPerdu", self.save_garage_usb, bg=GREEN).pack(side="right", padx=4)
        self._make_btn(bar, "📥 Lire depuis ESPerdu", self.load_garage_usb, bg=CYAN).pack(side="right", padx=4)

        self.garage_text = scrolledtext.ScrolledText(
            self.tab_garage, bg="#090c12", fg="#e2e8f0", insertbackground="#fff",
            font=("Consolas", 10), relief="flat", padx=10, pady=10
        )
        self.garage_text.pack(fill="both", expand=True)
        self.garage_text.insert("end", "Cliquez sur « Lire depuis ESPerdu » après connexion USB pour éditer votre garage.\n")

    # ---- TAB 4: CUSTOM SCREENS (USB GET_SCREENS / SET_SCREENS) ----
    def _build_screens_tab(self):
        bar = tk.Frame(self.tab_screens, bg=CARD, padx=14, pady=10, highlightthickness=1, highlightbackground=BORDER)
        bar.pack(fill="x", pady=(0, 10))
        tk.Label(bar, text="Écrans de Données Personnalisés (USB GET_SCREENS / SET_SCREENS)",
                 bg=CARD, fg=CYAN, font=("Segoe UI", 11, "bold")).pack(side="left")
        self._make_btn(bar, "💾 Envoyer sur ESPerdu (USB)", self.save_screens_usb, bg=GREEN).pack(side="right", padx=4)
        self._make_btn(bar, "📥 Lire depuis ESPerdu", self.load_screens_usb, bg=CYAN).pack(side="right", padx=4)
        self._make_btn(bar, "↺ Défauts", self.reset_screens_defaults, bg=CARD2, fg=FG).pack(side="right", padx=4)

        # Page selector row (Pages 1 - 3)
        psel = tk.Frame(self.tab_screens, bg=CARD, padx=14, pady=10, highlightthickness=1, highlightbackground=BORDER)
        psel.pack(fill="x", pady=(0, 10))
        tk.Label(psel, text="Page à éditer :", bg=CARD, fg=MUTED, font=("Segoe UI", 10, "bold")).pack(side="left", padx=(0, 10))

        self.screen_page_btns = []
        for idx in range(3):
            b = tk.Button(
                psel, text=f"Page {idx + 1}",
                command=lambda i=idx: self._select_screen_page(i),
                bg=CARD2, fg=FG, font=("Segoe UI", 9, "bold"),
                relief="flat", padx=14, pady=5, cursor="hand2"
            )
            b.pack(side="left", padx=4)
            self.screen_page_btns.append(b)

        self.scr_enabled_var = tk.BooleanVar(value=True)
        chk = tk.Checkbutton(
            psel, text="Page activée sur l'écran AMOLED", variable=self.scr_enabled_var,
            command=self._on_screen_ui_change, bg=CARD, fg=GREEN, selectcolor="#0a0d14",
            activebackground=CARD, activeforeground=GREEN, font=("Segoe UI", 10, "bold")
        )
        chk.pack(side="right", padx=8)

        # Body split: Left editor form, Right AMOLED preview
        body = tk.Frame(self.tab_screens, bg=BG)
        body.pack(fill="both", expand=True)

        editor = tk.Frame(body, bg=CARD, padx=16, pady=14, highlightthickness=1, highlightbackground=BORDER)
        editor.pack(side="left", fill="both", expand=True, padx=(0, 10))

        # Title & Layout
        tk.Label(editor, text="Titre affiché (max 23 car.) :", bg=CARD, fg=MUTED).grid(row=0, column=0, sticky="w", pady=6, padx=(0, 10))
        self.scr_title_var = tk.StringVar()
        self.scr_title_var.trace_add("write", lambda *_: self._on_screen_ui_change())
        tk.Entry(editor, textvariable=self.scr_title_var, bg="#0a0d14", fg="#fff",
                 insertbackground="#fff", relief="flat", width=30, font=("Segoe UI", 10)).grid(row=0, column=1, sticky="ew", pady=6)

        tk.Label(editor, text="Disposition (Layout) :", bg=CARD, fg=MUTED).grid(row=1, column=0, sticky="w", pady=6, padx=(0, 10))
        self.scr_layout_var = tk.StringVar()
        self.scr_layout_combo = ttk.Combobox(
            editor, textvariable=self.scr_layout_var,
            values=[lbl for _, lbl, _ in CUSTOM_LAYOUTS],
            state="readonly", width=30
        )
        self.scr_layout_combo.grid(row=1, column=1, sticky="ew", pady=6)
        self.scr_layout_combo.bind("<<ComboboxSelected>>", lambda _e: self._on_screen_ui_change())

        ttk.Separator(editor, orient="horizontal").grid(row=2, column=0, columnspan=2, sticky="ew", pady=10)
        tk.Label(editor, text="Choix des métriques (28 champs VTT / VAE disponibles) :",
                 bg=CARD, fg=CYAN, font=("Segoe UI", 10, "bold")).grid(row=3, column=0, columnspan=2, sticky="w", pady=(0, 6))

        self.scr_field_vars = []
        self.scr_field_combos = []
        self.scr_field_labels = []
        for j in range(6):
            lbl = tk.Label(editor, text=f"Case #{j + 1} :", bg=CARD, fg=FG, font=("Segoe UI", 9, "bold"))
            lbl.grid(row=4 + j, column=0, sticky="w", pady=5, padx=(0, 10))
            var = tk.StringVar()
            cb = ttk.Combobox(editor, textvariable=var, values=CUSTOM_METRICS, state="readonly", width=30)
            cb.grid(row=4 + j, column=1, sticky="ew", pady=5)
            cb.bind("<<ComboboxSelected>>", lambda _e: self._on_screen_ui_change())
            self.scr_field_labels.append(lbl)
            self.scr_field_vars.append(var)
            self.scr_field_combos.append(cb)

        editor.columnconfigure(1, weight=1)

        # Right preview panel (simulated AMOLED screen)
        prev_card = tk.Frame(body, bg=CARD, padx=14, pady=14, width=320, highlightthickness=1, highlightbackground=BORDER)
        prev_card.pack(side="right", fill="y")
        prev_card.pack_propagate(False)

        tk.Label(prev_card, text="Aperçu Écran AMOLED", bg=CARD, fg=CYAN, font=("Segoe UI", 10, "bold")).pack(anchor="w", pady=(0, 8))
        self.scr_preview_frame = tk.Frame(prev_card, bg="#000000", padx=8, pady=8, highlightthickness=2, highlightbackground=GREEN)
        self.scr_preview_frame.pack(fill="both", expand=True)

    def _layout_id_from_label(self, label: str) -> int:
        for lid, lbl, _cnt in CUSTOM_LAYOUTS:
            if lbl == label:
                return lid
        return 0

    def _layout_label_and_slots(self, lid: int) -> tuple[str, int]:
        for layout_id, lbl, cnt in CUSTOM_LAYOUTS:
            if layout_id == lid:
                return lbl, cnt
        return CUSTOM_LAYOUTS[0][1], CUSTOM_LAYOUTS[0][2]

    def _select_screen_page(self, idx: int):
        self._commit_screen_ui_to_data()
        self._load_screen_page_into_ui(idx)

    def _load_screen_page_into_ui(self, idx: int):
        self._loading_screen_ui = True
        self.current_screen_idx = idx
        pages = self.screens_data.get("pages", [])
        while len(pages) < 3:
            pages.append(default_custom_screens()["pages"][len(pages)])
        page = pages[idx]

        for i, btn in enumerate(self.screen_page_btns):
            active_flag = " ●" if pages[i].get("enabled") else ""
            btn.config(
                text=f"Page {i + 1}{active_flag}",
                bg=GREEN if i == idx else CARD2,
                fg="#000" if i == idx else FG,
            )

        self.scr_enabled_var.set(bool(page.get("enabled", False)))
        self.scr_title_var.set(str(page.get("title", f"Ecran {idx + 1}"))[:23])
        lid = int(page.get("layout", 0))
        lbl, _slots = self._layout_label_and_slots(lid)
        self.scr_layout_var.set(lbl)

        fields = list(page.get("fields", [0, 1, 2, 3, 4, 5]))
        while len(fields) < 6:
            fields.append(0)
        for j in range(6):
            fid = int(fields[j])
            if not (0 <= fid < len(CUSTOM_METRICS)):
                fid = 0
            self.scr_field_vars[j].set(CUSTOM_METRICS[fid])

        self._loading_screen_ui = False
        self._refresh_screen_preview()

    def _commit_screen_ui_to_data(self):
        if self._loading_screen_ui:
            return
        pages = self.screens_data.setdefault("pages", default_custom_screens()["pages"])
        while len(pages) < 3:
            pages.append(default_custom_screens()["pages"][len(pages)])
        page = pages[self.current_screen_idx]
        page["enabled"] = bool(self.scr_enabled_var.get())
        page["title"] = self.scr_title_var.get().strip()[:23] or f"Ecran {self.current_screen_idx + 1}"
        page["layout"] = self._layout_id_from_label(self.scr_layout_var.get())
        flds = []
        for j in range(6):
            name = self.scr_field_vars[j].get()
            flds.append(CUSTOM_METRICS.index(name) if name in CUSTOM_METRICS else 0)
        page["fields"] = flds

    def _on_screen_ui_change(self):
        if self._loading_screen_ui:
            return
        self._commit_screen_ui_to_data()
        # Update active dot on current page button
        pages = self.screens_data["pages"]
        for i, btn in enumerate(self.screen_page_btns):
            active_flag = " ●" if pages[i].get("enabled") else ""
            btn.config(text=f"Page {i + 1}{active_flag}")
        self._refresh_screen_preview()

    def _refresh_screen_preview(self):
        page = self.screens_data["pages"][self.current_screen_idx]
        lid = int(page.get("layout", 0))
        _, active_slots = self._layout_label_and_slots(lid)

        for j in range(6):
            is_used = j < active_slots
            role = " (HERO)" if (lid == 2 and j == 0) else ("" if is_used else " (inactif)")
            self.scr_field_labels[j].config(
                text=f"Case #{j + 1}{role} :",
                fg=GREEN if (lid == 2 and j == 0) else (FG if is_used else MUTED),
            )
            self.scr_field_combos[j].config(state="readonly" if is_used else "disabled")

        for w in self.scr_preview_frame.winfo_children():
            w.destroy()

        title_col = GREEN if page.get("enabled") else MUTED
        status_txt = "ACTIF" if page.get("enabled") else "MASQUÉ"
        tk.Label(
            self.scr_preview_frame,
            text=f"{page.get('title', 'Ecran Perso')}  [{status_txt}]",
            bg="#000000", fg=title_col, font=("Segoe UI", 10, "bold")
        ).pack(fill="x", pady=(2, 8))

        grid_box = tk.Frame(self.scr_preview_frame, bg="#000000")
        grid_box.pack(fill="both", expand=True)

        flds = page.get("fields", [0, 1, 2, 3, 4, 5])

        def make_tile(parent, metric_idx, big=False):
            m_name = CUSTOM_METRICS[metric_idx] if 0 <= metric_idx < len(CUSTOM_METRICS) else "---"
            f = tk.Frame(parent, bg="#0f141c", highlightthickness=1, highlightbackground="#233044", padx=6, pady=6)
            tk.Label(f, text=m_name.upper(), bg="#0f141c", fg=CYAN if big else MUTED,
                     font=("Segoe UI", 8, "bold"), wraplength=220 if big else 110).pack(anchor="w")
            tk.Label(f, text="--", bg="#0f141c", fg="#ffffff",
                     font=("Consolas", 20 if big else 14, "bold")).pack(expand=True)
            return f

        if lid == 2:  # HERO_1_PLUS_4
            hero = make_tile(grid_box, flds[0], big=True)
            hero.grid(row=0, column=0, columnspan=2, sticky="nsew", padx=3, pady=3)
            for idx_slot in range(4):
                r = 1 + (idx_slot // 2)
                c = idx_slot % 2
                t = make_tile(grid_box, flds[idx_slot + 1])
                t.grid(row=r, column=c, sticky="nsew", padx=3, pady=3)
            for r in range(3):
                grid_box.rowconfigure(r, weight=2 if r == 0 else 1)
            grid_box.columnconfigure(0, weight=1)
            grid_box.columnconfigure(1, weight=1)
        elif lid == 1:  # GRID_2X3 (6 cases)
            for idx_slot in range(6):
                t = make_tile(grid_box, flds[idx_slot])
                t.grid(row=idx_slot // 2, column=idx_slot % 2, sticky="nsew", padx=3, pady=3)
            for r in range(3):
                grid_box.rowconfigure(r, weight=1)
            grid_box.columnconfigure(0, weight=1)
            grid_box.columnconfigure(1, weight=1)
        else:  # GRID_2X2 (4 cases)
            for idx_slot in range(4):
                t = make_tile(grid_box, flds[idx_slot])
                t.grid(row=idx_slot // 2, column=idx_slot % 2, sticky="nsew", padx=3, pady=3)
            for r in range(2):
                grid_box.rowconfigure(r, weight=1)
            grid_box.columnconfigure(0, weight=1)
            grid_box.columnconfigure(1, weight=1)

    def load_screens_usb(self):
        ok, resp = self.client.command("GET_SCREENS")
        if not ok:
            messagebox.showerror("Écrans Perso", resp)
            return
        try:
            parsed = json.loads(resp)
            if "pages" not in parsed or not isinstance(parsed["pages"], list):
                raise ValueError("Format JSON inattendu (clé 'pages' manquante)")
            self.screens_data = parsed
            self._load_screen_page_into_ui(self.current_screen_idx)
            self.set_status("Écrans Perso chargés depuis ESPerdu (GET_SCREENS).", GREEN)
        except Exception as exc:
            messagebox.showerror("Écrans Perso", f"Réponse invalide : {exc}")

    def save_screens_usb(self):
        self._commit_screen_ui_to_data()
        compact = json.dumps(self.screens_data, separators=(",", ":"), ensure_ascii=False)
        ok, resp = self.client.command("SET_SCREENS:" + compact)
        if ok:
            self.set_status("Écrans Perso sauvegardés sur ESPerdu (SET_SCREENS).", GREEN)
            messagebox.showinfo("Écrans Perso", "Écrans personnalisés envoyés et appliqués sur ESPerdu !")
        else:
            messagebox.showerror("Erreur USB", resp)

    def reset_screens_defaults(self):
        self.screens_data = default_custom_screens()
        self._load_screen_page_into_ui(0)
        self.set_status("Écrans Perso réinitialisés aux valeurs par défaut (non envoyés).", ORANGE)

    # ---- TAB 5: CRASH / ICE & LOCAL SETTINGS ----
    def _build_ice_tab(self):
        bar = tk.Frame(self.tab_ice, bg=CARD, padx=14, pady=10, highlightthickness=1, highlightbackground=BORDER)
        bar.pack(fill="x", pady=(0, 10))
        tk.Label(bar, text="Alerte Chute, Fiche Médicale ICE & Réglages Locaux",
                 bg=CARD, fg=CYAN, font=("Segoe UI", 11, "bold")).pack(side="left")
        self._make_btn(bar, "💾 Enregistrer sur ESPerdu", self.save_config_usb, bg=GREEN).pack(side="right", padx=4)
        self._make_btn(bar, "📥 Lire depuis ESPerdu", self.load_config_usb, bg=CYAN).pack(side="right", padx=4)

        form = tk.Frame(self.tab_ice, bg=CARD, padx=16, pady=14, highlightthickness=1, highlightbackground=BORDER)
        form.pack(fill="both", expand=True)

        self.cfg_vars = {}
        fields = [
            ("rider_callsign", "Indicatif Kiroule (8 car.)"),
            ("hr_max_bpm", "FC Max (bpm)"),
            ("crash_sensitivity", "Sensibilité Chute (0=XC 4.5G, 1=Trail 5.5G, 2=Enduro 6.5G)"),
            ("ice_name", "Fiche ICE · Nom & Prénom"),
            ("ice_phone", "Fiche ICE · Téléphone Urgence"),
            ("ice_blood", "Fiche ICE · Groupe Sanguin"),
            ("ice_notes", "Fiche ICE · Allergies / Notes Médicales"),
            ("wifi_ssid", "Wi-Fi Sync · SSID"),
            ("wifi_pass", "Wi-Fi Sync · Mot de passe"),
        ]
        for idx, (key, label) in enumerate(fields):
            tk.Label(form, text=label, bg=CARD, fg=MUTED, anchor="w").grid(row=idx, column=0, sticky="w", pady=5, padx=(0, 14))
            var = tk.StringVar()
            ent = tk.Entry(form, textvariable=var, bg="#0a0d14", fg="#fff", insertbackground="#fff",
                           relief="flat", width=44, font=("Segoe UI", 10))
            ent.grid(row=idx, column=1, sticky="ew", pady=5)
            self.cfg_vars[key] = var
        form.columnconfigure(1, weight=1)

    # ---- TAB 6: MAPS & GPX ----
    def _build_maps_tab(self):
        box = tk.Frame(self.tab_maps, bg=CARD, padx=16, pady=14, highlightthickness=1, highlightbackground=BORDER)
        box.pack(fill="x", pady=(0, 10))
        tk.Label(box, text="Outils Carto (.emap), Validation GPX, Historique .FIT & MicroSD", bg=CARD, fg=CYAN,
                 font=("Segoe UI", 11, "bold")).pack(anchor="w")

        row = tk.Frame(box, bg=CARD)
        row.pack(fill="x", pady=10)
        self._make_btn(row, "📂 Lister Fichiers SD (USB)", self.list_files_usb, bg=CYAN).pack(side="left", padx=(0, 8))
        self._make_btn(row, "✅ Valider un GPX...", self.validate_gpx_dialog, bg=GREEN).pack(side="left", padx=4)
        self._make_btn(row, "📊 Inspecter .FIT / /rides/...", self.inspect_fit_rides_dialog, bg=CARD2, fg=CYAN).pack(side="left", padx=4)
        self._make_btn(row, "💾 Préparer MicroSD...", self.prepare_sd_dialog, bg=ORANGE).pack(side="left", padx=4)

        # Import GPX by URL row
        url_row = tk.Frame(box, bg=CARD)
        url_row.pack(fill="x", pady=(4, 2))
        tk.Label(url_row, text="Import GPX par URL (VisuGPX / lien direct .gpx) :", bg=CARD, fg=MUTED,
                 font=("Segoe UI", 9)).pack(side="left", padx=(0, 8))
        self.gpx_url_var = tk.StringVar()
        tk.Entry(url_row, textvariable=self.gpx_url_var, bg="#0a0d14", fg="#fff",
                 insertbackground="#fff", relief="flat", font=("Segoe UI", 10)).pack(side="left", fill="x", expand=True, padx=(0, 8))
        self._make_btn(url_row, "🌐 Télécharger & Valider", self.import_gpx_from_url, bg=GREEN).pack(side="right")

        self.maps_log = scrolledtext.ScrolledText(
            self.tab_maps, bg="#090c12", fg="#cbd5e1", font=("Consolas", 10), relief="flat", padx=10, pady=10
        )
        self.maps_log.pack(fill="both", expand=True)

    # ---- ACTIONS ----
    def set_status(self, msg: str, color=MUTED):
        self.status_lbl.config(text=msg, fg=color)

    def refresh_ports(self):
        ports = UsbDeviceClient.list_ports()
        self._ports_map = {desc: dev for dev, desc in ports}
        vals = [desc for _, desc in ports]
        self.port_combo["values"] = vals
        if vals:
            self.port_combo.current(0)
            self.set_status(f"{len(vals)} port(s) USB détecté(s).", CYAN)
        else:
            self.port_var.set("")
            self.set_status("Aucun port USB détecté — Branchez ESPerdu en USB-C.", MUTED)

    def _selected_port(self):
        return self._ports_map.get(self.port_var.get())

    def toggle_connect(self):
        if self.client.ser:
            self.client.disconnect()
            self.conn_btn.config(text="Connecter USB", bg=GREEN, fg="#000")
            self.set_status("Déconnecté.", MUTED)
            return
        port = self._selected_port()
        if not port:
            messagebox.showwarning("USB", "Sélectionnez d'abord un port USB.")
            return
        ok, msg = self.client.connect(port)
        if ok:
            self.conn_btn.config(text="Déconnecter", bg=RED, fg="#fff")
            self.set_status(f"Connecté : {msg}", GREEN)
            self.run_diag()
        else:
            messagebox.showerror("Erreur USB", msg)

    def run_diag(self):
        ok, resp = self.client.command("DIAG")
        self.diag_text.delete("1.0", "end")
        if ok:
            try:
                parsed = json.loads(resp)
                self.diag_text.insert("end", json.dumps(parsed, indent=2, ensure_ascii=False))
            except Exception:
                self.diag_text.insert("end", resp)
        else:
            self.diag_text.insert("end", f"Erreur : {resp}\n")

    def trigger_crash_test(self):
        ok, resp = self.client.command("CRASH_TEST")
        self.set_status(resp, ORANGE if ok else RED)

    def reboot_device(self):
        ok, resp = self.client.command("REBOOT")
        self.set_status(resp, CYAN if ok else RED)

    def load_garage_usb(self):
        ok, resp = self.client.command("GET_BIKES")
        if ok:
            self.garage_text.delete("1.0", "end")
            self.garage_text.insert("end", json.dumps(json.loads(resp), indent=2, ensure_ascii=False))
            self.set_status("Garage chargé depuis ESPerdu.", GREEN)
        else:
            messagebox.showerror("Garage", resp)

    def save_garage_usb(self):
        try:
            obj = json.loads(self.garage_text.get("1.0", "end"))
            compact = json.dumps(obj, separators=(",", ":"))
        except Exception as exc:
            messagebox.showerror("JSON invalide", str(exc))
            return
        ok, resp = self.client.command("SET_BIKES:" + compact)
        if ok:
            messagebox.showinfo("Garage", "Garage vélos sauvegardé sur ESPerdu !")
        else:
            messagebox.showerror("Erreur", resp)

    def load_config_usb(self):
        ok, resp = self.client.command("GET_CONFIG")
        if not ok:
            messagebox.showerror("Réglages", resp)
            return
        self.config_data = json.loads(resp)
        for k, var in self.cfg_vars.items():
            var.set(str(self.config_data.get(k, "")))
        self.set_status("Réglages & Fiche ICE chargés depuis ESPerdu.", GREEN)

    def save_config_usb(self):
        for k, var in self.cfg_vars.items():
            val = var.get()
            if k in ("hr_max_bpm", "crash_sensitivity"):
                try:
                    self.config_data[k] = int(val)
                except ValueError:
                    pass
            else:
                self.config_data[k] = val
        compact = json.dumps(self.config_data, separators=(",", ":"))
        ok, resp = self.client.command("SET_CONFIG:" + compact)
        if ok:
            messagebox.showinfo("Réglages", "Réglages locaux & Fiche ICE enregistrés !")
        else:
            messagebox.showerror("Erreur", resp)

    def _log_maps(self, txt: str, clear: bool = False):
        def _do():
            if clear:
                self.maps_log.delete("1.0", "end")
            self.maps_log.insert("end", txt + "\n")
            self.maps_log.see("end")
        self.after(0, _do)

    def list_files_usb(self):
        ok, resp = self.client.command("LIST_FILES")
        self.maps_log.delete("1.0", "end")
        if ok:
            self.maps_log.insert("end", json.dumps(json.loads(resp), indent=2, ensure_ascii=False))
        else:
            self.maps_log.insert("end", f"Erreur : {resp}\n")

    def validate_gpx_dialog(self):
        p = filedialog.askopenfilename(filetypes=[("GPX files", "*.gpx")])
        if not p:
            return
        script = os.path.join(REPO_ROOT, "tools", "gpx_validator.py")
        res = subprocess.run([sys.executable, script, p], capture_output=True, text=True)
        self.maps_log.delete("1.0", "end")
        self.maps_log.insert("end", res.stdout + res.stderr)

    def _download_gpx_url_bytes(self, url: str) -> tuple[bytes, str]:
        """Download GPX bytes from a direct URL or VisuGPX page URL."""
        candidates = [url]
        parsed = urllib.parse.urlparse(url)
        if "visugpx.com" in parsed.netloc.lower() and not url.lower().endswith(".gpx"):
            sep = "&" if parsed.query else "?"
            candidates.append(f"{url}{sep}download=1")
            slug = parsed.path.strip("/").split("/")[-1]
            if slug:
                candidates.append(f"https://www.visugpx.com/download.php?id={slug}")

        last_err = None
        for cand in candidates:
            try:
                req = urllib.request.Request(
                    cand,
                    headers={"User-Agent": "ESPerduManager/1.1 (+https://rcztracker.duckdns.org/esperdu)"}
                )
                with urllib.request.urlopen(req, timeout=15) as resp:
                    data = resp.read()
                    if b"<gpx" in data[:2048].lower() or b"<trkpt" in data.lower():
                        cd = resp.headers.get("Content-Disposition", "")
                        m = re.search(r'filename="?([^";]+)"?', cd)
                        if m:
                            fname = m.group(1)
                        else:
                            fname = os.path.basename(urllib.parse.urlparse(cand).path) or "trace_url.gpx"
                        if not fname.lower().endswith(".gpx"):
                            fname += ".gpx"
                        return data, fname
            except Exception as exc:
                last_err = exc
        raise RuntimeError(f"Impossible de récupérer un GPX valide depuis {url} ({last_err or 'contenu non-GPX'})")

    def import_gpx_from_url(self):
        url = self.gpx_url_var.get().strip()
        if not url or not url.startswith(("http://", "https://")):
            messagebox.showwarning("Import GPX URL", "Saisissez une URL valide commençant par http:// ou https://")
            return

        self._log_maps(f"Téléchargement GPX depuis {url} ...", clear=True)

        def worker():
            try:
                raw_bytes, fname = self._download_gpx_url_bytes(url)
                xml_text = raw_bytes.decode("utf-8", errors="replace")
                if gpx_validator is not None:
                    info = gpx_validator.analyze_gpx_xml(xml_text, default_name=fname, size_kb=len(raw_bytes) / 1024.0)
                    report = gpx_validator.format_report(info)
                else:
                    report = f"GPX téléchargé : {fname} ({len(raw_bytes) / 1024.0:.1f} KB)"
                self._log_maps(report)
                self.after(0, lambda: self._offer_save_or_upload_gpx(raw_bytes, fname))
            except Exception as exc:
                self._log_maps(f"ERREUR Import URL : {exc}")
                self.after(0, lambda: self.set_status(f"Échec import GPX URL : {exc}", RED))

        threading.Thread(target=worker, daemon=True).start()

    def _offer_save_or_upload_gpx(self, raw_bytes: bytes, fname: str):
        safe_name = re.sub(r"[^a-zA-Z0-9._-]", "_", fname)
        if not safe_name.lower().endswith(".gpx"):
            safe_name += ".gpx"

        choice = messagebox.askyesnocancel(
            "GPX Validé — Destination",
            f"Le fichier '{safe_name}' ({len(raw_bytes)/1024:.1f} KB) est valide !\n\n"
            "• OUI : Envoyer directement vers ESPerdu Wi-Fi (http://esperdu.local/upload)\n"
            "• NON : Enregistrer dans le dossier /gpx/ de la MicroSD (ou disque local)\n"
            "• Annuler : Ne pas enregistrer"
        )
        if choice is None:
            return
        if choice:
            threading.Thread(target=self._upload_gpx_wifi, args=(raw_bytes, safe_name), daemon=True).start()
        else:
            dest = filedialog.asksaveasfilename(
                title="Enregistrer le GPX (ex: SD:/gpx/)",
                initialfile=safe_name,
                defaultextension=".gpx",
                filetypes=[("GPX files", "*.gpx")],
            )
            if dest:
                with open(dest, "wb") as f:
                    f.write(raw_bytes)
                self._log_maps(f"Enregistré sur disque / MicroSD : {dest}")
                self.set_status(f"GPX enregistré : {os.path.basename(dest)}", GREEN)

    def _upload_gpx_wifi(self, raw_bytes: bytes, fname: str):
        boundary = f"----ESPerduBoundary{int(time.time() * 1000)}"
        body = (
            f"--{boundary}\r\n"
            f'Content-Disposition: form-data; name="gpx"; filename="{fname}"\r\n'
            f"Content-Type: application/gpx+xml\r\n\r\n"
        ).encode("utf-8") + raw_bytes + f"\r\n--{boundary}--\r\n".encode("utf-8")
        req = urllib.request.Request(
            "http://esperdu.local/upload",
            data=body,
            headers={"Content-Type": f"multipart/form-data; boundary={boundary}"},
            method="POST",
        )
        try:
            with urllib.request.urlopen(req, timeout=10) as resp:
                self._log_maps(f"Envoi Wi-Fi vers http://esperdu.local/upload réussi (HTTP {resp.status}) !")
                self.after(0, lambda: self.set_status(f"GPX '{fname}' envoyé sur ESPerdu Wi-Fi !", GREEN))
        except Exception as exc:
            self._log_maps(f"ESPerdu Wi-Fi injoignable ({exc}). Enregistrez le fichier sur la MicroSD (/gpx/).")
            self.after(0, lambda: self.set_status("Wi-Fi ESPerdu injoignable", ORANGE))

    def inspect_fit_rides_dialog(self):
        """Inspect a /rides/ (or /tracks/) folder on MicroSD or a single .fit file, plus USB summary."""
        lines = ["=== Inspection .FIT & Historique /rides/ ==="]
        if self.client.ser and self.client.ser.is_open:
            ok, resp = self.client.command("LIST_FILES")
            if ok:
                try:
                    files_json = json.loads(resp)
                    tracks = files_json.get("tracks", [])
                    rides = files_json.get("rides", [])
                    lines.append(f"[USB] /tracks/ : {len(tracks)} fichier(s) | /rides/ : {len(rides)} fichier(s)")
                    for item in rides + tracks:
                        lines.append(f"  - {item.get('name')} ({item.get('size', 0) / 1024.0:.1f} KB)")
                except Exception:
                    pass

        folder = filedialog.askdirectory(title="Sélectionnez le dossier /rides/ (ou racine MicroSD) à inspecter")
        if not folder:
            fit_path = filedialog.askopenfilename(
                title="Ou sélectionnez un fichier .fit individuel",
                filetypes=[("ANT+ FIT / GPX", "*.fit *.gpx"), ("All files", "*.*")]
            )
            if not fit_path:
                if len(lines) > 1:
                    self._log_maps("\n".join(lines), clear=True)
                return
            targets = [fit_path]
        else:
            # If user picked SD root containing /rides/ or /tracks/, scan them automatically
            scan_dirs = [folder]
            for sub in ("rides", "tracks"):
                sub_p = os.path.join(folder, sub)
                if os.path.isdir(sub_p):
                    scan_dirs.append(sub_p)
            targets = []
            seen = set()
            for d in scan_dirs:
                for entry in sorted(os.listdir(d)):
                    full = os.path.join(d, entry)
                    if os.path.isfile(full) and entry.lower().endswith((".fit", ".gpx")) and full not in seen:
                        seen.add(full)
                        targets.append(full)
            lines.append(f"Dossier inspecté : {folder} ({len(targets)} sortie(s) trouvée(s))")

        fit_count = 0
        gpx_count = 0
        for path in targets:
            if path.lower().endswith(".fit"):
                fit_count += 1
                info = inspect_fit_file(path)
                status = "VALIDE (.FIT)" if info["valid_fit"] else "INVALIDE / CORROMPU"
                lines.append(
                    f"  [FIT] {info['name']} | {info['size_bytes'] / 1024.0:.1f} KB | {info['modified']} | "
                    f"{status} | Proto v{info['protocol_version']} | Profil v{info['profile_version']} | "
                    f"Data {info['data_size']} B"
                )
            elif path.lower().endswith(".gpx"):
                gpx_count += 1
                if gpx_validator is not None:
                    try:
                        ginfo = gpx_validator.analyze_gpx(path)
                        lines.append(
                            f"  [GPX] {os.path.basename(path)} | {ginfo['distance_m']/1000.0:.2f} km | "
                            f"D+ {ginfo['dplus_m']:.0f} m | {ginfo['waypoint_count']} wpt | "
                            f"{len(ginfo['climbs'])} côte(s)"
                        )
                    except Exception as exc:
                        lines.append(f"  [GPX] {os.path.basename(path)} | Erreur lecture : {exc}")
                else:
                    lines.append(f"  [GPX] {os.path.basename(path)} | {os.path.getsize(path)/1024.0:.1f} KB")

        lines.append(f"Total inspecté : {fit_count} fichier(s) .FIT, {gpx_count} fichier(s) .GPX.")
        self._log_maps("\n".join(lines), clear=True)
        self.set_status(f"Inspection terminée : {fit_count} .FIT, {gpx_count} .GPX", CYAN)

    def prepare_sd_dialog(self):
        d = filedialog.askdirectory(title="Sélectionnez la racine de votre carte MicroSD")
        if not d:
            return
        script = os.path.join(REPO_ROOT, "tools", "prepare_sd.py")
        res = subprocess.run([sys.executable, script, "--out", d], capture_output=True, text=True)
        self.maps_log.delete("1.0", "end")
        self.maps_log.insert("end", res.stdout + res.stderr)

    def _selected_env(self):
        lbl = self.variant_var.get()
        for env, text in VARIANTS:
            if text == lbl:
                return env
        return "esperdu_slim"

    def _append_ota(self, txt: str):
        self.after(0, lambda: (self.ota_log.insert("end", txt + "\n"), self.ota_log.see("end")))

    def check_online_update(self):
        def worker():
            self._append_ota(f"Interrogation de {LATEST_JSON_URL} ...")
            try:
                with urllib.request.urlopen(LATEST_JSON_URL, timeout=10) as r:
                    self.latest_manifest = json.loads(r.read().decode("utf-8"))
                self._append_ota(f"Dernière version disponible : v{self.latest_manifest.get('version')}")
                self._append_ota(f"Notes : {self.latest_manifest.get('notes', '')}")
            except Exception as exc:
                self._append_ota(f"Hors-ligne ou serveur indisponible ({exc}). Les binaires locaux restent utilisables.")
        threading.Thread(target=worker, daemon=True).start()

    def _run_esptool(self, port: str, bin_path: str):
        # Disconnect serial monitor before flashing
        self.client.disconnect()
        self.after(0, lambda: self.conn_btn.config(text="Connecter USB", bg=GREEN, fg="#000"))

        cmd = [
            sys.executable, "-m", "esptool",
            "--chip", "esp32s3", "--port", port, "--baud", "921600",
            "--before", "default_reset", "--after", "hard_reset",
            "write_flash", "-z", "--flash_mode", "dio", "--flash_freq", "80m", "--flash_size", "16MB",
            "0x10000", bin_path
        ]
        self._append_ota("Exécution : " + " ".join(cmd))
        proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        for line in proc.stdout:
            self._append_ota(line.rstrip())
        rc = proc.wait()
        self._append_ota("SUCCÈS FLASH USB !" if rc == 0 else f"ÉCHEC FLASH (code {rc})")

    def flash_online_or_local(self):
        port = self._selected_port()
        if not port:
            messagebox.showwarning("USB", "Sélectionnez un port USB avant de flasher.")
            return
        env = self._selected_env()

        def worker():
            local_bin = os.path.join(REPO_ROOT, "web", "firmware", env, "firmware.bin")
            if self.latest_manifest and env in self.latest_manifest.get("targets", {}):
                url = self.latest_manifest["targets"][env]["url"]
                self._append_ota(f"Téléchargement {url} ...")
                try:
                    tmp = os.path.join(tempfile.gettempdir(), f"{env}_latest.bin")
                    urllib.request.urlretrieve(url, tmp)
                    self._run_esptool(port, tmp)
                    return
                except Exception as exc:
                    self._append_ota(f"Download échoué ({exc}), repli sur binaire local...")
            if os.path.exists(local_bin):
                self._run_esptool(port, local_bin)
            else:
                self._append_ota(f"Binaire introuvable : {local_bin}")

        threading.Thread(target=worker, daemon=True).start()

    def flash_custom_bin(self):
        port = self._selected_port()
        if not port:
            messagebox.showwarning("USB", "Sélectionnez un port USB.")
            return
        p = filedialog.askopenfilename(filetypes=[("ESP32 Firmware", "*.bin")])
        if p:
            threading.Thread(target=self._run_esptool, args=(port, p), daemon=True).start()


def main():
    app = ESPerduManagerApp()
    app.mainloop()


if __name__ == "__main__":
    main()
