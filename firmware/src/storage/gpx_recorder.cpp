#include "gpx_recorder.h"
#include <stdio.h>

#ifdef ARDUINO
#include <Arduino.h>
#include "sd_manager.h"
#include <ArduinoJson.h>
#include "../core/buzzer.h"
#include "../core/bike_garage.h"
#include "../core/config_manager.h"
#include "../drivers/baro_driver.h"
#include "../safety/jump_detector.h"
#endif

namespace esperdu {

size_t formatGpxTrackpoint(char* out, size_t out_len, const TelemetrySnapshot& snap) {
    return static_cast<size_t>(snprintf(
        out, out_len,
        "      <trkpt lat=\"%.7f\" lon=\"%.7f\">\n"
        "        <ele>%.1f</ele>\n"
        "        <time>%04u-%02u-%02uT%02u:%02u:%02uZ</time>\n"
        "        <extensions><gpxtpx:TrackPointExtension>"
        "<gpxtpx:hr>%u</gpxtpx:hr><gpxtpx:cad>%u</gpxtpx:cad>"
        "</gpxtpx:TrackPointExtension></extensions>\n"
        "      </trkpt>\n",
        snap.lat, snap.lon, snap.altitude_m,
        snap.year, snap.month, snap.day, snap.hour, snap.minute, snap.second,
        snap.hr_bpm, snap.cadence_rpm));
}

#ifdef ARDUINO

GpxRecorder g_recorder;

bool GpxRecorder::startNewRide() {
    if (active_) return true;

    const auto snap = g_telemetry.getSnapshot();
    snprintf(path_, sizeof(path_), "/tracks/ESPerdu_%04u%02u%02u_%02u%02u%02u.gpx",
             snap.year, snap.month, snap.day, snap.hour, snap.minute, snap.second);

    if (g_sd.isReady()) {
        File f = g_sd.fs().open(path_, FILE_WRITE);
        if (f) {
            f.print(
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<gpx version=\"1.1\" creator=\"ESPerdu OS\" "
                "xmlns=\"http://www.topografix.com/GPX/1/1\" "
                "xmlns:gpxtpx=\"http://www.garmin.com/xmlschemas/TrackPointExtension/v1\">\n"
                "  <trk>\n"
                "    <name>Sortie ESPerdu</name>\n"
                "    <trkseg>\n");
            f.close();
            Serial.printf("[REC] Started GPX recording: %s\n", path_);
        }
    }

    active_ = true;
    paused_ = false;
    points_written_ = 0;
    last_point_ms_ = millis();
    last_sec_ms_ = millis();
    g_baro.resetSessionStats();
    g_jump_detector.resetSession();
    g_buzzer.play(SoundPattern::REC_START);

    g_telemetry.update([](TelemetrySnapshot& t) {
        t.ride_state = RideState::RECORDING;
        t.ride_elapsed_s = 0;
        t.ride_moving_s = 0;
        t.ride_distance_m = 0.0f;
        t.ride_avg_speed_kmh = 0.0f;
        t.ride_max_speed_kmh = 0.0f;
        t.elev_gain_m = 0.0f;
        t.elev_loss_m = 0.0f;
    });
    return true;
}

void GpxRecorder::togglePause() {
    if (!active_) {
        startNewRide();
        return;
    }
    paused_ = !paused_;
    g_buzzer.play(paused_ ? SoundPattern::REC_STOP : SoundPattern::REC_START);
    g_telemetry.update([this](TelemetrySnapshot& t) {
        t.ride_state = paused_ ? RideState::PAUSED : RideState::RECORDING;
    });
}

void GpxRecorder::writeRideSummaryJson(const TelemetrySnapshot& snap) {
    if (!g_sd.isReady() || path_[0] == '\0') return;
    if (points_written_ == 0 && snap.ride_distance_m < 10.0f) return;
    char sum_path[72];
    strlcpy(sum_path, path_, sizeof(sum_path));
    char* dot = strrchr(sum_path, '.');
    if (dot) strcpy(dot, ".json");
    else strlcat(sum_path, ".json", sizeof(sum_path));

    JsonDocument doc;
    doc["bike"] = snap.active_bike_name;
    doc["distance_km"] = snap.ride_distance_m / 1000.0f;
    doc["elev_gain_m"] = snap.elev_gain_m;
    doc["elev_loss_m"] = snap.elev_loss_m;
    doc["elapsed_s"] = snap.ride_elapsed_s;
    doc["moving_s"] = snap.ride_moving_s;
    doc["avg_speed_kmh"] = snap.ride_avg_speed_kmh;
    doc["max_speed_kmh"] = snap.ride_max_speed_kmh;
    doc["jump_count"] = snap.jump_count;
    doc["best_jump_m"] = snap.best_jump_dist_m;
    doc["points"] = points_written_;

    char buf[512];
    serializeJsonPretty(doc, buf, sizeof(buf));
    g_sd.writeTextFile(sum_path, buf);
}

bool GpxRecorder::stopAndClose() {
    if (!active_) return false;
    if (g_sd.isReady() && path_[0] != '\0') {
        File f = g_sd.fs().open(path_, FILE_APPEND);
        if (f) {
            f.print("    </trkseg>\n  </trk>\n</gpx>\n");
            f.close();
            Serial.printf("[REC] Closed GPX (%lu pts): %s\n",
                          static_cast<unsigned long>(points_written_), path_);
        }
    }
    active_ = false;
    paused_ = false;
    auto_paused_ = false;
    low_speed_secs_ = 0;
    // Update active bike odometer, maintenance hours & write ride summary JSON
    const auto snap = g_telemetry.getSnapshot();
    g_garage.recordRideUsage(snap.ride_distance_m / 1000.0f, snap.ride_moving_s / 3600.0f);
    writeRideSummaryJson(snap);
    g_buzzer.play(SoundPattern::REC_STOP);
    g_telemetry.update([](TelemetrySnapshot& t) {
        t.ride_state = RideState::IDLE;
    });
    return true;
}

void GpxRecorder::update() {
    if (!active_ || paused_) return;

    const uint32_t now = millis();
    if (now - last_sec_ms_ >= 1000) {
        last_sec_ms_ += 1000;
        const auto snap = g_telemetry.getSnapshot();

        // Auto-Pause logic (< 1.5 km/h for 5s -> auto-pause; >= 2.5 km/h -> resume)
        if (!snap.demo_mode && g_config.get().auto_pause_enabled) {
            if (!auto_paused_) {
                if (snap.speed_kmh < 1.5f) {
                    if (++low_speed_secs_ >= 5) {
                        auto_paused_ = true;
                        g_telemetry.update([](TelemetrySnapshot& t) { t.ride_state = RideState::PAUSED; });
                    }
                } else {
                    low_speed_secs_ = 0;
                }
            } else if (snap.speed_kmh >= 2.5f) {
                auto_paused_ = false;
                low_speed_secs_ = 0;
                g_telemetry.update([](TelemetrySnapshot& t) { t.ride_state = RideState::RECORDING; });
            }
        }

        if (!auto_paused_) {
            g_telemetry.update([](TelemetrySnapshot& t) {
                if (!t.demo_mode) {
                    t.ride_elapsed_s++;
                    if (t.speed_kmh > 1.5f) t.ride_moving_s++;
                    if (t.ride_moving_s > 0) {
                        t.ride_avg_speed_kmh = (t.ride_distance_m / t.ride_moving_s) * 3.6f;
                    }
                }
            });
        }
    }

    if (auto_paused_) return;

    // Write GPX trackpoint every 2 seconds
    if (now - last_point_ms_ >= 2000) {
        last_point_ms_ = now;
        const auto snap = g_telemetry.getSnapshot();
        if (snap.gnss_fix && g_sd.isReady() && path_[0] != '\0') {
            char pt_buf[320];
            formatGpxTrackpoint(pt_buf, sizeof(pt_buf), snap);
            File f = g_sd.fs().open(path_, FILE_APPEND);
            if (f) {
                f.print(pt_buf);
                f.close();
                points_written_++;
            }
        }
    }
}

#endif // ARDUINO

} // namespace esperdu
