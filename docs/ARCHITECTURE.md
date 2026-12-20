# ESPerdu OS — Architecture Logicielle

## 1. Vue d'ensemble

**ESPerdu OS v1.1.0** est un firmware C++17 / PlatformIO conçu pour la gamme de compteurs GPS vélo/VTT/VAE open-source **ESPerdu** (3 modèles : **Core**, **Ultra-Raid**, **Top-Cap Round**), reposant sur le SoC **ESP32-S3R8** (Xtensa dual-core LX7 240 MHz, 16 Mo Flash QIO, 8 Mo PSRAM OPI) et une dalle **AMOLED QSPI** (`RM690B0` 450×600 sur **Core** Waveshare / LILYGO T4-S3 et **Ultra-Raid** ; `CO5300` 466×466 sur **Top-Cap Round** 1,75").

```mermaid
flowchart LR
  subgraph CORE0["Core 0 — Capteurs, Radios & Stockage (50 Hz)"]
    GNSS["u-blox M10 UART\n(TinyGPS++ / UBX 1-5Hz)"]
    BARO["BMP280 / BME280 I2C\n(Filtre D+ Hystérésis 3m)"]
    IMU["QMI8658 IMU + PCF85063 RTC\n(Détection Chute >5.5G)"]
    BLE["NimBLE Central\n(Cardio 0x180D + IEBikeProvider)"]
    RADIO["SX1262 LoRa 868 MHz\n+ Pont ANT+ nRF52840"]
    REC["GPX 1.1 Recorder\n+ Wi-Fi Sync AP (192.168.4.1)"]
  end

  STORE[("TelemetryStore\n(FreeRTOS Mutex)")]

  subgraph CORE1["Core 1 — Interface & Ergonomie (60 fps)"]
    LVGL["LVGL 8.3 AMOLED\n(4 écrans / UI Circulaire)"]
    MAP["MapTileEngine\n(Cache LRU 12 tuiles PSRAM)"]
    QSPI["QSPI DMA Driver\n(RM690B0 / CO5300)"]
    IO["Boutons (2x/4x) · Piezo PWM\nPowerManager (DFS / Sleep)"]
  end

  CORE0 --> STORE
  STORE --> CORE1
  MAP --> LVGL --> QSPI
```

---

## 2. Séparation Dual-Core FreeRTOS

* **Core 0 (`sensorTask`, stack 8 Ko, priorité 2)** :
  * Lit en continu le flux NMEA/UBX du module GNSS u-blox M10.
  * Fusionne l'altitude barométrique (BMP280/BME280) avec la dérive GNSS lente via un filtre complémentaire (`AltimeterFilter`) et calcule D+/D- avec une hystérésis de 3,0 m pour éviter toute inflation liée aux micro-variations de pression.
  * Surveille l'accéléromètre `QMI8658` pour la détection de chute (`> 5,5 G`) et synchronise la RTC `PCF85063`.
  * Gère la pile `NimBLE` (scan non-bloquant, reconnexion automatique ceinture cardio `0x180D` et VAE via `IEBikeProvider`).
  * Sur la version **Ultra-Raid**, pilote le transceiver LoRa `SX1262` (balises Kiroule / SOS) et le pont UART `nRF52840` ANT+ LEV.
  * Enregistre la sortie en flux continu sécurisé (append + close par point) dans `/tracks/ESPerdu_YYYYMMDD_HHMMSS.gpx` et sert l'interface Web locale lorsque le Wi-Fi Sync est activé.
* **Core 1 (`loop()` Arduino)** :
  * Gère les boutons physiques (anti-rebond 30 ms, appui court / appui long 750 ms), le buzzer piézo non-bloquant (LEDC PWM), la gestion d'énergie et le rendu **LVGL 8.3** à 60 fps.
  * Toute la communication entre Core 0 et Core 1 passe par un `TelemetrySnapshot` atomique protégé par mutex (`g_telemetry`), garantissant zéro blocage de l'interface lors d'accès SD ou BLE.

---

## 3. Budget Mémoire (SRAM interne vs 8 Mo PSRAM)

| Ressource | Zone | Taille estimée | Rôle |
| :--- | :--- | :--- | :--- |
| Double tampon LVGL (`450 × 40 × 2 × 2`) | PSRAM | ~72 Ko | Transferts QSPI DMA sans tearing |
| Framebuffer Canvas Carte (`450 × 416 × 2`) | PSRAM | ~374 Ko | Rendu hors-ligne tuiles + GPX + flèche |
| Cache LRU Tuiles Carte (`12 × 256 × 256 × 2`) | PSRAM | ~1,57 Mo | Zéro lag au pan/zoom depuis la MicroSD |
| Trace GPX chargée (jusqu'à 8000 points) | PSRAM | ~192 Ko | Projection position, D+ restant, profil |
| Piles FreeRTOS + NimBLE + Wi-Fi AP | SRAM interne | ~140 Ko | Latence minimale, zéro fragmentation |

---

## 4. Pipeline Graphique QSPI AMOLED

Les dalles `RM690B0` (2,41" 450×600) et `CO5300` (1,75" 466×466) sont pilotées directement via `driver/spi_master.h` en mode **Quad SPI (4 fils de données)** à 40 MHz :
1. `DisplayDriver::rounderCb` aligne automatiquement toutes les zones LVGL sur des coordonnées paires (`x1 & ~1`, `x2 | 1`), exigence matérielle des contrôleurs RM690B0/CO5300.
2. Les pixels sont au format RGB565 inversé (`LV_COLOR_16_SWAP = 1`) pour un transfert DMA direct sans swap CPU.
3. La luminosité est ajustée nativement via la commande MIPI-DCS `0x51` (`WRDISBV`), et les pixels noirs (`#000000`) consomment 0 mA sur AMOLED.

---

## 5. Gestion d'Énergie (`PowerManager`)

Trois profils configurables à la volée dans **Réglages** ou `/config.json` :
1. **Performance (`5 Hz`)** : CPU 240 MHz, dalle active en continu, GNSS 5 Hz (idéal spéciales Enduro).
2. **Trail Eco** : CPU 80 MHz en croisière, atténuation luminosité à 33 % après 30 s d'inactivité.
3. **Raid Sleep** : Extinction complète de la dalle (`SLPIN`) après 20 s d'inactivité ; réveil instantané sur appui bouton ou tactile.
4. **Veille Profonde (`Deep Sleep`)** : Coupe le rail 3,3 V via le MOSFET `AO3401` (Waveshare) ou place le u-blox M10 en *Software Backup* (`UBX-RXM-PMREQ`) + power-down `QMI8658` + coupure `GPIO 9` AMOLED (LILYGO T4-S3), réveil `ext0` sur `BTN_1` (RTC GPIO `0` ou `21`). Sur T4-S3 (`SY6970`), un **Mode Hivernage manuel** (*Shipping Mode*, BATFET OFF `< 5 µA`, réveil USB-C) est disponible dans Réglages.
