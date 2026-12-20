#include "power_manager.h"
#include <Arduino.h>
#include <esp_sleep.h>
#include "boards/board_config.h"
#include "config_manager.h"
#include "../drivers/display_driver.h"
#include "../drivers/gnss_driver.h"
#include "../drivers/imu_rtc_driver.h"

namespace esperdu {

PowerManager g_power;

void PowerManager::init() {
    if (PIN_PERIPH_PWR_EN >= 0) {
        pinMode(PIN_PERIPH_PWR_EN, OUTPUT);
        setPeripheralPower(true);
    }
    last_activity_ms_ = millis();
    current_brightness_ = g_config.get().brightness;
    setPowerProfile(g_config.get().power_profile);
}

void PowerManager::setPeripheralPower(bool enabled) {
    if (PIN_PERIPH_PWR_EN >= 0) {
        // AO3401 P-Channel MOSFET: LOW = ON, HIGH = OFF
        digitalWrite(PIN_PERIPH_PWR_EN, enabled ? LOW : HIGH);
    }
}

void PowerManager::setBrightness(uint8_t level) {
    current_brightness_ = level;
    if (!display_sleeping_) {
        g_display.setBrightness(level);
    }
    g_telemetry.update([level](TelemetrySnapshot& t) {
        t.brightness = level;
    });
}

void PowerManager::setPowerProfile(PowerProfile profile) {
    g_config.get().power_profile = profile;
    g_telemetry.update([profile](TelemetrySnapshot& t) {
        t.power_profile = profile;
    });

    switch (profile) {
        case PowerProfile::PERFORMANCE:
            setCpuBurst(true);
            break;
        case PowerProfile::TRAIL_ECO:
        case PowerProfile::RAID_SLEEP:
            setCpuBurst(false);
            break;
    }
}

void PowerManager::setScreenState(ScreenPowerState next) {
    if (screen_state_ == next) return;
    screen_state_ = next;
    display_sleeping_ = (next == ScreenPowerState::SCREEN_ECO_OFF);
    display_dimmed_ = (next == ScreenPowerState::SCREEN_DIMMED);
    g_telemetry.update([next](TelemetrySnapshot& t) {
        t.screen_eco_off = (next == ScreenPowerState::SCREEN_ECO_OFF);
    });
}

void PowerManager::notifyUserActivity() {
    last_activity_ms_ = millis();
    alert_wake_active_ = false;
    alert_wake_until_ms_ = 0;
    if (display_sleeping_) {
        wakeDisplay();
    } else if (display_dimmed_) {
        setScreenState(ScreenPowerState::SCREEN_ON);
        g_display.setBrightness(current_brightness_);
    }
}

void PowerManager::wakeForAlert(uint32_t duration_ms) {
    if (duration_ms < 5000UL) duration_ms = 5000UL;
    if (duration_ms > 30000UL) duration_ms = 30000UL;
    if (duration_ms > pending_alert_duration_ms_ || !pending_alert_wake_) {
        pending_alert_duration_ms_ = duration_ms;
    }
    pending_alert_wake_ = true;
}

void PowerManager::wakeDisplay() {
    if (display_sleeping_) {
        setScreenState(ScreenPowerState::SCREEN_ON);
        g_display.setSleep(false);
        g_display.setBrightness(current_brightness_);
        Serial.println("[PWR] Screen wake from SCREEN_ECO_OFF");
    } else if (display_dimmed_) {
        setScreenState(ScreenPowerState::SCREEN_ON);
        g_display.setBrightness(current_brightness_);
    }
}

void PowerManager::sleepDisplay() {
    enterScreenEcoOff();
}

void PowerManager::enterScreenEcoOff() {
    // Distinct from Deep Sleep: only puts AMOLED into SLPIN.
    // Core 0, GPX/FIT recording, GNSS (1Hz), Baro, IMU QMI8658 and NimBLE remain fully active.
    if (!display_sleeping_) {
        setScreenState(ScreenPowerState::SCREEN_ECO_OFF);
        alert_wake_active_ = false;
        alert_wake_until_ms_ = 0;
        g_display.setBrightness(0);
        g_display.setSleep(true);
        Serial.println("[PWR] Entered SCREEN_ECO_OFF (AMOLED SLPIN, Core 0 & sensors active)");
    }
}

void PowerManager::updateGnssAutoFallback(uint32_t now_ms, const TelemetrySnapshot& snap) {
    if (!g_gnss.isHighRate()) {
        gnss_low_speed_since_ms_ = 0;
        gnss_fallback_armed_ = false;
        return;
    }

    // Condition 1: Safety timeout after 15 min continuous high-rate (5 Hz)
    const uint32_t start_ms = g_gnss.getHighRateStartMs();
    if (start_ms > 0 && (now_ms - start_ms) >= GnssDriver::kAutoFallbackMaxMs) {
        if (!gnss_fallback_armed_) {
            gnss_fallback_armed_ = true;
            g_gnss.markAutoFallback();
        }
        return;
    }

    // Condition 2: Stopped / Auto-Pause (< 1.5 km/h or PAUSED for > 30 s)
    const bool stopped_or_paused =
        (snap.speed_kmh < GnssDriver::kAutoFallbackSpeedKmh) ||
        (snap.ride_state == RideState::PAUSED);

    if (stopped_or_paused) {
        if (gnss_low_speed_since_ms_ == 0) {
            gnss_low_speed_since_ms_ = now_ms;
        } else if ((now_ms - gnss_low_speed_since_ms_) >= GnssDriver::kAutoFallbackStopMs) {
            if (!gnss_fallback_armed_) {
                gnss_fallback_armed_ = true;
                g_gnss.markAutoFallback();
            }
        }
    } else {
        gnss_low_speed_since_ms_ = 0;
        gnss_fallback_armed_ = false;
    }
}

void PowerManager::update() {
    const uint32_t now_ms = millis();
    const auto snap = g_telemetry.getSnapshot();

    // 1. Evaluate automatic GNSS 5 Hz -> 1 Hz fallback
    updateGnssAutoFallback(now_ms, snap);

    // 2. Process deferred critical-alert wake requests safely on Core 1
    if (pending_alert_wake_) {
        const uint32_t dur = pending_alert_duration_ms_;
        pending_alert_wake_ = false;
        pending_alert_duration_ms_ = kDefaultAlertWakeMs;

        const bool was_eco_or_dim = (screen_state_ != ScreenPowerState::SCREEN_ON);
        if (was_eco_or_dim) {
            alert_wake_active_ = true;
            alert_wake_until_ms_ = now_ms + dur;
            wakeDisplay();
        } else if (alert_wake_active_) {
            // Extend existing temporary alert wake window
            const uint32_t candidate = now_ms + dur;
            if (static_cast<int32_t>(candidate - alert_wake_until_ms_) > 0) {
                alert_wake_until_ms_ = candidate;
            }
        } else {
            // Already awake from user activity: refresh idle timer
            last_activity_ms_ = now_ms;
        }
    }

    // Never auto-sleep during active crash / SOS alert
    if (snap.crash_alert_active) {
        if (display_sleeping_) wakeDisplay();
        return;
    }

    // 3. Return to SCREEN_ECO_OFF when temporary alert wake window expires
    if (alert_wake_active_) {
        if (static_cast<int32_t>(now_ms - alert_wake_until_ms_) >= 0) {
            alert_wake_active_ = false;
            enterScreenEcoOff();
        }
        return;
    }

    // 4. Configurable inactivity transition to dim / SCREEN_ECO_OFF
    const uint32_t idle_ms = now_ms - last_activity_ms_;
    const PowerProfile prof = g_config.get().power_profile;
    const uint32_t cfg_sleep_ms = static_cast<uint32_t>(g_config.get().auto_sleep_s) * 1000UL;

    if (prof == PowerProfile::RAID_SLEEP) {
        const uint32_t sleep_ms = (cfg_sleep_ms > 0) ? cfg_sleep_ms : kRaidSleepDefaultMs;
        if (!display_sleeping_ && idle_ms >= sleep_ms) {
            enterScreenEcoOff();
        }
    } else if (prof == PowerProfile::TRAIL_ECO) {
        if (cfg_sleep_ms > 0 && !display_sleeping_ && idle_ms >= cfg_sleep_ms) {
            enterScreenEcoOff();
        } else if (!display_dimmed_ && !display_sleeping_ && idle_ms >= kEcoDimDelayMs) {
            setScreenState(ScreenPowerState::SCREEN_DIMMED);
            g_display.setBrightness(current_brightness_ / 3);
        }
    } else {
        // PERFORMANCE: stay awake unless user explicitly configured auto_sleep_s > 0
        if (cfg_sleep_ms > 0 && !display_sleeping_ && idle_ms >= cfg_sleep_ms) {
            enterScreenEcoOff();
        }
    }
}

void PowerManager::setCpuBurst(bool high_perf) {
    if (high_perf == high_perf_) return;
    high_perf_ = high_perf;
    setCpuFrequencyMhz(high_perf ? 240 : 80);
}

void PowerManager::enterDeepSleep() {
    Serial.println("[PWR] Entering Deep Sleep...");
    sleepDisplay();
    g_imu_rtc.enterSleep();

    if (PIN_PERIPH_PWR_EN >= 0) {
        setPeripheralPower(false);
    }
#if defined(GNSS_USE_SW_BACKUP) && GNSS_USE_SW_BACKUP
    else {
        g_gnss.enterBackupMode();
    }
#endif

#if defined(PIN_LCD_PWR_EN) && PIN_LCD_PWR_EN >= 0
    digitalWrite(PIN_LCD_PWR_EN, LOW);
#endif

    delay(50);

    // Wake on BTN_1 (must be an ESP32-S3 RTC GPIO 0..21: GPIO 0 or GPIO 21)
    if (PIN_BTN_1 >= 0 && PIN_BTN_1 <= 21) {
        esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(PIN_BTN_1), 0);
    }
    esp_deep_sleep_start();
}

} // namespace esperdu
