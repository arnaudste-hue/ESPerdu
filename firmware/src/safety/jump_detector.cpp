#include "jump_detector.h"
#include <Arduino.h>
#include <math.h>
#include "../core/telemetry.h"
#include "../core/config_manager.h"
#include "../core/buzzer.h"

namespace esperdu {

JumpDetector g_jump_detector;

void JumpDetector::resetSession() {
    airborne_ = false;
    rms_accum_ = 0.0f;
    g_telemetry.update([](TelemetrySnapshot& t) {
        t.jump_count = 0;
        t.last_jump_air_s = 0.0f;
        t.last_jump_dist_m = 0.0f;
        t.best_jump_dist_m = 0.0f;
        t.trail_grit_rms = 0.0f;
    });
}

void JumpDetector::feedAccelSample(float mag_g, float speed_kmh) {
    // Rolling trail roughness (deviation from 1.0 G gravity)
    const float dev = fabsf(mag_g - 1.0f);
    rms_accum_ = rms_accum_ * 0.92f + dev * 0.08f;

    static uint32_t last_grit_pub = 0;
    const uint32_t now = millis();
    if (now - last_grit_pub >= 1000) {
        last_grit_pub = now;
        const float grit = rms_accum_;
        g_telemetry.update([grit](TelemetrySnapshot& t) { t.trail_grit_rms = grit; });
    }

    if (!g_config.get().jump_detect_enabled || speed_kmh < 6.0f) {
        airborne_ = false;
        return;
    }

    if (!airborne_) {
        if (mag_g < 0.35f) {
            airborne_ = true;
            takeoff_ms_ = now;
        }
    } else {
        const uint32_t air_ms = now - takeoff_ms_;
        if (air_ms > 2800) {
            // Timeout (not a real bike jump)
            airborne_ = false;
        } else if (mag_g > 1.75f) {
            airborne_ = false;
            if (air_ms >= 220) {
                const float air_s = air_ms / 1000.0f;
                const float dist_m = air_s * (speed_kmh / 3.6f);
                g_buzzer.play(SoundPattern::GPS_FIX);
                g_telemetry.update([air_s, dist_m, now](TelemetrySnapshot& t) {
                    t.jump_count++;
                    t.last_jump_air_s = air_s;
                    t.last_jump_dist_m = dist_m;
                    if (dist_m > t.best_jump_dist_m) t.best_jump_dist_m = dist_m;
                    t.last_jump_ms = now;
                });
                Serial.printf("[JUMP] Air=%.2fs Est=%.1fm\n", air_s, dist_m);
            }
        }
    }
}

} // namespace esperdu
