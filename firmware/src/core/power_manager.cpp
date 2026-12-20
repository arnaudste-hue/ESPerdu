#include "power_manager.h"
#include <Arduino.h>
#include <esp_sleep.h>
#include "boards/board_config.h"
#include "config_manager.h"
#include "../drivers/display_driver.h"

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

void PowerManager::notifyUserActivity() {
    last_activity_ms_ = millis();
    if (display_sleeping_) {
        wakeDisplay();
    } else if (display_dimmed_) {
        display_dimmed_ = false;
        g_display.setBrightness(current_brightness_);
    }
}

void PowerManager::wakeDisplay() {
    if (display_sleeping_) {
        display_sleeping_ = false;
        display_dimmed_ = false;
        g_display.setSleep(false);
        g_display.setBrightness(current_brightness_);
    }
}

void PowerManager::sleepDisplay() {
    if (!display_sleeping_) {
        display_sleeping_ = true;
        g_display.setBrightness(0);
        g_display.setSleep(true);
    }
}

void PowerManager::update() {
    const uint32_t idle_ms = millis() - last_activity_ms_;
    const PowerProfile prof = g_config.get().power_profile;

    if (prof == PowerProfile::TRAIL_ECO) {
        if (!display_dimmed_ && !display_sleeping_ && idle_ms > 30000) {
            display_dimmed_ = true;
            g_display.setBrightness(current_brightness_ / 3);
        }
    } else if (prof == PowerProfile::RAID_SLEEP) {
        if (!display_sleeping_ && idle_ms > 20000) {
            sleepDisplay();
        }
    }
}

void PowerManager::setCpuBurst(bool high_perf) {
    if (high_perf == high_perf_) return;
    high_perf_ = high_perf;
    setCpuFrequencyMhz(high_perf ? 240 : 80);
}

void PowerManager::enterDeepSleep() {
    Serial.println("[PWR] Entering Deep Sleep (<100 uA)...");
    sleepDisplay();
    setPeripheralPower(false);
    delay(50);

    // Wake on BTN_1 (GPIO 0, active LOW)
    if (PIN_BTN_1 >= 0) {
        esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(PIN_BTN_1), 0);
    }
    esp_deep_sleep_start();
}

} // namespace esperdu
