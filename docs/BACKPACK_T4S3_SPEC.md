# Spécification Électronique — Mini PCB « Backpack T4-S3 » (ESPerdu Core Pro)

**Objectif :** Remplacer la soudure filaire délicate au pas `1,27 mm` de la LILYGO T4-S3 Basic `[H678]` par une carte fille compacte assemblable en série (JLCPCB PCBA), offrant un couplage mécanique rigide de l'IMU `QMI8658`, le baromètre `BMP280`, la résistance piézo et des sorties propres au pas `2,54 mm` (boutons, piézo et GNSS).

---

## 1. Contraintes Mécaniques & Assemblage (PTH Low-Profile)

> [!IMPORTANT]
> **Pas de *castellated holes* :** Le header d'extension de la LILYGO T4-S3 est une **double rangée `2×15` au pas `1,27 mm`**. Les demi-trous crénelés (*castellated holes*) sont mécaniquement impossibles sur une double rangée interne. Le Backpack utilise donc des **trous traversants métallisés (PTH)** associés à un **header mâle/femelle `2×15` pas `1,27 mm` low-profile** (ou soudure directe par broches courtes traversantes, hauteur empilée totale **`~2,0 mm`**).

* **Dimensions PCB :** `24,0 × 18,0 × 1,0 mm` (FR-4 2 couches, épaisseur `1,0 mm`, finition ENIG ou HASL sans plomb).
* **Implantation :** Face composants orientée vers l'espace libre au dos de la T4-S3 (hauteur max composants SMT `1,0 mm`, empilement total PCB + header low-profile `≤ 2,2 mm`, nominal `2,0 mm`, compatible avec le boîtier **`core_t4s3_pro` en `77,0 × 51,0 × 22,2 mm`** : `back_h = 13,0 mm`, `front_h = 9,2 mm`).
* **Stack-up Z (`core_t4s3_pro`, tous jeux ≥ `0,3 mm`) :**
  - Fond coque : `0,0..2,7 mm` · Bossages inserts M3 Garmin : `2,7..4,9 mm` · Rails LiPo : `2,7..5,2 mm` (`+0,30 mm` sur bossages)
  - LiPo **`504050`** (`5,0 mm`) : `5,2..10,2 mm` · Rebords barrière : `10,5 mm` (`+0,30 mm` sur LiPo)
  - `LiPoBarrier` (`1,2 mm`) : `10,5..11,7 mm` · **Backpack (`2,0 mm`) : `12,1..14,1 mm`** (`+0,40 mm` sur barrière)
  - T4-S3 (`5,5 mm`) : `14,1..19,6 mm` (appui à `back_h + 6,6 = 19,6 mm`) · Rebord bezel FrontShell : `22,2 mm`
* **Évent barométrique & canal d'air dédié :** Évent Ø1,0 mm + logement membrane hydrophobe ePTFE Ø6,0 mm positionné en **`(9,0 ; 28,7 mm)`** dans la baie RF (`baro_x_override = 9,0 mm`, `rf_bay_y_rib = 21,2 mm`, `baro_y = 21,2 + 7,5 = 28,7 mm`). Un **canal d'air dédié** (`6,0 × 2,2 × 5,6 mm`) traverse la nervure de séparation à `y = 21,2 mm` pour relier directement l'évent ePTFE à la zone du baromètre `BMP280` (`U2`) sur le Backpack.
* **Orientation `QMI8658` :** Axes X/Y alignés avec l'écran AMOLED (`+Y` vers le haut du compteur, `+Z` vers la vitre) et soudure directe sur le PCB solidaire de la T4-S3 → **couplage mécanique idéal** pour `CrashAlert`, `JumpDetector`, `Grit RMS` et `BikeAlarm`.

---

## 2. Schéma Fonctionnel

