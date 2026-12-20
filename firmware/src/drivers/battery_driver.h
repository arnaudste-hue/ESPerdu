#pragma once

#include <stdint.h>
#include <stdbool.h>

namespace esperdu {

class BatteryDriver {
public:
    void init();
    void update();
    bool hasPmic() const { return axp_ok_; }

private:
    bool probeAxp2101();
    bool readAxp2101(uint16_t& mv, uint8_t& pct, bool& charging);

    bool axp_ok_ = false;
    uint32_t last_read_ms_ = 0;
    float filtered_mv_ = 4000.0f;
};

extern BatteryDriver g_battery;

} // namespace esperdu
