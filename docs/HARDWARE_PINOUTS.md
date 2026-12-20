# ESPerdu OS — Brochages & Câblage Matériel (Gamme 3 Modèles)

> [!CAUTION]
> **Batterie LiPo 1S (Connecteur JST MX1.25 / JST-GH 1.25)** : Toujours vérifier la polarité `+` (rouge) / `-` (noir) au multimètre avant de brancher la batterie. De nombreux packs LiPo du commerce ont une polarité inversée !

---

## 1. ESPerdu Core — Option W : Waveshare 2.41" (`esperdu_core_waveshare`)

Utilisée sur **ESPerdu Core (Option W)** et **ESPerdu Ultra-Raid**.  
*Carte : Waveshare `ESP32-S3-Touch-AMOLED-2.41` (Rev2.0) — Écran 2,41" 450×600 (`RM690B0` QSPI, 800 cd/m²), ESP32-S3R8 (16 Mo Flash / 8 Mo PSRAM), IMU `QMI8658` + RTC `PCF85063` intégrés, MicroSD SPI.*

### Bus Internes (Fixes sur PCB Waveshare)

| Sous-système | Signal | GPIO ESP32-S3 | Notes |
| :--- | :--- | :--- | :--- |
| **AMOLED QSPI** (`RM690B0`) | `CS`, `SCK`, `RST` | `GPIO 9`, `10`, `21` | SPI2_HOST @ 40 MHz |
| **AMOLED QSPI** Data | `D0`, `D1`, `D2`, `D3` | `GPIO 11`, `12`, `13`, `14` | Mode Quad-IO (`0x32`) |
| **Bus I2C Partagé** | `SDA`, `SCL` | `GPIO 47`, `GPIO 48` | 400 kHz · Pull-up intégrés |
| **Tactile** (`FT6336` / `CST816S`) | `TP_INT` | `GPIO 3` | Adresses `0x38` ou `0x15` (auto-détecté) |
| **MicroSD (SPI)** | `CS`, `SCK`, `MOSI`, `MISO` | `GPIO 2`, `4`, `5`, `6` | SPI3_HOST @ 20 MHz · FAT32 |
| **ADC Batterie** | `BAT_ADC` | `GPIO 1` | Pont diviseur 2:1 intégré |

### Périphériques Externes (`Core Waveshare` & `Ultra-Raid`)

| Périphérique | Signal | GPIO ESP32-S3 | Notes |
| :--- | :--- | :--- | :--- |
| **GNSS u-blox M10** (JST SH1.0 UART1) | `TX` → RX M10, `RX` ← TX M10 | `GPIO 17`, `GPIO 18` | 3,3 V natif · 1–5 Hz |
| **Baromètre BMP280/BME280** (JST SH1.0 I2C) | `SDA`, `SCL` | `GPIO 47`, `GPIO 48` | `0x76` ou `0x77` |
| **MOSFET P-Ch AO3401** *(optionnel)* | `PERIPH_PWR_EN` | `GPIO 7` | Actif BAS (ou `UBX-RXM-PMREQ`) |
| **Buzzer Piézo Ø9 mm** (+ 100 Ω) | `PIEZO_PWM` | `GPIO 16` | LEDC PWM |
| **Boutons physiques** (2 standard / 4 opt.) | `BTN_1`, `BTN_2` *(+ `3`, `4`)* | `GPIO 0`, `15` *(+ `38`, `39`)* | Pull-up interne (`GPIO 0` = réveil Deep Sleep) |

---

## 2. ESPerdu Core — Option T4-S3 : LILYGO T4-S3 Basic `[H678]`

*Écran 2,41" 450×600 (`RM690B0` QSPI), ESP32-S3R8 (16 Mo Flash / 8 Mo PSRAM), tactile `CST226SE` (`0x5A`), PMIC `SY6970` (`0x6A`), MicroSD SPI, antenne `u.FL`, 2× Qwiic.*

### Bus Internes (Fixes sur PCB LILYGO T4-S3)