```mermaid
flowchart LR
  H["Header PTH 2x15\n(1,27 mm Low-Profile)\nvers LILYGO T4-S3"]

  subgraph BACKPACK["PCB Backpack T4-S3 (24 x 18 x 1,0 mm)"]
    IMU["U1 : QMI8658C\nI2C 0x6B (SJ_SA0=GND)\n+ C1/C2 100nF (VDD/VDDIO)"]
    BARO["U2 : BMP280\nI2C 0x76 (SJ_SDO=GND)\n+ C3/C4 100nF (VDD/VDDIO)"]
    RPU["R2, R3 : Pull-ups I2C\n0402/0603 DNP"]
    RPIEZO["R1 : 100 Ω 0603\n(Limitation Piezo)"]
    JGNSS["J1 : 4x Pads 2,54 mm\nGNSS M10 (TX/RX à confirmer)"]
    JPADS["J2 : 5x Pads 2,54 mm\nBTN1 / BTN2 / PIEZO / GND"]
  end

  H -- "3V3, GND, SDA(IO6), SCL(IO7)" --> IMU
  H -- "3V3, GND, SDA(IO6), SCL(IO7)" --> BARO
  H -- "SDA(IO6), SCL(IO7), 3V3" --> RPU
  H -- "3V3, GND, TX(IO43), RX(IO44)" --> JGNSS
  H -- "IO38" --> RPIEZO --> JPADS
  H -- "IO21 (RTC), IO47, GND" --> JPADS
```

---

## 3. Netlist Complète (Prête pour Routage KiCad)

### 3.1. Alimentation & Bus I2C (Depuis Header `2×15` PTH `1,27 mm` T4-S3)

| Net | Pin T4-S3 | Connexions sur le Backpack | Notes |
| :--- | :--- | :--- | :--- |
| `VCC_3V3` | `3V3` | `U1.VDD` (Pin 8), `U1.VDDIO` (Pin 5), `U1.SDx` (Pin 2), `U1.SCx` (Pin 3), `U1.CS` (Pin 12), `SJ_SA0.3`, `U2.VDD` (Pin 8), `U2.VDDIO` (Pin 6), `U2.CSB`, `SJ_SDO.3`, `R2.1` (DNP), `R3.1` (DNP), `J1.Pin2`, `C1.1`, `C2.1`, `C3.1`, `C4.1` | Découplage `2× 100 nF` sur `U1` (`C1` VDD, `C2` VDDIO) et `2× 100 nF` sur `U2` (`C3` VDD, `C4` VDDIO) |
| `GND` | `GND` | `U1.GND`, `SJ_SA0.1` *(défaut)*, `U2.GND`, `SJ_SDO.1` *(défaut)*, `J1.Pin1`, `J2.Pin1`, `C1.2`, `C2.2`, `C3.2`, `C4.2` | Plan de masse continu en couche inférieure (sauf sous évent baro) |
| `I2C_SDA` | `GPIO 6` | `U1.SDA`, `U2.SDI`, `R2.2` *(DNP)* | **Empreinte pull-up `R2` (`0402/0603`, `DNP`)** — non peuplée par défaut (pull-ups déjà présents sur la T4-S3) |
| `I2C_SCL` | `GPIO 7` | `U1.SCL`, `U2.SCK`, `R3.2` *(DNP)* | 400 kHz, pistes courtes `< 15 mm`. **Empreinte pull-up `R3` (`0402/0603`, `DNP`)** — non peuplée par défaut |
| `U1_SA0` | — | `U1.SA0`, `SJ_SA0.2` *(pad central)* | Pont de soudure 3 pads : défaut relié à `GND` (`0x6B`) |
| `U2_SDO` | — | `U2.SDO`, `SJ_SDO.2` *(pad central)* | Pont de soudure 3 pads : défaut relié à `GND` (`0x76`) |

### 3.2. Capteurs SMT (`U1` & `U2`)

| Réf. | Composant | Boîtier | Adresse I2C | Configuration matérielle |
| :---: | :--- | :--- | :---: | :--- |
| **`U1`** | `QMI8658C` (IMU 6 axes) | LGA-14 (`2,5×3,0 mm`) | **`0x6B`** | **`SDx` (Pin 2) et `SCx` (Pin 3) reliés à `VDDIO` (`VCC_3V3`).** **`CS` (Pin 12) relié explicitement à `VCC_3V3` (mode I2C).** Pont de soudure 3 pads **`SJ_SA0`** sur `SA0` : défaut relié à `GND` → **`0x6B`** (évite collision avec `SY6970` à `0x6A`). Découplage **`2× 100 nF`** : `C1` au ras de `VDD` (Pin 8), `C2` au ras de `VDDIO` (Pin 5). |
| **`U2`** | `BMP280` (Baromètre) | LGA-8 (`2,0×2,5 mm`) | **`0x76`** | **`CSB` relié à `VCC_3V3` (mode I2C).** Pont de soudure 3 pads **`SJ_SDO`** sur `SDO` : défaut relié à `GND` → **`0x76`** (`0x77` si ponté vers `VCC_3V3`). Découplage **`2× 100 nF`** : `C3` au ras de `VDD` (Pin 8), `C4` au ras de `VDDIO` (Pin 6). Placer en bordure de PCB face au canal d'air dédié venant de l'évent hydrophobe Ø1 mm en `(9,0 ; 28,7 mm)`. |

