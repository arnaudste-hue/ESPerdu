# Nomenclature (BOM) & Guide de Choix — ESPerdu Core (2,41" AMOLED)

**ESPerdu Core** fusionne les anciennes versions Slim et Enduro en un seul compteur GPS universel (Route / Gravel / VTT / Enduro), sans bumper TPU externe, proposé en **3 configurations matérielles** partageant le même écran AMOLED 2,41" `450×600` (`RM690B0`) et le même OS (`ESPerdu OS v1.1.0`).

---

## 1. Guide de Choix Rapide pour le Maker

| Critère | Option W — Waveshare 2.41" | Option T4-S3 Qwiic *(Sans soudure)* | Option T4-S3 Pro *(Soudure / Backpack)* |
| :--- | :---: | :---: | :---: |
| **Pour qui ?** | **Recommandé par défaut** (meilleur rapport prix / simplicité / fiabilité) | Débutants **sans fer à souder** (montage 20 min) | Makers cherchant la **compacité ultime** (`77 mm`, format Garmin Edge 540) |
| **Gabarit boîtier** | `52 × 83 × 20,5 mm` | `51 × 81 × 21,5 mm` | **`51,0 × 77,0 × 22,2 mm`** *(`back_h = 13,0 mm`)* |
| **Budget total estimé (TTC)** | **~81 €** | **~103 €** | **~93 €** *(~99 € avec Backpack PCBA)* |
| **Soudure requise** | Facile (pas 2,54 mm, 4–6 fils) | **Aucune (0 soudure)** | Moyenne avec Backpack PTH 1,27 mm |
| **Firmware cible (`pio`)** | `esperdu_core_waveshare` | `esperdu_core_t4s3_qwiic` | `esperdu_core_t4s3_pro` |
| **STL CAO (`stl_fdm/`)** | `core_waveshare/` | `core_t4s3_qwiic/` | `core_t4s3_pro/` |

---

## 2. BOM Détaillée Comparée (Prix TTC estimés)

| Composant | Option W — Waveshare | Option T4-S3 Qwiic | Option T4-S3 Pro / Backpack |
| :--- | :--- | :--- | :--- |
| **Carte MCU + AMOLED 2,41"** | Waveshare `ESP32-S3-Touch-AMOLED-2.41` Rev2.0 (`SKU 30563`) — **~48 €** | LILYGO `T4-S3 Basic [H678]` *(carte nue sans boîtier ni headers)* — **~52 €** | LILYGO `T4-S3 Basic [H678]` *(carte nue)* — **~52 €** |
| **GNSS u-blox M10** | Module u-blox M10 UART (antenne céramique `15×15` ou `18×18 mm`, câble SH1.0) — **~14 €** | Module u-blox M10 **UART** avec prise **JST-SH1.0 4 pins** *(voir note critique ci-dessous)* — **~18 €** | Module u-blox M10 UART (`15×15` ou `18×18 mm`) — **~14 €** |
| **IMU 6 axes (`QMI8658`)** | **Intégré sur PCB** (`0 €`) | Breakout Qwiic `QMI8658` **(adresse verrouillée `0x6B`)** — **~8 €** | Intégré sur **PCB Backpack** *(ou breakout soudé `0x6B`)* — **~5 €** |
| **Baromètre (`BMP280`)** | Breakout `BMP280` / `BME280` I2C (`0x76`) — **~3 €** | Breakout Qwiic / STEMMA QT `BMP280` (`0x76`) — **~6 €** | Intégré sur **PCB Backpack** *(ou breakout `0x76`)* · évent `(9,0 ; 28,7 mm)` + canal d'air dédié — **~3 €** |
| **Batterie LiPo 1S** | LiPo `704050` ou `804050` **2000–2500 mAh** (JST MX1.25 2P) — **~9 €** | LiPo `704050` ou `804050` **2000–2500 mAh** (JST-GH 1.25 2P) — **~9 €** | LiPo **`504050`** *(ép. 5,0 mm, ~1000–1200 mAh, JST-GH 1.25 2P)* — **~8 €** |
| **Buzzer & Boutons** | Piézo Ø9 mm + R 100 Ω + 2× micro-switchs — **~3 €** | Poussoir 3D sur `BOOT` (`0 €`) · *Option : SparkFun Qwiic Buzzer `0x34` (~7 €)* | Piézo Ø9 mm + 2× micro-switchs (+ PCB Backpack PCBA ~6 €) — **~9 €** |
| **Câblage / Connectique** | Fils silicone AWG28 + 2× JST-SH1.0 — **~2 €** | 3× câbles Qwiic JST-SH1.0 + mini hub Qwiic passif — **~7 €** | Header 2×15 1,27 mm low-profile + fils AWG28 — **~3 €** |
| **Quincaillerie & Étanchéité** | 4× M2.5 + 2× M3 + inserts laiton + pastille ePTFE Ø5 mm + filament PETG/TPU — **~3 €** | Idem + 2× vis M2 (bridage IMU) + colle/silicone neutre — **~3 €** | Idem + pastille ePTFE Ø5 mm + film mat antireflet — **~3 €** |
| **TOTAL ESTIMÉ (TTC)** | **~82 €** | **~103 €** *(~110 € avec Buzzer Qwiic)* | **~92 €** *(filaire)* / **~98 €** *(avec Backpack)* |

---

## 3. Notes Techniques Critiques avant Achat (Option T4-S3)

1. **Module GNSS M10 sur Option Qwiic (`P1` UART) :**
   - Choisir impérativement un module **u-blox M10 en mode UART** muni d'un connecteur **JST-SH1.0 4 pins** (ne **pas** utiliser un module M10 I2C/DDC sur le port UART `P1`).
   - **Vérifier le croisement `TX`/`RX`** dans le connecteur plastique JST-SH1.0 (la broche `TX` du M10 doit arriver sur `GPIO 44` RX de la T4-S3, et `RX` du M10 sur `GPIO 43` TX). Si besoin, soulever délicatement les deux languettes plastique du connecteur SH1.0 avec une aiguille pour croiser les deux fils data.
   - **Optimisation Deep Sleep (`UBX-RXM-PMREQ`) :** Il est fortement recommandé de **dessouder ou retirer la LED Power verte/rouge** du module GNSS M10 (qui consomme 2 à 5 mA en permanence même lorsque la puce M10 est en Software Backup Mode à 20 µA).
2. **Adresse I2C du `QMI8658` :**
   - Vérifier que le breakout `QMI8658` est configuré sur **`0x6B`** (jamais `0x6A`, réservée au PMIC `SY6970`).
3. **Pull-ups I2C en chaînage Qwiic :**
   - Si 3 modules Qwiic sont branchés en chaîne sur `P2`, couper le jumper pull-up (`I2C PU`) sur au moins un des modules externes.
4. **Fixation mécanique du `QMI8658` (Option Qwiic) :**
   - Visser le breakout dans le berceau rigide intégré au `Core_T4S3_Qwiic_BackShell_PETG.stl` (2× M2, **zéro mousse double-face**) pour préserver la précision de `CrashAlert`, `JumpDetector`, `Grit RMS` et `BikeAlarm`.
