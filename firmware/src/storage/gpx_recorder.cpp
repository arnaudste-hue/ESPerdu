#include "gpx_recorder.h"
#include <stdio.h>
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#include "sd_manager.h"
#include <ArduinoJson.h>
#include "../core/buzzer.h"
#include "../core/bike_garage.h"
#include "../core/config_manager.h"
#include "../core/lap_manager.h"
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

static uint32_t computeSummaryCalories(float distance_km, float elev_gain_m,
                                       uint32_t moving_s, uint16_t avg_hr_bpm) {
    if (distance_km <= 0.01f && moving_s == 0) return 0;
    float kcal = (distance_km * 32.0f) + (elev_gain_m * 0.45f);
    if (kcal < 1.0f && moving_s > 0) {
        kcal = (static_cast<float>(moving_s) / 60.0f) * 7.5f;
    }
    if (avg_hr_bpm >= 100 && avg_hr_bpm <= 210) {
        const float hr_factor = 0.85f + ((static_cast<float>(avg_hr_bpm) - 100.0f) / 110.0f) * 0.35f;
        kcal *= hr_factor;
    }
    return static_cast<uint32_t>(kcal + 0.5f);
}

void GpxRecorder::setFitPath(const char* fit_path) {
    if (!fit_path) {
        fit_path_[0] = '\0';
        return;
    }
    snprintf(fit_path_, sizeof(fit_path_), "%s", fit_path);
}

void GpxRecorder::buildSummaryPath() {
    if (path_[0] == '\0') {
        summary_path_[0] = '\0';
        return;
    }
    snprintf(summary_path_, sizeof(summary_path_), "%s", path_);
    char* dot = strrchr(summary_path_, '.');
    if (dot && static_cast<size_t>(dot - summary_path_) + 6 <= sizeof(summary_path_)) {
        strcpy(dot, ".json");
    } else {
        strncat(summary_path_, ".json", sizeof(summary_path_) - strlen(summary_path_) - 1);
    }
}

#ifdef ARDUINO

GpxRecorder g_recorder;

void GpxRecorder::closeGpxFile() {
    if (gpx_file_) {
        gpx_file_.flush();
        gpx_file_.close();
    }
}

void GpxRecorder::flushIfDue(uint32_t now_ms) {
    if (!gpx_file_) return;
    if (now_ms - last_flush_ms_ >= kFlushIntervalMs) {
        gpx_file_.flush();
        last_flush_ms_ = now_ms;
    }
}

