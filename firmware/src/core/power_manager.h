#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "telemetry.h"

namespace esperdu {

class PowerManager {
public:
    void init();
    void update();

    void setPeripheralPower(bool enabled);
    void setBrightness(uint8_t level);
    uint8_t getBrightness() const { return current_brightness_; }

    void setPowerProfile(PowerProfile profile);
    void notifyUserActivity();
    void wakeDisplay();
    void sleepDisplay();
    bool isDisplaySleeping() const { return display_sleeping_; }

    void enterDeepSleep();
    void setCpuBurst(bool high_perf);

private:
    uint8_t current_brightness_ = 215;
    uint32_t last_activity_ms_ = 0;
    bool display_sleeping_ = false;
    bool display_dimmed_ = false;
    bool high_perf_ = true;
};

extern PowerManager g_power;

} // namespace esperdu
