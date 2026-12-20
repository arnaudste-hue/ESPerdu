#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "telemetry.h"

namespace esperdu {

struct DeviceConfig {
    char rider_callsign[16] = "HFR-RIDER";
    uint16_t hr_max_bpm = 190;
    uint16_t hr_alert_bpm = 175;
    uint8_t brightness = 215;
    bool auto_brightness = true;
    bool buzzer_enabled = true;
    bool crash_detect_enabled = true;
    uint8_t crash_sensitivity = 1;    // 0=XC(4.5G), 1=Trail(5.5G), 2=Enduro(6.5G)
    bool auto_pause_enabled = true;
    bool jump_detect_enabled = true;
    bool heading_up_map = true;
    uint8_t default_zoom = 15;
    PowerProfile power_profile = PowerProfile::TRAIL_ECO;
    uint16_t auto_sleep_s = 0;        // 0 = disabled, >0 = dim/sleep after idle s
    char wifi_ssid[32] = "ESPerdu-Sync";
    char wifi_pass[32] = "esperdu2026";
    char default_gpx[64] = "";
    char ebike_provider[24] = "auto"; // "auto", "ble_lev", "shimano", "specialized", "ant_bridge", "mock"
    int8_t tz_offset_hours = 1;       // CET = +1, CEST = +2

    // Emergency ICE (In Case of Emergency) Medical Card
    char ice_name[28] = "Pilote ESPerdu";
    char ice_phone[24] = "+33 6 00 00 00 00";
    char ice_blood[8] = "O+";
    char ice_notes[48] = "Aucune allergie";

    // Ride Profiles, Alerts, Navigation & FIT Export
    uint8_t activityProfile = 0;          // 0=Enduro, 1=XC, 2=Gravel, 3=Road
    uint16_t autoLapM = 0;                // 0 = disabled, >0 = auto-lap distance (m)
    uint16_t drinkIntervalMin = 20;       // Hydration reminder interval (min, 0 = off)
    uint16_t eatIntervalMin = 45;         // Nutrition reminder interval (min, 0 = off)
    bool trackUpMode = false;             // Map orientation: false = North-Up, true = Track-Up
    float altimeterCalibOffsetM = 0.0f;   // Manual barometric altimeter offset (m)
    bool fitExportEnabled = true;         // Record native Garmin .fit alongside GPX
};

class ConfigManager {
public:
    bool load();
    bool save();
    DeviceConfig& get() { return cfg_; }
    const DeviceConfig& get() const { return cfg_; }

    bool fromJson(const char* json_str);
    void toJson(char* out_buf, size_t out_len) const;

private:
    DeviceConfig cfg_{};
};

extern ConfigManager g_config;

} // namespace esperdu
