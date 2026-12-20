#pragma once

#include <lvgl.h>
#include "../core/telemetry.h"
#include "ui_status_bar.h"

namespace esperdu::ui {

class ScreenTelemetry {
public:
    lv_obj_t* create();
    void update(const TelemetrySnapshot& snap);

private:
    lv_obj_t* scr_ = nullptr;
    StatusBar status_bar_{};

    lv_obj_t* lbl_speed_ = nullptr;
    lv_obj_t* lbl_hr_ = nullptr;
    lv_obj_t* lbl_hr_zone_ = nullptr;
    lv_obj_t* zone_segs_[5] = {};

    lv_obj_t* lbl_ebike_pct_ = nullptr;
    lv_obj_t* bar_ebike_ = nullptr;
    lv_obj_t* pill_mode_ = nullptr;
    lv_obj_t* lbl_mode_ = nullptr;
    lv_obj_t* lbl_range_ = nullptr;

    lv_obj_t* lbl_dplus_ = nullptr;
    lv_obj_t* lbl_cadence_ = nullptr;
    lv_obj_t* lbl_distance_ = nullptr;

    lv_obj_t* lbl_rec_ = nullptr;
    lv_obj_t* lbl_timer_ = nullptr;
};

} // namespace esperdu::ui
