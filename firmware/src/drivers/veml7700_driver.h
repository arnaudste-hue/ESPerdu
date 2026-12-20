#pragma once

#include <stdint.h>
#include <stdbool.h>

namespace esperdu {

// Pure ambient-lux to AMOLED brightness mapper (40..255, host-testable)
uint8_t luxToAmoledBrightness(float lux);

/**
 * @brief VEML7700 I2C Ambient Light Sensor (0x10) for Auto-Lux AMOLED control.
 */
class Veml7700Driver {
public:
    bool init();
    void update();
    bool isAvailable() const { return ok_; }
    float lastLux() const { return last_lux_; }

private:
    bool writeReg16(uint8_t reg, uint16_t val);
    bool readReg16(uint8_t reg, uint16_t& val);

    bool ok_ = false;
    float last_lux_ = 500.0f;
    uint32_t last_read_ms_ = 0;
};

extern Veml7700Driver g_veml7700;

} // namespace esperdu
