# Étude d'intégration matérielle et logicielle — Écrans AMOLED pour ESPerdu

**Projet :** ESPerdu (Compteur / GPS vélo DIY Open-Source, impression 3D)  
**Site de référence :** `https://rcztracker.duckdns.org/esperdu/index.html`  
**Objectif du document :** Fournir un cahier des charges technique exhaustif des cartes de développement à écran AMOLED pertinentes (état du marché fin 2026) afin d'analyser leur intégration détaillée dans l'écosystème **ESPerdu OS** (matériel, pinout, bus, gestion énergétique, portage LVGL/HAL et conception mécanique 3D).

---

## 1. Contexte et exigences du projet ESPerdu

L'architecture actuelle d'ESPerdu repose sur :
- **Versions A / B / C (Formats rectangulaires) :** Waveshare ESP32-S3-Touch-AMOLED-2.41 (2,41", 450×600, 800 cd/m²).
- **Version D (Format Top-Cap rond) :** Waveshare ESP32-S3-Touch-AMOLED-1.75 (1,75", 466×466, 700 cd/m²).

### Critères prioritaires pour l'étude d'intégration
1. **Lisibilité plein soleil (VTT / Gravel / Route) :** Luminosité réelle ($\ge 600\text{ cd/m}^2$ idéalement, $800\text{ cd/m}^2$ étant la référence actuelle).
2. **Intégration électronique :** Disponibilité des bus (I2C, UART, SPI) pour connecter GNSS, baromètre/magnétomètre, LoRa ou pont ANT+ selon la variante. *Note : le nombre de boutons physiques n'est pas le critère bloquant.*
3. **Gestion énergétique :** Présence d'un PMIC / jauge batterie (ex. `AXP2101`, `SY6970`, `BQ27220`) pour la télémétrie précise et la mise en veille des rails périphériques.
4. **Portabilité Firmware (`ESPerdu OS` / LVGL) :** Coût d'abstraction des drivers écran/tactile et compatibilité MCU (`ESP32-S3` vs `ESP32-P4`).
5. **Reproductibilité DIY / Impression 3D :** Encombrement PCB, disponibilité grand public, absence de PCB custom complexe obligatoire.

---

## 2. Tableau maître comparatif des références à étudier

| Carte / Référence (SKU) | MCU & Mémoire | Dalle AMOLED (Taille · Rés. · Nits) | Driver Écran & Tactile (Bus) | PMIC / Batterie & Jauge | Périphériques embarqués | Bus & Extensions dispo | Encombrement mécanique (mm) | Prix est. |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Waveshare 2.41" AMOLED**<br>*(SKU 30563 / -B 30589 — Base actuelle)* | ESP32-S3R8<br>16 Mo Flash<br>8 Mo OPI PSRAM | **2,41"** Rect.<br>450×600<br>**800 cd/m²** | **RM690B0** (QSPI)<br>**FT6336** (I2C + INT) | Chargeur LiPo 3,7 V<br>MX1.25 2P<br>*(pas d'AXP)* | IMU QMI8658 (6 axes)<br>RTC PCF85063 (+ backup)<br>Slot MicroSD (SPI/SDMMC) | 1× UART (SH1.0)<br>1× I2C (SH1.0)<br>Header 34 pins (2,54 mm)<br>Antenne ext. via résistance | **61,6 × 44,7 × 11,5**<br>*(carte nue)* | ~45–50 € |
| **LILYGO T4-S3**<br>*(2,41" AMOLED)* | ESP32-S3R8<br>16 Mo Flash<br>8 Mo OPI PSRAM | **2,41"** Rect.<br>450×600<br>**550 cd/m²** *(spec GitHub)* | **RM690B0** (QSPI)<br>**CST226SE** (I2C + INT/RST) | **SY6970** (I2C, PMU/chargeur)<br>JST-GH / BAT | Slot MicroSD (SPI)<br>Connecteur antenne u.FL<br>*(Pas d'IMU ni RTC)* | 2× Qwiic (I2C + UART)<br>Header 2×15 pins (16 GPIO dont 7 libres, SPI partagé SD) | **56,0 × 44,0**<br>*(très fin)* | ~45–75 € |
| **Waveshare 2.06" AMOLED**<br>*(SKU 31958 / -EN)* | ESP32-S3R8<br>**32 Mo Flash**<br>8 Mo OPI PSRAM | **2,06"** Rect.<br>410×502<br>**600 cd/m²** | **CO5300** (QSPI)<br>**FT3168** (I2C) | **AXP2101** (I2C `0x34`, PMIC + jauge)<br>MX1.25 2P | IMU QMI8658 (6 axes)<br>RTC PCF85063<br>MicroSD · Audio ES8311 + ES7210 | Pastilles à souder :<br>1× I2C · 1× UART · 1× USB<br>*(Boutons PWR + BOOT)* | **50,8 × 42,0 × 13,6**<br>*(avec boîtier montre)* | ~28–32 € |
| **Waveshare 2.16" AMOLED**<br>*(SKU 33970 / -EN)* | ESP32-S3R8<br>16 Mo Flash<br>8 Mo OPI PSRAM | **2,16"** Carré<br>480×480<br>**600 cd/m²** *(à confirmer)* | **CO5300** (QSPI)<br>**CST9220** (I2C) | **AXP2101** (I2C, PMIC + jauge)<br>MX1.25 2P | IMU QMI8658 (6 axes)<br>RTC PCF85063<br>MicroSD · Audio + 2 micros | Connecteur antenne **IPEX1**<br>Bouton user **GPIO18** + PWR/BOOT<br>*(Vérifier pads UART/I2C)* | **46,0 × 46,0**<br>*(boîtier ~22,5 avec batt)* | ~30–35 € |
| **Waveshare 1.75" / 1.75"-G**<br>*(SKU 31261 / -G 31264)* | ESP32-S3R8<br>16 Mo Flash<br>8 Mo OPI PSRAM | **1,75"** Rond<br>466×466<br>**700 cd/m²** | **CO5300** (QSPI)<br>**CST9217** (I2C `0x5A`) | **AXP2101** (I2C `0x34`, PMIC + jauge)<br>MX1.25 2P | **GNSS LC76G + IPEX1** *(sur -G)*<br>IMU QMI8658 · RTC PCF85063<br>Expander TCA9554 · SD 1-bit · Audio | Header 8 pins 2,54 mm (3 GPIO + 1 UART) + pads I2C<br>*(UART routé sur -G)* | **PCB Ø 46,0**<br>Verre **Ø 48,96**<br>Épaisseur **~10,4** | ~35–40 € |
| **VIEWE 1.5" Knob AMOLED**<br>*(UEDX46460015-MD50E)* | ESP32-S3<br>16 Mo Flash<br>8 Mo OPI PSRAM | **1,5"** Rond<br>466×466<br>**1000 cd/m²** | **CO5300AF-42** (QSPI)<br>**CST820** (I2C) | **Aucun PMIC LiPo**<br>Alim **5 V DC** (100–150 mA) | **Encodeur rotatif mécanique + clic**<br>*(Pas de SD, pas d'IMU, pas de RTC)* | Connecteur 10 pins pas 0,5 mm (UART RX/TX, USB D+/D-, 5V)<br>*(Extensions très limitées)* | **Ø 51,6**<br>*(boîtier rotatif complet)* | ~40–55 € |
| **LILYGO T-Display-P4**<br>*(Version 4,1" AMOLED)* | **ESP32-P4** (360 MHz, 16 Mo Flash, **32 Mo PSRAM**) + **ESP32-C6** | **4,1"** Rect.<br>568×1232<br>**~500 cd/m²** | **RM69A10** (MIPI-DSI)<br>**GT9895** (I2C, 10 pts) | Chargeur **LGS4056H** (NTC) + Jauge **BQ27220** (I2C) | **GPS L76K** (UART) · **LoRa SX1262/LR2021** (SPI) · IMU **ICM20948** · RTC PCF8563 · Haptique · SD · Expander XL9535 | 1× Qwiic (I2C)<br>Rangée GPIO dédiée<br>2× USB-C + 1× USB-A | **109 × 63 × 22**<br>*(format smartphone compact)* | ~105–120 € |

---

## 3. Fiches techniques détaillées par carte

### 3.1. Waveshare ESP32-S3-Touch-AMOLED-2.41 *(Référence actuelle)*
- **Documentation :** [Wiki Waveshare 2.41"](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.41) · [Fiche Produit](https://www.waveshare.com/esp32-s3-touch-amoled-2.41.htm)
- **Rôle dans ESPerdu :** Base des versions A, B et C. Meilleur compromis actuel entre surface d'affichage, luminosité plein soleil (800 cd/m²) et richesse des E/S (34 broches).
- **Points de vigilance :**
  - **Révisions V1 vs V2 :** Les assignations de broches diffèrent entre V1 et V2 ; le firmware doit gérer les deux via des macros de compilation (`board_config.h`).
  - **Énergie :** Absence de PMIC intelligent (pas d'`AXP2101`), la mesure batterie repose sur un pont diviseur ADC classique.

### 3.2. LILYGO T4-S3 (2,41")
- **Documentation :** [GitHub LilyGo-AMOLED-Series](https://github.com/xinyuan-lilygo/lilygo-amoled-series) · [Pinout T4-S3](https://www.espboards.dev/esp32/lilygo-t4-s3/)
- **Intérêt :** Même diagonale et résolution que la Waveshare 2.41", mais profil mécanique plus fin, PMU `SY6970` intégré, connecteurs Qwiic natifs et connecteur d'antenne `u.FL`.
- **Freins / Points de vigilance :**
  - **Luminosité :** Spécifiée à **550 cd/m²** sur le dépôt officiel (inférieure aux 800 cd/m² de la Waveshare).
  - **Capteurs :** Pas d'IMU ni de RTC embarqués (à ajouter sur le bus Qwiic).
  - **Extensions :** Moins de GPIO libres que la Waveshare 2.41", SPI partagé avec la MicroSD.

### 3.3. Waveshare ESP32-S3-Touch-AMOLED-2.06
- **Documentation :** [Wiki Waveshare 2.06"](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.06) · [Fiche Produit](https://www.waveshare.com/esp32-s3-touch-amoled-2.06.htm)
- **Intérêt :** Excellent candidat pour un **ESPerdu "Enduro Mini"** ultra-compact (potence 35 mm) et économique (~30 €). Embarque **32 Mo de Flash** (utile pour embarquer des polices/tuiles ou partitions OTA généreuses) et un PMIC `AXP2101`.
- **Freins / Points de vigilance :**
  - **Luminosité :** 600 cd/m² (correct, mais en retrait face aux 800 cd/m²).
  - **Câblage DIY :** Extensions accessibles uniquement via pastilles à souder (I2C, UART, USB) — moins accessible aux débutants. Vérifier la disponibilité d'un bus SPI pour le LoRa (probablement à cantonner aux versions sans LoRa).

### 3.4. Waveshare ESP32-S3-Touch-AMOLED-2.16 (Format Carré)
- **Documentation :** [Fiche Produit](https://www.waveshare.com/esp32-s3-touch-amoled-2.16.htm) *(Wiki sur `docs.waveshare.com`)*
- **Intérêt :** Format carré **480×480** très adapté à l'affichage d'une trace topo centrée ou d'une grille de données 2×2 / 3×3. Intègre un connecteur d'antenne externe **IPEX1** (meilleure portée BLE / ESP-NOW dans un boîtier 3D épais) et l'`AXP2101`.
- **Freins / Points de vigilance :**
  - **Luminosité réelle :** À vérifier sur la datasheet de la dalle (généralement 500–600 cd/m² sur ce type de dalle montre).
  - **Pinout :** Vérifier sur le schéma PDF l'accessibilité des bus UART/I2C externes pour le module GNSS.

### 3.5. Waveshare ESP32-S3-Touch-AMOLED-1.75 & 1.75-G (Rond Top-Cap)
- **Documentation :** [Wiki Waveshare 1.75"](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-1.75) · [Guide Ingénierie 1.75"](https://wiki.openelab.io/aiot/waveshare/waveshare-esp32-s3-amoled-175-development-guide)
- **Intérêt :** La variante **`-G` (SKU 31264)** intègre directement un module **GNSS LC76G** avec connecteur d'antenne IPEX1 sur le PCB. Idéal pour la version **ESPerdu D (Top-Cap)** : supprime un PCB externe, réduit l'épaisseur totale sur la potence et conserve **700 cd/m²**.
- **Freins / Points de vigilance :**
  - **Bus I2C très chargé :** `AXP2101` (`0x34`), `QMI8658` (`0x6B`), `PCF85063` (`0x51`), `TCA9554` (`0x20`), `ES8311` (`0x18`), `ES7210` (`0x40`), `CST9217` (`0x5A`), plus le GNSS `LC76G` (`0x50`/`0x54`) qui **impose une horloge I2C à 100 kHz**.
  - **UART :** Vérifier le routage UART sur la variante `-G` si un autre périphérique série est requis.

### 3.6. VIEWE UEDX46460015-MD50E (1,5" Rond avec Molette)
- **Documentation :** [GitHub VIEWESMART 1.5" Knob](https://github.com/VIEWESMART/UEDX46460015-MD50ESP32-1.5inch-Touch-Knob-Display) · [Wiki VIEWE (PDF/STEP)](https://www.displaywiki.com/support/resource/)
- **Intérêt :** Deux atouts majeurs en VTT : **1000 cd/m²** (lisibilité extrême) et une **bague rotative mécanique crantée + clic** permettant de naviguer dans les écrans sous la pluie, dans la boue ou avec des gants d'hiver sans dépendre du tactile capacitif.
- **Freins / Points de vigilance :**
  - **Alimentation :** Aucun PMIC ni chargeur LiPo intégré (alimenté en 5 V DC). Impose un PCB d'alimentation externe (chargeur LiPo + boost 5 V ou rétro-ingénierie du rail 3,3 V).
  - **Périphériques :** Pas de MicroSD, pas d'IMU, pas de RTC, connectique très restreinte (FPC 10 pins pas 0,5 mm).
  - **Encombrement :** Diamètre 51,6 mm et hauteur du mécanisme rotatif à valider pour un montage Top-Cap étanche.

### 3.7. LILYGO T-Display-P4 (4,1" AMOLED — Nouvelle architecture)
- **Documentation :** [GitHub Xinyuan-LilyGO/T-Display-P4](https://github.com/Xinyuan-LilyGO/T-Display-P4) · [Article Makerguides](https://www.makerguides.com/lilygo-t-display-p4-t-display-p4-keyboard/)
- **Intérêt :** Plateforme tout-en-un proche d'un **ESPerdu C "Ultra-Raid / Bikepacking"** (type Garmin Edge 1050 / Hammerhead Karoo) déjà assemblée : `ESP32-P4` (360 MHz, 32 Mo PSRAM), coprocesseur `ESP32-C6` (Wi-Fi 6 / BLE 5), AMOLED 4,1" (568×1232), **GPS L76K**, **LoRa SX1262/LR2021**, IMU 9 axes `ICM20948`, retour haptique, jauge `BQ27220` et MicroSD.
- **Freins / Points de vigilance :**
  - **Luminosité :** ~500 cd/m² seulement (moins lisible en plein soleil direct que le 2,41" à 800 cd/m²).
  - **Gabarit :** 109 × 63 × 22 mm (format petit smartphone, encombrant sur un cintre VTT enduro).
  - **Portage logiciel lourd :** Passage de Xtensa (`ESP32-S3`) à RISC-V (`ESP32-P4`), passage de QSPI à **MIPI-DSI** (`RM69A10`), et pile BLE/Wi-Fi déportée sur l'`ESP32-C6` via SDIO (`esp-hosted`).

---

## 4. Pistes écartées et « chaînon manquant » (à ne pas ré-étudier)

Pour éviter de perdre du temps lors de l'analyse, les familles suivantes ont déjà été écartées :
- **Waveshare 1.8" AMOLED :** Luminosité limitée à **350 cd/m²**, insuffisante en extérieur.
- **LILYGO T-Display S3 AMOLED 1.91" :** Format trop étroit (< 20 mm de large), inadapté à la lecture d'une trace cartographique.
- **Cartes ESP32-S3 2,8" et 3,5" (Waveshare / VIEWE) :** Ce sont des dalles **IPS LCD à 220–350 cd/m²**, illisibles au soleil.
- **Dalles nues AMOLED 2,8" à 3,2" (Microtech LCD, TailorPixels, etc.) :** Presque exclusivement en **MIPI-DSI**, nécessitent un PCB custom avec alimentation symétrique (`ELVDD`/`ELVSS`) et sont difficiles à sourcer à l'unité pour un projet DIY open-source.

---

## 5. Axes d'analyse demandés à l'IA d'ingénierie

Lors de l'étude détaillée d'intégration de ces cartes dans **ESPerdu**, l'IA devra systématiquement évaluer les 4 axes suivants :

### 5.1. Abstraction Firmware (`ESPerdu OS` / LVGL)
- **Drivers d'affichage :** Comparer l'effort d'intégration entre `RM690B0` (QSPI), `CO5300` (QSPI — commun aux 2.06", 2.16", 1.75", 1.5") et `RM69A10` (MIPI-DSI sur ESP32-P4).
- **Drivers tactiles :** Concevoir une couche HAL unifiée couvrant `FT6336`, `CST226SE`, `FT3168`, `CST9220`, `CST9217`, `CST820` et `GT9895`.
- **Résolutions & UI :** Évaluer l'impact sur les layouts LVGL (450×600, 410×502, 480×480, 466×466 rond, 568×1232).

### 5.2. Cartographie des bus et conflits matériels
- Vérifier pour chaque carte les **adresses I2C déjà occupées** afin d'éviter toute collision avec les capteurs externes d'ESPerdu (baromètre BMP280/BMP390, magnétomètre, etc.) et vérifier la contrainte de fréquence (100 kHz vs 400 kHz, notamment sur la 1.75"-G).
- Identifier pour chaque carte si un **UART libre** (GNSS) et un **SPI libre ou partageable** (LoRa / MicroSD) sont accessibles sans sacrifier une fonction critique.

### 5.3. Budget énergétique et autonomie
- Comparer la gestion d'alimentation entre chargeur linéaire simple (2.41"), PMIC `AXP2101` (2.06" / 2.16" / 1.75"), `SY6970` (T4-S3), `BQ27220` (T-Display-P4) et alimentation externe (VIEWE 1.5").
- Évaluer la possibilité de couper électriquement les périphériques inutilisés (audio ES8311/ES7210, micros) via les rails du PMIC pour maximiser l'autonomie sur batterie LiPo.

### 5.4. Intégration mécanique et impression 3D
- Analyser l'épaisseur totale (PCB + dalle + batterie LiPo + antenne GNSS/LoRa) et le placement des connecteurs USB-C (étanchéité par bouchon TPU) et IPEX1.
- Déterminer pour chaque carte quelle variante de la gamme ESPerdu elle peut servir :
  - **ESPerdu Slim / Enduro Mini** (2.06" ou 2.16")
  - **ESPerdu Standard / Pro** (2.41" Waveshare ou T4-S3)
  - **ESPerdu Top-Cap** (1.75"-G ou VIEWE 1.5" Knob)
  - **ESPerdu Max / Bikepacking** (T-Display-P4)