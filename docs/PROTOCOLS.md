# ESPerdu OS v1.1.0 — Protocoles Sans Fil (BLE, VAE, Radar, Di2/AXS, ESP-NOW, LoRa, ANT+)

## 1. Bluetooth Low Energy (`NimBLE-Arduino`)

### 1.1 Ceinture Cardio (`0x180D` / `0x2A37`)
* Décodage Bluetooth SIG natif (8-bit & 16-bit BPM), 5 zones cardiaques dynamiques par rapport à `hr_max_bpm` (`config.json`).

### 1.2 Architecture Modulaire VAE & Puissance (`IEBikeProvider`)
Interface C++ abstraite ([`firmware/src/ble/ebike_provider.h`](../firmware/src/ble/ebike_provider.h)) prenant en charge :
* **`SpecializedTurboProvider`** : batterie %, mode d'assistance (`OFF`/`ECO`/`TRAIL`/`BOOST`), puissance pilote (W) sur Specialized Turbo Levo / Kenevo / Creo.
* **`ShimanoStepsProvider`** : télémétrie Shimano STEPS / EP8 / EP801 (batterie %, mode assistance, cadence).
* **`GiantSyncDriveProvider`** : télémétrie Giant SyncDrive / RideControl (batterie %, mode assistance).
* **`BleCyclingPowerProvider` (`0x1818` / `0x2A63`)** : capteurs de puissance BLE standard (watts instantanés et cadence).
* **`GenericCscEBikeProvider` (`0x1816` / `0x2A5B`)** : capteurs de vitesse/cadence BLE avec circonférence de roue configurable par vélo (`bikes.json`).

### 1.3 Radar Arrière BLE (`RadarProvider`)
* Compatible **Garmin Varia RTL515/516** et radars arrière BLE compatibles.
* Décode jusqu'à **8 véhicules simultanés** (distance, vitesse d'approche, niveau de menace) et affiche une barre latérale AMOLED temps réel (`OverlayAlerts`).

### 1.4 Transmissions Électroniques (`DrivetrainProvider`)
* Support BLE **Shimano Di2** et **SRAM AXS** : affichage du braquet courant (ex. `32×42`), niveau de batterie dérailleur et compteur de changements de vitesse.

### 1.5 Notifications Smartphone BLE (`PhoneNotifyManager`)
* Serveur GATT concurrent compatible **Gadgetbridge / ANCS** affichant les alertes Appel / SMS / App en bannière discrète.

---

## 2. Réseau Maillé 2,4 GHz — ESP-NOW Kiroule (Toute la Gamme)

* Disponible sur **tous les modèles** (`Core Waveshare`, `Core T4-S3`, `Ultra-Raid`, `Top-Cap Round`) sans module LoRa requis.
* **Parking Join 10 s** : appairage de groupe rapide au départ.
* Diffusion toutes les 5 s des balises `KiroulePacket` (position, altitude, cardio, batterie, **SOS chute**, déclenchement distant **Spéciale Ghost** Haut↔Bas).

---

## 3. Protocole LoRa 868 MHz — Kiroule & SOS (`ESPerdu Ultra-Raid`)

* **Transceiver** : Semtech **SX1262** (`RadioLib`) · EU868 `869,525 MHz` · BW `250 kHz` · SF `11` · CR `4/5` · TX `+22 dBm`.
* **Trame binaire `KiroulePacket` (26 octets, packed little-endian, CRC-16/CCITT-FALSE)** :

| Offset | Taille | Champ | Description |
| :---: | :---: | :--- | :--- |
| `0` | 2 o | `magic` | `0xE5D0` |
| `2` | 1 o | `type` | `0x01` Beacon · `0x02` SOS · `0x03` RaceStart · `0x04` RaceFinish |
| `3` | 1 o | `flags` | bit0 = en mouvement · bit1 = VAE |
| `4` | 8 o | `callsign` | Indicatif ASCII (8 car. max) |
| `12` | 4 o | `lat_e7` | Latitude × 10⁷ |
| `16` | 4 o | `lon_e7` | Longitude × 10⁷ |
| `20` | 2 o | `alt_m` | Altitude (int16 m) |
| `22` | 1 o | `batt_pct` | Batterie (0–100 %) |
| `23` | 1 o | `hr_bpm` | Fréquence cardiaque (0–255 bpm) |
| `24` | 2 o | `crc16` | CRC-16/CCITT-FALSE (`0x1021`, init `0xFFFF`) |

---

## 4. Pont UART ANT+ LEV `nRF52840` (`ESPerdu Ultra-Raid`)

Communication UART2 (`GPIO 43/44` @ `115200 bauds`) par trames ASCII terminées par `\n` :
* `$ANTLEV,<batt_pct>,<mode_0_4>,<range_km>,<cadence_rpm>,<power_w>`
* `$ANTHR,<bpm>`
