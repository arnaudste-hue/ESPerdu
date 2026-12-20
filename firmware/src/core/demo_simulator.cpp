#include "demo_simulator.h"
#include <Arduino.h>
#include <math.h>
#include "telemetry.h"
#include "config_manager.h"
#include "../storage/gpx_parser.h"

namespace esperdu {

DemoSimulator g_demo;

void DemoSimulator::init(bool enabled) {
    enabled_ = enabled;
    last_tick_ms_ = millis();
    if (enabled_) {
        g_gpx_track.loadSyntheticDemoTrack();
        g_telemetry.update([](TelemetrySnapshot& t) {
            t.demo_mode = true;
            t.gnss_fix = true;
            t.gnss_sats = 16;
            t.gnss_signal_bars = 4;
            t.baro_ok = true;
            t.hr_connected = true;
            strlcpy(t.hr_device_name, "HRM-Pro", sizeof(t.hr_device_name));
            t.ebike_connected = true;
            strlcpy(t.ebike_provider_name, "Shimano EP8", sizeof(t.ebike_provider_name));
            t.ride_state = RideState::RECORDING;
            t.battery_pct = 87;
            t.battery_mv = 4035;
        });
    }
}

void DemoSimulator::setEnabled(bool enabled) {
    if (enabled == enabled_) return;
    init(enabled);
    if (!enabled) {
        g_telemetry.update([](TelemetrySnapshot& t) {
            t.demo_mode = false;
        });
    }
}

void DemoSimulator::update() {
    if (!enabled_) return;

    const uint32_t now = millis();
    const uint32_t dt_ms = now - last_tick_ms_;
    if (dt_ms < 250) return;
    last_tick_ms_ = now;
    const float dt_s = dt_ms / 1000.0f;

    const auto& pts = g_gpx_track.points();
    if (pts.size() < 2) return;

    // Advance along synthetic demo track
    const float total_dist = g_gpx_track.totalDistanceM();
    const float speed_ms = 6.8f + 2.4f * sinf(track_phase_ * 6.28318f * 3.0f); // ~16..33 km/h
    const float ds = speed_ms * dt_s;
    sim_dist_m_ += ds;

    float prog_m = track_phase_ * total_dist + ds;
    if (prog_m >= total_dist) prog_m -= total_dist;
    track_phase_ = prog_m / total_dist;

    // Find current segment
    size_t idx = 0;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        if (pts[i + 1].cum_dist_m >= prog_m) {
            idx = i;
            break;
        }
    }

    const auto& p0 = pts[idx];
    const auto& p1 = pts[idx + 1];
    const float seg_len = fmaxf(0.1f, p1.cum_dist_m - p0.cum_dist_m);
    const float frac = constrain((prog_m - p0.cum_dist_m) / seg_len, 0.0f, 1.0f);

    const double cur_lat = p0.lat + (p1.lat - p0.lat) * frac;
    const double cur_lon = p0.lon + (p1.lon - p0.lon) * frac;
    const float cur_alt = p0.ele + (p1.ele - p0.ele) * frac;
    const float d_ele = p1.ele - p0.ele;
    const float grade = constrain((d_ele / seg_len) * 100.0f, -25.0f, 25.0f);
    const float heading = initialBearingDeg(p0.lat, p0.lon, p1.lat, p1.lon);

    if (d_ele > 0.0f) {
        sim_dplus_m_ += (d_ele / seg_len) * ds;
    }

    // Realistic HR lag based on grade & speed
    const float target_hr = constrain(132.0f + grade * 3.2f + speed_ms * 1.4f, 118.0f, 178.0f);
    sim_hr_ += (target_hr - sim_hr_) * 0.08f;

    // E-bike mode & gradual discharge
    EBikeMode mode = EBikeMode::TRAIL;
    if (grade > 9.0f) mode = EBikeMode::BOOST;
    else if (grade < 1.0f) mode = EBikeMode::ECO;
    sim_ebike_batt_ = fmaxf(5.0f, sim_ebike_batt_ - dt_s * 0.002f);

    static uint32_t sec_accum_ms = 0;
    sec_accum_ms += dt_ms;
    if (sec_accum_ms >= 1000) {
        sim_elapsed_s_ += sec_accum_ms / 1000;
        sec_accum_ms %= 1000;
    }

    const float rem_dplus = g_gpx_track.remainingDPlusFrom(idx);
    const uint16_t hr_int = static_cast<uint16_t>(sim_hr_ + 0.5f);
    const uint8_t hr_zone = computeHrZone(hr_int, g_config.get().hr_max_bpm);

    g_telemetry.update([&](TelemetrySnapshot& t) {
        t.demo_mode = true;
        t.gnss_fix = true;
        t.gnss_sats = 16;
        t.gnss_signal_bars = 4;
        t.lat = cur_lat;
        t.lon = cur_lon;
        t.gnss_alt_m = cur_alt;
        t.altitude_m = cur_alt;
        t.grade_pct = grade;
        t.speed_kmh = speed_ms * 3.6f;
        t.heading_deg = heading;
        t.elev_gain_m = sim_dplus_m_;
        t.ride_distance_m = sim_dist_m_;
        t.ride_elapsed_s = sim_elapsed_s_;
        t.ride_moving_s = sim_elapsed_s_;
        t.ride_avg_speed_kmh = (sim_elapsed_s_ > 0) ? (sim_dist_m_ / sim_elapsed_s_) * 3.6f : 0.0f;
        if (t.speed_kmh > t.ride_max_speed_kmh) t.ride_max_speed_kmh = t.speed_kmh;

        t.hr_connected = true;
        t.hr_bpm = hr_int;
        t.hr_zone = hr_zone;

        t.ebike_connected = true;
        t.ebike_battery_pct = static_cast<uint8_t>(sim_ebike_batt_);
        t.ebike_mode = mode;
        t.ebike_range_km = static_cast<uint16_t>(sim_ebike_batt_ * 0.52f);
        t.cadence_rpm = static_cast<uint16_t>(76 + (grade > 0 ? 10 : -4) + static_cast<int>(sinf(now * 0.002f) * 4));
        t.rider_power_w = static_cast<uint16_t>(185 + grade * 12);

        t.gpx_loaded = true;
        strlcpy(t.gpx_name, g_gpx_track.name(), sizeof(t.gpx_name));
        t.gpx_progress_m = prog_m;
        t.gpx_total_dist_m = total_dist;
        t.gpx_remaining_dplus_m = rem_dplus;
        t.gpx_off_track_m = 2.1f;
        t.gpx_off_track_alert = false;

        // Simulated Kiroule buddy riding ~120m ahead on the trail
        const size_t buddy_idx = (idx + 3) % pts.size();
        t.lora_peer_count = 1;
        t.lora_peers[0].valid = true;
        strlcpy(t.lora_peers[0].callsign, "HFR-TOM", sizeof(t.lora_peers[0].callsign));
        t.lora_peers[0].lat = pts[buddy_idx].lat;
        t.lora_peers[0].lon = pts[buddy_idx].lon;
        t.lora_peers[0].alt_m = pts[buddy_idx].ele;
        t.lora_peers[0].rssi = -68;
        t.lora_peers[0].sos = false;
        t.lora_peers[0].last_seen_ms = now;

        // Clock ticks realistically
        t.hour = (10 + (sim_elapsed_s_ / 3600)) % 24;
        t.minute = (sim_elapsed_s_ / 60) % 60;
        t.second = sim_elapsed_s_ % 60;
    });
}

} // namespace esperdu
