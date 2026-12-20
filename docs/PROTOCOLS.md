# ESPerdu OS — Protocoles Sans Fil (BLE, VAE, LoRa 868, ANT+ Bridge)

## 1. Bluetooth Low Energy (`NimBLE-Arduino`)

### 1.1 Ceinture Cardio Standard (Heart Rate Service `0x180D`)
* **Service UUID** : `0x180D`
* **Caractéristique** : `0x2A37` (*Heart Rate Measurement*, Notify)
* **Décodage** : Conforme à la spécification Bluetooth SIG (détection automatique du bit 0 du champ `flags` pour les formats BPM 8 bits et 16 bits).
* **Zones cardiaques** : Calculées dynamiquement sur 5 zones par rapport à `hr_max_bpm` (`config.json`, défaut 190 bpm) :
  * Zone 1 : `< 60 %` · Zone 2 : `60–70 %` · Zone 3 : `70–80 %` · Zone 4 : `80–90 %` · Zone 5 : `>= 90 %`.

### 1.2 Architecture Modulaire VAE (`IEBikeProvider`)
L'ESP32-S3 ne disposant pas d'ANT+ natif, les VAE compatibles BLE sont pris en charge via une interface C++ abstraite définie dans [`firmware/src/ble/ebike_provider.h`](../firmware/src/ble/ebike_provider.h) :

```cpp
class IEBikeProvider {
public:
    virtual const char* name() const = 0;
    virtual const char* serviceUuid() const = 0;
    virtual const char* characteristicUuid() const = 0;
    virtual bool decodeNotification(const uint8_t* data, size_t len, EBikeData& out) = 0;
};
```

**Providers intégrés :**
* `SpecializedTurboProvider` : Décode batterie %, mode d'assistance (`OFF`/`ECO`/`TRAIL`/`BOOST`) et puissance pilote (W) sur les vélos Specialized Turbo Levo / Kenevo / Creo.
* `GenericCscEBikeProvider` : Décode la cadence pédalier (RPM) depuis le service standard Bluetooth SIG Cycling Speed & Cadence (`0x1816` / `0x2A5B`).

**Ajouter un nouveau moteur VAE (ex: Shimano STEPS, Giant, Bosch) :**
1. Créer une sous-classe de `IEBikeProvider` implémentant `serviceUuid()`, `characteristicUuid()` et `decodeNotification()`.
2. L'enregistrer dans `BleManager` (`firmware/src/ble/ble_manager.cpp`).

---

## 2. Protocole LoRa 868 MHz — Kiroule & SOS (Version C Ultra-Raid)

* **Transceiver** : Semtech **SX1262** (`RadioLib`)
* **Paramètres RF EU868** : `869,525 MHz` · BW `250 kHz` · SF `11` · CR `4/5` · TX `+22 dBm`
* **Trame binaire compacte `KiroulePacket` (26 octets, packed little-endian)** :

| Offset | Taille | Champ | Description |
| :---: | :---: | :--- | :--- |
| `0` | 2 o | `magic` | `0xE5D0` (identifiant ESPerdu) |
| `2` | 1 o | `type` | `0x01` Beacon · `0x02` SOS · `0x03` RaceStart · `0x04` RaceFinish |
| `3` | 1 o | `flags` | bit0 = en mouvement · bit1 = VAE |
| `4` | 8 o | `callsign` | Indicatif ASCII (8 caractères max, ex. `HFR-ARNO`) |
| `12` | 4 o | `lat_e7` | Latitude signée × 10⁷ |
| `16` | 4 o | `lon_e7` | Longitude signée × 10⁷ |
| `20` | 2 o | `alt_m` | Altitude en mètres (int16) |
| `22` | 1 o | `batt_pct` | Batterie compteur (0–100 %) |
| `23` | 1 o | `hr_bpm` | Fréquence cardiaque (0–255 bpm) |
| `24` | 2 o | `crc16` | Checksum **CRC-16/CCITT-FALSE** (polynôme `0x1021`, init `0xFFFF`) |

---

## 3. Pont UART ANT+ LEV `nRF52840` (Version C Ultra-Raid)

La carte fille `nRF52840` (pile ANT+ SoftDevice S340) communique avec l'ESP32-S3 via UART2 (`GPIO 43/44` @ `115200 bauds`) par trames ASCII terminées par `\n` :

* **Télémétrie VAE (ANT+ LEV Profile)** :
  ```text
  $ANTLEV,<batt_pct>,<mode_0_4>,<range_km>,<cadence_rpm>,<power_w>
  ```
  Exemple : `$ANTLEV,74,2,38,84,210` → Batterie 74 %, Mode `2` (`TRAIL`), Autonomie 38 km, Cadence 84 rpm, Puissance 210 W.
* **Cardio ANT+ (fallback si pas de ceinture BLE)** :
  ```text
  $ANTHR,<bpm>
  ```
  Exemple : `$ANTHR,156` → 156 bpm.