bool GpxRecorder::startNewRide() {
    if (isActive()) return true;

    closeGpxFile();

    const auto snap = g_telemetry.getSnapshot();
    snprintf(path_, sizeof(path_), "/tracks/ESPerdu_%04u%02u%02u_%02u%02u%02u.gpx",
             snap.year, snap.month, snap.day, snap.hour, snap.minute, snap.second);
    buildSummaryPath();
    fit_path_[0] = '\0';

    if (g_sd.isReady()) {
        gpx_file_ = g_sd.fs().open(path_, FILE_WRITE);
        if (gpx_file_) {
            gpx_file_.print(
                "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<gpx version=\"1.1\" creator=\"ESPerdu OS\" "
                "xmlns=\"http://www.topografix.com/GPX/1/1\" "
                "xmlns:gpxtpx=\"http://www.garmin.com/xmlschemas/TrackPointExtension/v1\">\n"
                "  <trk>\n"
                "    <name>Sortie ESPerdu</name>\n"
                "    <trkseg>\n");
            gpx_file_.flush();
            Serial.printf("[REC] Started GPX recording: %s\n", path_);
        }
    }

    state_ = RecorderState::RECORDING;
    auto_paused_ = false;
    low_speed_secs_ = 0;
    points_written_ = 0;
    hr_sum_ = 0;
    hr_samples_ = 0;
    max_hr_ = 0;

    const uint32_t now = millis();
    last_point_ms_ = now;
    last_sec_ms_ = now;
    last_flush_ms_ = now;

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

void GpxRecorder::pause() {
    if (state_ != RecorderState::RECORDING) return;
    state_ = RecorderState::PAUSED;
    auto_paused_ = false;
    low_speed_secs_ = 0;
    if (gpx_file_) gpx_file_.flush();
    g_buzzer.play(SoundPattern::REC_STOP);
    g_telemetry.update([](TelemetrySnapshot& t) {
        t.ride_state = RideState::PAUSED;
    });
}

void GpxRecorder::resume() {
    if (state_ != RecorderState::PAUSED) return;
    state_ = RecorderState::RECORDING;
    auto_paused_ = false;
    low_speed_secs_ = 0;
    const uint32_t now = millis();
    last_sec_ms_ = now;
    last_point_ms_ = now;
    g_buzzer.play(SoundPattern::REC_START);
    g_telemetry.update([](TelemetrySnapshot& t) {
        t.ride_state = RideState::RECORDING;
    });
}

void GpxRecorder::togglePause() {
    if (state_ == RecorderState::IDLE) {
        startNewRide();
    } else if (state_ == RecorderState::RECORDING) {
        pause();
    } else if (state_ == RecorderState::PAUSED) {
        resume();
    }
}

void GpxRecorder::writeRideSummaryJson(const TelemetrySnapshot& snap) {
    if (!g_sd.isReady() || summary_path_[0] == '\0') return;
    if (points_written_ == 0 && snap.ride_distance_m < 10.0f && snap.ride_elapsed_s < 5U) return;

    const float dist_km = snap.ride_distance_m / 1000.0f;
    const uint16_t avg_hr = sessionAvgHr();
    const uint16_t max_hr = sessionMaxHr();
    const uint32_t kcal = computeSummaryCalories(dist_km, snap.elev_gain_m,
                                                 snap.ride_moving_s, avg_hr);
    const uint16_t laps = (g_lap_manager.lapCount() > 0)
                              ? static_cast<uint16_t>(g_lap_manager.lapCount())
                              : snap.lap_count;

    JsonDocument doc;
    // Canonical fields
    doc["gpxPath"] = path_;
    doc["fitPath"] = fit_path_;
    doc["bikeName"] = snap.active_bike_name;
    doc["distanceKm"] = dist_km;
    doc["ascentM"] = snap.elev_gain_m;
    doc["descentM"] = snap.elev_loss_m;
    doc["durationS"] = snap.ride_elapsed_s;
    doc["movingTimeS"] = snap.ride_moving_s;
    doc["avgSpeedKmh"] = snap.ride_avg_speed_kmh;
    doc["maxSpeedKmh"] = snap.ride_max_speed_kmh;
    doc["avgHr"] = avg_hr;
    doc["maxHr"] = max_hr;
    doc["caloriesKcal"] = kcal;
    doc["jumpCount"] = snap.jump_count;
    doc["lapCount"] = laps;
    doc["synced"] = false;

    // Legacy snake_case aliases for full backward compatibility
    doc["bike"] = snap.active_bike_name;
    doc["distance_km"] = dist_km;
    doc["elev_gain_m"] = snap.elev_gain_m;
    doc["elev_loss_m"] = snap.elev_loss_m;
    doc["elapsed_s"] = snap.ride_elapsed_s;
    doc["moving_s"] = snap.ride_moving_s;
    doc["avg_speed_kmh"] = snap.ride_avg_speed_kmh;
    doc["max_speed_kmh"] = snap.ride_max_speed_kmh;
    doc["jump_count"] = snap.jump_count;
    doc["best_jump_m"] = snap.best_jump_dist_m;
    doc["points"] = points_written_;

    char buf[1024];
    serializeJsonPretty(doc, buf, sizeof(buf));
    g_sd.writeTextFile(summary_path_, buf);
}

bool GpxRecorder::stopAndClose() {
    if (!isActive()) return false;
    state_ = RecorderState::FINALIZING;

    // Guarantee GPX XML footer is written cleanly
    if (g_sd.isReady() && path_[0] != '\0') {
        if (!gpx_file_) {
            gpx_file_ = g_sd.fs().open(path_, FILE_APPEND);
        }
        if (gpx_file_) {
            gpx_file_.print("    </trkseg>\n  </trk>\n</gpx>\n");
            gpx_file_.flush();
            gpx_file_.close();
            Serial.printf("[REC] Closed GPX (%lu pts): %s\n",
                          static_cast<unsigned long>(points_written_), path_);
        }
    } else {
        closeGpxFile();
    }

    auto_paused_ = false;
    low_speed_secs_ = 0;

    const auto snap = g_telemetry.getSnapshot();
    g_garage.recordRideUsage(snap.ride_distance_m / 1000.0f, snap.ride_moving_s / 3600.0f);
    writeRideSummaryJson(snap);
    g_buzzer.play(SoundPattern::REC_STOP);

    state_ = RecorderState::IDLE;
    g_telemetry.update([](TelemetrySnapshot& t) {
        t.ride_state = RideState::IDLE;
    });
    return true;
}

bool GpxRecorder::discardAndDelete() {
    if (state_ == RecorderState::IDLE && path_[0] == '\0') return false;
    state_ = RecorderState::FINALIZING;

    closeGpxFile();

    if (g_sd.isReady()) {
        if (path_[0] != '\0' && g_sd.exists(path_)) {
            g_sd.removeFile(path_);
        }
        if (summary_path_[0] != '\0' && g_sd.exists(summary_path_)) {
            g_sd.removeFile(summary_path_);
        }
    }

    Serial.printf("[REC] Discarded & deleted ride: %s\n", path_);
    path_[0] = '\0';
    summary_path_[0] = '\0';
    fit_path_[0] = '\0';
    points_written_ = 0;
    auto_paused_ = false;
    low_speed_secs_ = 0;
    hr_sum_ = 0;
    hr_samples_ = 0;
    max_hr_ = 0;
    state_ = RecorderState::IDLE;

    g_telemetry.update([](TelemetrySnapshot& t) {
        t.ride_state = RideState::IDLE;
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

bool GpxRecorder::markSummarySynced(const char* json_path) {
    if (!json_path || json_path[0] == '\0' || !g_sd.isReady() || !g_sd.exists(json_path)) {
        return false;
    }
    String raw = g_sd.readTextFile(json_path, 4096);
    if (raw.length() < 2) return false;

    JsonDocument doc;
    if (deserializeJson(doc, raw) != DeserializationError::Ok) {
        return false;
    }
    doc["synced"] = true;

    char buf[1024];
    serializeJsonPretty(doc, buf, sizeof(buf));
    return g_sd.writeTextFile(json_path, buf);
}

void GpxRecorder::update() {
    if (state_ != RecorderState::RECORDING) return;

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
            if (snap.hr_bpm > 0) {
                hr_sum_ += snap.hr_bpm;
                hr_samples_++;
                if (snap.hr_bpm > max_hr_) max_hr_ = snap.hr_bpm;
            }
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

    flushIfDue(now);
    if (auto_paused_) return;

    // Write GPX trackpoint every 2 seconds
    if (now - last_point_ms_ >= 2000) {
        last_point_ms_ = now;
        const auto snap = g_telemetry.getSnapshot();
        if (snap.gnss_fix && g_sd.isReady() && path_[0] != '\0') {
            char pt_buf[320];
            formatGpxTrackpoint(pt_buf, sizeof(pt_buf), snap);
            if (!gpx_file_) {
                gpx_file_ = g_sd.fs().open(path_, FILE_APPEND);
            }
            if (gpx_file_) {
                gpx_file_.print(pt_buf);
                points_written_++;
            }
        }
    }
}

#else

bool GpxRecorder::markSummarySynced(const char* json_path) {
    (void)json_path;
    return false;
}

#endif // ARDUINO

} // namespace esperdu
