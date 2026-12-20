#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "telemetry.h"

namespace esperdu {

enum class ActivityProfileId : uint8_t {
    ENDURO = 0,
    XC = 1,
    GRAVEL = 2,
    ROAD = 3,
    COUNT = 4
};

struct ActivityProfile {
    ActivityProfileId id;
    const char* label;
    float autoPauseSpeedKmh;
    float crashSensitivityG;
    bool radarEnabled;
    bool climbProEnabled;
    float autoLapM;
};

enum class RideAlertType : uint8_t {
    NONE = 0,
    HYDRATION = 1,
    NUTRITION = 2,
    HR_ZONE = 3,
    POWER_ZONE = 4
};

enum class RideAlertIcon : uint8_t {
    NONE = 0,
    WATER = 1,
    FOOD = 2,
    HEART = 3,
    POWER = 4
};

struct ActiveRideAlert {
    bool active = false;
    RideAlertType type = RideAlertType::NONE;
    RideAlertIcon icon = RideAlertIcon::NONE;
    char text[48] = "";
    uint32_t triggeredMs = 0;
    uint32_t ttlMs = 8000;
    bool acknowledged = false;
};

struct RideAlertConfig {
    uint16_t drinkIntervalMin = 20;     // 0 = disabled
    uint16_t eatIntervalMin = 45;       // 0 = disabled
    uint16_t hrThresholdBpm = 175;      // 0 = disabled
    uint16_t powerThresholdW = 0;       // 0 = disabled
    uint32_t zoneCooldownMs = 30000;    // Cooldown between HR/Power buzzer alerts
    uint32_t alertTtlMs = 8000;         // Active banner display duration
};

class RideAlertsManager {
public:
    void reset();

    void setConfig(const RideAlertConfig& cfg);
    const RideAlertConfig& config() const { return cfg_; }

    void setDrinkIntervalMin(uint16_t minutes) { cfg_.drinkIntervalMin = minutes; }
    void setEatIntervalMin(uint16_t minutes) { cfg_.eatIntervalMin = minutes; }
    void setHrThresholdBpm(uint16_t bpm) { cfg_.hrThresholdBpm = bpm; }
    void setPowerThresholdW(uint16_t watts) { cfg_.powerThresholdW = watts; }
    void setZoneCooldownMs(uint32_t cooldown_ms) { cfg_.zoneCooldownMs = cooldown_ms; }

    void update(const TelemetrySnapshot& snap, uint32_t now_ms);
#ifdef ARDUINO
    void update();
#endif

    void acknowledge();
    bool hasActiveAlert() const { return alert_.active && !alert_.acknowledged; }
    const ActiveRideAlert& activeAlert() const { return alert_; }

    uint32_t nextDrinkInS(uint32_t ride_elapsed_s) const;
    uint32_t nextEatInS(uint32_t ride_elapsed_s) const;

    // Activity profiles
    void setProfile(ActivityProfileId id);
    ActivityProfileId activeProfileId() const { return profile_id_; }
    const ActivityProfile& activeProfile() const { return getProfile(profile_id_); }

    static const ActivityProfile& getProfile(ActivityProfileId id);
    static constexpr size_t profileCount() {
        return static_cast<size_t>(ActivityProfileId::COUNT);
    }

private:
    void triggerAlert(RideAlertType type, RideAlertIcon icon, const char* text, uint32_t now_ms);

    RideAlertConfig cfg_{};
    ActiveRideAlert alert_{};
    ActivityProfileId profile_id_ = ActivityProfileId::ENDURO;

    uint32_t last_drink_s_ = 0;
    uint32_t last_eat_s_ = 0;
    uint32_t last_hr_alert_ms_ = 0;
    uint32_t last_power_alert_ms_ = 0;
    bool has_hr_alerted_ = false;
    bool has_power_alerted_ = false;
};

extern RideAlertsManager g_ride_alerts;

} // namespace esperdu