| Sous-système | Signal | GPIO ESP32-S3 | Notes |
| :--- | :--- | :--- | :--- |
| **AMOLED Power Enable** | `PIN_LCD_PWR_EN` | **`GPIO 9`** | **CRITIQUE :** `HIGH` (+ 20 ms) avant init QSPI |
| **AMOLED QSPI** (`RM690B0`) | `CS`, `SCK`, `RST`, `TE` | `GPIO 11`, `15`, `13`, `18` | SPI2_HOST @ 40 MHz (`GPIO 18` réservé) |
| **AMOLED QSPI** Data | `D0`, `D1`, `D2`, `D3` | `GPIO 14`, `10`, `16`, `12` | Mode Quad-IO (`0x32`) |
| **Bus I2C Partagé** (Qwiic `P2`) | `SDA`, `SCL` | **`GPIO 6`, `GPIO 7`** | 400 kHz · Pull-up internes sur PCB |
| **Tactile `CST226SE`** | `TP_INT`, `TP_RST` | `GPIO 8`, `GPIO 17` | Adresse **`0x5A`** |
| **PMIC `SY6970`** | `PMU_IRQ` | `GPIO 5` | Adresse **`0x6A`** · `disableWatchdog()` obligatoire |
| **MicroSD (SPI)** | `CS`, `MOSI`, `SCK`, `MISO` | `GPIO 1`, `2`, `3`, `4` | SPI3_HOST @ 20 MHz · FAT32 |
| **GNSS u-blox M10** (Qwiic `P1` UART1) | `TX` → RX M10, `RX` ← TX M10 | **`GPIO 43`, `GPIO 44`** | USB-CDC actif sur `GPIO 19/20` · Veille `UBX-RXM-PMREQ` |

### Déclinaison T4-S3 Pro (`esperdu_core_t4s3_pro`) vs Qwiic (`esperdu_core_t4s3_qwiic`)

| Sous-système | Option T4-S3 Pro *(Soudure / Backpack)* | Option T4-S3 Qwiic *(Sans soudure)* | Notes techniques |
| :--- | :--- | :--- | :--- |
| **Bouton 1 (Réveil Deep Sleep `ext0`)** | **`GPIO 21`** *(RTC GPIO valide !)* | **`GPIO 0`** *(poussoir 3D sur `BOOT`)* | Sur ESP32-S3, seuls `GPIO 0..21` réveillent en Deep Sleep |
| **Bouton 2 (Action / Rain-Lock)** | **`GPIO 47`** | Non câblé (`-1`) | Pull-up interne |
| **Boutons 3 & 4 (Optionnels)** | `GPIO 39`, `GPIO 40` | Non câblés (`-1`) | Pull-up interne |
| **Buzzer Piézo Ø9 mm (+ 100 Ω)** | **`GPIO 38`** *(LEDC PWM)* | Optionnel : Qwiic Buzzer `0x34` | `PIN_PIEZO_PWM = -1` en Qwiic |
| **IMU `QMI8658` + Baro `BMP280`** | Intégrés sur **PCB Backpack PTH 1,27 mm** | Modules Qwiic chaînés sur `P2` | **QMI8658 verrouillé sur `0x6B` !** |

> [!WARNING]
> **Règles impératives I2C sur LILYGO T4-S3 :**
> 1. **Adresse `QMI8658` = `0x6B` obligatoire** : `0x6A` est déjà occupée par le PMIC `SY6970`.
> 2. **Pull-ups Qwiic (Option sans soudure)** : si 3 modules Qwiic sont chaînés (`QMI8658` + `BMP280` + `Buzzer`), couper les jumpers pull-up sur au moins un breakout pour éviter une résistance équivalente `< 1,5 kΩ`.

---

## 3. ESPerdu Ultra-Raid (`esperdu_ultraraid`) — Radios Spécifiques

Base identique à `Core Waveshare` (`GPIO 0..21`, `47/48`), complétée par :

