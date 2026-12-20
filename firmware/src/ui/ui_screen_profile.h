#pragma once

#include <lvgl.h>
#include "../core/telemetry.h"
#include "ui_status_bar.h"

namespace esperdu::ui {

class ScreenProfile {
public:
    lv_obj_t* create();
    void update(const TelemetrySnapshot& snap);

private:
    lv_obj_t* scr_ = nullptr;
    StatusBar status_bar_{};

    lv_obj_t* lbl_grade_ = nullptr;
    lv_obj_t* lbl_rem_dplus_ = nullptr;
    lv_obj_t* lbl_pos_alt_ = nullptr;
    lv_obj_t* chart_ = nullptr;
    lv_chart_series_t* ser_done_ = nullptr;
    lv_chart_series_t* ser_rem_ = nullptr;

    lv_obj_t* lbl_lock_val_ = nullptr;
    lv_obj_t* lbl_hr_val_ = nullptr;
    lv_obj_t* lbl_hr_badge_ = nullptr;
    lv_obj_t* lbl_eb_val_ = nullptr;
    lv_obj_t* lbl_eb_badge_ = nullptr;
    lv_obj_t* lbl_gpx_val_ = nullptr;

    int last_split_idx_ = -1;
    size_t last_gpx_pts_ = 0;
};

} // namespace esperdu::ui
