#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "telemetry.h"

namespace esperdu {

constexpr size_t MAX_LAPS = 64;

struct LapStats {
    uint16_t lapNumber = 0;
    uint32_t startMs = 0;
    uint32_t durationS = 0;
    float distanceM = 0.0f;
    float ascentM = 0.0f;
    float avgSpeedKmh = 0.0f;
    uint16_t avgHr = 0;
    uint16_t avgPowerW = 0;
    double startLat = 0.0;
    double startLon = 0.0;
};

class LapManager {
public:
    void reset();

    void setAutoLapDistanceM(float distance_m);
    float autoLapDistanceM() const { return auto_lap_m_; }

    void startSession(const TelemetrySnapshot& snap, uint32_t now_ms);
    void update(const TelemetrySnapshot& snap, uint32_t now_ms);
    bool triggerLap(const TelemetrySnapshot& snap, uint32_t now_ms);

#ifdef ARDUINO
    void update();
    bool triggerLap();
#endif

    const LapStats& currentLap() const { return current_; }
    const LapStats* getLap(size_t index) const;
    const LapStats* lastCompletedLap() const;

    size_t lapCount() const { return count_; }
    uint16_t currentLapNumber() const { return active_ ? current_.lapNumber : 0; }
    bool isActive() const { return active_; }

    // Returns true once after a manual or auto lap completes (useful for UI toast/banner).
    bool consumeLapEvent(LapStats* out_lap = nullptr, bool* out_was_auto = nullptr);

private:
    bool completeCurrentLap(const TelemetrySnapshot& snap, uint32_t now_ms, bool is_auto);
    void initLapAnchor(const TelemetrySnapshot& snap, uint32_t now_ms, uint16_t lap_num);

    LapStats laps_[MAX_LAPS] = {};
    size_t count_ = 0;
    LapStats current_{};

    bool active_ = false;
    float auto_lap_m_ = 0.0f; // 0 = disabled

    // Session snapshot anchors at the start of the current lap
    float anchor_dist_m_ = 0.0f;
    float anchor_ascent_m_ = 0.0f;
    uint32_t anchor_elapsed_s_ = 0;
    uint32_t anchor_moving_s_ = 0;

    // Accumulators for HR and Power averages during current lap
    uint32_t hr_sum_ = 0;
    uint32_t hr_samples_ = 0;
    uint32_t power_sum_ = 0;
    uint32_t power_samples_ = 0;
    uint32_t last_sample_ms_ = 0;

    // Pending event notification for UI
    bool lap_event_pending_ = false;
    bool last_lap_was_auto_ = false;
    LapStats last_event_lap_{};
};

extern LapManager g_lap_manager;

} // namespace esperdu
