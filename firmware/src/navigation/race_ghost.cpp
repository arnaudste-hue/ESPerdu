#include "race_ghost.h"
#include <math.h>

#ifdef ARDUINO
#include <Arduino.h>
#include "../core/telemetry.h"
#include "../core/buzzer.h"
#endif

namespace esperdu {

RaceGhostEngine g_race_ghost;

float computeGhostDeltaSeconds(float rider_dist_m, float ghost_dist_m, float ref_speed_ms) {
    if (ref_speed_ms < 0.5f) ref_speed_ms = 0.5f;
    return (ghost_dist_m - rider_dist_m) / ref_speed_ms;
}

void RaceGhostEngine::setReferenceSpeedKmh(float kmh) {
    if (kmh < 5.0f) kmh = 5.0f;
    if (kmh > 60.0f) kmh = 60.0f;
    ref_speed_ms_ = kmh / 3.6f;
}

void RaceGhostEngine::startSegment() {
#ifdef ARDUINO
    const auto snap = g_telemetry.getSnapshot();
    active_ = true;
    start_ms_ = millis();
    start_progress_m_ = snap.gpx_progress_m;
    g_buzzer.play(SoundPattern::REC_START);
    g_telemetry.update([](TelemetrySnapshot& t) {
        t.ghost_active = true;
        t.ghost_delta_s = 0.0f;
        t.segment_elapsed_ms = 0;
    });
    Serial.printf("[RACE] Ghost segment started (ref %.1f km/h)\n", referenceSpeedKmh());
#endif
}

void RaceGhostEngine::stopSegment() {
#ifdef ARDUINO
    if (!active_) return;
    active_ = false;
    g_buzzer.play(SoundPattern::REC_STOP);
    g_telemetry.update([](TelemetrySnapshot& t) {
        t.ghost_active = false;
        t.ghost_has_pos = false;
    });
    Serial.println("[RACE] Ghost segment stopped");
#endif
}

void RaceGhostEngine::toggleSegment() {
    if (active_) stopSegment();
    else startSegment();
}

void RaceGhostEngine::update(const GpxTrack& track, float rider_progress_m) {
#ifdef ARDUINO
    if (!active_) return;

    const uint32_t elapsed_ms = millis() - start_ms_;
    const float elapsed_s = elapsed_ms / 1000.0f;
    float rider_seg_m = rider_progress_m - start_progress_m_;
    if (rider_seg_m < 0.0f) rider_seg_m = 0.0f;

    const float ghost_seg_m = ref_speed_ms_ * elapsed_s;
    const float delta_s = computeGhostDeltaSeconds(rider_seg_m, ghost_seg_m, ref_speed_ms_);

    double g_lat = 0.0, g_lon = 0.0;
    bool has_pos = false;

    if (track.isLoaded()) {
        const float target_m = start_progress_m_ + ghost_seg_m;
        const auto& pts = track.points();
        for (size_t i = 0; i + 1 < pts.size(); ++i) {
            if (pts[i + 1].cum_dist_m >= target_m) {
                const float seg = fmaxf(0.1f, pts[i + 1].cum_dist_m - pts[i].cum_dist_m);
                const float f = constrain((target_m - pts[i].cum_dist_m) / seg, 0.0f, 1.0f);
                g_lat = pts[i].lat + (pts[i + 1].lat - pts[i].lat) * f;
                g_lon = pts[i].lon + (pts[i + 1].lon - pts[i].lon) * f;
                has_pos = true;
                break;
            }
        }
    }

    g_telemetry.update([&](TelemetrySnapshot& t) {
        t.ghost_active = true;
        t.ghost_delta_s = delta_s;
        t.ghost_dist_m = ghost_seg_m;
        t.ghost_lat = g_lat;
        t.ghost_lon = g_lon;
        t.ghost_has_pos = has_pos;
        t.segment_elapsed_ms = elapsed_ms;
    });
#else
    (void)track; (void)rider_progress_m;
#endif
}

} // namespace esperdu
