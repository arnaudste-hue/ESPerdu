#include "battery_driver.h"
#include <Arduino.h>
#include <Wire.h>
#include "boards/board_config.h"
#include "../core/telemetry.h"
#include "../core/demo_simulator.h"

#if defined(HAS_PMIC_SY6970) && HAS_PMIC_SY6970
    #define XPOWERS_CHIP_SY6970
    #include <XPowersLib.h>
    static XPowersPPM s_sy6970;
#endif

namespace esperdu {

BatteryDriver g_battery;

bool BatteryDriver::probeAxp2101() {
#if defined(I2C_ADDR_AXP2101)
    Wire.beginTransmission(I2C_ADDR_AXP2101);
    if (Wire.endTransmission() != 0) return false;
    // Enable battery voltage ADC channel (reg 0x30 bit 0)
    Wire.beginTransmission(I2C_ADDR_AXP2101);
    Wire.write(0x30);
    Wire.write(0x01);
    Wire.endTransmission();
    Serial.println("[BAT] AXP2101 PMIC detected (0x34)");
    return true;
#else
    return false;
#endif
}

bool BatteryDriver::readAxp2101(uint16_t& mv, uint8_t& pct, bool& charging) {
#if defined(I2C_ADDR_AXP2101)
    // Status register 0x00 (bit 5 = VBUS good)
    Wire.beginTransmission(I2C_ADDR_AXP2101);
    Wire.write(0x00);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(I2C_ADDR_AXP2101), static_cast<uint8_t>(1)) != 1) return false;
    const uint8_t st0 = Wire.read();
    charging = (st0 & 0x20) != 0;

    // Battery voltage (0x34 high 6 bits, 0x35 low 8 bits -> 1 mV/LSB)
    Wire.beginTransmission(I2C_ADDR_AXP2101);
    Wire.write(0x34);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(I2C_ADDR_AXP2101), static_cast<uint8_t>(2)) != 2) return false;
    const uint8_t vh = Wire.read() & 0x3F;
    const uint8_t vl = Wire.read();
    mv = static_cast<uint16_t>((vh << 8) | vl);

    // Hardware fuel gauge SOC% (0xA4)
    Wire.beginTransmission(I2C_ADDR_AXP2101);
    Wire.write(0xA4);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(I2C_ADDR_AXP2101), static_cast<uint8_t>(1)) != 1) return false;
    pct = Wire.read();
    if (pct > 100) pct = lipoVoltageToPercent(mv);
    return true;
#else
    (void)mv; (void)pct; (void)charging;
    return false;
#endif
}

bool BatteryDriver::probeSy6970() {
#if defined(HAS_PMIC_SY6970) && HAS_PMIC_SY6970
    if (!s_sy6970.init(Wire, PIN_I2C_SDA, PIN_I2C_SCL, SY6970_SLAVE_ADDRESS)) {
        Serial.println("[BAT] SY6970 PMIC not detected (0x6A)");
        return false;
    }
    // CRITICAL: Disable SY6970 internal watchdog to prevent unexpected reset/cutoff
    s_sy6970.disableWatchdog();
    s_sy6970.disableOTG();
    s_sy6970.enableMeasure();
    Serial.println("[BAT] SY6970 PMIC detected (0x6A, watchdog disabled)");
    return true;
#else
    return false;
#endif
}

bool BatteryDriver::readSy6970(uint16_t& mv, uint8_t& pct, bool& charging) {
#if defined(HAS_PMIC_SY6970) && HAS_PMIC_SY6970
    const uint16_t raw_mv = s_sy6970.getBattVoltage();
    if (raw_mv < 2500 || raw_mv > 4500) {
        return false;
    }
    mv = raw_mv;
    pct = lipoVoltageToPercent(mv);
    charging = s_sy6970.isCharging() || s_sy6970.isVbusIn();
    return true;
#else
    (void)mv; (void)pct; (void)charging;
    return false;
#endif
}

void BatteryDriver::enterShippingMode() {
#if defined(HAS_PMIC_SY6970) && HAS_PMIC_SY6970
    if (!sy6970_ok_) return;
    Serial.println("[BAT] Entering SY6970 Shipping Mode (BATFET OFF, <5 uA — USB-C required to wake)");
    delay(50);
    s_sy6970.shutdown();
#endif
}

void BatteryDriver::init() {
    axp_ok_ = probeAxp2101();
    sy6970_ok_ = probeSy6970();
    if (!axp_ok_ && !sy6970_ok_ && PIN_BAT_ADC >= 0) {
        analogReadResolution(12);
        analogSetPinAttenuation(PIN_BAT_ADC, ADC_11db);
    }
    last_read_ms_ = 0;
}

void BatteryDriver::update() {
    if (g_demo.isEnabled()) return;

    const uint32_t now = millis();
    if (last_read_ms_ != 0 && (now - last_read_ms_) < 5000) return;

    uint16_t mv = 4000;
    uint8_t pct = 80;
    bool charging = false;

    if (axp_ok_) {
        if (!readAxp2101(mv, pct, charging)) return;
    } else if (sy6970_ok_) {
        if (!readSy6970(mv, pct, charging)) return;
    } else if (PIN_BAT_ADC >= 0) {
        uint32_t sum_mv = 0;
        for (int i = 0; i < 8; ++i) {
            sum_mv += analogReadMilliVolts(PIN_BAT_ADC);
        }
        const float raw_mv = (sum_mv / 8.0f) * BAT_ADC_DIVIDER_RATIO;
        filtered_mv_ = (last_read_ms_ == 0) ? raw_mv : (filtered_mv_ * 0.8f + raw_mv * 0.2f);
        mv = static_cast<uint16_t>(filtered_mv_ + 0.5f);
        pct = lipoVoltageToPercent(mv);
        charging = (mv > 4220);
    } else {
        return;
    }

    last_read_ms_ = now;
    g_telemetry.update([mv, pct, charging](TelemetrySnapshot& t) {
        t.battery_mv = mv;
        t.battery_pct = pct;
        t.usb_charging = charging;
    });
}

} // namespace esperdu
