#include "radar_provider.h"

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

uint8_t computeThreatLevel(float distanceM, float speedKmh) {
    if (distanceM <= 0.0f) return 0;
    if (speedKmh >= 55.0f || distanceM <= 12.0f || (distanceM <= 25.0f && speedKmh >= 20.0f)) {
        return 2; // High threat (fast or very close)
    }
    return 1; // Medium threat (vehicle approaching)
}

} // namespace

bool parseRadarPacket(const uint8_t* data, size_t len, RadarSnapshot& out, uint32_t nowMs) {
    if (!data || len < 1) return false;

    // Clear previous targets while preserving connection state & device name
    out.vehicleCount = 0;
    out.maxThreat = 0;
    out.closestDistM = 0.0f;
    out.lastUpdateMs = nowMs;

    for (size_t i = 0; i < MAX_RADAR_TARGETS; ++i) {
        out.targets[i] = RadarTarget{};
    }

    // Garmin Varia / Magene L508 / Bryton Gardia RDR notification layout:
    // Byte 0: packet sequence / header
    // Bytes 1..N: triplets [target_id, distance_m, closing_speed_mps]
    // A 1-byte packet indicates "road clear" (0 vehicles).
    if (len == 1) {
        return true;
    }

    size_t offset = 1;
    while (offset + 3 <= len && out.vehicleCount < MAX_RADAR_TARGETS) {
        const uint8_t rawId = data[offset];
        const uint8_t rawDistM = data[offset + 1];
        const uint8_t rawSpeedMps = data[offset + 2];
        offset += 3;

        // Ignore empty/invalid slots (0m or 0xFF sentinel)
        if (rawDistM == 0 || rawDistM == 0xFF) {
            continue;
        }

        RadarTarget t{};
        t.targetId = rawId;
        t.distanceM = static_cast<float>(rawDistM);
        t.speedKmh = static_cast<float>(rawSpeedMps) * 3.6f;
        t.threatLevel = computeThreatLevel(t.distanceM, t.speedKmh);

        out.targets[out.vehicleCount++] = t;
        if (t.threatLevel > out.maxThreat) {
            out.maxThreat = t.threatLevel;
        }
        if (out.closestDistM == 0.0f || t.distanceM < out.closestDistM) {
            out.closestDistM = t.distanceM;
        }
    }

    // Sort targets by ascending distance (closest first) for clean UI rendering
    for (uint8_t i = 1; i < out.vehicleCount; ++i) {
        const RadarTarget key = out.targets[i];
        int j = static_cast<int>(i) - 1;
        while (j >= 0 && out.targets[j].distanceM > key.distanceM) {
            out.targets[j + 1] = out.targets[j];
            --j;
        }
        out.targets[j + 1] = key;
    }

    return true;
}

RadarProvider g_radar;

bool RadarProvider::decodeNotification(const uint8_t* data, size_t len, uint32_t nowMs) {
    if (!parseRadarPacket(data, len, snap_, nowMs)) {
        return false;
    }
    snap_.connected = true;
    return true;
}

void RadarProvider::setConnected(bool connected, const char* deviceName) {
    snap_.connected = connected;
    if (deviceName) {
        copyStr(snap_.deviceName, sizeof(snap_.deviceName), deviceName);
    }
    if (!connected) {
        snap_.vehicleCount = 0;
        snap_.maxThreat = 0;
        snap_.closestDistM = 0.0f;
        for (size_t i = 0; i < MAX_RADAR_TARGETS; ++i) {
            snap_.targets[i] = RadarTarget{};
        }
    }
}

void RadarProvider::update(uint32_t nowMs) {
    if (!snap_.connected) return;
    if (snap_.vehicleCount > 0 && (nowMs - snap_.lastUpdateMs) > STALE_TIMEOUT_MS) {
        snap_.vehicleCount = 0;
        snap_.maxThreat = 0;
        snap_.closestDistM = 0.0f;
        for (size_t i = 0; i < MAX_RADAR_TARGETS; ++i) {
            snap_.targets[i] = RadarTarget{};
        }
    }
}

void RadarProvider::reset() {
    snap_ = RadarSnapshot{};
}

RadarSnapshot RadarProvider::getSnapshot() const {
    return snap_;
}

bool RadarProvider::matchesServiceUuid(const char* uuidStr) {
    if (!uuidStr) return false;
    return iequals(uuidStr, kServiceUuid) || iequals(uuidStr, kVariaServiceUuid);
}

#ifdef ARDUINO
static RadarProvider* s_radar_cb_target = nullptr;

static void onRadarBleNotify(NimBLERemoteCharacteristic* /*chr*/, uint8_t* data, size_t len, bool /*isNotify*/) {
    if (s_radar_cb_target) {
        s_radar_cb_target->decodeNotification(data, len, millis());
    }
}

bool RadarProvider::attachToClient(NimBLEClient* client, const char* deviceName) {
    if (!client || !client->isConnected()) return false;

    NimBLERemoteService* svc = client->getService(NimBLEUUID(kVariaServiceUuid));
    if (!svc) {
        svc = client->getService(NimBLEUUID(kServiceUuid));
    }
    if (!svc) return false;

    NimBLERemoteCharacteristic* chr = svc->getCharacteristic(NimBLEUUID(kCharUuid));
    if (!chr || !chr->canNotify()) return false;

    s_radar_cb_target = this;
    if (!chr->subscribe(true, onRadarBleNotify)) {
        return false;
    }

    setConnected(true, deviceName ? deviceName : "Rear Radar");
    snap_.lastUpdateMs = millis();
    Serial.printf("[BLE][Radar] Subscribed to RDR: %s\n", snap_.deviceName);
    return true;
}
#endif // ARDUINO

} // namespace esperdu
