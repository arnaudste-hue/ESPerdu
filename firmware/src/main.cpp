/**
 * @file main.cpp
 * @brief ESPerdu OS — Open-Source ESP32-S3 AMOLED Bike/MTB GPS Entry Point
 *
 * Dual-Core FreeRTOS Architecture:
 *   - Core 0 (sensorTask): GNSS u-blox M10, BMP280, QMI8658/PCF85063, NimBLE,
 *                          LoRa SX1262, ANT+ Bridge, GPX Recorder, Wi-Fi Sync.
 *   - Core 1 (loop):       LVGL 8.3 QSPI AMOLED 60fps UI, Buttons, Buzzer, Power.
 */

#include <Arduino.h>
#include <Wire.h>

#include "boards/board_config.h"
#include "core/telemetry.h"
#include "core/config_manager.h"
#include "core/bike_garage.h"
#include "core/custom_screens.h"
#include "core/lap_manager.h"
#include "core/ride_alerts.h"
#include "core/ride_history.h"
#include "core/power_manager.h"
#include "core/buzzer.h"
#include "core/demo_simulator.h"
#include "core/usb_cli.h"
#include "drivers/display_driver.h"
#include "drivers/touch_driver.h"
#include "drivers/gnss_driver.h"
#include "drivers/baro_driver.h"
#include "drivers/imu_rtc_driver.h"
#include "drivers/input_driver.h"
#include "drivers/battery_driver.h"
#include "drivers/veml7700_driver.h"
#include "drivers/lora_driver.h"
#include "drivers/ant_bridge_driver.h"
#include "ble/ble_manager.h"
#include "ble/radar_provider.h"
#include "ble/drivetrain_provider.h"
#include "radio/espnow_kiroule.h"
#include "radio/cloud_relay.h"
#include "safety/bike_alarm.h"
#include "navigation/tbt_engine.h"
#include "navigation/race_ghost.h"
#include "navigation/climb_pro.h"
#include "navigation/waypoints.h"
#include "navigation/back_to_start.h"
#include "storage/sd_manager.h"
#include "storage/sd_updater.h"
#include "storage/gpx_parser.h"
#include "storage/gpx_recorder.h"
#include "storage/fit_writer.h"
#include "storage/map_tiles.h"
#include "storage/cloud_sync.h"
#include "storage/wifi_sync.h"
#include "ui/ui_manager.h"

using namespace esperdu;

