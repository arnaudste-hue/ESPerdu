#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <lvgl.h>

namespace esperdu {

enum class TouchChip : uint8_t {
    NONE = 0,
    FT6336,
    CST816S,
    CST9217,
    CST226SE
};

class TouchDriver {
public:
    bool init();
    void setLocked(bool locked);
    bool isLocked() const { return locked_; }
    bool read(int16_t& x, int16_t& y);
    void lvglReadCb(lv_indev_drv_t* drv, lv_indev_data_t* data);

private:
    bool probeAddr(uint8_t addr);
    bool readFT6336(int16_t& x, int16_t& y);
    bool readCST816(int16_t& x, int16_t& y);
    bool readCST9217(int16_t& x, int16_t& y);
    bool readCST226SE(int16_t& x, int16_t& y);

    TouchChip chip_ = TouchChip::NONE;
    bool locked_ = false;
    int16_t last_x_ = 0;
    int16_t last_y_ = 0;
};

extern TouchDriver g_touch;

} // namespace esperdu
