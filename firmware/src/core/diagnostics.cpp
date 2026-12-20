#include "diagnostics.h"
#include <Arduino.h>
#include <Wire.h>
#include <ArduinoJson.h>
#include "boards/board_config.h"
#include "telemetry.h"
#include "bike_garage.h"
#include "../storage/sd_manager.h"
#include "../drivers/battery_driver.h"
#include "../drivers/veml7700_driver.h"

namespace esperdu {

HardwareDiagnostics g_diag;

const char* HardwareDiagnostics::identifyI2cAddr(uint8_t addr) const {
    switch (addr) {
        case 0x10: return "VEML7700 (Auto-Lux)";
        case 0x15: return "CST816S (Touch)";
        case 0x20: return "TCA9554 (IO Expander)";
#if defined(BOARD_LILYGO_T4_S3) && BOARD_LILYGO_T4_S3
        case 0x34: return "Qwiic Buzzer (Optional)";
        case 0x5A: return "CST226SE (T4-S3 Touch)";
#else
        case 0x34: return "AXP2101 (PMIC)";
        case 0x5A: return "CST9217 (Round Touch)";
#endif
        case 0x38: return "FT6336 (Touch)";
        case 0x51: return "PCF85063 (RTC)";
        case 0x6A: return "SY6970 (T4-S3 PMIC)";
        case 0x6B: return "QMI8658 (IMU 6-axis)";
        case 0x76: return "BMP280/BME280 (Baro)";
        case 0x77: return "BMP280/BME280 (Baro Alt)";
        default:   return "Unknown I2C";
    }
}

size_t HardwareDiagnostics::scanI2cBus(I2cDeviceInfo* out_list, size_t max_items) {
    size_t found = 0;
    for (uint8_t addr = 0x08; addr <= 0x77 && found < max_items; ++addr) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            out_list[found++] = {addr, identifyI2cAddr(addr)};
        }
    }
    return found;
}

void HardwareDiagnostics::buildJsonReport(char* out_buf, size_t out_len) {
    JsonDocument doc;
    const auto snap = g_telemetry.getSnapshot();

    doc["fw_version"] = ESPERDU_FW_VERSION;
    doc["variant"] = ESPERDU_VARIANT_NAME;
    doc["uptime_s"] = millis() / 1000;
    doc["cpu_mhz"] = getCpuFrequencyMhz();
    doc["free_heap_kb"] = ESP.getFreeHeap() / 1024;
    doc["free_psram_kb"] = ESP.getFreePsram() / 1024;
    doc["total_psram_kb"] = ESP.getPsramSize() / 1024;

    doc["battery_mv"] = snap.battery_mv;
    doc["battery_pct"] = snap.battery_pct;
    doc["pmic_axp2101"] = g_battery.hasPmic();
    doc["veml7700_ok"] = g_veml7700.isAvailable();
    doc["veml7700_lux"] = g_veml7700.lastLux();

    doc["gnss_fix"] = snap.gnss_fix;
    doc["gnss_sats"] = snap.gnss_sats;
    doc["gnss_hdop"] = snap.gnss_hdop;
    doc["baro_ok"] = snap.baro_ok;
    doc["pressure_hpa"] = snap.pressure_hpa;
    doc["temp_c"] = snap.temperature_c;
    doc["sd_ready"] = g_sd.isReady();
    doc["sd_total_mb"] = g_sd.totalBytes() / 1048576.0;
    doc["sd_used_mb"] = g_sd.usedBytes() / 1048576.0;
    doc["active_bike"] = g_garage.activeBike().name;
    doc["trail_grit_rms"] = snap.trail_grit_rms;

    I2cDeviceInfo devs[12];
    const size_t n = scanI2cBus(devs, 12);
    JsonArray i2c = doc["i2c_devices"].to<JsonArray>();
    for (size_t i = 0; i < n; ++i) {
        JsonObject o = i2c.add<JsonObject>();
        char hex[8];
        snprintf(hex, sizeof(hex), "0x%02X", devs[i].addr);
        o["addr"] = hex;
        o["name"] = devs[i].name;
    }

    serializeJsonPretty(doc, out_buf, out_len);
}

} // namespace esperdu
