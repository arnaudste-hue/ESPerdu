#include "drivetrain_provider.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <NimBLEDevice.h>
#endif

namespace esperdu {

namespace {

void copyStr(char* dst, size_t dstLen, const char* src) {
    if (!dst || dstLen == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    for (; i + 1 < dstLen && src[i] != '\0'; ++i) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

bool iequals(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (tolower(static_cast<unsigned char>(*a)) != tolower(static_cast<unsigned char>(*b))) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

} // namespace

const char* drivetrainBrandToString(DrivetrainBrand brand) {
    switch (brand) {
        case DrivetrainBrand::SRAM_AXS:    return "SRAM AXS";
        case DrivetrainBrand::SHIMANO_DI2: return "Shimano Di2";
        case DrivetrainBrand::GENERIC_BLE: return "BLE Shift";
        default:                           return "Aucune";
    }
}

void formatGearRatio(char* out, size_t outLen, uint8_t frontTeeth, uint8_t rearTeeth) {
    if (!out || outLen == 0) return;
    if (frontTeeth == 0 || rearTeeth == 0) {
        copyStr(out, outLen, "--");
        return;
    }
    snprintf(out, outLen, "%ux%u", static_cast<unsigned>(frontTeeth), static_cast<unsigned>(rearTeeth));
}

bool parseSramAxsPacket(const uint8_t* data, size_t len, uint8_t& frontGear, uint8_t& rearGear, uint8_t& batteryPct) {
    if (!data || len < 2) return false;

    // SRAM AXS BLE telemetry notification:
    // Compact frame (2-4 bytes): [rear_gear (1..13), front_gear (1..3 or 0->1), battery_pct (0..100, optional)]
    // Extended frame (>= 5 bytes, opcode 0x01/0x02): [opcode, flags, rear_gear, front_gear, battery_pct, ...]
    uint8_t fg = 1;
    uint8_t rg = 0;
    uint8_t batt = 0xFF; // unchanged sentinel

    if (len >= 5 && (data[0] == 0x01 || data[0] == 0x02)) {
        rg = data[2];
        fg = data[3] > 0 ? data[3] : 1;
        if (data[4] <= 100) batt = data[4];
    } else {
        rg = data[0];
        fg = data[1] > 0 ? data[1] : 1;
        if (len >= 3 && data[2] <= 100) batt = data[2];
    }

    if (rg == 0 || rg > DrivetrainProvider::MAX_COGS) return false;
    if (fg > DrivetrainProvider::MAX_CHAINRINGS) fg = 1;

    frontGear = fg;
    rearGear = rg;
    if (batt <= 100) batteryPct = batt;
    return true;
}

bool parseShimanoDi2Packet(const uint8_t* data, size_t len, uint8_t& frontGear, uint8_t& rearGear, uint8_t& batteryPct) {
    if (!data || len < 3) return false;

    // Shimano Di2 D-Fly / E-Tube BLE gear status frame (0x2AC1):
    // Byte 0: flags / status
    // Byte 1: rear gear index (1..12) in low nibble, front gear index (1..3) in high nibble (or byte 2)
    // Byte 2: front gear (when byte 1 high nibble == 0) or battery % (0..100)
    // Byte 3 (optional): battery % (0..100)
    uint8_t rg = data[1] & 0x0F;
    uint8_t fg = (data[1] >> 4) & 0x0F;
    uint8_t batt = 0xFF;

    if (fg == 0) {
        if (data[2] >= 1 && data[2] <= DrivetrainProvider::MAX_CHAINRINGS) {
            fg = data[2];
            if (len >= 4 && data[3] <= 100) batt = data[3];
        } else {
            fg = 1;
            if (data[2] <= 100) batt = data[2];
        }
    } else {
        if (data[2] <= 100) batt = data[2];
    }

    if (rg == 0 || rg > DrivetrainProvider::MAX_COGS) return false;
    if (fg == 0 || fg > DrivetrainProvider::MAX_CHAINRINGS) fg = 1;

    frontGear = fg;
    rearGear = rg;
    if (batt <= 100) batteryPct = batt;
    return true;
}

DrivetrainProvider g_drivetrain;

DrivetrainProvider::DrivetrainProvider() {
    formatGearRatio(snap_.ratioStr, sizeof(snap_.ratioStr), snap_.frontTeeth, snap_.rearTeeth);
}

void DrivetrainProvider::setChainrings(const uint8_t* teeth, uint8_t count) {
    if (!teeth || count == 0) return;
    chainring_count_ = count > MAX_CHAINRINGS ? static_cast<uint8_t>(MAX_CHAINRINGS) : count;
    for (uint8_t i = 0; i < chainring_count_; ++i) {
        chainrings_[i] = teeth[i];
    }
    if (snap_.frontGear >= 1 && snap_.frontGear <= chainring_count_) {
        snap_.frontTeeth = chainrings_[snap_.frontGear - 1];
        formatGearRatio(snap_.ratioStr, sizeof(snap_.ratioStr), snap_.frontTeeth, snap_.rearTeeth);
    }
}

void DrivetrainProvider::setCassette(const uint8_t* teeth, uint8_t count) {
    if (!teeth || count == 0) return;
    cog_count_ = count > MAX_COGS ? static_cast<uint8_t>(MAX_COGS) : count;
    for (uint8_t i = 0; i < cog_count_; ++i) {
        cassette_[i] = teeth[i];
    }
    if (snap_.rearGear >= 1 && snap_.rearGear <= cog_count_) {
        snap_.rearTeeth = cassette_[snap_.rearGear - 1];
        formatGearRatio(snap_.ratioStr, sizeof(snap_.ratioStr), snap_.frontTeeth, snap_.rearTeeth);
    }
}

void DrivetrainProvider::applyGears(uint8_t frontGear, uint8_t rearGear, uint8_t batteryPct, uint32_t nowMs) {
    if (frontGear < 1) frontGear = 1;
    if (frontGear > chainring_count_) frontGear = chainring_count_;
    if (rearGear < 1) rearGear = 1;
    if (rearGear > cog_count_) rearGear = cog_count_;

    if (has_prev_gear_ && (frontGear != snap_.frontGear || rearGear != snap_.rearGear)) {
        snap_.shiftCount++;
    }
    has_prev_gear_ = true;

    snap_.frontGear = frontGear;
    snap_.rearGear = rearGear;
    snap_.frontTeeth = chainrings_[frontGear - 1];
    snap_.rearTeeth = cassette_[rearGear - 1];
    if (batteryPct <= 100) {
        snap_.batteryPct = batteryPct;
    }
    snap_.lastUpdateMs = nowMs;
    formatGearRatio(snap_.ratioStr, sizeof(snap_.ratioStr), snap_.frontTeeth, snap_.rearTeeth);
}

bool DrivetrainProvider::decodeNotification(DrivetrainBrand brand, const uint8_t* data, size_t len, uint32_t nowMs) {
    uint8_t fg = snap_.frontGear;
    uint8_t rg = snap_.rearGear;
    uint8_t batt = 0xFF;

    bool ok = false;
    if (brand == DrivetrainBrand::SRAM_AXS) {
        ok = parseSramAxsPacket(data, len, fg, rg, batt);
    } else if (brand == DrivetrainBrand::SHIMANO_DI2) {
        ok = parseShimanoDi2Packet(data, len, fg, rg, batt);
    } else {
        ok = parseSramAxsPacket(data, len, fg, rg, batt);
    }

    if (!ok) return false;
    snap_.connected = true;
    snap_.brand = brand;
    applyGears(fg, rg, batt, nowMs);
    return true;
}

void DrivetrainProvider::setBatteryPct(uint8_t pct) {
    snap_.batteryPct = pct <= 100 ? pct : 100;
}

void DrivetrainProvider::setConnected(bool connected, DrivetrainBrand brand, const char* deviceName) {
    snap_.connected = connected;
    if (connected) {
        snap_.brand = brand;
        if (deviceName) {
            copyStr(snap_.deviceName, sizeof(snap_.deviceName), deviceName);
        }
    } else {
        snap_.brand = DrivetrainBrand::NONE;
        has_prev_gear_ = false;
    }
}

void DrivetrainProvider::resetSessionShifts() {
    snap_.shiftCount = 0;
}

void DrivetrainProvider::reset() {
    snap_ = DrivetrainSnapshot{};
    has_prev_gear_ = false;
    formatGearRatio(snap_.ratioStr, sizeof(snap_.ratioStr), snap_.frontTeeth, snap_.rearTeeth);
}

DrivetrainSnapshot DrivetrainProvider::getSnapshot() const {
    return snap_;
}

DrivetrainBrand DrivetrainProvider::matchServiceUuid(const char* uuidStr) {
    if (!uuidStr) return DrivetrainBrand::NONE;
    if (iequals(uuidStr, kSramAxsServiceUuid) || iequals(uuidStr, "fe82")) {
        return DrivetrainBrand::SRAM_AXS;
    }
    if (iequals(uuidStr, kDi2ServiceUuid)) {
        return DrivetrainBrand::SHIMANO_DI2;
    }
    return DrivetrainBrand::NONE;
}

#ifdef ARDUINO
static DrivetrainProvider* s_dt_cb_target = nullptr;
static DrivetrainBrand s_dt_cb_brand = DrivetrainBrand::NONE;

static void onDrivetrainBleNotify(NimBLERemoteCharacteristic* /*chr*/, uint8_t* data, size_t len, bool /*isNotify*/) {
    if (s_dt_cb_target) {
        s_dt_cb_target->decodeNotification(s_dt_cb_brand, data, len, millis());
    }
}

static void onDrivetrainBattNotify(NimBLERemoteCharacteristic* /*chr*/, uint8_t* data, size_t len, bool /*isNotify*/) {
    if (s_dt_cb_target && data && len >= 1) {
        s_dt_cb_target->setBatteryPct(data[0]);
    }
}

bool DrivetrainProvider::attachToClient(NimBLEClient* client, DrivetrainBrand brand, const char* deviceName) {
    if (!client || !client->isConnected()) return false;

    const char* svcUuid = (brand == DrivetrainBrand::SHIMANO_DI2) ? kDi2ServiceUuid : kSramAxsServiceUuid;
    const char* chrUuid = (brand == DrivetrainBrand::SHIMANO_DI2) ? kDi2GearCharUuid : kSramAxsCharUuid;

    NimBLERemoteService* svc = client->getService(NimBLEUUID(svcUuid));
    if (!svc) return false;

    NimBLERemoteCharacteristic* chr = svc->getCharacteristic(NimBLEUUID(chrUuid));
    if (!chr || !chr->canNotify()) return false;

    s_dt_cb_target = this;
    s_dt_cb_brand = brand;
    if (!chr->subscribe(true, onDrivetrainBleNotify)) {
        return false;
    }

    // Optional standard Battery Service (0x180F / 0x2A19)
    NimBLERemoteService* battSvc = client->getService(NimBLEUUID(kBatteryServiceUuid));
    if (battSvc) {
        NimBLERemoteCharacteristic* battChr = battSvc->getCharacteristic(NimBLEUUID(kBatteryCharUuid));
        if (battChr) {
            if (battChr->canRead()) {
                std::string val = battChr->readValue();
                if (!val.empty()) {
                    setBatteryPct(static_cast<uint8_t>(val[0]));
                }
            }
            if (battChr->canNotify()) {
                battChr->subscribe(true, onDrivetrainBattNotify);
            }
        }
    }

    setConnected(true, brand, deviceName ? deviceName : drivetrainBrandToString(brand));
    snap_.lastUpdateMs = millis();
    Serial.printf("[BLE][Drivetrain] Subscribed (%s): %s\n", drivetrainBrandToString(brand), snap_.deviceName);
    return true;
}
#endif // ARDUINO

} // namespace esperdu
