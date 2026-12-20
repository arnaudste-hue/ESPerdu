#!/usr/bin/env python3
"""
ESPerdu Manager — Application Desktop PC (Windows) & Mac (macOS)
================================================================
Gestion USB-C complète de votre compteur GPS VTT/VAE ESPerdu :
  1. Détection automatique USB (COM / /dev/cu.usbmodem*) & Diagnostic I2C
  2. Mises à jour & Flash USB-C en 1 clic (en ligne latest.json ou .bin local)
  3. Éditeur Garage Vélos (Musculaire/VTTAE, PSI suspensions, bars pneus, entretien)
  4. Éditeur Alerte Chute, Fiche Médicale ICE & Réglages Locaux
  5. Gestion MicroSD, Validation GPX & Génération Cartes Hors-Ligne (.emap)
"""

import json
import os
import subprocess
import sys
import tempfile
import threading
import time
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

VARIANTS = [
    ("esperdu_slim",      "Version A · Slim HFR (2,41\" · 2 boutons)"),
    ("esperdu_slim_demo", "Mode Démo · Carte Waveshare nue"),
    ("esperdu_enduro",    "Version B · Enduro Armor (4 boutons · 5 Hz)"),
    ("esperdu_ultraraid", "Version C · Ultra-Raid (LoRa 868 + ANT+)"),
    ("esperdu_round",     "Version D · Top-Cap Round (1,75\" rond)"),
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
        self.title("ESPerdu Manager — PC & Mac USB Suite (v1.0.0)")
        self.geometry("1020x700")
        self.minsize(900, 620)
        self.configure(bg=BG)

        self.client = UsbDeviceClient()
        self.garage_data = {"active_idx": 0, "bikes": []}
        self.config_data = {}
        self.latest_manifest = None

        self._configure_styles()
        self._build_header()
        self._build_tabs()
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
        self.tab_ice = ttk.Frame(self.nb, style="Dark.TFrame")
        self.tab_maps = ttk.Frame(self.nb, style="Dark.TFrame")

        self.nb.add(self.tab_diag, text=" 🔌 Appareil & Diagnostic ")
        self.nb.add(self.tab_ota, text=" ⚡ Flash & Mises à jour ")
        self.nb.add(self.tab_garage, text=" 🚲 Garage Vélos ")
        self.nb.add(self.tab_ice, text=" 🛟 Chute / ICE & Réglages ")
        self.nb.add(self.tab_maps, text=" 🗺️ Cartes & GPX ")

        self._build_diag_tab()
        self._build_ota_tab()
        self._build_garage_tab()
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

    # ---- TAB 4: CRASH / ICE & LOCAL SETTINGS ----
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

    # ---- TAB 5: MAPS & GPX ----
    def _build_maps_tab(self):
        box = tk.Frame(self.tab_maps, bg=CARD, padx=16, pady=14, highlightthickness=1, highlightbackground=BORDER)
        box.pack(fill="x", pady=(0, 10))
        tk.Label(box, text="Outils Carto (.emap), Validation GPX & MicroSD", bg=CARD, fg=CYAN,
                 font=("Segoe UI", 11, "bold")).pack(anchor="w")

        row = tk.Frame(box, bg=CARD)
        row.pack(fill="x", pady=10)
        self._make_btn(row, "📂 Lister Fichiers SD (USB)", self.list_files_usb, bg=CYAN).pack(side="left", padx=(0, 8))
        self._make_btn(row, "✅ Valider un GPX...", self.validate_gpx_dialog, bg=GREEN).pack(side="left", padx=4)
        self._make_btn(row, "💾 Préparer MicroSD...", self.prepare_sd_dialog, bg=ORANGE).pack(side="left", padx=4)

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
            self.conn_btn.config(text="Connecter USB", bg=GREEN)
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