static void sensorTask(void* /*param*/) {
    for (;;) {
        g_demo.update();
        g_gnss.update();
        g_baro.update();
        g_imu_rtc.update();
        g_battery.update();
        g_veml7700.update();
        g_ble.update();
        g_lora.update();
        g_espnow.update();
        g_cloud_relay.update();
        g_ant_bridge.update();
        g_recorder.update();
        g_wifi_sync.handleClient();

        // Anti-theft coffee-stop bike alarm state machine + radio theft trigger
        g_bike_alarm.update();
        if (g_bike_alarm.consumeRadioAlertTrigger()) {
            g_lora.sendBeacon(true);
            g_espnow.sendBeacon(true);
        }

        // Update Navigation (GPX, TBT, ClimbPro, BackToStart), Laps, Alerts, Radar, Drivetrain at 2 Hz
        static uint32_t last_nav_ms = 0;
        static uint32_t last_fit_rec_ms = 0;
        const uint32_t now_nav = millis();
        if (now_nav - last_nav_ms >= 500) {
            last_nav_ms = now_nav;
            const auto snap = g_telemetry.getSnapshot();

            // Breadcrumb recorder for TracBack / Direct-to-Start
            if (snap.gnss_fix || g_demo.isEnabled()) {
                g_back_to_start.recordPoint(snap.lat, snap.lon, snap.altitude_m);
            }

            // GPX projection, TBT cues, Race Ghost & ClimbPro
            ClimbLiveState climb_st{};
            if (g_gpx_track.isLoaded()) {
                float track_progress_m = snap.gpx_progress_m;
                if (!g_demo.isEnabled() && snap.gnss_fix) {
                    const auto proj = g_gpx_track.projectPosition(snap.lat, snap.lon);
                    track_progress_m = proj.progress_m;
                    const bool off_track_now = (proj.dist_to_track_m > 40.0f);
                    if (off_track_now && !snap.gpx_off_track_alert) {
                        g_power.wakeForAlert();
                    }
                    g_telemetry.update([&proj, off_track_now](TelemetrySnapshot& t) {
                        t.gpx_progress_m = proj.progress_m;
                        t.gpx_remaining_dplus_m = proj.remaining_dplus_m;
                        t.gpx_off_track_m = proj.dist_to_track_m;
                        t.gpx_off_track_alert = off_track_now;
                    });
                    g_tbt.update(proj.progress_m);
                    g_race_ghost.update(g_gpx_track, proj.progress_m);
                } else if (g_demo.isEnabled()) {
                    g_tbt.update(snap.gpx_progress_m);
                    g_race_ghost.update(g_gpx_track, snap.gpx_progress_m);
                }
                climb_st = g_climb_pro.update(track_progress_m, snap.altitude_m);
            }

            // Laps & Ride Alerts (hydration / nutrition / HR & power zones)
            g_lap_manager.update(snap, now_nav);
            LapStats done_lap{};
            bool was_auto_lap = false;
            if (g_lap_manager.consumeLapEvent(&done_lap, &was_auto_lap)) {
                g_buzzer.play(SoundPattern::TBT_TURN);
                if (g_fit_writer.isOpen()) {
                    const uint32_t fit_ts = dateTimeToFitTimestamp(
                        snap.year, snap.month, snap.day, snap.hour, snap.minute, snap.second);
                    g_fit_writer.writeLap(fit_ts, was_auto_lap ? 2 : 0);
                }
            }
            g_ride_alerts.update(snap, now_nav);

            // BLE Rear Radar & Electronic Drivetrain snapshots
            g_radar.update(now_nav);
            const auto radar_snap = g_radar.getSnapshot();
            if (radar_snap.connected && radar_snap.vehicleCount > 0 &&
                radar_snap.maxThreat > snap.radar_threat) {
                g_power.wakeForAlert();
            }
            const auto dt_snap = g_drivetrain.getSnapshot();
            const auto& cur_lap = g_lap_manager.currentLap();

            g_telemetry.update([&](TelemetrySnapshot& t) {
                t.climb_active = climb_st.active;
                t.climb_rem_dist_m = climb_st.distRemainingM;
                t.climb_rem_gain_m = climb_st.gainRemainingM;

                t.lap_number = g_lap_manager.currentLapNumber();
                t.lap_dist_m = cur_lap.distanceM;
                t.lap_duration_s = cur_lap.durationS;

                t.radar_connected = radar_snap.connected;
                t.radar_vehicles = radar_snap.vehicleCount;
                t.radar_threat = radar_snap.maxThreat;

                t.drivetrain_connected = dt_snap.connected;
                strlcpy(t.gear_ratio, dt_snap.ratioStr, sizeof(t.gear_ratio));
                t.drivetrain_batt_pct = dt_snap.batteryPct;
            });

            // Parallel Garmin .FIT v2.0 recording alongside GPX Recorder
            const bool fit_enabled = g_config.get().fitExportEnabled;
            const uint32_t fit_ts = dateTimeToFitTimestamp(
                snap.year, snap.month, snap.day, snap.hour, snap.minute, snap.second);

            if (fit_enabled && g_recorder.isActive() && !g_fit_writer.isOpen()) {
                const uint8_t sub_sport = snap.active_bike_is_ebike
                    ? FIT_SUBSPORT_EBIKE : FIT_SUBSPORT_MOUNTAIN;
                if (g_fit_writer.begin(nullptr, fit_ts, sub_sport)) {
                    g_recorder.setFitPath(g_fit_writer.currentPath());
                }
            } else if (!g_recorder.isActive() && g_fit_writer.isOpen()) {
                g_fit_writer.finish(fit_ts);
            }

            // Keep FIT pause/resume state synchronized with GPX Recorder (manual & auto-pause)
            if (g_fit_writer.isOpen()) {
                const bool should_pause = g_recorder.isPaused() || (snap.ride_state == RideState::PAUSED);
                if (should_pause && !g_fit_writer.isPaused()) {
                    g_fit_writer.pause(fit_ts);
                } else if (!should_pause && g_recorder.isRecording() && g_fit_writer.isPaused()) {
                    g_fit_writer.resume(fit_ts);
                }
            }

            if (g_recorder.isRecording() && !g_recorder.isPaused() &&
                snap.ride_state == RideState::RECORDING &&
                g_fit_writer.isOpen() && !g_fit_writer.isPaused() &&
                (now_nav - last_fit_rec_ms >= 1000)) {
                last_fit_rec_ms = now_nav;
                g_fit_writer.writeRecord(snap);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n========================================");
    Serial.printf("  ESPerdu OS %s (%s)\n", ESPERDU_FW_VERSION, ESPERDU_VARIANT_NAME);
    Serial.printf("  PSRAM: %u KB | Flash: %u MB\n",
                  ESP.getPsramSize() / 1024, ESP.getFlashChipSize() / (1024 * 1024));
    Serial.println("========================================");

    // 1. Core state & shared I2C bus
    g_telemetry.init();
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);

    // 2. Storage, SD Auto-Updater (/update.bin), Config, Bike Garage, POIs, History & Cloud
    g_sd.init();
    g_sd_updater.checkAndApply();
    g_config.load();
    g_garage.load();
    g_custom_screens.load();
    g_waypoints.loadUserPois();
    g_ride_history.scan();
    g_cloud_sync.loadConfig();

    // Apply persisted user configuration to navigation & ride engines
    {
        const auto& cfg = g_config.get();
        const uint8_t prof_idx = (cfg.activityProfile < 4) ? cfg.activityProfile : 0;
        g_ride_alerts.setProfile(static_cast<ActivityProfileId>(prof_idx));
        g_ride_alerts.setDrinkIntervalMin(cfg.drinkIntervalMin);
        g_ride_alerts.setEatIntervalMin(cfg.eatIntervalMin);
        g_ride_alerts.setHrThresholdBpm(cfg.hr_alert_bpm);
        g_lap_manager.setAutoLapDistanceM(static_cast<float>(cfg.autoLapM));
        g_map_engine.setTrackUp(cfg.trackUpMode);
        g_telemetry.update([prof_idx](TelemetrySnapshot& t) {
            t.activity_profile = prof_idx;
        });
    }

    // 3. Power, Buzzer & Buttons
    g_power.init();
    g_buzzer.init();
    g_input.init();

    // 4. Display, Touch & LVGL UI
    g_display.init();
    g_display.setBrightness(g_config.get().brightness);
    g_touch.init();
    ui::g_ui.init();

    // 5. Sensors & Radios
    g_gnss.init();
    g_baro.init();
    g_baro.setCalibrationOffset(g_config.get().altimeterCalibOffsetM);
    g_imu_rtc.init();
    g_battery.init();
    g_veml7700.init();
    g_ble.init();
    g_lora.init();
    g_espnow.init();
    g_ant_bridge.init();

    // 6. Load default GPX from SD or boot into Demo Mode
#if defined(ESPERDU_DEMO_MODE) && ESPERDU_DEMO_MODE
    g_demo.init(true);
    if (g_gpx_track.isLoaded()) {
        g_climb_pro.analyze(g_gpx_track);
    }
#else
    String loaded_gpx_path;
    if (g_config.get().default_gpx[0] != '\0') {
        if (g_gpx_track.loadFromSd(g_config.get().default_gpx)) {
            loaded_gpx_path = g_config.get().default_gpx;
        }
    } else if (g_sd.isReady()) {
        auto files = g_sd.listDir("/gpx", ".gpx");
        if (!files.empty()) {
            String first = "/gpx/" + files[0].name;
            if (g_gpx_track.loadFromSd(first.c_str())) {
                loaded_gpx_path = first;
            }
        }
    }
    if (g_gpx_track.isLoaded()) {
        g_climb_pro.analyze(g_gpx_track);
        if (loaded_gpx_path.length() > 0) {
            g_waypoints.loadFromGpxFile(loaded_gpx_path.c_str());
        }
    }
    g_ble.startScan(6);
#endif

    // 7. Launch Core 0 sensor/radio task
    xTaskCreatePinnedToCore(sensorTask, "esperdu_sensors", 8192, nullptr, 2, nullptr, 0);
    g_buzzer.play(SoundPattern::GPS_FIX);
}

void loop() {
    g_usb_cli.update();
    const ButtonEvent evt = g_input.poll();
    if (evt != ButtonEvent::NONE) {
        ui::g_ui.handleButton(evt);
    }
    g_buzzer.update();
    g_power.update();
    ui::g_ui.update();
    delay(5);
}
