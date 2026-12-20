#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

namespace esperdu {

enum class BikeAlarmState : uint8_t {
    DISARMED = 0,
    ARMING = 1,     // 5s countdown before arming + gravity vector calibration
    ARMED = 2,      // Monitoring IMU for movement/tilt
    WARNING = 3,    // Small shake detected -> 2 warning beeps
    TRIGGERED = 4   // Sustained motion -> loud siren + LoRa/Relay theft alert flag
};

class BikeAlarm {
public:
    static constexpr uint32_t kArmingDurationMs = 5000;
    static constexpr uint32_t kWarningTimeoutMs = 10000;
    static constexpr uint32_t kSustainedMotionMs = 1500;
    static constexpr uint32_t kSirenIntervalMs = 1200;
    static constexpr uint32_t kDefaultLongPressMs = 3000;

    void arm(uint32_t now_ms);
    void update(uint32_t now_ms);
    void feedAccel(float ax, float ay, float az, uint32_t now_ms);

    // Disarming methods
    bool disarmWithPin(const char* pin);
    bool feedLongPress(bool pressed, uint32_t now_ms);
    void forceDisarm();

#ifdef ARDUINO
    void arm();
    void update();
    void feedAccel(float ax, float ay, float az);
    bool feedLongPress(bool pressed);
#endif

    // Configuration
    void setPin(const char* pin);
    void setPinRequired(bool required) { pin_required_ = required; }
    bool isPinRequired() const { return pin_required_; }

    void setSensitivity(float warn_threshold_g, float trigger_threshold_g);
    void setLongPressMs(uint32_t duration_ms);

    // State & telemetry getters
    BikeAlarmState state() const { return state_; }
    bool isActive() const { return state_ != BikeAlarmState::DISARMED; }
    uint8_t armingCountdownS(uint32_t now_ms) const;
    float disarmHoldProgress(uint32_t now_ms) const;

    // Radio / LoRa / Cloud Relay alert flags
    bool radioAlertActive() const { return radio_alert_active_; }
    bool consumeRadioAlertTrigger();

    uint16_t warningCount() const { return warning_count_; }
    float lastDeltaG() const { return last_delta_g_; }

    static const char* stateToString(BikeAlarmState st);

private:
    void enterDisarmed();
    void enterWarning(uint32_t now_ms);
    void enterTriggered(uint32_t now_ms);

    BikeAlarmState state_ = BikeAlarmState::DISARMED;
    uint32_t state_enter_ms_ = 0;
    uint32_t last_sample_ms_ = 0;
    uint32_t last_motion_ms_ = 0;
    uint32_t last_siren_ms_ = 0;
    uint32_t motion_accum_ms_ = 0;

    // Reference gravity vector captured during ARMING / ARMED
    bool ref_valid_ = false;
    float ref_ax_ = 0.0f;
    float ref_ay_ = 0.0f;
    float ref_az_ = 1.0f;
    float last_delta_g_ = 0.0f;

    // Thresholds (in g)
    float warn_threshold_g_ = 0.15f;
    float trigger_threshold_g_ = 0.35f;

    // Disarm PIN & long press state
    char pin_[8] = "1234";
    bool pin_required_ = false;
    uint32_t long_press_ms_ = kDefaultLongPressMs;
    bool hold_active_ = false;
    uint32_t hold_start_ms_ = 0;

    // Radio alert & counters
    bool radio_alert_active_ = false;
    bool radio_alert_pending_ = false;
    uint16_t warning_count_ = 0;
};

extern BikeAlarm g_bike_alarm;

} // namespace esperdu
