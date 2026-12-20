#include "config_manager.h"
#include <Arduino.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include "../storage/sd_manager.h"

namespace esperdu {

ConfigManager g_config;
static constexpr const char* kConfigPath = "/config.json";
static constexpr const char* kNvsNamespace = "esperdu";

bool ConfigManager::load() {
    // 1. Try SD card /config.json first (easy for users to edit on PC)
    if (g_sd.isReady() && g_sd.exists(kConfigPath)) {
        String content = g_sd.readTextFile(kConfigPath, 4096);
        if (content.length() > 2 && fromJson(content.c_str())) {
            Serial.println("[CFG] Loaded from SD /config.json");
            return true;
        }
    }

    // 2. Fallback to ESP32 NVS Preferences
    Preferences prefs;
    if (prefs.begin(kNvsNamespace, true)) {
        String json = prefs.getString("json", "");
        prefs.end();
        if (json.length() > 2 && fromJson(json.c_str())) {
            Serial.println("[CFG] Loaded from NVS");
            return true;
        }
    }

    Serial.println("[CFG] Using default configuration");
    return false;
}

bool ConfigManager::save() {
    char buf[1536];
    toJson(buf, sizeof(buf));

    bool ok = false;
    Preferences prefs;
    if (prefs.begin(kNvsNamespace, false)) {
        prefs.putString("json", buf);
        prefs.end();
        ok = true;
    }

    if (g_sd.isReady()) {
        if (g_sd.writeTextFile(kConfigPath, buf)) {
            ok = true;
        }
    }
    return ok;
}

bool ConfigManager::fromJson(const char* json_str) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json_str);
    if (err) return false;

    if (doc["rider_callsign"].is<const char*>()) {
        strlcpy(cfg_.rider_callsign, doc["rider_callsign"], sizeof(cfg_.rider_callsign));
    }
    cfg_.hr_max_bpm = doc["hr_max_bpm"] | cfg_.hr_max_bpm;
    cfg_.hr_alert_bpm = doc["hr_alert_bpm"] | cfg_.hr_alert_bpm;
    cfg_.brightness = doc["brightness"] | cfg_.brightness;
    cfg_.auto_brightness = doc["auto_brightness"] | cfg_.auto_brightness;
    cfg_.buzzer_enabled = doc["buzzer_enabled"] | cfg_.buzzer_enabled;
    cfg_.crash_detect_enabled = doc["crash_detect_enabled"] | cfg_.crash_detect_enabled;
    cfg_.crash_sensitivity = doc["crash_sensitivity"] | cfg_.crash_sensitivity;
    if (cfg_.crash_sensitivity > 2) cfg_.crash_sensitivity = 1;
    cfg_.auto_pause_enabled = doc["auto_pause_enabled"] | cfg_.auto_pause_enabled;
    cfg_.jump_detect_enabled = doc["jump_detect_enabled"] | cfg_.jump_detect_enabled;
    cfg_.heading_up_map = doc["heading_up_map"] | cfg_.heading_up_map;
    cfg_.default_zoom = doc["default_zoom"] | cfg_.default_zoom;
    cfg_.auto_sleep_s = doc["auto_sleep_s"] | cfg_.auto_sleep_s;
    cfg_.tz_offset_hours = doc["tz_offset_hours"] | cfg_.tz_offset_hours;

    uint8_t prof = doc["power_profile"] | static_cast<uint8_t>(cfg_.power_profile);
    if (prof <= 2) cfg_.power_profile = static_cast<PowerProfile>(prof);

    if (doc["wifi_ssid"].is<const char*>()) {
        strlcpy(cfg_.wifi_ssid, doc["wifi_ssid"], sizeof(cfg_.wifi_ssid));
    }
    if (doc["wifi_pass"].is<const char*>()) {
        strlcpy(cfg_.wifi_pass, doc["wifi_pass"], sizeof(cfg_.wifi_pass));
    }
    if (doc["default_gpx"].is<const char*>()) {
        strlcpy(cfg_.default_gpx, doc["default_gpx"], sizeof(cfg_.default_gpx));
    }
    if (doc["ebike_provider"].is<const char*>()) {
        strlcpy(cfg_.ebike_provider, doc["ebike_provider"], sizeof(cfg_.ebike_provider));
    }
    if (doc["ice_name"].is<const char*>()) {
        strlcpy(cfg_.ice_name, doc["ice_name"], sizeof(cfg_.ice_name));
    }
    if (doc["ice_phone"].is<const char*>()) {
        strlcpy(cfg_.ice_phone, doc["ice_phone"], sizeof(cfg_.ice_phone));
    }
    if (doc["ice_blood"].is<const char*>()) {
        strlcpy(cfg_.ice_blood, doc["ice_blood"], sizeof(cfg_.ice_blood));
    }
    if (doc["ice_notes"].is<const char*>()) {
        strlcpy(cfg_.ice_notes, doc["ice_notes"], sizeof(cfg_.ice_notes));
    }
    cfg_.activityProfile = doc["activityProfile"] | cfg_.activityProfile;
    if (cfg_.activityProfile > 3) cfg_.activityProfile = 0;
    cfg_.autoLapM = doc["autoLapM"] | cfg_.autoLapM;
    cfg_.drinkIntervalMin = doc["drinkIntervalMin"] | cfg_.drinkIntervalMin;
    cfg_.eatIntervalMin = doc["eatIntervalMin"] | cfg_.eatIntervalMin;
    cfg_.trackUpMode = doc["trackUpMode"] | cfg_.trackUpMode;
    cfg_.altimeterCalibOffsetM = doc["altimeterCalibOffsetM"] | cfg_.altimeterCalibOffsetM;
    cfg_.fitExportEnabled = doc["fitExportEnabled"] | cfg_.fitExportEnabled;
    return true;
}

