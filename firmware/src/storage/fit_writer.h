#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../core/telemetry.h"

#ifdef ARDUINO
#include <FS.h>
#endif

namespace esperdu {

// FIT Protocol v2.0 constants
constexpr uint32_t FIT_EPOCH_UNIX_OFFSET = 631065600UL; // 1989-12-31 00:00:00 UTC

// FIT Timer Event Types (Global Message 21, field 1)
constexpr uint8_t FIT_EVENT_TYPE_START    = 0;
constexpr uint8_t FIT_EVENT_TYPE_STOP     = 1;
constexpr uint8_t FIT_EVENT_TYPE_STOP_ALL = 4;

// FIT Sport / Sub-Sport constants
constexpr uint8_t FIT_SPORT_CYCLING       = 2;
constexpr uint8_t FIT_SUBSPORT_GENERIC    = 0;
constexpr uint8_t FIT_SUBSPORT_MOUNTAIN   = 8;
constexpr uint8_t FIT_SUBSPORT_EBIKE      = 28;

// Pure FIT v2.0 helpers (host-testable)
uint16_t fitCrc16Update(uint16_t crc, uint8_t byte);
uint16_t fitCrc16Buffer(const uint8_t* data, size_t len, uint16_t initCrc = 0);
uint32_t dateTimeToFitTimestamp(uint16_t year, uint8_t month, uint8_t day,
                                uint8_t hour, uint8_t minute, uint8_t second);
int32_t degreesToSemicircles(double degrees);
void buildFitHeader(uint8_t outHeader14[14], uint32_t dataSize);

struct FitRecordData {
    uint32_t fitTimestamp = 0;   // Seconds since 1989-12-31 00:00:00 UTC
    bool hasPosition = false;
    double lat = 0.0;
    double lon = 0.0;
    float altitudeM = 0.0f;
    float distanceM = 0.0f;
    float speedMps = 0.0f;
    uint8_t heartRateBpm = 0;    // 0 = invalid
    uint8_t cadenceRpm = 0;      // 0 = invalid
    uint16_t powerW = 0;         // 0 = invalid
    float gradePct = 0.0f;
    int8_t temperatureC = 0x7F;  // 0x7F = invalid
    bool hasEBikeBattery = false;
    uint8_t ebikeBatteryPct = 0; // 0..100
};

/**
 * @brief Autonomous streaming Garmin FIT v2.0 binary activity encoder (zero external libs).
 *
 * Streams Definition + Data messages directly to SD (/rides/ride_XXXX.fit):
 * file_id, event (timer start/stop), record, lap, session, activity, and spec-compliant CRC-16.
 */
class FitWriter {
public:
    bool begin(const char* customPath = nullptr, uint32_t startFitTs = 0, uint8_t subSport = FIT_SUBSPORT_MOUNTAIN);
    bool pause(uint32_t fitTs = 0);
    bool resume(uint32_t fitTs = 0);
    bool writeEvent(uint32_t fitTs, uint8_t eventType);
    bool writeRecord(const TelemetrySnapshot& snap);
    bool writeRecordRaw(const FitRecordData& rec);
    bool writeLap(uint32_t fitTs, uint8_t lapTrigger = 0);
    bool finish(uint32_t endFitTs = 0);
    bool discardAndDelete();

    bool isOpen() const { return open_; }
    bool isPaused() const { return paused_; }
    const char* currentPath() const { return path_; }
    uint32_t recordCount() const { return record_count_; }
    uint32_t dataBytesWritten() const { return data_size_; }

private:
    struct StatsAccum {
        uint32_t startTs = 0;
        float startDistM = 0.0f;
        float lastDistM = 0.0f;
        float maxSpeedMps = 0.0f;
        double speedSumMps = 0.0;
        uint32_t speedSamples = 0;
        uint32_t hrSum = 0;
        uint32_t hrSamples = 0;
        uint8_t maxHr = 0;
        uint32_t cadSum = 0;
        uint32_t cadSamples = 0;
        uint32_t powerSum = 0;
        uint32_t powerSamples = 0;
        float lastAltM = 0.0f;
        bool hasAlt = false;
        float ascentM = 0.0f;
        float descentM = 0.0f;
        uint32_t pausedS = 0;
    };

    bool writeDataBytes(const uint8_t* buf, size_t len);
    bool writeDefinition(uint8_t localMsg, uint16_t globalMsg, const uint8_t* fieldDefs, uint8_t fieldCount);
    bool writeFileIdMessage(uint32_t createTs);
    bool writeLapInternal(uint32_t endTs, uint8_t lapTrigger);
    bool writeSessionMessage(uint32_t endTs);
    bool writeActivityMessage(uint32_t endTs);
    void updateStats(StatsAccum& acc, const FitRecordData& rec);

    bool open_ = false;
    bool paused_ = false;
    char path_[64] = "";
    uint32_t data_size_ = 0;
    uint16_t data_crc_ = 0;
    uint32_t record_count_ = 0;
    uint16_t lap_count_ = 0;
    uint8_t sub_sport_ = FIT_SUBSPORT_MOUNTAIN;

    uint32_t start_ts_ = 0;
    uint32_t last_ts_ = 0;
    uint32_t pause_start_ts_ = 0;
    uint32_t records_since_flush_ = 0;
    uint32_t last_flush_ms_ = 0;
    bool def_event_written_ = false;
    bool def_record_written_ = false;
    bool def_lap_written_ = false;

    StatsAccum session_stats_{};
    StatsAccum lap_stats_{};

#ifdef ARDUINO
    File file_{};
#endif
};

extern FitWriter g_fit_writer;

} // namespace esperdu
