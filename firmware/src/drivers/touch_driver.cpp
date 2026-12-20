#include "touch_driver.h"
#include <Arduino.h>
#include <Wire.h>
#include "boards/board_config.h"
#include "../core/telemetry.h"
#include "../core/power_manager.h"

namespace esperdu {

TouchDriver g_touch;

bool TouchDriver::probeAddr(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;
}

bool TouchDriver::init() {
    if (PIN_TOUCH_RST >= 0) {
        pinMode(PIN_TOUCH_RST, OUTPUT);
        digitalWrite(PIN_TOUCH_RST, LOW);
        delay(10);
        digitalWrite(PIN_TOUCH_RST, HIGH);
        delay(50);
    }
    if (PIN_TOUCH_INT >= 0) {
        pinMode(PIN_TOUCH_INT, INPUT_PULLUP);
    }

#if defined(DISPLAY_IS_ROUND) && DISPLAY_IS_ROUND
    if (probeAddr(TOUCH_I2C_ADDR_CST9217)) {
        chip_ = TouchChip::CST9217;
        Serial.println("[TOUCH] Detected CST9217 (0x5A)");
        return true;
    }
#elif defined(BOARD_LILYGO_T4_S3) && BOARD_LILYGO_T4_S3
    if (probeAddr(TOUCH_I2C_ADDR_CST226SE)) {
        chip_ = TouchChip::CST226SE;
        Serial.println("[TOUCH] Detected CST226SE (0x5A)");
        return true;
    }
#else
    if (probeAddr(TOUCH_I2C_ADDR_FT6336)) {
        chip_ = TouchChip::FT6336;
        Serial.println("[TOUCH] Detected FT6336 (0x38)");
        return true;
    }
    if (probeAddr(TOUCH_I2C_ADDR_CST816)) {
        chip_ = TouchChip::CST816S;
        Serial.println("[TOUCH] Detected CST816S (0x15)");
        return true;
    }
#endif

    Serial.println("[TOUCH] No capacitive touch controller found (buttons-only fallback)");
    return false;
}

void TouchDriver::setLocked(bool locked) {
    locked_ = locked;
    g_telemetry.update([locked](TelemetrySnapshot& t) {
        t.touch_locked = locked;
    });

#if !defined(DISPLAY_IS_ROUND) && !defined(BOARD_LILYGO_T4_S3)
    // Optional hardware sleep on CST816S during Rain-Lock (-12 mA)
    if (chip_ == TouchChip::CST816S) {
        Wire.beginTransmission(TOUCH_I2C_ADDR_CST816);
        Wire.write(0xE5);
        Wire.write(locked ? 0x03 : 0x00);
        Wire.endTransmission();
    }
#endif
}

bool TouchDriver::readFT6336(int16_t& x, int16_t& y) {
#if !defined(DISPLAY_IS_ROUND) && !defined(BOARD_LILYGO_T4_S3)
    Wire.beginTransmission(TOUCH_I2C_ADDR_FT6336);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(TOUCH_I2C_ADDR_FT6336), static_cast<uint8_t>(5)) != 5) return false;

    const uint8_t touches = Wire.read() & 0x0F;
    const uint8_t xh = Wire.read();
    const uint8_t xl = Wire.read();
    const uint8_t yh = Wire.read();
    const uint8_t yl = Wire.read();
    if (touches == 0 || touches > 2) return false;

    x = ((xh & 0x0F) << 8) | xl;
    y = ((yh & 0x0F) << 8) | yl;
    return true;
#else
    (void)x; (void)y;
    return false;
#endif
}

bool TouchDriver::readCST816(int16_t& x, int16_t& y) {
#if !defined(DISPLAY_IS_ROUND) && !defined(BOARD_LILYGO_T4_S3)
    Wire.beginTransmission(TOUCH_I2C_ADDR_CST816);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(TOUCH_I2C_ADDR_CST816), static_cast<uint8_t>(5)) != 5) return false;

    const uint8_t points = Wire.read();
    const uint8_t xh = Wire.read();
    const uint8_t xl = Wire.read();
    const uint8_t yh = Wire.read();
    const uint8_t yl = Wire.read();
    if (points == 0) return false;

    x = ((xh & 0x0F) << 8) | xl;
    y = ((yh & 0x0F) << 8) | yl;
    return true;
