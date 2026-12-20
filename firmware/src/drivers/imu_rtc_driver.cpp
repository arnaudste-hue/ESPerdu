#include "imu_rtc_driver.h"
#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <time.h>
#include "boards/board_config.h"
#include "../core/telemetry.h"
#include "../core/config_manager.h"
#include "../core/buzzer.h"
#include "../core/demo_simulator.h"
#include "../safety/crash_alert.h"
#include "../safety/jump_detector.h"
#include "../safety/bike_alarm.h"

namespace esperdu {

ImuRtcDriver g_imu_rtc;

#if defined(I2C_ADDR_PCF85063)
static uint8_t bcd2dec(uint8_t val) { return ((val >> 4) * 10) + (val & 0x0F); }
static uint8_t dec2bcd(uint8_t val) { return static_cast<uint8_t>(((val / 10) << 4) | (val % 10)); }
#endif

bool ImuRtcDriver::initQmi8658() {
    Wire.beginTransmission(I2C_ADDR_QMI8658);
    Wire.write(0x00); // WHO_AM_I (expected 0x05)
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(I2C_ADDR_QMI8658), static_cast<uint8_t>(1)) != 1) return false;
    const uint8_t who = Wire.read();
    if (who != 0x05) return false;

    // CTRL1: address auto-increment
    Wire.beginTransmission(I2C_ADDR_QMI8658);
    Wire.write(0x02); Wire.write(0x60);
    Wire.endTransmission();

    // CTRL2: Accel +-8g, 125Hz ODR
    Wire.beginTransmission(I2C_ADDR_QMI8658);
    Wire.write(0x03); Wire.write(0x25);
    Wire.endTransmission();

    // CTRL7: Enable Accelerometer
    Wire.beginTransmission(I2C_ADDR_QMI8658);
    Wire.write(0x08); Wire.write(0x01);
    Wire.endTransmission();

    Serial.println("[IMU] QMI8658 initialized (+-8g crash detection)");
    return true;
}

bool ImuRtcDriver::readAccelG(float& ax, float& ay, float& az) {
    Wire.beginTransmission(I2C_ADDR_QMI8658);
    Wire.write(0x35); // AX_L
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(I2C_ADDR_QMI8658), static_cast<uint8_t>(6)) != 6) return false;

    int16_t rx = static_cast<int16_t>(Wire.read() | (Wire.read() << 8));
    int16_t ry = static_cast<int16_t>(Wire.read() | (Wire.read() << 8));
    int16_t rz = static_cast<int16_t>(Wire.read() | (Wire.read() << 8));

    // +-8g -> 4096 LSB/g
    ax = rx / 4096.0f;
    ay = ry / 4096.0f;
    az = rz / 4096.0f;
    return true;
}

bool ImuRtcDriver::initPcf85063() {
#if defined(I2C_ADDR_PCF85063)
    Wire.beginTransmission(I2C_ADDR_PCF85063);
    if (Wire.endTransmission() != 0) return false;
    Serial.println("[RTC] PCF85063 detected (0x51)");
    return true;
#else
    return false;
#endif
}

bool ImuRtcDriver::readRtc() {
#if defined(I2C_ADDR_PCF85063)
    Wire.beginTransmission(I2C_ADDR_PCF85063);
    Wire.write(0x04); // Seconds register
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(I2C_ADDR_PCF85063), static_cast<uint8_t>(7)) != 7) return false;

    const uint8_t sec  = bcd2dec(Wire.read() & 0x7F);
    const uint8_t min  = bcd2dec(Wire.read() & 0x7F);
    const uint8_t hour = bcd2dec(Wire.read() & 0x3F);
    const uint8_t day  = bcd2dec(Wire.read() & 0x3F);
    Wire.read(); // weekday
    const uint8_t mon  = bcd2dec(Wire.read() & 0x1F);
    const uint16_t yr  = 2000 + bcd2dec(Wire.read());

    if (!g_demo.isEnabled()) {
        g_telemetry.update([&](TelemetrySnapshot& t) {
            if (!t.gnss_fix) {
                t.hour = hour;
                t.minute = min;
                t.second = sec;
                t.day = day;
                t.month = mon;
                t.year = yr;
            }
        });
    }
    return true;
#else
    return false;
#endif
}

void ImuRtcDriver::syncRtcFromTelemetry() {
#if defined(I2C_ADDR_PCF85063)
    if (!rtc_ok_) return;
    const auto snap = g_telemetry.getSnapshot();
    Wire.beginTransmission(I2C_ADDR_PCF85063);
    Wire.write(0x04);
    Wire.write(dec2bcd(snap.second));
    Wire.write(dec2bcd(snap.minute));
    Wire.write(dec2bcd(snap.hour));
    Wire.write(dec2bcd(snap.day));
    Wire.write(0);
    Wire.write(dec2bcd(snap.month));
    Wire.write(dec2bcd(static_cast<uint8_t>(snap.year >= 2000 ? snap.year - 2000 : 26)));
    Wire.endTransmission();
#endif
}

void ImuRtcDriver::enterSleep() {
    if (!imu_ok_) return;
    // CTRL7 (0x08) = 0x00 -> Power-down Accelerometer & Gyroscope (~15 uA)
    Wire.beginTransmission(I2C_ADDR_QMI8658);
    Wire.write(0x08);
    Wire.write(0x00);
    Wire.endTransmission();
}

bool ImuRtcDriver::init() {
    imu_ok_ = initQmi8658();
    rtc_ok_ = initPcf85063();
    if (rtc_ok_) readRtc();
    return imu_ok_ || rtc_ok_;
}

void ImuRtcDriver::cancelCrashAlert() {
    g_crash_alert.cancel();
}

void ImuRtcDriver::update() {
    const uint32_t now = millis();

    if (now - last_rtc_ms_ >= 1000) {
        last_rtc_ms_ = now;
        if (rtc_ok_) {
            readRtc();
        } else if (!g_demo.isEnabled()) {
            // Fallback to internal ESP32 POSIX clock (synced on first GNSS fix)
            time_t epoch = time(nullptr);
            if (epoch > 1700000000) {
                epoch += static_cast<time_t>(g_config.get().tz_offset_hours) * 3600;
                struct tm tm_now = {};
                gmtime_r(&epoch, &tm_now);
                g_telemetry.update([&](TelemetrySnapshot& t) {
                    if (!t.gnss_fix) {
                        t.hour   = static_cast<uint8_t>(tm_now.tm_hour);
                        t.minute = static_cast<uint8_t>(tm_now.tm_min);
                        t.second = static_cast<uint8_t>(tm_now.tm_sec);
                        t.day    = static_cast<uint8_t>(tm_now.tm_mday);
                        t.month  = static_cast<uint8_t>(tm_now.tm_mon + 1);
                        t.year   = static_cast<uint16_t>(tm_now.tm_year + 1900);
                    }
                });
            }
        }
    }

    if (imu_ok_ && now - last_imu_ms_ >= 40) {
        last_imu_ms_ = now;
        float ax = 0, ay = 0, az = 0;
        if (readAccelG(ax, ay, az)) {
            const float mag_g = sqrtf(ax * ax + ay * ay + az * az);
            const float speed_kmh = g_telemetry.getSnapshot().speed_kmh;
            g_crash_alert.feedAccelSample(mag_g, speed_kmh);
            g_jump_detector.feedAccelSample(mag_g, speed_kmh);
            g_bike_alarm.feedAccel(ax, ay, az);
        }
    }

    g_crash_alert.update();
}

} // namespace esperdu
