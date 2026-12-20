#include "lap_manager.h"

#ifdef ARDUINO
#include <Arduino.h>
#include "buzzer.h"
#endif

namespace esperdu {

LapManager g_lap_manager;

void LapManager::reset() {
    count_ = 0;
    current_ = LapStats{};
    active_ = false;
    anchor_dist_m_ = 0.0f;
    anchor_ascent_m_ = 0.0f;
    anchor_elapsed_s_ = 0;
    anchor_moving_s_ = 0;
    hr_sum_ = 0;
    hr_samples_ = 0;
    power_sum_ = 0;
    power_samples_ = 0;
    last_sample_ms_ = 0;
    lap_event_pending_ = false;
    last_lap_was_auto_ = false;
    last_event_lap_ = LapStats{};
}

void LapManager::setAutoLapDistanceM(float distance_m) {
    auto_lap_m_ = (distance_m > 0.0f) ? distance_m : 0.0f;
}

void LapManager::initLapAnchor(const TelemetrySnapshot& snap, uint32_t now_ms, uint16_t lap_num) {
    current_ = LapStats{};
    current_.lapNumber = lap_num;
    current_.startMs = now_ms;
    current_.startLat = snap.lat;
    current_.startLon = snap.lon;

    anchor_dist_m_ = snap.ride_distance_m;
    anchor_ascent_m_ = snap.elev_gain_m;
    anchor_elapsed_s_ = snap.ride_elapsed_s;
    anchor_moving_s_ = snap.ride_moving_s;

    hr_sum_ = 0;
    hr_samples_ = 0;
    power_sum_ = 0;
    power_samples_ = 0;
    last_sample_ms_ = now_ms;
}

void LapManager::startSession(const TelemetrySnapshot& snap, uint32_t now_ms) {
    reset();
    active_ = true;
    initLapAnchor(snap, now_ms, 1);
}

bool LapManager::completeCurrentLap(const TelemetrySnapshot& snap, uint32_t now_ms, bool is_auto) {
    if (!active_) {
        startSession(snap, now_ms);
        return false;
    }

    // Finalize current lap metrics before archiving
    if (snap.ride_distance_m >= anchor_dist_m_) {
        current_.distanceM = snap.ride_distance_m - anchor_dist_m_;
    }
    if (snap.elev_gain_m >= anchor_ascent_m_) {
        current_.ascentM = snap.elev_gain_m - anchor_ascent_m_;
    }
    if (snap.ride_elapsed_s >= anchor_elapsed_s_) {
        current_.durationS = snap.ride_elapsed_s - anchor_elapsed_s_;
    } else {
        current_.durationS = (now_ms - current_.startMs) / 1000U;
    }

    const uint32_t lap_moving_s = (snap.ride_moving_s > anchor_moving_s_)
                                      ? (snap.ride_moving_s - anchor_moving_s_)
                                      : current_.durationS;
    if (lap_moving_s > 0) {
        current_.avgSpeedKmh = (current_.distanceM / static_cast<float>(lap_moving_s)) * 3.6f;
    }
    if (hr_samples_ > 0) {
        current_.avgHr = static_cast<uint16_t>(hr_sum_ / hr_samples_);
    }
    if (power_samples_ > 0) {
        current_.avgPowerW = static_cast<uint16_t>(power_sum_ / power_samples_);
    }

    last_event_lap_ = current_;
    lap_event_pending_ = true;
    last_lap_was_auto_ = is_auto;

    if (count_ < MAX_LAPS) {
        laps_[count_++] = current_;
    }

    const uint16_t next_lap = static_cast<uint16_t>(current_.lapNumber + 1U);
    initLapAnchor(snap, now_ms, next_lap);

#ifdef ARDUINO
    g_buzzer.play(SoundPattern::CLICK);
    g_telemetry.update([this](TelemetrySnapshot& t) {
        t.lap_count = static_cast<uint16_t>(count_);
    });
#endif

    return true;
}

bool LapManager::triggerLap(const TelemetrySnapshot& snap, uint32_t now_ms) {
    return completeCurrentLap(snap, now_ms, false);
}

void LapManager::update(const TelemetrySnapshot& snap, uint32_t now_ms) {
    if (snap.ride_state == RideState::IDLE) {
        if (active_ && snap.ride_elapsed_s == 0 && snap.ride_distance_m < 1.0f) {
            reset();
        }
        return;
    }

    if (!active_) {
        startSession(snap, now_ms);
    }

    if (snap.ride_state != RideState::RECORDING) {
        return;
    }

    // Detect ride reset while active
    if (snap.ride_distance_m + 1.0f < anchor_dist_m_) {
        startSession(snap, now_ms);
    }

    current_.distanceM = snap.ride_distance_m - anchor_dist_m_;
    if (current_.distanceM < 0.0f) current_.distanceM = 0.0f;

    current_.ascentM = snap.elev_gain_m - anchor_ascent_m_;
    if (current_.ascentM < 0.0f) current_.ascentM = 0.0f;

    if (snap.ride_elapsed_s >= anchor_elapsed_s_) {
        current_.durationS = snap.ride_elapsed_s - anchor_elapsed_s_;
    } else {
        current_.durationS = (now_ms - current_.startMs) / 1000U;
    }

    const uint32_t lap_moving_s = (snap.ride_moving_s > anchor_moving_s_)
                                      ? (snap.ride_moving_s - anchor_moving_s_)
                                      : current_.durationS;
    if (lap_moving_s > 0) {
        current_.avgSpeedKmh = (current_.distanceM / static_cast<float>(lap_moving_s)) * 3.6f;
    } else {
        current_.avgSpeedKmh = 0.0f;
    }

    // Sample HR & Power at most ~1 Hz to keep averages balanced
    if (now_ms - last_sample_ms_ >= 1000U) {
        last_sample_ms_ = now_ms;
        if (snap.hr_bpm > 0) {
            hr_sum_ += snap.hr_bpm;
            hr_samples_++;
            current_.avgHr = static_cast<uint16_t>(hr_sum_ / hr_samples_);
        }
        if (snap.rider_power_w > 0) {
            power_sum_ += snap.rider_power_w;
            power_samples_++;
            current_.avgPowerW = static_cast<uint16_t>(power_sum_ / power_samples_);
        }
    }

    // Auto-Lap check
    if (auto_lap_m_ > 0.0f && current_.distanceM >= auto_lap_m_) {
        completeCurrentLap(snap, now_ms, true);
    }
}

#ifdef ARDUINO
void LapManager::update() {
    update(g_telemetry.getSnapshot(), millis());
}

bool LapManager::triggerLap() {
    return triggerLap(g_telemetry.getSnapshot(), millis());
}
#endif

const LapStats* LapManager::getLap(size_t index) const {
    if (index >= count_) return nullptr;
    return &laps_[index];
}

const LapStats* LapManager::lastCompletedLap() const {
    if (count_ == 0) return nullptr;
    return &laps_[count_ - 1];
}

bool LapManager::consumeLapEvent(LapStats* out_lap, bool* out_was_auto) {
    if (!lap_event_pending_) return false;
    lap_event_pending_ = false;
    if (out_lap) *out_lap = last_event_lap_;
    if (out_was_auto) *out_was_auto = last_lap_was_auto_;
    return true;
}

} // namespace esperdu
