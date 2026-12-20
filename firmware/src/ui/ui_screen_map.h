#pragma once

#include <lvgl.h>
#include "../core/telemetry.h"
#include "ui_status_bar.h"

namespace esperdu::ui {

class ScreenMap {
public:
    lv_obj_t* create();
    void update(const TelemetrySnapshot& snap);
    void zoomIn();
    void zoomOut();
    uint8_t zoom() const { return zoom_; }

private:
    lv_obj_t* scr_ = nullptr;
    StatusBar status_bar_{};

    lv_obj_t* canvas_ = nullptr;
    uint16_t* map_fb_ = nullptr;
    uint16_t map_w_ = 450;
    uint16_t map_h_ = 416;
    uint8_t zoom_ = 15;

    lv_obj_t* lbl_scale_ = nullptr;
    lv_obj_t* tbt_banner_ = nullptr;
    lv_obj_t* lbl_tbt_ = nullptr;
    lv_obj_t* lbl_speed_ = nullptr;
    lv_obj_t* lbl_hr_ = nullptr;
    lv_obj_t* lbl_ebike_pct_ = nullptr;
    lv_obj_t* lbl_ebike_mode_ = nullptr;
    lv_obj_t* bar_ebike_ = nullptr;

    // Dirty-check cache to skip redundant 187k-pixel map redraws when stationary
    double last_lat_ = 0.0;
    double last_lon_ = 0.0;
    float last_heading_ = -999.0f;
    uint8_t last_zoom_ = 0;
    uint8_t last_peers_ = 255;
    bool map_dirty_ = true;
};

} // namespace esperdu::ui
