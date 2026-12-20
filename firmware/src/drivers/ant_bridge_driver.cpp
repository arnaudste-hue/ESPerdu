#include "ant_bridge_driver.h"
#include <string.h>
#include <stdlib.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <HardwareSerial.h>
#include "boards/board_config.h"
#include "../core/telemetry.h"
#include "../core/config_manager.h"
#endif

namespace esperdu {

AntBridgeDriver g_ant_bridge;

bool AntBridgeDriver::parseLine(const char* line) {
    if (!line || line[0] != '$') return false;

    if (strncmp(line, "$ANTLEV,", 8) == 0) {
        int batt = 0, mode = 0, range = 0, cad = 0, pwr = 0;
        if (sscanf(line + 8, "%d,%d,%d,%d,%d", &batt, &mode, &range, &cad, &pwr) >= 3) {
#ifdef ARDUINO
            g_telemetry.update([&](TelemetrySnapshot& t) {
                t.ebike_connected = true;
                t.ebike_battery_pct = static_cast<uint8_t>(constrain(batt, 0, 100));
                t.ebike_mode = (mode >= 0 && mode <= 4) ? static_cast<EBikeMode>(mode) : EBikeMode::UNKNOWN;
                t.ebike_range_km = static_cast<uint16_t>(range > 0 ? range : 0);
                t.cadence_rpm = static_cast<uint16_t>(cad > 0 ? cad : 0);
                t.rider_power_w = static_cast<uint16_t>(pwr > 0 ? pwr : 0);
                strlcpy(t.ebike_provider_name, "ANT+ LEV", sizeof(t.ebike_provider_name));
            });
#endif
            return true;
        }
    } else if (strncmp(line, "$ANTHR,", 7) == 0) {
        int bpm = atoi(line + 7);
        if (bpm > 30 && bpm < 240) {
#ifdef ARDUINO
            g_telemetry.update([&](TelemetrySnapshot& t) {
                if (!t.hr_connected) {
                    t.hr_connected = true;
                    strlcpy(t.hr_device_name, "ANT+ HR", sizeof(t.hr_device_name));
                }
                t.hr_bpm = static_cast<uint16_t>(bpm);
                t.hr_zone = computeHrZone(t.hr_bpm, g_config.get().hr_max_bpm);
            });
#endif
            return true;
        }
    }
    return false;
}

#ifdef ARDUINO

#if defined(HAS_ANT_BRIDGE)
static HardwareSerial s_ant_serial(ANT_UART_NUM);

bool AntBridgeDriver::init() {
    s_ant_serial.begin(ANT_UART_BAUD, SERIAL_8N1, PIN_ANT_RX, PIN_ANT_TX);
    ok_ = true;
    Serial.printf("[ANT+] UART%d bridge ready (RX=%d TX=%d)\n", ANT_UART_NUM, PIN_ANT_RX, PIN_ANT_TX);
    return true;
}

void AntBridgeDriver::update() {
    if (!ok_) return;
    while (s_ant_serial.available() > 0) {
        char c = static_cast<char>(s_ant_serial.read());
        if (c == '\n' || c == '\r') {
            if (rx_idx_ > 0) {
                rx_buf_[rx_idx_] = '\0';
                parseLine(rx_buf_);
                rx_idx_ = 0;
            }
        } else if (rx_idx_ + 1 < sizeof(rx_buf_)) {
            rx_buf_[rx_idx_++] = c;
        }
    }
}
#else
bool AntBridgeDriver::init() { return false; }
void AntBridgeDriver::update() {}
#endif

#endif // ARDUINO

} // namespace esperdu