| Module | Signal | GPIO ESP32-S3 | Notes |
| :--- | :--- | :--- | :--- |
| **LoRa Semtech SX1262** (EU868) | `SCK`, `MOSI`, `MISO` | `GPIO 40`, `41`, `42` | Bus FSPI dédié |
| **LoRa SX1262 Contrôle** | `CS`, `RST`, `BUSY`, `DIO1` | `GPIO 38`, `39`, `45`, `46` | 869,525 MHz · +22 dBm |
| **Pont ANT+ nRF52840** (UART2) | `ANT_TX`, `ANT_RX` | `GPIO 43`, `GPIO 44` | 115200 bauds (`$ANTLEV`, `$ANTHR`) |

---

## 4. ESPerdu Top-Cap Round (`esperdu_round`) — Waveshare 1.75"

*Écran rond 1,75" 466×466 (`CO5300` QSPI), tactile `CST9217` (`0x5A`), PMIC `AXP2101` (`0x34`), MicroSD 1-bit SDMMC, LiPo 1200 mAh.*

| Sous-système | Signal | GPIO ESP32-S3 | Notes |
| :--- | :--- | :--- | :--- |
| **AMOLED QSPI** (`CO5300`) | `CS`, `SCK`, `RST` | `GPIO 12`, `38`, `39` | SPI2_HOST @ 40 MHz |
| **AMOLED QSPI** Data | `D0`, `D1`, `D2`, `D3` | `GPIO 4`, `5`, `6`, `7` | Offset colonne +6 px |
| **Bus I2C Partagé** | `SDA`, `SCL` | `GPIO 15`, `GPIO 14` | Touch `0x5A`, IMU `0x6B`, RTC `0x51`, PMIC `0x34`, Baro `0x76` |
| **Tactile CST9217** | `TP_INT`, `TP_RST` | `GPIO 11`, `GPIO 40` | Capacitif rond |
| **MicroSD (SDMMC 1-bit)** | `CLK`, `CMD`, `D0` | `GPIO 2`, `1`, `3` | Rapide, zéro conflit SPI |
| **GNSS M10** (UART1) | `TX`, `RX` | `GPIO 43`, `GPIO 44` | 3,3 V natif · 5 Hz |
| **Boutons / Piezo / Power** | `BTN_1`, `BTN_2`, `PIEZO`, `PWR` | `GPIO 0`, `16`, `17`, `18` | Contrôle gants 2 boutons |

---

## 5. Plan d'Adresses I2C Unifié (Toute la Gamme)

| Adresse 7-bit | Waveshare 2.41" *(Core W / Ultra-Raid)* | LILYGO T4-S3 *(Core T4-S3 Pro / Qwiic)* | Waveshare 1.75" *(Round)* |
| :---: | :--- | :--- | :--- |
| `0x10` | `VEML7700` *(opt.)* | `VEML7700` *(opt.)* | `VEML7700` *(opt.)* |
| `0x15` | `CST816S` *(Touch alt)* | — | — |
| `0x20` | `TCA9554` *(Rev1)* | — | `TCA9554` |
| `0x34` | — | **Qwiic Buzzer** *(opt. T1)* | **`AXP2101`** *(PMIC)* |
| `0x38` | `FT6336` *(Touch Rev2)* | — | — |
| `0x51` | `PCF85063` *(RTC)* | *(Absente → sync POSIX GNSS)* | `PCF85063` *(RTC)* |
| `0x5A` | — | **`CST226SE`** *(Touch)* | **`CST9217`** *(Touch)* |
| `0x6A` | — | **`SY6970`** *(PMIC — réservé !)* | — |
| `0x6B` | **`QMI8658`** *(IMU interne)* | **`QMI8658`** *(IMU externe — verrouiller `0x6B` !)* | **`QMI8658`** *(IMU interne)* |
| `0x76` / `0x77` | `BMP280` / `BME280` | `BMP280` / `BME280` | `BMP280` / `BME280` |
