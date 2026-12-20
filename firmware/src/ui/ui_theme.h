#pragma once

#include <lvgl.h>

namespace esperdu::ui {

// AMOLED pure-black high-contrast palette (matches UI2/UI3/UI4 mockups)
constexpr uint32_t kColBlack       = 0x000000;
constexpr uint32_t kColCardBg      = 0x111418;
constexpr uint32_t kColCardBorder  = 0x22272E;
constexpr uint32_t kColDivider     = 0x1F242B;
constexpr uint32_t kColTextMain    = 0xFFFFFF;
constexpr uint32_t kColTextMuted   = 0x8E96A0;
constexpr uint32_t kColNeonGreen   = 0x22FF55;
constexpr uint32_t kColGreenOk     = 0x32D74B;
constexpr uint32_t kColCyan        = 0x00E5FF;
constexpr uint32_t kColRed         = 0xFF3B30;
constexpr uint32_t kColOrange      = 0xFF9500;
constexpr uint32_t kColYellow      = 0xFFD60A;
constexpr uint32_t kColBlue        = 0x2B95FF;

inline lv_color_t col(uint32_t hex) {
    return lv_color_hex(hex);
}

inline void styleDarkCard(lv_obj_t* obj, int radius = 14) {
    lv_obj_set_style_bg_color(obj, col(kColCardBg), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(obj, col(kColCardBorder), 0);
    lv_obj_set_style_border_width(obj, 1, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_pad_all(obj, 10, 0);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

} // namespace esperdu::ui
