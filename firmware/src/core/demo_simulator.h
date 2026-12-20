#pragma once

#include <stdint.h>
#include <stdbool.h>

namespace esperdu {

class DemoSimulator {
public:
    void init(bool enabled);
    void setEnabled(bool enabled);
    bool isEnabled() const { return enabled_; }
    void update();

private:
    bool enabled_ = false;
    uint32_t last_tick_ms_ = 0;
    float track_phase_ = 0.0f; // 0..1 along synthetic loop
    float sim_dist_m_ = 18400.0f;
    float sim_dplus_m_ = 420.0f;
    uint32_t sim_elapsed_s_ = 4350; // 01:12:30 (matches UI2 mockup!)
    float sim_ebike_batt_ = 74.0f;
    float sim_hr_ = 152.0f;
};

extern DemoSimulator g_demo;

} // namespace esperdu
