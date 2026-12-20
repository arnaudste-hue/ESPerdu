#include "bike_garage.h"
#include <Arduino.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <string.h>
#include "telemetry.h"
#include "../storage/sd_manager.h"

namespace esperdu {

BikeGarage g_garage;
static constexpr const char* kBikesPath = "/bikes.json";
static constexpr const char* kNvsNs = "esperdu_bikes";

void BikeGarage::loadDefaults() {
    count_ = 2;
    active_idx_ = 0;

    // Bike 0: Acoustic Trail/Enduro MTB
    BikeProfile b0{};
    strlcpy(b0.name, "SC Tallboy 29", sizeof(b0.name));
    b0.is_ebike = false;
    b0.wheel_circ_mm = 2288;
    b0.wheelCircumferenceMm = 2288;
    b0.battery_wh = 0;
    strlcpy(b0.ebike_proto, "none", sizeof(b0.ebike_proto));
    b0.fork_psi = 92;
    b0.shock_psi = 175;
    b0.tire_front_bar = 1.45f;
    b0.tire_rear_bar = 1.65f;
    b0.odo_km = 420.0f;
    b0.chain_km = 420.0f;
    b0.fork_hours = 18.5f;
    bikes_[0] = b0;

    // Bike 1: e-MTB (VTTAE)
    BikeProfile b1{};
    strlcpy(b1.name, "YT Decoy EP8", sizeof(b1.name));
    b1.is_ebike = true;
    b1.wheel_circ_mm = 2240; // Mullet 29/27.5
    b1.wheelCircumferenceMm = 2240;
    b1.battery_wh = 720;
    strlcpy(b1.ebike_proto, "shimano", sizeof(b1.ebike_proto));
    b1.fork_psi = 105;
    b1.shock_psi = 205;
    b1.tire_front_bar = 1.60f;
    b1.tire_rear_bar = 1.85f;
    b1.odo_km = 860.0f;
    b1.chain_km = 860.0f;
    b1.fork_hours = 34.0f;
    bikes_[1] = b1;
}

bool BikeGarage::load() {
    loadDefaults();

    if (g_sd.isReady() && g_sd.exists(kBikesPath)) {
        String txt = g_sd.readTextFile(kBikesPath, 4096);
        if (txt.length() > 2 && fromJson(txt.c_str())) {
            Serial.printf("[GARAGE] Loaded %u bikes from SD\n", static_cast<unsigned>(count_));
            selectIndex(active_idx_);
            return true;
        }
    }

    Preferences prefs;
    if (prefs.begin(kNvsNs, true)) {
        String txt = prefs.getString("json", "");
        prefs.end();
        if (txt.length() > 2 && fromJson(txt.c_str())) {
            Serial.printf("[GARAGE] Loaded %u bikes from NVS\n", static_cast<unsigned>(count_));
            selectIndex(active_idx_);
            return true;
        }
    }

    selectIndex(active_idx_);
    return false;
}

bool BikeGarage::save() {
    char buf[2048];
    toJson(buf, sizeof(buf));

    bool ok = false;
    Preferences prefs;
    if (prefs.begin(kNvsNs, false)) {
        prefs.putString("json", buf);
        prefs.end();
        ok = true;
    }
    if (g_sd.isReady() && g_sd.writeTextFile(kBikesPath, buf)) {
        ok = true;
    }
    return ok;
}

const BikeProfile& BikeGarage::activeBike() const {
    return bikes_[active_idx_ < count_ ? active_idx_ : 0];
}

BikeProfile& BikeGarage::activeBikeMut() {
    return bikes_[active_idx_ < count_ ? active_idx_ : 0];
}

void BikeGarage::selectIndex(size_t idx) {
    if (count_ == 0) return;
    active_idx_ = idx % count_;
    const auto& b = activeBike();
    g_telemetry.update([&](TelemetrySnapshot& t) {
        strlcpy(t.active_bike_name, b.name, sizeof(t.active_bike_name));
        t.active_bike_is_ebike = b.is_ebike;
        t.bike_maint_alert = needsMaintenance();
    });
}

void BikeGarage::selectNext() {
    if (count_ == 0) return;
    selectIndex((active_idx_ + 1) % count_);
    save();
}

void BikeGarage::recordRideUsage(float delta_km, float delta_hours) {
    if (count_ == 0 || delta_km <= 0.01f) return;
    auto& b = activeBikeMut();
    b.odo_km += delta_km;
    b.chain_km += delta_km;
    b.fork_hours += delta_hours;
    save();
    selectIndex(active_idx_);
}

bool BikeGarage::needsMaintenance() const {
    if (count_ == 0) return false;
    const auto& b = activeBike();
    return (b.chain_km >= 1500.0f) || (b.fork_hours >= 50.0f);
}

bool BikeGarage::fromJson(const char* json_str) {
    JsonDocument doc;
    if (deserializeJson(doc, json_str)) return false;

    JsonArray arr = doc["bikes"].as<JsonArray>();
    if (arr.isNull() || arr.size() == 0) return false;

    count_ = 0;
    for (JsonObject o : arr) {
        if (count_ >= kMaxBikes) break;
        BikeProfile b{};
        strlcpy(b.name, o["name"] | "VTT", sizeof(b.name));
        b.is_ebike = o["is_ebike"] | false;
        uint16_t wheelMm = o["wheelCircumferenceMm"] | (o["wheel_circ_mm"] | 2288);
        if (wheelMm < 1000 || wheelMm > 3000) wheelMm = 2288;
        b.wheelCircumferenceMm = wheelMm;
        b.wheel_circ_mm = wheelMm;
        b.battery_wh = o["battery_wh"] | 0;
        strlcpy(b.ebike_proto, o["ebike_proto"] | "auto", sizeof(b.ebike_proto));
        b.fork_psi = o["fork_psi"] | 95;
        b.shock_psi = o["shock_psi"] | 185;
        b.tire_front_bar = o["tire_front_bar"] | 1.5f;
        b.tire_rear_bar = o["tire_rear_bar"] | 1.7f;
        b.odo_km = o["odo_km"] | 0.0f;
        b.chain_km = o["chain_km"] | 0.0f;
        b.fork_hours = o["fork_hours"] | 0.0f;
        bikes_[count_++] = b;
    }
    active_idx_ = doc["active_idx"] | 0;
    if (active_idx_ >= count_) active_idx_ = 0;
    return count_ > 0;
}

void BikeGarage::toJson(char* out_buf, size_t out_len) const {
    JsonDocument doc;
    doc["active_idx"] = active_idx_;
    JsonArray arr = doc["bikes"].to<JsonArray>();
    for (size_t i = 0; i < count_; ++i) {
        const auto& b = bikes_[i];
        JsonObject o = arr.add<JsonObject>();
        o["name"] = b.name;
        o["is_ebike"] = b.is_ebike;
        const uint16_t wheelMm = b.wheelCircumferenceMm ? b.wheelCircumferenceMm : b.wheel_circ_mm;
        o["wheel_circ_mm"] = wheelMm;
        o["wheelCircumferenceMm"] = wheelMm;
        o["battery_wh"] = b.battery_wh;
        o["ebike_proto"] = b.ebike_proto;
        o["fork_psi"] = b.fork_psi;
        o["shock_psi"] = b.shock_psi;
        o["tire_front_bar"] = b.tire_front_bar;
        o["tire_rear_bar"] = b.tire_rear_bar;
        o["odo_km"] = b.odo_km;
        o["chain_km"] = b.chain_km;
        o["fork_hours"] = b.fork_hours;
    }
    serializeJsonPretty(doc, out_buf, out_len);
}

} // namespace esperdu