#else
    (void)x; (void)y;
    return false;
#endif
}

bool TouchDriver::readCST9217(int16_t& x, int16_t& y) {
#if defined(DISPLAY_IS_ROUND) && DISPLAY_IS_ROUND
    Wire.beginTransmission(TOUCH_I2C_ADDR_CST9217);
    Wire.write(0xD0);
    Wire.write(0x00);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(TOUCH_I2C_ADDR_CST9217), static_cast<uint8_t>(7)) != 7) return false;

    uint8_t buf[7];
    for (int i = 0; i < 7; ++i) buf[i] = Wire.read();
    const uint8_t finger = buf[5] & 0x7F;
    if (finger == 0) return false;

    x = (static_cast<int16_t>(buf[1]) << 4) | ((buf[3] >> 4) & 0x0F);
    y = (static_cast<int16_t>(buf[2]) << 4) | (buf[3] & 0x0F);
    return true;
#else
    (void)x; (void)y;
    return false;
#endif
}

bool TouchDriver::readCST226SE(int16_t& x, int16_t& y) {
#if defined(BOARD_LILYGO_T4_S3) && BOARD_LILYGO_T4_S3
    Wire.beginTransmission(TOUCH_I2C_ADDR_CST226SE);
    Wire.write(0xD0);
    Wire.write(0x00);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(TOUCH_I2C_ADDR_CST226SE), static_cast<uint8_t>(7)) != 7) return false;

    uint8_t buf[7];
    for (int i = 0; i < 7; ++i) buf[i] = Wire.read();

    // Send ACK (0xD000AB) so CST226SE clears touch status
    Wire.beginTransmission(TOUCH_I2C_ADDR_CST226SE);
    Wire.write(0xD0);
    Wire.write(0x00);
    Wire.write(0xAB);
    Wire.endTransmission();

    const uint8_t status = buf[0] & 0x0F;
    const uint8_t fingers = buf[5] & 0x7F;
    if (fingers == 0 || fingers > 5 || status != 0x06) return false;

    x = (static_cast<int16_t>(buf[1]) << 4) | ((buf[3] >> 4) & 0x0F);
    y = (static_cast<int16_t>(buf[2]) << 4) | (buf[3] & 0x0F);
    return true;
#else
    (void)x; (void)y;
    return false;
#endif
}

bool TouchDriver::read(int16_t& x, int16_t& y) {
    if (locked_ || chip_ == TouchChip::NONE) return false;

    bool pressed = false;
    switch (chip_) {
        case TouchChip::FT6336:   pressed = readFT6336(x, y); break;
        case TouchChip::CST816S:  pressed = readCST816(x, y); break;
        case TouchChip::CST9217:  pressed = readCST9217(x, y); break;
        case TouchChip::CST226SE: pressed = readCST226SE(x, y); break;
        default: break;
    }
    if (!pressed) return false;

#if defined(DISPLAY_ROTATION_180) && DISPLAY_ROTATION_180
    x = DISPLAY_WIDTH - 1 - x;
    y = DISPLAY_HEIGHT - 1 - y;
#endif
    x = constrain(x, 0, DISPLAY_WIDTH - 1);
    y = constrain(y, 0, DISPLAY_HEIGHT - 1);
    return true;
}

void TouchDriver::lvglReadCb(lv_indev_drv_t* /*drv*/, lv_indev_data_t* data) {
    int16_t x = 0, y = 0;
    if (read(x, y)) {
        last_x_ = x;
        last_y_ = y;
        data->state = LV_INDEV_STATE_PR;
        g_power.notifyUserActivity();
    } else {
        data->state = LV_INDEV_STATE_REL;
    }
    data->point.x = last_x_;
    data->point.y = last_y_;
}

} // namespace esperdu
