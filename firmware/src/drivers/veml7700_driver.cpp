#include "veml7700_driver.h"
#include <math.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <Wire.h>
#include "boards/board_config.h"
#include "../core/config_manager.h"
#include "../core/power_manager.h"
#endif

namespace esperdu {

uint8_t luxToAmoledBrightness(float lux) {
    if (lux <= 5.0f) return 75;        // Night / tunnel
    if (lux >= 25000.0f) return 255;   // Direct summer sunlight (800 nits max)
    // Logarithmic human-eye response between 5 lux and 25,000 lux
    const float norm = (log10f(lux) - log10f(5.0f)) / (log10f(25000.0f) - log10f(5.0f));
    int b = static_cast<int>(75.0f + norm * 180.0f + 0.5f);
    if (b < 75) b = 75;
    if (b > 255) b = 255;
    return static_cast<uint8_t>(b);
}

#ifdef ARDUINO

Veml7700Driver g_veml7700;

bool Veml7700Driver::writeReg16(uint8_t reg, uint16_t val) {
    Wire.beginTransmission(I2C_ADDR_VEML7700);
    Wire.write(reg);
    Wire.write(static_cast<uint8_t>(val & 0xFF));
    Wire.write(static_cast<uint8_t>((val >> 8) & 0xFF));
    return Wire.endTransmission() == 0;
}

bool Veml7700Driver::readReg16(uint8_t reg, uint16_t& val) {
    Wire.beginTransmission(I2C_ADDR_VEML7700);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(I2C_ADDR_VEML7700), static_cast<uint8_t>(2)) != 2) {
        return false;
    }
    const uint8_t lo = Wire.read();
    const uint8_t hi = Wire.read();
    val = static_cast<uint16_t>(lo | (hi << 8));
    return true;
}

bool Veml7700Driver::init() {
    // ALS_CONF_0 (0x00): Gain = 1/8x (bits 12:11 = 10 -> 0x1000) for bright sunlight,
    // IT = 100ms (bits 9:6 = 0000), power on (bit 0 = 0)
    if (!writeReg16(0x00, 0x1000)) {
        ok_ = false;
        return false;
    }
    ok_ = true;
    Serial.println("[LUX] VEML7700 initialized (Auto-Lux OLED enabled)");
    return true;
}

void Veml7700Driver::update() {
    if (!ok_ || !g_config.get().auto_brightness || g_power.isDisplaySleeping()) return;
    const uint32_t now = millis();
    if (now - last_read_ms_ < 1500) return;
    last_read_ms_ = now;

    uint16_t raw = 0;
    if (!readReg16(0x04, raw)) return;

    // Resolution at Gain 1/8, IT 100ms is 0.4608 lux/count
    const float lux = static_cast<float>(raw) * 0.4608f;
    last_lux_ = last_lux_ * 0.7f + lux * 0.3f;

    const uint8_t target = luxToAmoledBrightness(last_lux_);
    const int diff = static_cast<int>(target) - static_cast<int>(g_power.getBrightness());
    if (diff > 8 || diff < -8) {
        g_power.setBrightness(target);
    }
}

#endif // ARDUINO

} // namespace esperdu
