#include "ride_alerts.h"
#include <stdio.h>
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#include "buzzer.h"
#include "power_manager.h"
#endif

namespace esperdu {

RideAlertsManager g_ride_alerts;

static constexpr ActivityProfile kActivityProfiles[static_cast<size_t>(ActivityProfileId::COUNT)] = {
    // id,                      label,     autoPause, crashG, radar, climbPro, autoLapM
    { ActivityProfileId::ENDURO, "Enduro", 1.5f,      6.5f,   false, true,     0.0f    },
    { ActivityProfileId::XC,     "XC",     2.0f,      4.5f,   false, true,     5000.0f },
    { ActivityProfileId::GRAVEL, "Gravel", 2.5f,      5.0f,   true,  true,     5000.0f },
    { ActivityProfileId::ROAD,   "Route",  3.5f,      4.5f,   true,  true,     5000.0f },
};

const ActivityProfile& RideAlertsManager::getProfile(ActivityProfileId id) {
    const size_t idx = static_cast<size_t>(id);
    if (idx >= profileCount()) {
        return kActivityProfiles[0];
    }
    return kActivityProfiles[idx];
}

void RideAlertsManager::setProfile(ActivityProfileId id) {
    if (static_cast<size_t>(id) < profileCount()) {
        profile_id_ = id;
    }
}

void RideAlertsManager::reset() {
    alert_ = ActiveRideAlert{};
    last_drink_s_ = 0;
    last_eat_s_ = 0;
    last_hr_alert_ms_ = 0;
    last_power_alert_ms_ = 0;
    has_hr_alerted_ = false;
    has_power_alerted_ = false;
}

void RideAlertsManager::setConfig(const RideAlertConfig& cfg) {
    cfg_ = cfg;
}

void RideAlertsManager::acknowledge() {
    alert_.acknowledged = true;
    alert_.active = false;
}

void RideAlertsManager::triggerAlert(RideAlertType type, RideAlertIcon icon,
                                     const char* text, uint32_t now_ms) {
    alert_.active = true;
    alert_.type = type;
    alert_.icon = icon;
    snprintf(alert_.text, sizeof(alert_.text), "%s", text ? text : "");
    alert_.triggeredMs = now_ms;
    alert_.ttlMs = cfg_.alertTtlMs;
    alert_.acknowledged = false;

#ifdef ARDUINO
    if (type == RideAlertType::HYDRATION || type == RideAlertType::NUTRITION) {
        g_power.wakeForAlert();
    }
    if (type == RideAlertType::HR_ZONE || type == RideAlertType::POWER_ZONE) {
        g_buzzer.play(SoundPattern::HR_ALERT);
    } else {
        g_buzzer.play(SoundPattern::TBT_TURN);
    }
#endif
}

void RideAlertsManager::update(const TelemetrySnapshot& snap, uint32_t now_ms) {
    // Expire active alert after TTL
    if (alert_.active && !alert_.acknowledged) {
        if (alert_.ttlMs > 0 && (now_ms - alert_.triggeredMs) >= alert_.ttlMs) {
            alert_.active = false;
        }
    }

    // Reset session reminder anchors when ride restarts
    if (snap.ride_state == RideState::IDLE && snap.ride_elapsed_s == 0) {
        last_drink_s_ = 0;
        last_eat_s_ = 0;
        return;
    }

    if (snap.ride_state != RideState::RECORDING) {
        return;
    }

    // If elapsed time wrapped/restarted below previous anchors
    if (snap.ride_elapsed_s < last_drink_s_) last_drink_s_ = 0;
    if (snap.ride_elapsed_s < last_eat_s_) last_eat_s_ = 0;

    // 1. Heart Rate threshold alert (with cooldown)
    if (cfg_.hrThresholdBpm > 0 && snap.hr_bpm >= cfg_.hrThresholdBpm) {
        const bool cooldown_ok = !has_hr_alerted_ || (now_ms - last_hr_alert_ms_ >= cfg_.zoneCooldownMs);
        if (cooldown_ok) {
            last_hr_alert_ms_ = now_ms;
            has_hr_alerted_ = true;
            char buf[48];
            snprintf(buf, sizeof(buf), "FC elevee : %u bpm", static_cast<unsigned>(snap.hr_bpm));
            triggerAlert(RideAlertType::HR_ZONE, RideAlertIcon::HEART, buf, now_ms);
            return;
        }
    }

    // 2. Power threshold alert (with cooldown)
    if (cfg_.powerThresholdW > 0 && snap.rider_power_w >= cfg_.powerThresholdW) {
        const bool cooldown_ok = !has_power_alerted_ || (now_ms - last_power_alert_ms_ >= cfg_.zoneCooldownMs);
        if (cooldown_ok) {
            last_power_alert_ms_ = now_ms;
            has_power_alerted_ = true;
            char buf[48];
            snprintf(buf, sizeof(buf), "Puissance : %u W", static_cast<unsigned>(snap.rider_power_w));
            triggerAlert(RideAlertType::POWER_ZONE, RideAlertIcon::POWER, buf, now_ms);
            return;
        }
    }

    // 3. Nutrition reminder (higher priority than hydration if both fall on same second)
    if (cfg_.eatIntervalMin > 0) {
        const uint32_t eat_interval_s = static_cast<uint32_t>(cfg_.eatIntervalMin) * 60U;
        if (snap.ride_elapsed_s >= last_eat_s_ + eat_interval_s) {
            last_eat_s_ = snap.ride_elapsed_s;
            triggerAlert(RideAlertType::NUTRITION, RideAlertIcon::FOOD, "Pensez a manger !", now_ms);
            return;
        }
    }

    // 4. Hydration reminder
    if (cfg_.drinkIntervalMin > 0) {
        const uint32_t drink_interval_s = static_cast<uint32_t>(cfg_.drinkIntervalMin) * 60U;
        if (snap.ride_elapsed_s >= last_drink_s_ + drink_interval_s) {
            last_drink_s_ = snap.ride_elapsed_s;
            triggerAlert(RideAlertType::HYDRATION, RideAlertIcon::WATER, "Pensez a boire !", now_ms);
            return;
        }
    }
}

#ifdef ARDUINO
void RideAlertsManager::update() {
    update(g_telemetry.getSnapshot(), millis());
}
#endif

uint32_t RideAlertsManager::nextDrinkInS(uint32_t ride_elapsed_s) const {
    if (cfg_.drinkIntervalMin == 0) return 0;
    const uint32_t target_s = last_drink_s_ + static_cast<uint32_t>(cfg_.drinkIntervalMin) * 60U;
    return (target_s > ride_elapsed_s) ? (target_s - ride_elapsed_s) : 0;
}

uint32_t RideAlertsManager::nextEatInS(uint32_t ride_elapsed_s) const {
    if (cfg_.eatIntervalMin == 0) return 0;
    const uint32_t target_s = last_eat_s_ + static_cast<uint32_t>(cfg_.eatIntervalMin) * 60U;
    return (target_s > ride_elapsed_s) ? (target_s - ride_elapsed_s) : 0;
}

} // namespace esperdu
