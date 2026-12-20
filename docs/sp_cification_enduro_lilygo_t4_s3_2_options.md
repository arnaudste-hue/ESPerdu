# Spécification d'Étude — ESPerdu Enduro sur LILYGO T4-S3 (2 Options)

**Carte cible :** LILYGO **T4-S3** — Version **Basic `[H678]`** impérative (carte nue, sans boîtier plastique et sans headers 1,27 mm soudés).  
**Documentation officielle :** [Wiki LILYGO T4-S3](https://wiki.lilygo.cc/products/t4-series/t4-s3/) · [GitHub LilyGo-AMOLED-Series](https://github.com/xinyuan-lilygo/lilygo-amoled-series) · [Schéma PDF](https://github.com/Xinyuan-LilyGO/LilyGo-AMOLED-Series/blob/master/schematic/T4-S3-240719.pdf)

---

## 1. Caractéristiques matérielles de la LILYGO T4-S3

- **MCU :** ESP32-S3R8 (16 Mo Flash QIO, 8 Mo OPI PSRAM)
- **Écran :** AMOLED 2,41" rectangulaire, `450 × 600`, **800 cd/m² crête** (zone active `36,2 × 48,96 mm`), contrôleur `RM690B0` (QSPI)
  - *Point critique firmware :* **`GPIO 9` doit être mis à `HIGH`** au démarrage pour alimenter la dalle AMOLED.
- **Tactile :** **`CST226SE`** sur I2C (`GPIO 6` SDA / `GPIO 7` SCL)
- **PMIC / Batterie :** **`SY6970`** sur I2C (`GPIO 6/7`), gestion Power Path + télémétrie tension/courant, connecteur JST-GH 1,25 mm 2P + interrupteur physique batterie.
  - *Point critique firmware :* **Désactiver le Watchdog interne du `SY6970`** à l'initialisation (via `XPowersLib`).
  - *Deep Sleep :* ~230 µA mesurés sur la carte nue (à intégrer dans le bilan d'autonomie).
- **Stockage & RF :** Slot MicroSD SPI interne (`GPIO 1..4`), connecteur d'antenne externe **`u.FL` natif** (2,4 GHz BLE / Wi-Fi / ESP-NOW).
- **Connectique d'extension :**
  - **Qwiic 1 (`P2` — I2C)** : `3,3 V`, `GND`, `SDA (GPIO 6)`, `SCL (GPIO 7)`
  - **Qwiic 2 (`P1` — UART)** : `3,3 V`, `GND`, `TX (GPIO 43)`, `RX (GPIO 44)`
  - **Header 2×15 pins au pas 1,27 mm** : 10 GPIO libres (`IO21`, `IO38`, `IO39`, `IO40`, `IO41`, `IO42`, `IO43`, `IO44`, `IO47`, `IO48`) + `BOOT (GPIO 0)`.
- **Composants absents (à compenser) :** Pas d'IMU `QMI8658`, pas de RTC `PCF85063`.
- **Encombrement PCB nu :** **`56,0 × 44,0 mm`** (-5,6 mm en longueur vs Waveshare 2.41").

---

## 2. Option T1 — Enduro T4-S3 « Sans Soudure » (Plug & Play Qwiic)

**Objectif :** Permettre à un maker sans fer à souder d'assembler un ESPerdu Enduro compact en ~20 minutes, en exploitant les 2 ports Qwiic natifs de la T4-S3.

### Architecture matérielle (Option T1)
- **GNSS u-blox M10 :** Module équipé d'un connecteur JST-SH 1.0 mm 4 broches branché sur **Qwiic 2 (`P1` — UART `GPIO 43/44`)**. *(Vérifier le croisement TX/RX sur le câble SH1.0).*
  - **Mise en veille :** Logicielle via commande **`UBX-RXM-PMREQ`** (*Software Backup Mode*, ~15–30 µA), supprimant le besoin du MOSFET `AO3401`.
- **Capteurs I2C (`BMP280` + `QMI8658`) :** Modules au format **Qwiic / STEMMA QT** chaînés sur **Qwiic 1 (`P2` — I2C `GPIO 6/7`)** (ou via un mini hub Qwiic passif 15×15 mm).
  - *Impératif mécanique :* Le breakout `QMI8658` doit être clipsé/bridé rigidement dans un logement du châssis interne (pas flottant).
- **RTC :** Absente (synchronisation horloge système au premier fix GNSS).
- **Bouton physique (0 fil) :** Poussoir mécanique imprimé en 3D venant appuyer directement sur le bouton **`BOOT` (`GPIO 0`)** du PCB T4-S3 (appui court = page suivante, appui long = Rain-Lock ou Réglages).
- **Buzzer :** Absent par défaut *(option possible : module Qwiic Buzzer I2C `0x34`, adresse libre car le PMIC est `SY6970` et non `AXP2101`)*.
- **Sécurisation vibrations :** Point de colle chaude ou silicone neutre sur chaque prise JST-SH 1.0 mm.

---

## 3. Option T2 — Enduro T4-S3 « Avec Soudure » (Enduro Pro Compact)

**Objectif :** Compacité maximale (~51 × 77 × 19,5 mm) et fiabilité mécanique absolue sur les pistes Enduro engagées (zéro connecteur volant).

### Architecture matérielle & Brochage cible (Option T2)
*Principe de montage :* **Ne pas souder le header plastique 1,27 mm.** Souder des fils silicone souples (AWG 28–30) directement à plat sur les pastilles du PCB (avec décharge de traction colle/résine UV) — **ou** étudier un mini **PCB "Backpack" 1,27 mm** (~25×20 mm) regroupant `QMI8658`, `BMP280` et `AO3401`.

| Sous-système | GPIO T4-S3 | Notes |
| :--- | :--- | :--- |
| **I2C Partagé** (`CST226SE`, `SY6970`, `BMP280` `0x76`, `QMI8658` `0x6B`) | `GPIO 6` (SDA), `GPIO 7` (SCL) | 400 kHz, bus court soudé |
| **MicroSD (SPI)** | `GPIO 1` (CS), `2` (MOSI), `3` (SCK), `4` (MISO) | Interne PCB |
| **GNSS u-blox M10 (UART1)** | `GPIO 43` (TX), `GPIO 44` (RX) | 3,3 V, 1–5 Hz |
| **MOSFET `AO3401`** *(optionnel si `UBX-RXM-PMREQ`)* | `GPIO 21` | `PERIPH_PWR_EN` (Actif BAS) |
| **Buzzer Piézo Ø9 mm** (+ 100 Ω) | `GPIO 38` | LEDC PWM |
| **Boutons étanches (2 standard / 4 max)** | `GPIO 47`, `GPIO 48` *(+ `39`, `40` opt.)* | Pull-up interne |
| **Antenne 2,4 GHz externe** *(optionnel)* | Connecteur `u.FL` | Antenne FPC collée sur flanc interne |

---

## 4. Stack-up Mécanique cible (Sans bumper TPU)

### Emprise au sol (`X × Y`)
- **Largeur (`X`) :** `~51,0 mm` (PCB `44,0 mm` + parois rigides PETG/ASA + gorge joint TPU)
- **Longueur (`Y`) :**
  - **Option T2 (Soudée) :** **`~76 à 78 mm`** (PCB `56,0 mm` + zone haute capteurs/antenne M10 `~16 mm` + parois)
  - **Option T1 (Sans soudure Qwiic) :** **`~80 à 82 mm`** (+3 à 4 mm pour le rayon de courbure des câbles JST-SH 1.0 mm)

### Empilement vertical (`Z`)
1. Rebord rigide de protection vitre : `1,5 mm`
2. Ensemble dalle AMOLED + PCB T4-S3 nu : `~5,5 mm`
3. Cloison de protection batterie : `1,2 mm`
4. Batterie LiPo 1S **2000–2500 mAh** (format `704050` ou `804050` : `40 × 50 mm`, logée pile sous le PCB `44 × 56 mm`) : `7,5 mm`
5. Fond de coque + inserts M3 quart-de-tour : `2,8 mm`
- **Épaisseur totale cible :** **`~18,5 à 19,5 mm`** (Option T2) / **`~21 à 22 mm`** (Option T1).

### Détails CAO spécifiques à valider par Antigravity
1. **Déport du quart-de-tour Garmin** (+5 à +8 mm) pour un montage propre au-dessus d'une potence courte de **35 mm** sans interférence avec le bouchon de potence ou le cintre.
2. **Dégagements internes PCB** autour des boutons `BOOT`/`RST` et de l'interrupteur physique batterie de la T4-S3.
3. **Accès USB-C & MicroSD** spécifiques à la T4-S3 (bouchon TPU étanche dédié).
4. **Évent barométrique** Ø1 mm sous le boîtier + membrane hydrophobe pour le `BMP280`.

---

## 5. Travaux Firmware requis dans `ESPerdu OS`

1. Créer `firmware/include/boards/board_t4_s3.h` et les environnements `esperdu_enduro_t4s3` / `esperdu_enduro_t4s3_qwiic` dans `platformio.ini`.
2. **`DisplayDriver` :** Remapper les broches QSPI `RM690B0` selon le schéma T4-S3 et activer `GPIO 9 = HIGH` avant l'initialisation écran.
3. **`TouchDriver` :** Ajouter le support du contrôleur capacitif **`CST226SE`**.
4. **`PowerManager` :** Intégrer le PMIC **`SY6970`** (`XPowersLib`), désactiver son Watchdog interne, et exposer la télémétrie batterie I2C.
5. **`ImuRtcDriver` :** Rendre l'absence de RTC `PCF85063` (`0x51`) non bloquante (fallback horloge interne synchronisée GNSS).
6. **`GnssDriver` :** Implémenter la mise en veille logicielle **`UBX-RXM-PMREQ`** pour l'Option T1 sans soudure.