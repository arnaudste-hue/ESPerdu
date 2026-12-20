#include "crash_alert.h"
#include <Arduino.h>
#include "../core/config_manager.h"
#include "../core/buzzer.h"
#include "../core/power_manager.h"
#include "../radio/espnow_kiroule.h"
#include "../radio/cloud_relay.h"
#include "../drivers/lora_driver.h"

namespace esperdu {

CrashAlertSystem g_crash_alert;

float crashThresholdG(uint8_t sensitivity) {
    switch (sensitivity) {
        case 0: return 4.5f;  // XC
        case 2: return 6.5f;  // Enduro / Bike Park
        default: return 5.5f; // Trail
    }
}

void CrashAlertSystem::feedAccelSample(float mag_g, float speed_kmh) {
    if (!g_config.get().crash_detect_enabled) return;

    const uint32_t now = millis();
    if (state_ == CrashState::IDLE) {
        if (mag_g >= crashThresholdG(g_config.get().crash_sensitivity)) {
            state_ = CrashState::IMPACT_CHECK;
            state_enter_ms_ = now;
            Serial.printf("[CRASH] High-G impact (%.2f G), checking immobility for 5s...\n", mag_g);
        }
    } else if (state_ == CrashState::IMPACT_CHECK) {
        // If rider keeps rolling (> 4 km/h), it was a hard landing / drop -> silent cancel!
        if (speed_kmh > 4.0f && (now - state_enter_ms_) > 1500) {
            state_ = CrashState::IDLE;
            Serial.println("[CRASH] Rider still moving -> false positive filtered");
        }
    }
}

void CrashAlertSystem::triggerTestCrash() {
    state_ = CrashState::COUNTDOWN;
    state_enter_ms_ = millis();
    last_beep_ms_ = 0;
    g_power.wakeForAlert(30000UL);
    g_power.setBrightness(255);
    g_buzzer.play(SoundPattern::CRASH_ALARM);
    g_telemetry.update([](TelemetrySnapshot& t) {
        t.crash_alert_active = true;
        t.crash_state = CrashState::COUNTDOWN;
        t.crash_countdown_s = 30;
    });
    Serial.println("[CRASH] Manual test alert triggered!");
}

void CrashAlertSystem::cancel() {
    if (state_ == CrashState::IDLE) return;
    state_ = CrashState::IDLE;
    g_buzzer.play(SoundPattern::CLICK);
    g_telemetry.update([](TelemetrySnapshot& t) {
        t.crash_alert_active = false;
        t.crash_state = CrashState::IDLE;
        t.crash_countdown_s = 0;
        t.lora_sos_active = false;
    });
    Serial.println("[CRASH] Alert cancelled by rider");
}

void CrashAlertSystem::dispatchSos() {
    g_espnow.sendBeacon(true);
    g_lora.sendBeacon(true);
    g_cloud_relay.sendBeaconNow(true);
    last_sos_tx_ms_ = millis();
    Serial.println("[CRASH] SOS BEACON TRANSMITTED (ESP-NOW + LoRa + Relay)!");
}

void CrashAlertSystem::update() {
    if (state_ == CrashState::IDLE) return;

    const uint32_t now = millis();
    const uint32_t elapsed_ms = now - state_enter_ms_;

    if (state_ == CrashState::IMPACT_CHECK) {
        if (elapsed_ms >= 5000) {
            // Still stationary after 5s -> escalate to full 30s countdown!
            state_ = CrashState::COUNTDOWN;
            state_enter_ms_ = now;
            last_beep_ms_ = 0;
            g_power.wakeForAlert(30000UL);
            g_power.setBrightness(255);
            g_buzzer.play(SoundPattern::CRASH_ALARM);
            g_telemetry.update([](TelemetrySnapshot& t) {
                t.crash_alert_active = true;
                t.crash_state = CrashState::COUNTDOWN;
                t.crash_countdown_s = 30;
            });
        }
        return;
    }

    if (state_ == CrashState::COUNTDOWN) {
        const uint32_t elapsed_s = elapsed_ms / 1000;
        const uint8_t rem = (elapsed_s >= 30) ? 0 : static_cast<uint8_t>(30 - elapsed_s);

        if (rem == 0) {
            state_ = CrashState::SOS_SENT;
            state_enter_ms_ = now;
            dispatchSos();
            g_telemetry.update([](TelemetrySnapshot& t) {
                t.crash_alert_active = true;
                t.crash_state = CrashState::SOS_SENT;
                t.crash_countdown_s = 0;
                t.lora_sos_active = true;
            });
            return;
        }

        if (now - last_beep_ms_ >= 2000) {
            last_beep_ms_ = now;
            g_buzzer.play(SoundPattern::CRASH_ALARM);
        }

        g_telemetry.update([rem](TelemetrySnapshot& t) {
            t.crash_alert_active = true;
            t.crash_state = CrashState::COUNTDOWN;
            t.crash_countdown_s = rem;
        });
        return;
    }

    if (state_ == CrashState::SOS_SENT) {
        // Re-transmit SOS every 15s and sound locating siren every 4s
        if (now - last_sos_tx_ms_ >= 15000) {
            dispatchSos();
        }
        if (now - last_beep_ms_ >= 4000) {
            last_beep_ms_ = now;
            g_buzzer.play(SoundPattern::CRASH_ALARM);
        }
    }
}

} // namespace esperdu
