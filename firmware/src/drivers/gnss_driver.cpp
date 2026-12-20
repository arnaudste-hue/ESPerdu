#include "gnss_driver.h"
#include <Arduino.h>
#include <HardwareSerial.h>
#include "boards/board_config.h"
#include "../core/telemetry.h"
#include "../core/config_manager.h"
#include "../core/buzzer.h"
#include "../core/demo_simulator.h"

namespace esperdu {

GnssDriver g_gnss;
static HardwareSerial s_gnss_serial(GNSS_UART_NUM);

bool GnssDriver::init() {
    s_gnss_serial.setRxBufferSize(2048);
    s_gnss_serial.begin(GNSS_BAUD_DEFAULT, SERIAL_8N1, PIN_GNSS_RX, PIN_GNSS_TX);
    delay(50);
    configureM10(GNSS_DEFAULT_RATE_HZ);
    initialized_ = true;
    Serial.printf("[GNSS] UART%d ready (RX=%d TX=%d @ %d baud, %d Hz)\n",
                  GNSS_UART_NUM, PIN_GNSS_RX, PIN_GNSS_TX, GNSS_BAUD_DEFAULT, GNSS_DEFAULT_RATE_HZ);
    return true;
}

void GnssDriver::sendUbx(uint8_t cls, uint8_t id, const uint8_t* payload, uint16_t len) {
    uint8_t ck_a = 0, ck_b = 0;
    auto acc = [&](uint8_t b) {
        ck_a = static_cast<uint8_t>(ck_a + b);
        ck_b = static_cast<uint8_t>(ck_b + ck_a);
    };

    const uint8_t hdr[6] = {
        0xB5, 0x62, cls, id,
        static_cast<uint8_t>(len & 0xFF),
        static_cast<uint8_t>((len >> 8) & 0xFF)
    };
    for (int i = 2; i < 6; ++i) acc(hdr[i]);
    for (uint16_t i = 0; i < len; ++i) acc(payload[i]);

    s_gnss_serial.write(hdr, 6);
    if (len > 0 && payload) s_gnss_serial.write(payload, len);
    s_gnss_serial.write(ck_a);
    s_gnss_serial.write(ck_b);
}

void GnssDriver::setUpdateRateHz(uint8_t hz) {
    if (hz < 1) hz = 1;
    if (hz > 10) hz = 10;
    const uint16_t meas_ms = 1000 / hz;
    // UBX-CFG-RATE (0x06 0x08): measRate, navRate=1, timeRef=UTC(0)
    const uint8_t payload[6] = {
        static_cast<uint8_t>(meas_ms & 0xFF),
        static_cast<uint8_t>((meas_ms >> 8) & 0xFF),
        0x01, 0x00,
        0x00, 0x00
    };
    sendUbx(0x06, 0x08, payload, sizeof(payload));
}

void GnssDriver::configureM10(uint8_t rate_hz) {
    setUpdateRateHz(rate_hz);
}

void GnssDriver::update() {
    if (!initialized_ || g_demo.isEnabled()) return;

    while (s_gnss_serial.available() > 0) {
        gps_.encode(s_gnss_serial.read());
    }

    const uint32_t now = millis();
    if (now - last_publish_ms_ < 200) return;
    last_publish_ms_ = now;

    const bool fix = gps_.location.isValid() && gps_.location.age() < 3000;
    const uint8_t sats = gps_.satellites.isValid() ? static_cast<uint8_t>(gps_.satellites.value()) : 0;
    const float hdop = gps_.hdop.isValid() ? static_cast<float>(gps_.hdop.hdop()) : 99.9f;

    uint8_t bars = 0;
    if (fix) {
        if (sats >= 12 && hdop < 1.2f) bars = 4;
        else if (sats >= 8 && hdop < 2.0f) bars = 3;
        else if (sats >= 5) bars = 2;
        else bars = 1;
    }

    if (fix && !had_fix_) {
        had_fix_ = true;
        g_buzzer.play(SoundPattern::GPS_FIX);
    }

    double delta_dist_m = 0.0;
    const float speed_kmh = (fix && gps_.speed.isValid()) ? static_cast<float>(gps_.speed.kmph()) : 0.0f;

    if (fix) {
        const double lat = gps_.location.lat();
        const double lon = gps_.location.lng();
        if (has_last_pos_ && speed_kmh > 1.5f) {
            const double d = haversineDistanceM(last_lat_, last_lon_, lat, lon);
            if (d > 1.0 && d < 250.0) {
                delta_dist_m = d;
            }
        }
        last_lat_ = lat;
        last_lon_ = lon;
        has_last_pos_ = true;
    }

    g_telemetry.update([&](TelemetrySnapshot& t) {
        t.gnss_fix = fix;
        t.gnss_sats = sats;
        t.gnss_hdop = hdop;
        t.gnss_signal_bars = bars;

        if (fix) {
            t.lat = gps_.location.lat();
            t.lon = gps_.location.lng();
            if (gps_.altitude.isValid()) {
                t.gnss_alt_m = static_cast<float>(gps_.altitude.meters());
                if (!t.baro_ok) t.altitude_m = t.gnss_alt_m;
            }
            t.speed_kmh = (speed_kmh < 1.0f) ? 0.0f : speed_kmh;
            if (gps_.course.isValid() && speed_kmh > 2.5f) {
                t.heading_deg = static_cast<float>(gps_.course.deg());
            }
            if (t.ride_state == RideState::RECORDING && delta_dist_m > 0.0) {
                t.ride_distance_m += static_cast<float>(delta_dist_m);
                if (t.speed_kmh > t.ride_max_speed_kmh) {
                    t.ride_max_speed_kmh = t.speed_kmh;
                }
            }
        }

        if (gps_.time.isValid() && gps_.time.age() < 5000) {
            int h = static_cast<int>(gps_.time.hour()) + g_config.get().tz_offset_hours;
            if (h < 0) h += 24;
            if (h >= 24) h -= 24;
            t.hour = static_cast<uint8_t>(h);
            t.minute = gps_.time.minute();
            t.second = gps_.time.second();
        }
        if (gps_.date.isValid() && gps_.date.age() < 5000) {
            t.year = gps_.date.year();
            t.month = gps_.date.month();
            t.day = gps_.date.day();
        }
    });
}

} // namespace esperdu
