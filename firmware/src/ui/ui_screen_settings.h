#pragma once

#include <lvgl.h>
#include "../core/telemetry.h"
#include "ui_status_bar.h"

namespace esperdu::ui {

class ScreenSettings {
public:
    lv_obj_t* create();
    void update(const TelemetrySnapshot& snap);

private:
    lv_obj_t* scr_ = nullptr;
    StatusBar status_bar_{};

    lv_obj_t* lbl_bike_ = nullptr;
    lv_obj_t* lbl_bike_memo_ = nullptr;
    lv_obj_t* lbl_gpx_active_ = nullptr;
    lv_obj_t* lbl_wifi_ = nullptr;
    lv_obj_t* lbl_crash_ = nullptr;
    lv_obj_t* lbl_autopause_ = nullptr;
    lv_obj_t* lbl_buzzer_ = nullptr;
    lv_obj_t* lbl_prof_ = nullptr;
    lv_obj_t* lbl_demo_ = nullptr;
    lv_obj_t* slider_bright_ = nullptr;
    lv_obj_t* qr_panel_ = nullptr;
    lv_obj_t* qr_obj_ = nullptr;
};

} // namespace esperdu::ui
