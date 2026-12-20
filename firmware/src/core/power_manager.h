#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "telemetry.h"

namespace esperdu {

enum class ScreenPowerState : uint8_t {
    SCREEN_ON = 0,
    SCREEN_DIMMED = 1,
    SCREEN_ECO_OFF = 2   // AMOLED SLPIN only; Core 0, GPX/FIT, GNSS 1Hz, Baro, IMU, NimBLE stay active
};

class PowerManager {
public:
    static constexpr uint32_t kDefaultAlertWakeMs = 12000UL; // 12 s temporary wake on critical alert
    static constexpr uint32_t kEcoDimDelayMs = 30000UL;      // 30 s dim in TRAIL_ECO
    static constexpr uint32_t kRaidSleepDefaultMs = 20000UL; // 20 s default screen-off in RAID_SLEEP

    void init();
    void update();

    void setPeripheralPower(bool enabled);
    void setBrightness(uint8_t level);
    uint8_t getBrightness() const { return current_brightness_; }

    void setPowerProfile(PowerProfile profile);
    void notifyUserActivity();
    void wakeForAlert(uint32_t duration_ms = kDefaultAlertWakeMs);
    void wakeDisplay();
    void sleepDisplay();
    void enterScreenEcoOff();
    bool isDisplaySleeping() const { return display_sleeping_; }
    bool isScreenEcoOff() const { return screen_state_ == ScreenPowerState::SCREEN_ECO_OFF; }
    ScreenPowerState getScreenState() const { return screen_state_; }

    void enterDeepSleep();
    void setCpuBurst(bool high_perf);

private:
    void setScreenState(ScreenPowerState next);
    void updateGnssAutoFallback(uint32_t now_ms, const TelemetrySnapshot& snap);

    uint8_t current_brightness_ = 215;
    uint32_t last_activity_ms_ = 0;
    ScreenPowerState screen_state_ = ScreenPowerState::SCREEN_ON;
    bool display_sleeping_ = false;
    bool display_dimmed_ = false;
    bool high_perf_ = true;

    bool alert_wake_active_ = false;
    uint32_t alert_wake_until_ms_ = 0;
    volatile bool pending_alert_wake_ = false;
    volatile uint32_t pending_alert_duration_ms_ = kDefaultAlertWakeMs;

    uint32_t gnss_low_speed_since_ms_ = 0;
    bool gnss_fallback_armed_ = false;
};

extern PowerManager g_power;

} // namespace esperdu
