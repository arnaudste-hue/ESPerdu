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
#include "radio/espnow_kiroule.h"
#include "radio/cloud_relay.h"
#include "navigation/tbt_engine.h"
#include "navigation/race_ghost.h"
#include "storage/sd_manager.h"
#include "storage/sd_updater.h"
#include "storage/gpx_parser.h"
#include "storage/gpx_recorder.h"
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

        // Update GPX projection, TBT cues, and Race Ghost at 2 Hz (saves 25x Core 0 CPU)
        static uint32_t last_nav_ms = 0;
        const uint32_t now_nav = millis();
        if (g_gpx_track.isLoaded() && (now_nav - last_nav_ms >= 500)) {
            last_nav_ms = now_nav;
            const auto snap = g_telemetry.getSnapshot();
            if (!g_demo.isEnabled() && snap.gnss_fix) {
                const auto proj = g_gpx_track.projectPosition(snap.lat, snap.lon);
                g_telemetry.update([&proj](TelemetrySnapshot& t) {
                    t.gpx_progress_m = proj.progress_m;
                    t.gpx_remaining_dplus_m = proj.remaining_dplus_m;
                    t.gpx_off_track_m = proj.dist_to_track_m;
                    t.gpx_off_track_alert = (proj.dist_to_track_m > 40.0f);
                });
                g_tbt.update(proj.progress_m);
                g_race_ghost.update(g_gpx_track, proj.progress_m);
            } else if (g_demo.isEnabled()) {
                g_tbt.update(snap.gpx_progress_m);
                g_race_ghost.update(g_gpx_track, snap.gpx_progress_m);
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

    // 2. Storage, SD Auto-Updater (/update.bin), Config & Bike Garage
    g_sd.init();
    g_sd_updater.checkAndApply();
    g_config.load();
    g_garage.load();
    g_custom_screens.load();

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
#else
    if (g_config.get().default_gpx[0] != '\0') {
        g_gpx_track.loadFromSd(g_config.get().default_gpx);
    } else if (g_sd.isReady()) {
        auto files = g_sd.listDir("/gpx", ".gpx");
        if (!files.empty()) {
            String first = "/gpx/" + files[0].name;
            g_gpx_track.loadFromSd(first.c_str());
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
