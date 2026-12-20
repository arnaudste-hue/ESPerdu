# ESPerdu OS — Compilation, Flash & Préparation Carte SD

## 1. Prérequis

* **PlatformIO Core >= 6.1** (CLI `pio` ou extension VS Code PlatformIO IDE)
* **Python 3.10+** + `pillow` (pour les outils PC `tools/tile_builder.py` et `tools/gpx_validator.py`)
* Un câble **USB-C Data** relié à la carte Waveshare ESP32-S3

---

## 2. Environnements de Compilation (`firmware/platformio.ini`)

| Environnement | Matériel cible | Particularités |
| :--- | :--- | :--- |
| `esperdu_slim` | **Version A — Slim HFR** | 2,41" RM690B0 450×600 · 2 boutons · 1 Hz GNSS |
| `esperdu_slim_demo` | **Version A (Mode Démo)** | Simule une sortie complète sur carte Waveshare nue (sans capteurs soudés) |
| `esperdu_enduro` | **Version B — Enduro Armor** | 2,41" RM690B0 · 4 boutons gants · Rain-Lock · 5 Hz GNSS |
| `esperdu_ultraraid` | **Version C — Ultra-Raid** | 2,41" RM690B0 · LoRa SX1262 868 MHz + Pont ANT+ nRF52840 |
| `esperdu_round` | **Version D — Top-Cap Round** | 1,75" CO5300 466×466 · Interface circulaire native · SDMMC 1-bit |

### Compiler une version
```bash
cd firmware
pio run -e esperdu_slim
```

### Compiler toutes les versions d'un coup
```bash
cd firmware
pio run
```

### Flasher sur la carte Waveshare (USB-C)
```bash
cd firmware
pio run -e esperdu_slim -t upload
pio device monitor -b 115200
```

> [!TIP]
> **Tester sur carte Waveshare nue dès réception** : Flashez l'environnement `esperdu_slim_demo` (`pio run -e esperdu_slim_demo -t upload`). Le simulateur embarqué (`DemoSimulator`) anime la carte, la trace GPX verte, la vitesse, le cardio, le VAE et le profil altimétrique sans qu'aucun capteur externe ne soit encore câblé.

---

## 3. Préparation de la Carte MicroSD (FAT32 · 16 ou 32 Go)

Au premier démarrage, ESPerdu OS crée automatiquement l'arborescence suivante :
```text
SD:/
├── config.json              # Configuration utilisateur (HR max, Wi-Fi, profil énergie)
├── gpx/                     # Traces GPX à suivre (Trailforks, Komoot, Strava)
│   └── bois_du_cerf.gpx
├── tracks/                  # Sorties enregistrées automatiquement par ESPerdu
│   └── ESPerdu_20261219_104200.gpx
└── maps/                    # Tuiles cartographiques hors-ligne AMOLED RGB565
    └── 15/
        └── 16998/
            └── 11412.bin
```

### Générer des cartes hors-ligne AMOLED (`tools/tile_builder.py`)
```bash
pip install -r tools/requirements.txt

# 1. Valider votre trace GPX
python tools/gpx_validator.py examples/bois_du_cerf_demo.gpx

# 2. Télécharger & convertir les tuiles OpenTopoMap en thème sombre AMOLED
python tools/tile_builder.py \
  --gpx examples/bois_du_cerf_demo.gpx \
  --zooms 13,14,15 \
  --style opentopo \
  --out ./sd_card

# 3. Copier le dossier ./sd_card/maps sur la racine de la carte MicroSD
```

---

## 4. Synchronisation GPX par Wi-Fi (Sans retirer la MicroSD)

1. Ouvrir l'écran **Réglages** (appui long sur `BTN_1` ou swipe jusqu'au 4e écran).
2. Toucher **Wi-Fi Sync GPX** pour activer le point d'accès local.
3. Connecter un smartphone ou PC au réseau Wi-Fi **`ESPerdu-Sync`** (mot de passe par défaut : `esperdu2026`, modifiable dans `/config.json`).
4. Ouvrir **`http://192.168.4.1`** dans le navigateur :
   * **Uploader** des traces `.gpx` directement dans `/gpx/` (chargées immédiatement).
   * **Télécharger** vos sorties enregistrées depuis `/tracks/` pour les importer sur Strava / Komoot / Trailforks.
   * **Consulter** l'état JSON en direct (`/api/status`).
5. Couper le Wi-Fi Sync dès le transfert terminé pour préserver la batterie.
