#include "bike_alarm.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#include "../core/buzzer.h"
#endif

namespace esperdu {

BikeAlarm g_bike_alarm;

const char* BikeAlarm::stateToString(BikeAlarmState st) {
    switch (st) {
        case BikeAlarmState::DISARMED:  return "DESARMEE";
        case BikeAlarmState::ARMING:    return "ARMEMENT";
        case BikeAlarmState::ARMED:     return "ARMEE";
        case BikeAlarmState::WARNING:   return "ALERTE";
        case BikeAlarmState::TRIGGERED: return "SIRENE";
        default:                        return "INCONNU";
    }
}

void BikeAlarm::setPin(const char* pin) {
    if (!pin || pin[0] == '\0') return;
    snprintf(pin_, sizeof(pin_), "%s", pin);
}

void BikeAlarm::setSensitivity(float warn_threshold_g, float trigger_threshold_g) {
    if (warn_threshold_g > 0.02f) warn_threshold_g_ = warn_threshold_g;
    if (trigger_threshold_g > warn_threshold_g_) trigger_threshold_g_ = trigger_threshold_g;
}

void BikeAlarm::setLongPressMs(uint32_t duration_ms) {
    if (duration_ms >= 500U) long_press_ms_ = duration_ms;
}

void BikeAlarm::arm(uint32_t now_ms) {
    state_ = BikeAlarmState::ARMING;
    state_enter_ms_ = now_ms;
    last_sample_ms_ = now_ms;
    last_motion_ms_ = now_ms;
    last_siren_ms_ = 0;
    motion_accum_ms_ = 0;
    ref_valid_ = false;
    last_delta_g_ = 0.0f;
    hold_active_ = false;
    radio_alert_active_ = false;
    radio_alert_pending_ = false;
    warning_count_ = 0;

#ifdef ARDUINO
    g_buzzer.play(SoundPattern::LOCK_TOGGLE);
    Serial.println("[ALARM] Arming bike alarm (5s countdown)...");
#endif
}

void BikeAlarm::enterDisarmed() {
    state_ = BikeAlarmState::DISARMED;
    motion_accum_ms_ = 0;
    hold_active_ = false;
    radio_alert_active_ = false;
    radio_alert_pending_ = false;
    last_delta_g_ = 0.0f;

#ifdef ARDUINO
    g_buzzer.play(SoundPattern::LOCK_TOGGLE);
    Serial.println("[ALARM] Bike alarm disarmed");
#endif
}

void BikeAlarm::enterWarning(uint32_t now_ms) {
    state_ = BikeAlarmState::WARNING;
    state_enter_ms_ = now_ms;
    last_motion_ms_ = now_ms;
    motion_accum_ms_ = 0;
    warning_count_++;

#ifdef ARDUINO
    // 2 warning beeps (TBT_TURN plays a double-beep pattern)
    g_buzzer.play(SoundPattern::TBT_TURN);
    Serial.printf("[ALARM] Motion warning #%u (delta=%.2fg)\n",
                  static_cast<unsigned>(warning_count_), last_delta_g_);
#endif
}

void BikeAlarm::enterTriggered(uint32_t now_ms) {
    state_ = BikeAlarmState::TRIGGERED;
    state_enter_ms_ = now_ms;
    last_siren_ms_ = now_ms;
    radio_alert_active_ = true;
    radio_alert_pending_ = true;

#ifdef ARDUINO
    g_buzzer.play(SoundPattern::CRASH_ALARM);
    Serial.println("[ALARM] THEFT ALARM TRIGGERED! Siren + LoRa/Relay alert active");
#endif
}

bool BikeAlarm::disarmWithPin(const char* pin) {
    if (state_ == BikeAlarmState::DISARMED) return true;
    if (!pin) return false;
    if (strcmp(pin, pin_) == 0) {
        enterDisarmed();
        return true;
    }
    return false;
}

bool BikeAlarm::feedLongPress(bool pressed, uint32_t now_ms) {
    if (state_ == BikeAlarmState::DISARMED) {
        hold_active_ = false;
        return false;
    }

    if (!pressed) {
        hold_active_ = false;
        return false;
    }

    if (!hold_active_) {
        hold_active_ = true;
        hold_start_ms_ = now_ms;
        return false;
    }

    if (!pin_required_ && (now_ms - hold_start_ms_) >= long_press_ms_) {
        enterDisarmed();
        return true;
    }
    return false;
}

void BikeAlarm::forceDisarm() {
    if (state_ != BikeAlarmState::DISARMED) {
        enterDisarmed();
    }
}

void BikeAlarm::feedAccel(float ax, float ay, float az, uint32_t now_ms) {
    if (state_ == BikeAlarmState::DISARMED) return;

    uint32_t dt_ms = (now_ms >= last_sample_ms_) ? (now_ms - last_sample_ms_) : 0U;
    if (dt_ms > 250U) dt_ms = 250U;
    last_sample_ms_ = now_ms;

    // During ARMING, smoothly calibrate reference gravity vector
    if (state_ == BikeAlarmState::ARMING) {
        if (!ref_valid_) {
            ref_ax_ = ax;
            ref_ay_ = ay;
            ref_az_ = az;
            ref_valid_ = true;
        } else {
            constexpr float alpha = 0.15f;
            ref_ax_ += alpha * (ax - ref_ax_);
            ref_ay_ += alpha * (ay - ref_ay_);
            ref_az_ += alpha * (az - ref_az_);
        }
        return;
    }

    if (!ref_valid_) {
        ref_ax_ = ax;
        ref_ay_ = ay;
        ref_az_ = az;
        ref_valid_ = true;
        return;
    }

    const float dx = ax - ref_ax_;
    const float dy = ay - ref_ay_;
    const float dz = az - ref_az_;
    const float delta_g = sqrtf(dx * dx + dy * dy + dz * dz);
    last_delta_g_ = delta_g;

    if (state_ == BikeAlarmState::ARMED) {
        if (delta_g >= warn_threshold_g_) {
            enterWarning(now_ms);
        } else {
            // Very slow drift compensation when bike is completely still
            constexpr float drift_alpha = 0.01f;
            ref_ax_ += drift_alpha * (ax - ref_ax_);
            ref_ay_ += drift_alpha * (ay - ref_ay_);
            ref_az_ += drift_alpha * (az - ref_az_);
        }
    } else if (state_ == BikeAlarmState::WARNING) {
        if (delta_g >= trigger_threshold_g_) {
            // Strong movement accelerates escalation (3x weight)
            last_motion_ms_ = now_ms;
            motion_accum_ms_ += dt_ms * 3U;
        } else if (delta_g >= warn_threshold_g_) {
            last_motion_ms_ = now_ms;
            motion_accum_ms_ += dt_ms;
        }

        if (motion_accum_ms_ >= kSustainedMotionMs) {
            enterTriggered(now_ms);
        }
    }
}

void BikeAlarm::update(uint32_t now_ms) {
    if (state_ == BikeAlarmState::DISARMED) return;

    if (state_ == BikeAlarmState::ARMING) {
        if ((now_ms - state_enter_ms_) >= kArmingDurationMs) {
            state_ = BikeAlarmState::ARMED;
            state_enter_ms_ = now_ms;
            motion_accum_ms_ = 0;
#ifdef ARDUINO
            g_buzzer.play(SoundPattern::GPS_FIX);
            Serial.println("[ALARM] Bike alarm ARMED");
#endif
        }
        return;
    }

    if (state_ == BikeAlarmState::WARNING) {
        if ((now_ms - last_motion_ms_) >= kWarningTimeoutMs) {
            state_ = BikeAlarmState::ARMED;
            state_enter_ms_ = now_ms;
            motion_accum_ms_ = 0;
#ifdef ARDUINO
            Serial.println("[ALARM] Calm restored -> back to ARMED");
#endif
        }
        return;
    }

    if (state_ == BikeAlarmState::TRIGGERED) {
        if ((now_ms - last_siren_ms_) >= kSirenIntervalMs) {
            last_siren_ms_ = now_ms;
#ifdef ARDUINO
            g_buzzer.play(SoundPattern::CRASH_ALARM);
#endif
        }
    }
}

uint8_t BikeAlarm::armingCountdownS(uint32_t now_ms) const {
    if (state_ != BikeAlarmState::ARMING) return 0;
    const uint32_t elapsed = now_ms - state_enter_ms_;
    if (elapsed >= kArmingDurationMs) return 0;
    return static_cast<uint8_t>((kArmingDurationMs - elapsed + 999U) / 1000U);
}

float BikeAlarm::disarmHoldProgress(uint32_t now_ms) const {
    if (!hold_active_ || state_ == BikeAlarmState::DISARMED || long_press_ms_ == 0) {
        return 0.0f;
    }
    const uint32_t held = now_ms - hold_start_ms_;
    const float pct = static_cast<float>(held) / static_cast<float>(long_press_ms_);
    return (pct > 1.0f) ? 1.0f : pct;
}

bool BikeAlarm::consumeRadioAlertTrigger() {
    if (!radio_alert_pending_) return false;
    radio_alert_pending_ = false;
    return true;
}

#ifdef ARDUINO
void BikeAlarm::arm() {
    arm(millis());
}

void BikeAlarm::update() {
    update(millis());
}

void BikeAlarm::feedAccel(float ax, float ay, float az) {
    feedAccel(ax, ay, az, millis());
}

bool BikeAlarm::feedLongPress(bool pressed) {
    return feedLongPress(pressed, millis());
}
#endif

} // namespace esperdu
