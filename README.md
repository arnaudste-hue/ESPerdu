<div align="center">

# ESPerdu

### Le compteur GPS VTT / VTTAE AMOLED 100 % Open-Source, imprimable en 3D et réparable

[![ESP32-S3](https://img.shields.io/badge/MCU-ESP32--S3%20Dual--Core-E7352C?style=for-the-badge&logo=espressif&logoColor=white)](firmware/platformio.ini)
[![LVGL 8.3](https://img.shields.io/badge/UI-LVGL%208.3%20%C2%B7%2060%20fps-00A8E8?style=for-the-badge)](firmware/include/lv_conf.h)
[![4 Boîtiers 3D](https://img.shields.io/badge/3D%20FDM-4%20Variantes%20%C2%B7%200%25%20Support-F97316?style=for-the-badge)](stl_fdm/PRINT_GUIDE.md)
[![License: MIT](https://img.shields.io/badge/Licence-MIT-22C55E?style=for-the-badge)](LICENSE)

**4 boîtiers étanches PETG + TPU · 1 OS unifié (`ESPerdu OS v1.1.0`) · ~102 à 175 € TTC pièces UE · Zéro abonnement**

[Site vitrine & Simulateurs](https://rcztracker.duckdns.org/esperdu/index.html) · [Web Flasher 1-Clic](https://rcztracker.duckdns.org/esperdu/install.html) · [Guide d'impression 3D](stl_fdm/PRINT_GUIDE.md) · [Documentation](docs/ARCHITECTURE.md)

<br>

<img src="docs/images/hero_studio.jpg" alt="ESPerdu Slim HFR — Face avant AMOLED et face arrière fixation Garmin quart-de-tour" width="100%">

</div>

---

## Pourquoi ESPerdu ?

* **Lisibilité plein soleil & contraste infini** : dalle **AMOLED 800 nits** fond noir pur (`#000000`) pilotée en QSPI DMA 40 MHz à **60 fps** avec ajustement automatique de luminosité (`VEML7700`).
* **Taillé pour le vrai VTT & VTTAE** : cartes OpenStreetMap hors-ligne, guidage Turn-by-Turn, **détection de chute 3 niveaux + Fiche médicale ICE**, **détecteur de sauts (Air-Time)**, **Rain-Lock** pour la pluie/gants, et support natif des moteurs VAE (**Specialized Turbo, Shimano STEPS/EP8, Giant SyncDrive, ANT+ LEV**).
* **Imprimable chez soi, sans support, réparable** : 4 boîtiers conçus pour l'impression **FDM 0 % support** (PETG/ASA + joints/boutons TPU 95A), visserie inox M2.5 sur inserts laiton et fixation **Garmin quart-de-tour** vissable.
* **100 % libre, 0 % cloud imposé** : firmware C++17 PlatformIO, portail Wi-Fi local **`http://esperdu.local`** (QR Code sur l'écran), Web Flasher navigateur et application Desktop PC/Mac.

---

## Les 4 Versions Matérielles

Un seul socle logiciel, **quatre formats de boîtiers** adaptés à chaque pratique :

<table>
  <tr>
    <td width="50%" align="center">
      <img src="docs/images/variant_a_slim.jpg" alt="Version A — Slim HFR" width="100%"><br>
      <b>A · Slim HFR</b><br>
      <sub>AMOLED 2,41" (450×600) · Ultra-fin 19,2 mm · 112 g · 2 boutons · LiPo 2500 mAh</sub>
    </td>
    <td width="50%" align="center">
      <img src="docs/images/variant_b_enduro.jpg" alt="Version B — Enduro Armor" width="100%"><br>
      <b>B · Enduro Armor</b><br>
      <sub>AMOLED 2,41" · Format court 84 mm · Bumper TPU 95A · 4 boutons gants · GNSS 5 Hz</sub>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <img src="docs/images/variant_c_ultraraid.jpg" alt="Version C — Ultra-Raid LoRa" width="100%"><br>
      <b>C · Ultra-Raid LoRa</b><br>
      <sub>AMOLED 2,41" · LoRa SX1262 868 MHz (Kiroule/SOS) · Pont ANT+ LEV · LiPo 4000 mAh</sub>
    </td>
    <td width="50%" align="center">
      <img src="docs/images/variant_d_round.jpg" alt="Version D — Top-Cap Round" width="100%"><br>
      <b>D · Top-Cap Round</b><br>
      <sub>AMOLED 1,75" rond (466×466) · Bouchon de potence M6 · 68 g · UI circulaire native</sub>
    </td>
  </tr>
</table>

| Version | Nom | Dalle AMOLED | Spécificités Matérielles | Cible PlatformIO |
| :---: | :--- | :--- | :--- | :--- |
| **A** | **Slim HFR** | 2,41" `450×600` (`RM690B0`) | Ultra-fin 19,2 mm · 112 g · 2 boutons · LiPo 2500 mAh | `esperdu_slim` |
| **B** | **Enduro Armor** | 2,41" `450×600` (`RM690B0`) | Court 84 mm · Bumper TPU 95A · **4 boutons gants** · GNSS 5 Hz | `esperdu_enduro` |
| **C** | **Ultra-Raid** | 2,41" `450×600` (`RM690B0`) | **LoRa SX1262 868 MHz** (Kiroule/SOS) · **Pont ANT+ LEV nRF52840** · 4000 mAh | `esperdu_ultraraid` |
| **D** | **Top-Cap Round** | 1,75" `466×466` (`CO5300`) | Bouchon de potence M6 · 68 g · **UI circulaire native** · SDMMC 1-bit | `esperdu_round` |

---

## Interface `ESPerdu OS` (AMOLED 60 fps)

<table width="100%">
  <tr>
    <td width="33%" align="center">
      <img src="docs/images/ui_navigation.jpg" alt="Écran Navigation Carto OSM et Trace GPX" width="100%"><br>
      <b>Navigation & Carto Hors-Ligne</b><br>
      <sub>Tuiles OSM sombres RGB565, trace GPX fluo, guidage Turn-by-Turn & bandeau 3 champs</sub>
    </td>
    <td width="33%" align="center">
      <img src="docs/images/ui_telemetrie.jpg" alt="Écran Télémétrie VTT et VAE" width="100%"><br>
      <b>Télémétrie VTT / VTTAE</b><br>
      <sub>Vitesse XL, zones cardio BLE, batterie/mode/autonomie VAE, D+, cadence & chrono REC</sub>
    </td>
    <td width="33%" align="center">
      <img src="docs/images/ui_profil_controles.jpg" alt="Écran Profil Altimétrique et Contrôles Rapides" width="100%"><br>
      <b>Profil & Contrôles Gants</b><br>
      <sub>Pente temps réel, D+ restant, profil GPX en direct et raccourcis Rain-Lock / capteurs</sub>
    </td>
  </tr>
</table>

### Fonctionnalités Clés (`ESPerdu OS v1.1.0`)

* **Cartographie AMOLED, Track-Up & Guidage TBT** : tuiles hors-ligne RGB565 (cache LRU 12 tuiles PSRAM), mode **Track-Up (Cap en haut) & Pan tactile**, **Waypoints / POI `<wpt>`** (Eau, Sommet, Abri, Danger), **Back-to-Start / TracBack & vecteur retour hors-trace**, guidage Turn-by-Turn + double-bip.
* **ClimbPro Embarqué** : détection automatique des côtes sur le GPX chargé avec profil de pente AMOLED coloré (vert/jaune/orange/rouge), distance, D+ et pente moyenne restante.
* **Écosystème Capteurs BLE & VTTAE** : cardio BLE (`0x180D`), puissance (`0x1818`), cadence/vitesse (`CSC` avec **circonférence roue** par vélo), **Radar arrière BLE** (Varia / barre latérale véhicules), **Transmissions Shimano Di2 & SRAM AXS** (braquet temps réel), **Notifications Smartphone BLE** (Appels/SMS/Apps), et moteurs VAE (**Specialized Turbo, Shimano STEPS/EP8, Giant SyncDrive & ANT+ LEV**).
* **Entraînement, Profils & Historique** : **Profils d'activité**, **Tours / Laps** (manuel & Auto-Lap), **Rappels Nutrition/Hydratation & Zones**, **Calibration altimètre barométrique** manuelle, **Menu Fin de sortie** (Reprendre / Sauvegarder / Supprimer + bilan) et **Historique des sorties** sur SD.
* **Sécurité, Chute 3 Niveaux + ICE & Alarme Antivol** : détection de chute réglable (`XC 4.5G` / `Trail 5.5G` / `Enduro 6.5G`) avec filtre anti-faux-positifs sauts, compte à rebours 30 s, **SOS ESP-NOW + LoRa 868**, **Fiche médicale ICE**, et **Alarme Antivol IMU (Pause café)** avec désarmement appui long.
* **Export Natif `.fit` v2.0, Cloud Sync & Écrans Perso (28 métriques)** : enregistrement binaire **ANT+ FIT v2.0** (`/rides/`), synchronisation Wi-Fi (**Strava, Intervals.icu, Webhook**), **Import GPX par URL** et 3 pages d'écrans personnalisés configurables en Wi-Fi (`http://esperdu.local`) ou en USB-C (`ESPerdu Manager`).
* **Fonctions Spéciales VTT & Sorties en Groupe (`Kiroule`)** : **Détecteur de Sauts** (*Air-Time* via `QMI8658`), *Grit RMS*, **Auto-Pause**, **Rain-Lock**, suivi de groupe **ESP-NOW + LoRa 868**, **Race Ghost** et **Garage Multi-Vélos (6 vélos)** avec suivi entretien & **OTA Wi-Fi**.

---

## Conception 3D & Impression FDM (0 % Support)

Toutes les pièces sont disponibles en **STL prêts à trancher** ([`stl_fdm/`](stl_fdm/)) ainsi qu'en **sources Blender** ([`cad/`](cad/)) et scripts générateurs Python paramétriques.

<table width="100%">
  <tr>
    <td width="50%" align="center">
      <img src="docs/images/architecture_interne.jpg" alt="Architecture interne ESPerdu Slim HFR" width="100%"><br>
      <b>Intégration interne optimisée</b><br>
      <sub>PCB Waveshare, LiPo 1S, antenne GNSS dégagée en partie haute, baro BMP280, joint TPU et inserts laiton M2.5</sub>
    </td>
    <td width="50%" align="center">
      <img src="docs/images/printplate_fdm.jpg" alt="Plateau d'impression FDM complet des 4 variantes" width="100%"><br>
      <b>Zéro support d'impression</b><br>
      <sub>Toutes les coques PETG/ASA et pièces souples TPU 95A orientées prêtes pour le slicer</sub>
    </td>
  </tr>
</table>

> Consultez le **[Guide d'impression 3D complet](stl_fdm/PRINT_GUIDE.md)** (hauteurs de couches, matériaux PETG/ASA & TPU 95A, visserie et inserts).

---

## Installation Simplifiée (1-Clic, Zéro Code)

1. **Web Flasher navigateur (Recommandé)** : ouvrez **[https://rcztracker.duckdns.org/esperdu/install.html](https://rcztracker.duckdns.org/esperdu/install.html)** dans Chrome ou Edge, branchez la carte Waveshare en USB-C, choisissez votre variante (ou *Mode Démo carte nue*) et cliquez sur **Installer**.
2. **Application Desktop PC & Mac (`ESPerdu Manager`)** : flash USB-C & MAJ en ligne, scan I2C, Garage Vélos, **Écrans Perso USB (28 métriques)**, Fiche ICE, **Import GPX par URL**, inspection `.fit` / `/rides/` et préparation MicroSD :
   * Windows : double-cliquer sur [`desktop/launch_windows.bat`](desktop/launch_windows.bat) (ou compiler l'`.exe` via `python desktop/build_app.py`)
   * macOS : double-cliquer sur [`desktop/launch_macos.command`](desktop/launch_macos.command)
3. **Script CLI interactif** : `.\install.ps1` (Windows) ou `./install.sh` (Linux/macOS).
4. **Mises à jour sans fil (OTA Wi-Fi)** : rendez-vous sur `http://esperdu.local` → *Diagnostic & OTA* pour flasher un nouveau firmware sans ouvrir le boîtier IP65.

---

## Démarrage Rapide (Développeurs PlatformIO)

```bash
# 1. Compiler le firmware (ex: Version A Slim HFR)
cd firmware
pio run -e esperdu_slim

# 2. Flasher en USB-C (ou tester en mode démo sur carte nue sans capteurs)
pio run -e esperdu_slim_demo -t upload

# 3. Valider une trace GPX et générer les tuiles cartographiques hors-ligne AMOLED
cd ..
pip install -r tools/requirements.txt
python tools/gpx_validator.py examples/bois_du_cerf_demo.gpx
python tools/tile_builder.py --gpx examples/bois_du_cerf_demo.gpx --zooms 13,14,15 --out ./sd_card
```

---

## Structure du Dépôt

```text
ESPerdu/
├── firmware/          # Firmware ESPerdu OS (PlatformIO C++17 · ESP32-S3 · LVGL 8.3)
├── stl_fdm/           # Fichiers STL prêts à imprimer (4 variantes) + scripts CAO Python + PRINT_GUIDE.md
├── cad/               # Assemblages 3D sources Blender (.blend)
├── desktop/           # Application PC / Mac (ESPerdu Manager)
├── tools/             # Outils CLI Python (tuiles OSM, validation GPX, préparation MicroSD)
├── server/            # Relais optionnel FastAPI (suivi live Kiroule & alertes SOS)
├── docs/              # Architecture, brochages I2C/SPI, protocoles BLE/LoRa/ANT+, changelog
├── examples/          # Trace GPX de démonstration
└── .github/workflows/ # CI GitHub Actions (build automatique des 5 firmwares & app desktop)
```

---

## Documentation Technique

* [Architecture Logicielle & Budget Mémoire](docs/ARCHITECTURE.md)
* [Brochages Matériels & Plan I2C (4 Versions)](docs/HARDWARE_PINOUTS.md)
* [Compilation, Flash, MicroSD & Wi-Fi Sync](docs/BUILD_AND_FLASH.md)
* [Protocoles BLE, VAE (`IEBikeProvider`), LoRa 868 & ANT+ Bridge](docs/PROTOCOLS.md)
* [Historique des Versions (Changelog)](docs/CHANGELOG.md)

---

## Licence

Code source logiciel, scripts CAO et outils PC distribués sous licence **MIT** ([LICENSE](LICENSE)).