### 3.3. Sortie GNSS (`J1` — 4 Pads de Soudure `2,54 mm`, Trous Ø1,0 mm)

> [!NOTE]
> **Contrainte mécanique Z :** Une prise `JST-SH1.0` (~`2,95 mm` de hauteur) dépasse le budget Z de `1,0 mm` du Backpack face composants. Elle est remplacée par **4 pads de soudure au pas `2,54 mm`** (hauteur nulle côté composants ; alternative : déport d'un connecteur hors zone batterie si nécessaire).
> **Croisement UART :** Le croisement `TX/RX` ci-dessous est **à confirmer sur datasheet du module M10 retenu** avant routage final / câblage série.

| Pad `J1` | Net Backpack | Pin T4-S3 | Rôle côté module GNSS u-blox M10 |
| :---: | :--- | :--- | :--- |
| `1` | `GND` | `GND` | Masse (`GND`) |
| `2` | `VCC_3V3` | `3V3` | Alimentation `3,3 V` |
| `3` | `GNSS_TX_TO_M10_RX` | `GPIO 43` (TX1) | `TX_ESP -> RX_M10` *(à confirmer sur datasheet du module M10 retenu)* |
| `4` | `GNSS_RX_FROM_M10_TX` | `GPIO 44` (RX1) | `RX_ESP <- TX_M10` *(à confirmer sur datasheet du module M10 retenu)* |

### 3.4. Pads de Soudure Faciles (`J2` — Pas `2,54 mm`, Trous Ø1,0 mm)

| Pad `J2` | Net | Pin T4-S3 | Rôle |
| :---: | :--- | :--- | :--- |
| `1` | `GND` | `GND` | Masse commune boutons + borne `-` buzzer piézo |
| `2` | `BTN_1_WAKE` | **`GPIO 21`** | **Bouton 1 (Page / Réglages / Réveil Deep Sleep `ext0` RTC GPIO)** |
| `3` | `BTN_2_ACTION` | **`GPIO 47`** | Bouton 2 (Action / Rain-Lock) |
| `4` | `PIEZO_OUT` | `GPIO 38` via **`R1 (100 Ω)`** | Borne `+` buzzer piézo Ø9 mm (LEDC PWM) |
| `5` *(opt.)* | `BTN_3` / `BTN_4` | `GPIO 39` / `40` | Extension optionnelle 4 boutons |

---

## 4. BOM PCBA JLCPCB (Estimation par lot de 5 pièces)

| Réf. | Composant | Référence LCSC indicative | Qté |
| :--- | :--- | :--- | :---: |
| `U1` | QST `QMI8658C` LGA-14 | `C2982848` | 1 |
| `U2` | Bosch `BMP280` LGA-8 | `C83291` | 1 |
| `R1` | Résistance `100 Ω` 1% 0603 | `C22775` | 1 |
| `R2, R3` | Empreintes pull-up I2C `0402/0603` — **`DNP`** *(non peuplées par défaut)* | `DNP` | 2 *(DNP)* |
| `C1–C4` | Condensateur `100 nF` 16 V X7R 0603 (`U1`: `C1` VDD, `C2` VDDIO ; `U2`: `C3` VDD, `C4` VDDIO) | `C14663` | 4 |
| `SJ_SA0, SJ_SDO` | Ponts de soudure 3 pads (cuivre PCB, défaut côté `GND`) | Empreinte PCB | 2 |
| `J1` | 4 pads de soudure `2,54 mm` (trous Ø1,0 mm, remplace `JST-SH1.0` ~2,95 mm) | Empreinte PCB | 1 |
| `H1` | Header `2×15` pas `1,27 mm` PTH low-profile *(soudé à la main ou PCBA)* | Standard 1,27 mm (`P5` paramétré) | 1 |

> [!WARNING]
> **Numérotation `P5` (Header `H1` `2×15` pas `1,27 mm`) :** La correspondance broche-à-broche physique du connecteur **`P5`** de la LILYGO T4-S3 `[H678]` reste **paramétrée** dans le projet KiCad (`hardware/backpack_t4s3/`) tant que la mesure physique de continuité / orientation n'a pas été confirmée sur la carte cible.
