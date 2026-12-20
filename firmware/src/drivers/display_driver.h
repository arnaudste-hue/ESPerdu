#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <lvgl.h>

namespace esperdu {

class DisplayDriver {
public:
    bool init();
    void setBrightness(uint8_t level);
    void setSleep(bool sleep);
    void flush(const lv_area_t* area, lv_color_t* color_p);
    static void rounderCb(lv_disp_drv_t* disp_drv, lv_area_t* area);

    uint16_t width() const;
    uint16_t height() const;

private:
    void sendCmd(uint8_t cmd, const uint8_t* data = nullptr, size_t len = 0);
    void setWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
    void initPanelSequence();

    bool initialized_ = false;
};

extern DisplayDriver g_display;

} // namespace esperdu
