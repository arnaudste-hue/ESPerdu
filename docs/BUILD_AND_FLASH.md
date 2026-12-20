# ESPerdu OS v1.1.0 — Compilation, Flash & Préparation Carte SD

## 1. Prérequis

* **PlatformIO Core >= 6.1** (CLI `pio` ou extension VS Code PlatformIO IDE)
* **Python 3.10+** + `pillow` (pour les outils PC `tools/tile_builder.py` et `tools/gpx_validator.py`)
* Un câble **USB-C Data** relié à votre carte Waveshare 2.41" / 1.75" ou LILYGO T4-S3

---

## 2. Environnements de Compilation (`firmware/platformio.ini`)

| Environnement | Matériel cible | Particularités |
| :--- | :--- | :--- |
| **`esperdu_core_waveshare`** *(défaut)* | **ESPerdu Core — Option W (Waveshare 2.41")** | `RM690B0` 450×600 · IMU/RTC intégrés · 2 boutons · 5 Hz GNSS |
| `esperdu_core_waveshare_demo` | **ESPerdu Core — Option W (Mode Démo)** | Simule une sortie complète sur carte Waveshare nue (sans capteurs soudés) |
| **`esperdu_core_t4s3_pro`** | **ESPerdu Core — Option T4-S3 Pro (Backpack)** | LILYGO T4-S3 · `SY6970` + `CST226SE` · `BTN_1=GPIO 21` (RTC) · Piézo `GPIO 38` · `UBX-RXM-PMREQ` |
| **`esperdu_core_t4s3_qwiic`** | **ESPerdu Core — Option T4-S3 Qwiic (0 soudure)** | LILYGO T4-S3 · `SY6970` + `CST226SE` · 1 bouton sur `BOOT (GPIO 0)` · `UBX-RXM-PMREQ` |
| `esperdu_ultraraid` | **ESPerdu Ultra-Raid (Waveshare 2.41")** | LoRa `SX1262` 868 MHz + Pont ANT+ `nRF52840` + LiPo 4000 mAh |
| `esperdu_round` | **ESPerdu Top-Cap Round (Waveshare 1.75")** | `CO5300` 466×466 · UI circulaire native · `AXP2101` · SDMMC 1-bit |

### Compiler une version
```bash
cd firmware
pio run -e esperdu_core_waveshare
# ou pour LILYGO T4-S3 Pro :
pio run -e esperdu_core_t4s3_pro
```

### Compiler toutes les cibles de la gamme
```bash
cd firmware
pio run -e esperdu_core_waveshare -e esperdu_core_waveshare_demo -e esperdu_core_t4s3_pro -e esperdu_core_t4s3_qwiic -e esperdu_ultraraid -e esperdu_round
```

### Flasher par USB-C
```bash
cd firmware
pio run -e esperdu_core_waveshare -t upload
pio device monitor -b 115200
```

> [!TIP]
> **Tester sur carte Waveshare nue dès réception** : Flashez `esperdu_core_waveshare_demo` (`pio run -e esperdu_core_waveshare_demo -t upload`). Le simulateur embarqué (`DemoSimulator`) anime la carte, la trace GPX, ClimbPro, la vitesse, le cardio et le VAE sans aucun capteur externe câblé.

---

## 3. Préparation de la Carte MicroSD (FAT32 · 16 ou 32 Go)

Au premier démarrage, ESPerdu OS v1.1.0 crée et utilise l'arborescence suivante :
```text
SD:/
├── config.json              # Configuration globale (profil d'activité, HR max, Wi-Fi, énergie, altimètre)
├── bikes.json               # Garage multi-vélos (jusqu'à 6 vélos, PSI suspensions, bars pneus, entretien)
├── screens.json             # Jusqu'à 3 pages de données personnalisées (layouts 2×2 / 2×3 / Hero 1+4)
├── pois.json                # Waypoints / POI terrain (Eau, Sommet, Abri, Danger)
├── gpx/                     # Traces GPX 1.1 à suivre (Trailforks, Komoot, Strava, VisuGPX)
│   └── bois_du_cerf.gpx
├── tracks/                  # Sorties enregistrées en GPX 1.1 + résumés JSON compagnons
│   ├── ESPerdu_20261220_104200.gpx
│   └── ESPerdu_20261220_104200.json
├── rides/                   # Exports binaires natifs Garmin/ANT+ .FIT v2.0 (Strava, Intervals.icu)
│   └── ESPerdu_20261220_104200.fit
└── maps/                    # Tuiles cartographiques hors-ligne AMOLED RGB565
    └── 15/16998/11412.bin
```

### Générer des cartes hors-ligne AMOLED (`tools/tile_builder.py`)
```bash
pip install -r tools/requirements.txt
python tools/gpx_validator.py examples/bois_du_cerf_demo.gpx
python tools/tile_builder.py --gpx examples/bois_du_cerf_demo.gpx --zooms 13,14,15 --style opentopo --out ./sd_card
```

---

## 4. Synchronisation GPX, FIT & OTA Wi-Fi (`http://esperdu.local`)

1. Ouvrir **Réglages → Portail Wi-Fi** sur l'écran AMOLED et scanner le **QR Code** (AP `ESPerdu-Sync`).
2. Ouvrir **`http://esperdu.local`** (ou `http://192.168.4.1`) dans le navigateur :
   * **Uploader** des traces `.gpx` dans `/gpx/` et télécharger vos sorties `.gpx` (`/tracks/`) ou `.fit` (`/rides/`).
   * **Configurer** le Garage Vélos (`/bikes.json`), les Écrans Perso (`/screens.json`) et la Fiche ICE.
   * **Mettre à jour le firmware sans fil (OTA)** via `POST /update` sans ouvrir le bouchon USB-C étanche.
