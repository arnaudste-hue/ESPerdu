#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <TinyGPSPlus.h>

namespace esperdu {

class GnssDriver {
public:
    bool init();
    void update();
    void setUpdateRateHz(uint8_t hz);

private:
    void sendUbx(uint8_t cls, uint8_t id, const uint8_t* payload, uint16_t len);
    void configureM10(uint8_t rate_hz);

    TinyGPSPlus gps_{};
    bool initialized_ = false;
    bool had_fix_ = false;
    double last_lat_ = 0.0;
    double last_lon_ = 0.0;
    bool has_last_pos_ = false;
    uint32_t last_publish_ms_ = 0;
};

extern GnssDriver g_gnss;

} // namespace esperdu
