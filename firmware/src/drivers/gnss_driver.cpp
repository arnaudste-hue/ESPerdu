#include "gnss_driver.h"
#include <Arduino.h>
#include <HardwareSerial.h>
#include <sys/time.h>
#include <time.h>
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
#if defined(GNSS_USE_SW_BACKUP) && GNSS_USE_SW_BACKUP
    wakeFromBackup();
#endif
    configureM10(GNSS_DEFAULT_RATE_HZ);
    initialized_ = true;
    Serial.printf("[GNSS] UART%d ready (RX=%d TX=%d @ %d baud, %d Hz)\n",
                  GNSS_UART_NUM, PIN_GNSS_RX, PIN_GNSS_TX, GNSS_BAUD_DEFAULT, GNSS_DEFAULT_RATE_HZ);
    return true;
}

void GnssDriver::wakeFromBackup() {
    // Send 0xFF bytes on UART TX to wake u-blox M10 from Software Backup Mode
    const uint8_t wake_bytes[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    s_gnss_serial.write(wake_bytes, sizeof(wake_bytes));
    s_gnss_serial.flush();
    delay(60);
}

void GnssDriver::enterBackupMode() {
    if (!initialized_) return;
    // UBX-RXM-PMREQ (0x02 0x41), 16-byte payload (v0):
    //   version=0, reserved[3]=0, duration=0 (infinite),
    //   flags=0x00000002 (backup), wakeupSources=0x00000008 (UART RXD)
    const uint8_t payload[16] = {
        0x00, 0x00, 0x00, 0x00, // version + reserved
        0x00, 0x00, 0x00, 0x00, // duration = 0 ms (indefinite)
        0x02, 0x00, 0x00, 0x00, // flags: bit 1 = backup
        0x08, 0x00, 0x00, 0x00  // wakeupSources: bit 3 = rx_d (UART RX)
    };
    sendUbx(0x02, 0x41, payload, sizeof(payload));
    s_gnss_serial.flush();
    delay(30);
    Serial.println("[GNSS] Sent UBX-RXM-PMREQ Software Backup (~15-30 uA)");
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
    const uint8_t prev = current_rate_hz_;
    current_rate_hz_ = hz;
    if (hz > 1 && prev <= 1) {
        high_rate_since_ms_ = millis();
    } else if (hz <= 1) {
        high_rate_since_ms_ = 0;
    }

    const uint16_t meas_ms = 1000 / hz;
    // UBX-CFG-RATE (0x06 0x08): measRate, navRate=1, timeRef=UTC(0)
    const uint8_t payload[6] = {
        static_cast<uint8_t>(meas_ms & 0xFF),
        static_cast<uint8_t>((meas_ms >> 8) & 0xFF),
        0x01, 0x00,
        0x00, 0x00
    };
    sendUbx(0x06, 0x08, payload, sizeof(payload));

    g_telemetry.update([hz](TelemetrySnapshot& t) {
        t.gnss_rate_hz = hz;
    });
    Serial.printf("[GNSS] Update rate set to %u Hz\n", static_cast<unsigned>(hz));
}

void GnssDriver::requestUpdateRateHz(uint8_t hz) {
    if (hz < 1) hz = 1;
    if (hz > 10) hz = 10;
    pending_rate_hz_ = hz;
    pending_rate_change_ = true;
}

void GnssDriver::markAutoFallback() {
    pending_fallback_notice_ = true;
    const uint32_t now = millis();
    requestUpdateRateHz(1);
    g_telemetry.update([now](TelemetrySnapshot& t) {
        t.gnss_rate_hz = 1;
        t.gnss_fallback_ms = now;
    });
    Serial.println("[GNSS] Auto-fallback 5Hz -> 1Hz triggered");
}

void GnssDriver::configureM10(uint8_t rate_hz) {
    setUpdateRateHz(rate_hz);
}

void GnssDriver::update() {
    // Apply deferred rate changes from Core 1 safely on Core 0
    if (pending_rate_change_) {
        pending_rate_change_ = false;
        const uint8_t target = pending_rate_hz_;
        if (initialized_) {
            setUpdateRateHz(target);
        } else {
            current_rate_hz_ = target;
            if (target <= 1) high_rate_since_ms_ = 0;
            g_telemetry.update([target](TelemetrySnapshot& t) {
                t.gnss_rate_hz = target;
            });
        }
        if (pending_fallback_notice_) {
            pending_fallback_notice_ = false;
            g_buzzer.play(SoundPattern::CLICK);
        }
    }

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

    // Synchronize ESP32 internal POSIX clock on first valid GNSS date+time (useful without PCF85063 RTC)
    if (!posix_clock_synced_ && gps_.date.isValid() && gps_.time.isValid() &&
        gps_.date.year() >= 2024 && gps_.date.age() < 5000 && gps_.time.age() < 5000) {
        struct tm tm_utc = {};
        tm_utc.tm_year = static_cast<int>(gps_.date.year()) - 1900;
        tm_utc.tm_mon  = static_cast<int>(gps_.date.month()) - 1;
        tm_utc.tm_mday = static_cast<int>(gps_.date.day());
        tm_utc.tm_hour = static_cast<int>(gps_.time.hour());
        tm_utc.tm_min  = static_cast<int>(gps_.time.minute());
        tm_utc.tm_sec  = static_cast<int>(gps_.time.second());
        const time_t epoch = mktime(&tm_utc);
        if (epoch > 1700000000) {
            struct timeval tv = {epoch, 0};
            settimeofday(&tv, nullptr);
            posix_clock_synced_ = true;
            Serial.println("[GNSS] ESP32 POSIX clock synchronized from GNSS");
        }
    }
}

} // namespace esperdu
