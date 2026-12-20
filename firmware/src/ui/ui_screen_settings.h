#pragma once

#include <lvgl.h>
#include "../core/telemetry.h"
#include "ui_status_bar.h"

namespace esperdu::ui {

class ScreenSettings {
public:
    using RideEndCallback = void (*)();

    lv_obj_t* create();
    void update(const TelemetrySnapshot& snap);

    void setOnRequestRideEnd(RideEndCallback cb) { on_request_ride_end_ = cb; }

private:
    static void onRideEndClick(lv_event_t* e);

    lv_obj_t* scr_ = nullptr;
    StatusBar status_bar_{};
    RideEndCallback on_request_ride_end_ = nullptr;

    lv_obj_t* lbl_bike_ = nullptr;
    lv_obj_t* lbl_bike_memo_ = nullptr;
    lv_obj_t* lbl_activity_prof_ = nullptr;
    lv_obj_t* lbl_return_mode_ = nullptr;
    lv_obj_t* lbl_autolap_ = nullptr;
    lv_obj_t* lbl_hydration_ = nullptr;
    lv_obj_t* lbl_fit_export_ = nullptr;
    lv_obj_t* lbl_alt_calib_ = nullptr;
    lv_obj_t* lbl_alarm_btn_ = nullptr;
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
