#include "custom_screens.h"
#include <Arduino.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <stdio.h>
#include "../storage/sd_manager.h"

namespace esperdu {

CustomScreensManager g_custom_screens;
static constexpr const char* kScreensPath = "/screens.json";
static constexpr const char* kNvsNs = "esperdu_scr";

FormattedMetric formatDataField(DataFieldId id, const TelemetrySnapshot& snap) {
    FormattedMetric m{"---", "--", "", 0xFFFFFF};

    switch (id) {
        case DataFieldId::SPEED:
            m.label = "VITESSE"; m.unit = "km/h"; m.accent_hex = 0xFFFFFF;
            snprintf(m.value, sizeof(m.value), "%.1f", snap.speed_kmh);
            break;
        case DataFieldId::AVG_SPEED:
            m.label = "VITESSE MOY"; m.unit = "km/h"; m.accent_hex = 0x00E5FF;
            snprintf(m.value, sizeof(m.value), "%.1f", snap.ride_avg_speed_kmh);
            break;
        case DataFieldId::MAX_SPEED:
            m.label = "VITESSE MAX"; m.unit = "km/h"; m.accent_hex = 0xFF9500;
            snprintf(m.value, sizeof(m.value), "%.1f", snap.ride_max_speed_kmh);
            break;
        case DataFieldId::HEART_RATE:
            m.label = "CARDIO"; m.unit = "bpm"; m.accent_hex = 0xFF3B30;
            if (snap.hr_connected && snap.hr_bpm > 0) snprintf(m.value, sizeof(m.value), "%u", snap.hr_bpm);
            break;
        case DataFieldId::HR_ZONE:
            m.label = "ZONE FC"; m.unit = ""; m.accent_hex = 0xFF9500;
            if (snap.hr_zone > 0) snprintf(m.value, sizeof(m.value), "Z%u", snap.hr_zone);
            break;
        case DataFieldId::EBIKE_BATT:
            m.label = "BATTERIE VAE"; m.unit = "%"; m.accent_hex = 0x22FF55;
            if (snap.ebike_connected) snprintf(m.value, sizeof(m.value), "%u", snap.ebike_battery_pct);
            break;
        case DataFieldId::EBIKE_MODE:
            m.label = "MODE VAE"; m.unit = ""; m.accent_hex = 0x22FF55;
            snprintf(m.value, sizeof(m.value), "%s", ebikeModeToString(snap.ebike_mode));
            break;
        case DataFieldId::EBIKE_RANGE:
            m.label = "AUTONOMIE"; m.unit = "km"; m.accent_hex = 0x22FF55;
            if (snap.ebike_connected) snprintf(m.value, sizeof(m.value), "%u", snap.ebike_range_km);
            break;
        case DataFieldId::CADENCE:
            m.label = "CADENCE"; m.unit = "rpm"; m.accent_hex = 0x00E5FF;
            snprintf(m.value, sizeof(m.value), "%u", snap.cadence_rpm);
            break;
        case DataFieldId::POWER_W:
            m.label = "PUISSANCE"; m.unit = "W"; m.accent_hex = 0xFFD60A;
            snprintf(m.value, sizeof(m.value), "%u", snap.rider_power_w);
            break;
        case DataFieldId::ALTITUDE:
            m.label = "ALTITUDE"; m.unit = "m"; m.accent_hex = 0xFFFFFF;
            snprintf(m.value, sizeof(m.value), "%.0f", snap.altitude_m);
            break;
        case DataFieldId::GRADE_PCT:
            m.label = "PENTE"; m.unit = "%";
            m.accent_hex = (snap.grade_pct >= 6.0f) ? 0xFF9500 : 0x22FF55;
            snprintf(m.value, sizeof(m.value), "%+.1f", snap.grade_pct);
            break;
        case DataFieldId::ELEV_GAIN:
            m.label = "D+ SESSION"; m.unit = "m"; m.accent_hex = 0xFF9500;
            snprintf(m.value, sizeof(m.value), "%.0f", snap.elev_gain_m);
            break;
        case DataFieldId::ELEV_LOSS:
            m.label = "D- SESSION"; m.unit = "m"; m.accent_hex = 0x00E5FF;
            snprintf(m.value, sizeof(m.value), "%.0f", snap.elev_loss_m);
            break;
        case DataFieldId::REM_DPLUS:
            m.label = "RESTE D+"; m.unit = "m"; m.accent_hex = 0xFF9500;
            snprintf(m.value, sizeof(m.value), "%.0f", snap.gpx_remaining_dplus_m);
            break;
        case DataFieldId::DISTANCE:
            m.label = "DISTANCE"; m.unit = "km"; m.accent_hex = 0xFFFFFF;
            snprintf(m.value, sizeof(m.value), "%.2f", snap.ride_distance_m / 1000.0f);
            break;
        case DataFieldId::TIMER:
            m.label = "CHRONO"; m.unit = ""; m.accent_hex = 0xFFFFFF;
            snprintf(m.value, sizeof(m.value), "%02lu:%02lu",
                     static_cast<unsigned long>(snap.ride_elapsed_s / 3600),
                     static_cast<unsigned long>((snap.ride_elapsed_s % 3600) / 60));
            break;
        case DataFieldId::CLOCK:
            m.label = "HEURE"; m.unit = ""; m.accent_hex = 0xFFFFFF;
            snprintf(m.value, sizeof(m.value), "%02u:%02u", snap.hour, snap.minute);
            break;
        case DataFieldId::TEMP_C:
            m.label = "TEMP"; m.unit = "C"; m.accent_hex = 0x00E5FF;
            snprintf(m.value, sizeof(m.value), "%.1f", snap.temperature_c);
            break;
        case DataFieldId::GPS_BATTERY:
            m.label = "BATT GPS"; m.unit = "%"; m.accent_hex = 0x32D74B;
            snprintf(m.value, sizeof(m.value), "%u", snap.battery_pct);
            break;
        case DataFieldId::JUMPS_COUNT:
            m.label = "SAUTS"; m.unit = "nb"; m.accent_hex = 0x22FF55;
            snprintf(m.value, sizeof(m.value), "%u", snap.jump_count);
            break;
        case DataFieldId::BEST_JUMP:
            m.label = "TOP SAUT"; m.unit = "m"; m.accent_hex = 0x22FF55;
            snprintf(m.value, sizeof(m.value), "%.1f", snap.best_jump_dist_m);
            break;
        case DataFieldId::TRAIL_GRIT:
            m.label = "GRIT TRAIL"; m.unit = "G"; m.accent_hex = 0xFFD60A;
            snprintf(m.value, sizeof(m.value), "%.2f", snap.trail_grit_rms);
            break;
        case DataFieldId::GHOST_DELTA:
            m.label = "GHOST PR"; m.unit = "s";
            m.accent_hex = (snap.ghost_delta_s <= 0.0f) ? 0x22FF55 : 0xFF3B30;
            snprintf(m.value, sizeof(m.value), "%+.1f", snap.ghost_delta_s);
            break;
        case DataFieldId::LAP_TIME:
            m.label = "TEMPS TOUR"; m.unit = ""; m.accent_hex = 0x2B95FF;
            if (snap.lap_duration_s >= 3600U) {
                snprintf(m.value, sizeof(m.value), "%lu:%02lu:%02lu",
                         static_cast<unsigned long>(snap.lap_duration_s / 3600U),
                         static_cast<unsigned long>((snap.lap_duration_s % 3600U) / 60U),
                         static_cast<unsigned long>(snap.lap_duration_s % 60U));
            } else {
                snprintf(m.value, sizeof(m.value), "%02lu:%02lu",
                         static_cast<unsigned long>(snap.lap_duration_s / 60U),
                         static_cast<unsigned long>(snap.lap_duration_s % 60U));
            }
            break;
        case DataFieldId::LAP_DIST:
            m.label = "DIST TOUR"; m.unit = "km"; m.accent_hex = 0x2B95FF;
            snprintf(m.value, sizeof(m.value), "%.2f", snap.lap_dist_m / 1000.0f);
            break;
        case DataFieldId::GEAR_RATIO:
            m.label = "BRAQUET"; m.unit = ""; m.accent_hex = 0x00E5FF;
            if (snap.drivetrain_connected && snap.gear_ratio[0] != '\0') {
                snprintf(m.value, sizeof(m.value), "%s", snap.gear_ratio);
            }
            break;
        case DataFieldId::CLIMB_REM:
            m.label = "COTE REST."; m.unit = ""; m.accent_hex = 0xFF9500;
            if (snap.climb_active) {
                if (snap.climb_rem_dist_m >= 1000.0f) {
                    snprintf(m.value, sizeof(m.value), "%.1fkm +%.0fm",
                             static_cast<double>(snap.climb_rem_dist_m / 1000.0f),
                             static_cast<double>(snap.climb_rem_gain_m));
                } else {
                    snprintf(m.value, sizeof(m.value), "%.0fm +%.0fm",
                             static_cast<double>(snap.climb_rem_dist_m),
                             static_cast<double>(snap.climb_rem_gain_m));
                }
            }
            break;
        default:
            break;
    }
    return m;
}

void CustomScreensManager::loadDefaults() {
    // Page 0: Enabled by default — "Enduro & Sauts" (1 Hero + 4)
    pages_[0].enabled = true;
    strlcpy(pages_[0].title, "Enduro & Sauts", sizeof(pages_[0].title));
    pages_[0].layout = CustomLayout::HERO_1_PLUS_4;
    pages_[0].fields[0] = DataFieldId::GRADE_PCT;
    pages_[0].fields[1] = DataFieldId::ELEV_GAIN;
    pages_[0].fields[2] = DataFieldId::JUMPS_COUNT;
    pages_[0].fields[3] = DataFieldId::BEST_JUMP;
    pages_[0].fields[4] = DataFieldId::HEART_RATE;
    pages_[0].fields[5] = DataFieldId::EBIKE_BATT;

    // Page 1: Disabled by default — "Perf & Watts" (2x3)
    pages_[1].enabled = false;
    strlcpy(pages_[1].title, "Perf & Watts", sizeof(pages_[1].title));
    pages_[1].layout = CustomLayout::GRID_2X3;
    pages_[1].fields[0] = DataFieldId::SPEED;
    pages_[1].fields[1] = DataFieldId::AVG_SPEED;
    pages_[1].fields[2] = DataFieldId::POWER_W;
    pages_[1].fields[3] = DataFieldId::CADENCE;
    pages_[1].fields[4] = DataFieldId::HEART_RATE;
    pages_[1].fields[5] = DataFieldId::TIMER;

    // Page 2: Disabled by default — "Raid VTTAE" (2x2)
    pages_[2].enabled = false;
    strlcpy(pages_[2].title, "Raid VTTAE", sizeof(pages_[2].title));
    pages_[2].layout = CustomLayout::GRID_2X2;
    pages_[2].fields[0] = DataFieldId::EBIKE_BATT;
    pages_[2].fields[1] = DataFieldId::EBIKE_RANGE;
    pages_[2].fields[2] = DataFieldId::REM_DPLUS;
    pages_[2].fields[3] = DataFieldId::DISTANCE;
    pages_[2].fields[4] = DataFieldId::TEMP_C;
    pages_[2].fields[5] = DataFieldId::GPS_BATTERY;
}

bool CustomScreensManager::load() {
    loadDefaults();
    if (g_sd.isReady() && g_sd.exists(kScreensPath)) {
        String txt = g_sd.readTextFile(kScreensPath, 3072);
        if (txt.length() > 2 && fromJson(txt.c_str())) {
            Serial.printf("[UI] Loaded custom screens from SD (%u active)\n",
                          static_cast<unsigned>(enabledCount()));
            return true;
        }
    }
    Preferences prefs;
    if (prefs.begin(kNvsNs, true)) {
        String txt = prefs.getString("json", "");
        prefs.end();
        if (txt.length() > 2 && fromJson(txt.c_str())) {
            Serial.printf("[UI] Loaded custom screens from NVS (%u active)\n",
                          static_cast<unsigned>(enabledCount()));
            return true;
        }
    }
    return false;
}

bool CustomScreensManager::save() {
    char buf[1536];
    toJson(buf, sizeof(buf));
    bool ok = false;
    Preferences prefs;
    if (prefs.begin(kNvsNs, false)) {
        prefs.putString("json", buf);
        prefs.end();
        ok = true;
    }
    if (g_sd.isReady() && g_sd.writeTextFile(kScreensPath, buf)) {
        ok = true;
    }
    return ok;
}

const CustomPageConfig& CustomScreensManager::page(size_t idx) const {
    return pages_[idx < kMaxCustomPages ? idx : 0];
}

size_t CustomScreensManager::enabledCount() const {
    size_t c = 0;
    for (size_t i = 0; i < kMaxCustomPages; ++i) {
        if (pages_[i].enabled) c++;
    }
    return c;
}

int CustomScreensManager::nthEnabledPageIndex(size_t n) const {
    size_t seen = 0;
    for (size_t i = 0; i < kMaxCustomPages; ++i) {
        if (pages_[i].enabled) {
            if (seen == n) return static_cast<int>(i);
            seen++;
        }
    }
    return -1;
}

bool CustomScreensManager::fromJson(const char* json_str) {
    JsonDocument doc;
    if (deserializeJson(doc, json_str)) return false;
    JsonArray arr = doc["pages"].as<JsonArray>();
    if (arr.isNull()) return false;

    size_t i = 0;
    for (JsonObject o : arr) {
        if (i >= kMaxCustomPages) break;
        pages_[i].enabled = o["enabled"] | false;
        strlcpy(pages_[i].title, o["title"] | "Ecran Perso", sizeof(pages_[i].title));
        uint8_t lay = o["layout"] | 0;
        pages_[i].layout = (lay <= 2) ? static_cast<CustomLayout>(lay) : CustomLayout::GRID_2X2;

        JsonArray flds = o["fields"].as<JsonArray>();
        if (!flds.isNull()) {
            size_t j = 0;
            for (JsonVariant v : flds) {
                if (j >= kMaxFieldsPerPage) break;
                uint8_t fid = v | 0;
                if (fid < static_cast<uint8_t>(DataFieldId::COUNT)) {
                    pages_[i].fields[j] = static_cast<DataFieldId>(fid);
                }
                j++;
            }
        }
        i++;
    }
    revision_++;
    return true;
}

void CustomScreensManager::toJson(char* out_buf, size_t out_len) const {
    JsonDocument doc;
    JsonArray arr = doc["pages"].to<JsonArray>();
    for (size_t i = 0; i < kMaxCustomPages; ++i) {
        JsonObject o = arr.add<JsonObject>();
        o["enabled"] = pages_[i].enabled;
        o["title"] = pages_[i].title;
        o["layout"] = static_cast<uint8_t>(pages_[i].layout);
        JsonArray flds = o["fields"].to<JsonArray>();
        for (size_t j = 0; j < kMaxFieldsPerPage; ++j) {
            flds.add(static_cast<uint8_t>(pages_[i].fields[j]));
        }
    }
    serializeJsonPretty(doc, out_buf, out_len);
}

} // namespace esperdu
