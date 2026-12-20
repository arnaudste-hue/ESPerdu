# ESPerdu OS — Brochages & Câblage Matériel (4 Versions)

> [!CAUTION]
> **Batterie LiPo 1S (Connecteur JST MX1.25)** : Toujours vérifier la polarité `+` (rouge) / `-` (noir) au multimètre avant de brancher la batterie sur la carte Waveshare. De nombreux packs LiPo du commerce ont la polarité inversée sur les connecteurs MX1.25 !

---

## 1. Versions A / B / C — Waveshare ESP32-S3-Touch-AMOLED-2.41 (Rev2.0)

Utilisée sur **Slim HFR (A)**, **Enduro Armor (B)** et **Ultra-Raid LoRa (C)**.
*Écran 2,41" 450×600 (RM690B0 QSPI), ESP32-S3R8 (16 Mo Flash / 8 Mo PSRAM), IMU QMI8658, RTC PCF85063, MicroSD SPI.*

### Bus Internes (Fixes sur PCB Waveshare)

| Sous-système | Signal | GPIO ESP32-S3 | Notes |
| :--- | :--- | :--- | :--- |
| **AMOLED QSPI** (`RM690B0`) | `CS`, `SCK` | `GPIO 9`, `GPIO 10` | SPI2_HOST @ 40 MHz |
| **AMOLED QSPI** Data | `D0`, `D1`, `D2`, `D3` | `GPIO 11`, `12`, `13`, `14` | Mode Quad-IO (`0x32`) |
| **AMOLED Reset** | `LCD_RST` | `GPIO 21` | Rotation 180° logicielle (USB-C haut) |
| **Bus I2C Partagé** | `SDA`, `SCL` | `GPIO 47`, `GPIO 48` | 400 kHz · Pull-up intégrés |
| **Tactile** (`FT6336` / `CST816S`) | `TP_INT` | `GPIO 3` | Adresses `0x38` ou `0x15` (auto-détecté) |
| **MicroSD (SPI)** | `CS`, `SCK`, `MOSI`, `MISO` | `GPIO 2`, `4`, `5`, `6` | SPI3_HOST @ 20 MHz · FAT32 |
| **ADC Batterie** | `BAT_ADC` | `GPIO 1` | Pont diviseur 2:1 intégré |

### Périphériques Externes (Connecteurs JST SH1.0 & Pastilles GPIO)

| Périphérique | Signal | GPIO ESP32-S3 | Versions concernées |
| :--- | :--- | :--- | :--- |
| **GNSS u-blox M10** (JST SH1.0 UART1) | `TX` → RX M10, `RX` ← TX M10 | `GPIO 17`, `GPIO 18` | A, B, C (3,3 V natif) |
| **Baromètre BMP280/BME280** (JST SH1.0 I2C) | `SDA`, `SCL` | `GPIO 47`, `GPIO 48` | A, B, C (`0x76` ou `0x77`) |
| **MOSFET P-Ch AO3401** (Rail 3,3 V RF) | `PERIPH_PWR_EN` | `GPIO 7` | A, B, C (Actif BAS) |
| **Buzzer Piézo Ø9 mm** (via 100 Ω) | `PIEZO_PWM` | `GPIO 16` | A, B, C (LEDC PWM) |
| **Bouton 1** (Page suivante / Réglages) | `BTN_1` | `GPIO 0` | A, B, C (Pull-up interne) |
| **Bouton 2** (Action / Rain-Lock) | `BTN_2` | `GPIO 15` | A, B, C (Pull-up interne) |
| **Bouton 3** (Zoom + / Précédent) | `BTN_3` | `GPIO 38` | **B (Enduro Armor)** uniquement |
| **Bouton 4** (Zoom - / Rec-Pause) | `BTN_4` | `GPIO 39` | **B (Enduro Armor)** uniquement |

### Radios Spécifiques Version C — Ultra-Raid LoRa

| Module | Signal | GPIO ESP32-S3 | Notes |
| :--- | :--- | :--- | :--- |
| **LoRa Semtech SX1262** (EU868) | `SCK`, `MOSI`, `MISO` | `GPIO 40`, `41`, `42` | Bus FSPI dédié |
| **LoRa SX1262 Contrôle** | `CS`, `RST`, `BUSY`, `DIO1` | `GPIO 38`, `39`, `45`, `46` | 869,525 MHz · +22 dBm |
| **Pont ANT+ nRF52840** (UART2) | `ANT_TX`, `ANT_RX` | `GPIO 43`, `GPIO 44` | 115200 bauds (`$ANTLEV`, `$ANTHR`) |

---

## 2. Version D — Top-Cap Round (Waveshare ESP32-S3-Touch-AMOLED-1.75)

*Écran rond 1,75" 466×466 (`CO5300` QSPI), tactile `CST9217` (`0x5A`), MicroSD 1-bit SDMMC, LiPo 1200 mAh.*

| Sous-système | Signal | GPIO ESP32-S3 | Notes |
| :--- | :--- | :--- | :--- |
| **AMOLED QSPI** (`CO5300`) | `CS`, `SCK`, `RST` | `GPIO 12`, `38`, `39` | SPI2_HOST @ 40 MHz |
| **AMOLED QSPI** Data | `D0`, `D1`, `D2`, `D3` | `GPIO 4`, `5`, `6`, `7` | Offset colonne +6 px |
| **Bus I2C Partagé** | `SDA`, `SCL` | `GPIO 15`, `GPIO 14` | Touch `0x5A`, IMU `0x6B`, RTC `0x51`, BMP280 `0x76` |
| **Tactile CST9217** | `TP_INT`, `TP_RST` | `GPIO 11`, `GPIO 40` | Capacitif rond |
| **MicroSD (SDMMC 1-bit)** | `CLK`, `CMD`, `D0` | `GPIO 2`, `1`, `3` | Rapide, zéro conflit SPI |
| **GNSS M10** (Header 8-pin UART1) | `TX`, `RX` | `GPIO 43`, `GPIO 44` | 3,3 V natif · 5 Hz |
| **Boutons / Piezo / Power** | `BTN_1`, `BTN_2`, `PIEZO`, `PWR` | `GPIO 0`, `16`, `17`, `18` | Contrôle gants 2 boutons |

---

## 3. Plan d'Adresses I2C Partagé

| Adresse 7-bit | Composant | Rôle |
| :---: | :--- | :--- |
| `0x10` | `VEML7700` *(optionnel)* | Capteur de luminosité ambiante (Auto-Lux OLED) |
| `0x15` | `CST816S` *(2.41" alt)* | Contrôleur tactile capacitif |
| `0x20` | `TCA9554` *(2.41" Rev1)* | Expander I/O interne |
| `0x34` | `AXP2101` *(1.75")* | PMIC gestion batterie & charge |
| `0x38` | `FT6336` *(2.41" Rev2)* | Contrôleur tactile capacitif |
| `0x51` | `PCF85063` | Horloge temps réel (RTC) synchronisée GNSS |
| `0x5A` | `CST9217` *(1.75")* | Contrôleur tactile rond |
| `0x6B` | `QMI8658` | IMU 6 axes (détection de chute > 5,5 G) |
| `0x76` / `0x77` | `BMP280` / `BME280` | Baromètre haute précision (D+ et pente %) |
