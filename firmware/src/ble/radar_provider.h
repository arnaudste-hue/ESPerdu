#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef ARDUINO
class NimBLEClient;
#endif

namespace esperdu {

constexpr size_t MAX_RADAR_TARGETS = 8;

struct RadarTarget {
    float distanceM = 0.0f;      // Distance behind rider in meters
    float speedKmh = 0.0f;       // Closing speed in km/h
    uint8_t threatLevel = 0;     // 0 = none, 1 = approaching (amber), 2 = fast/close (red)
    uint8_t targetId = 0;        // Raw radar target identifier
};

struct RadarSnapshot {
    bool connected = false;
    uint8_t vehicleCount = 0;    // 0..MAX_RADAR_TARGETS
    uint8_t maxThreat = 0;       // 0..2
    float closestDistM = 0.0f;   // 0.0f when vehicleCount == 0
    uint32_t lastUpdateMs = 0;
    RadarTarget targets[MAX_RADAR_TARGETS] = {};
    char deviceName[24] = "";
};

// Pure BLE Rear Radar packet decoder (Garmin Varia / Magene L508 / Bryton Gardia RDR).
// Host-testable without Arduino/NimBLE dependencies.
bool parseRadarPacket(const uint8_t* data, size_t len, RadarSnapshot& out, uint32_t nowMs = 0);

/**
 * @brief BLE Rear Radar provider (Garmin Varia, Magene L508, Bryton Gardia, Trek CarBack).
 *
 * Supports both the standard Garmin Varia service UUID (6a4e3200-...) and the
 * RDR characteristic/service UUID (6a4e3203-667b-11e3-949a-0800200c9a66).
 */
class RadarProvider {
public:
    static constexpr size_t MAX_TARGETS = MAX_RADAR_TARGETS;
    static constexpr uint32_t STALE_TIMEOUT_MS = 4000;

    static constexpr const char* kServiceUuid      = "6a4e3203-667b-11e3-949a-0800200c9a66";
    static constexpr const char* kVariaServiceUuid = "6a4e3200-667b-11e3-949a-0800200c9a66";
    static constexpr const char* kCharUuid         = "6a4e3203-667b-11e3-949a-0800200c9a66";

    bool decodeNotification(const uint8_t* data, size_t len, uint32_t nowMs);
    void setConnected(bool connected, const char* deviceName = nullptr);
    void update(uint32_t nowMs);
    void reset();

    RadarSnapshot getSnapshot() const;
    bool isConnected() const { return snap_.connected; }

    static bool matchesServiceUuid(const char* uuidStr);

#ifdef ARDUINO
    // Subscribe to the radar RDR notification characteristic on an already-connected NimBLEClient.
    bool attachToClient(NimBLEClient* client, const char* deviceName = nullptr);
#endif

private:
    RadarSnapshot snap_{};
};

extern RadarProvider g_radar;

} // namespace esperdu