void ConfigManager::toJson(char* out_buf, size_t out_len) const {
    JsonDocument doc;
    doc["rider_callsign"] = cfg_.rider_callsign;
    doc["hr_max_bpm"] = cfg_.hr_max_bpm;
    doc["hr_alert_bpm"] = cfg_.hr_alert_bpm;
    doc["brightness"] = cfg_.brightness;
    doc["auto_brightness"] = cfg_.auto_brightness;
    doc["buzzer_enabled"] = cfg_.buzzer_enabled;
    doc["crash_detect_enabled"] = cfg_.crash_detect_enabled;
    doc["crash_sensitivity"] = cfg_.crash_sensitivity;
    doc["auto_pause_enabled"] = cfg_.auto_pause_enabled;
    doc["jump_detect_enabled"] = cfg_.jump_detect_enabled;
    doc["heading_up_map"] = cfg_.heading_up_map;
    doc["default_zoom"] = cfg_.default_zoom;
    doc["power_profile"] = static_cast<uint8_t>(cfg_.power_profile);
    doc["auto_sleep_s"] = cfg_.auto_sleep_s;
    doc["wifi_ssid"] = cfg_.wifi_ssid;
    doc["wifi_pass"] = cfg_.wifi_pass;
    doc["default_gpx"] = cfg_.default_gpx;
    doc["ebike_provider"] = cfg_.ebike_provider;
    doc["tz_offset_hours"] = cfg_.tz_offset_hours;
    doc["ice_name"] = cfg_.ice_name;
    doc["ice_phone"] = cfg_.ice_phone;
    doc["ice_blood"] = cfg_.ice_blood;
    doc["ice_notes"] = cfg_.ice_notes;
    doc["activityProfile"] = cfg_.activityProfile;
    doc["autoLapM"] = cfg_.autoLapM;
    doc["drinkIntervalMin"] = cfg_.drinkIntervalMin;
    doc["eatIntervalMin"] = cfg_.eatIntervalMin;
    doc["trackUpMode"] = cfg_.trackUpMode;
    doc["altimeterCalibOffsetM"] = cfg_.altimeterCalibOffsetM;
    doc["fitExportEnabled"] = cfg_.fitExportEnabled;
    serializeJsonPretty(doc, out_buf, out_len);
}

} // namespace esperdu
