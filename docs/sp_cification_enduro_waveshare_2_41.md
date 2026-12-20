# Spécification Référentielle — ESPerdu Enduro (Waveshare 2.41", sans bumper TPU)

**Rôle :** Baseline matérielle et mécanique de référence pour la comparaison avec les deux options LILYGO T4-S3.

---

## 1. Carte de base & Périphériques intégrés

- **Carte :** Waveshare `ESP32-S3-Touch-AMOLED-2.41` (Rev 2.0, SKU 30563 / -B 30589)
- **MCU :** ESP32-S3R8 (16 Mo Flash QIO, 8 Mo OPI PSRAM)
- **Écran :** AMOLED 2,41" rectangulaire, `450 × 600`, **800 cd/m²**, contrôleur `RM690B0` (QSPI 40 MHz)
- **Tactile :** `FT6336` (`0x38`) ou `CST816S` (`0x15`) sur I2C (`GPIO 47/48`, `TP_INT = GPIO 3`)
- **Intégrés sur PCB (zéro module externe requis) :**
  - IMU 6 axes **`QMI8658`** (`0x6B`) — déjà soudée rigidement au PCB
  - RTC **`PCF85063`** (`0x51`) avec batterie de sauvegarde
  - Slot **MicroSD** (SPI `GPIO 2/4/5/6`)
  - Chargeur LiPo 1S (JST MX1.25 2P) + mesure ADC batterie (`GPIO 1`)
- **Connectique d'extension :**
  - 1× UART1 (JST SH1.0 : `GPIO 17/18`)
  - 1× I2C (JST SH1.0 : `GPIO 47/48`)
  - Header 34 pins au pas **2,54 mm** (facile à souder)
- **Encombrement PCB nu :** `61,6 × 44,7 × 11,5 mm`

---

## 2. BOM externe minimale (Version Enduro revisitée)

| Composant | Rôle | Interface | Notes |
| :--- | :--- | :--- | :--- |
| **u-blox M10** (antenne céramique 15×15 ou 18×18 mm) | GNSS 1–5 Hz | UART1 (`GPIO 17/18`, SH1.0) | Fix rapide, compatible UBX |
| **BMP280 / BME280** | Baromètre D+/D- & pente % | I2C (`GPIO 47/48`, SH1.0, `0x76`) | Nécessite évent hydrophobe |
| **MOSFET P-Ch `AO3401`** *(optionnel si `UBX-RXM-PMREQ`)* | Coupure rail 3,3 V RF | `GPIO 7` (Actif BAS) | Deep Sleep `< 100 µA` |
| **Buzzer Piézo Ø9 mm** (+ 100 Ω) | Alertes TBT, Chute, Alarme | `GPIO 16` (LEDC PWM) | Recommandé en Enduro |
| **2 Boutons physiques** *(4 optionnels)* | Page / Réglages / Rain-Lock | `GPIO 0`, `GPIO 15` (+ `38/39` opt.) | Pull-up interne |
| **LiPo 1S 2500 mAh** (MX1.25 2P) | Alimentation | Connecteur BAT | Vérifier polarité ! |

---

## 3. Conception Mécanique (Sans bumper TPU)

### Philosophie de protection
- **Suppression du sur-boîtier TPU externe** (gain d'environ 5–6 mm en largeur/longueur, moins de rétention de boue/eau).
- **Coque rigide 2 demi-coques en PETG ou ASA** (assemblage par 4 à 6 vis M2.5/M3 + inserts laiton).
- **Protection vitre :** Rebord (bezel) rigide surélevé de **1,5 à 2,0 mm** autour de la dalle AMOLED + film mat antireflet.
- **Étanchéité ciblée TPU :** Joint torique/gorge TPU imprimé entre les deux demi-coques + bouchon TPU USB-C/SD.
- **Interface Garmin quart-de-tour :** Pièce rapportée séparée (imprimée à plat pour la résistance au cisaillement), fixée par 2 vis M3, remplaçable en cas de casse + **œillet dragonne (leash)**.
- **Équilibrage barométrique :** Micro-perçage Ø1 mm sous le boîtier + pastille membrane hydrophobe (ePTFE).

### Gabarit cible estimé (Waveshare 2.41" sans bumper)
- **Largeur (`X`) :** `~52 mm` (PCB `44,7 mm` + parois/joint)
- **Longueur (`Y`) :** `~82–84 mm` (PCB `61,6 mm` + zone haute antenne M10 `~16 mm` + parois)
- **Épaisseur (`Z`) :** `~20–21 mm` (hors ailettes quart-de-tour)

---

## 4. Points forts & Limites face à la LILYGO T4-S3

- **Points forts :**
  - IMU `QMI8658` et RTC `PCF85063` déjà intégrés et solidaires du PCB (zéro câblage IMU, BOM minimale).
  - Pas **2,54 mm** accessible à tous les makers.
  - Déjà 100 % supportée par `ESPerdu OS v1.1.0` (zéro développement firmware requis).
- **Limites :**
  - PCB plus long de **5,6 mm** que la T4-S3 (`61,6 mm` vs `56,0 mm`).
  - Pas de PMIC intelligent (jauge batterie par simple ADC `GPIO 1`).
  - Pas de connecteur d'antenne externe `u.FL` natif (modification de résistance 0 Ω requise).