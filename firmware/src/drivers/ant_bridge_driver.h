#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

namespace esperdu {

/**
 * @brief UART Bridge to nRF52840 ANT+ LEV / HR daughterboard (Version C Ultra-Raid).
 *
 * Line-oriented ASCII protocol at 115200 baud:
 *   $ANTLEV,<batt_pct>,<mode_0_4>,<range_km>,<cadence_rpm>,<power_w>*
 *   $ANTHR,<bpm>*
 */
class AntBridgeDriver {
public:
    bool init();
    void update();
    bool parseLine(const char* line);

private:
    bool ok_ = false;
    char rx_buf_[96] = {};
    size_t rx_idx_ = 0;
};

extern AntBridgeDriver g_ant_bridge;

} // namespace esperdu
