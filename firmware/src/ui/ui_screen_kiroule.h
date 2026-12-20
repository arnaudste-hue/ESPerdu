#pragma once

#include <lvgl.h>
#include "../core/telemetry.h"
#include "ui_status_bar.h"

namespace esperdu::ui {

/**
 * @brief Jalon 03 Screen: Race Ghost / Enduro Spéciale + Kiroule Group Radar (Parking Join 10s).
 */
class ScreenKiroule {
public:
    lv_obj_t* create();
    void update(const TelemetrySnapshot& snap);

private:
    lv_obj_t* scr_ = nullptr;
    StatusBar status_bar_{};

    lv_obj_t* lbl_delta_ = nullptr;
    lv_obj_t* lbl_seg_time_ = nullptr;
    lv_obj_t* lbl_race_btn_ = nullptr;

    lv_obj_t* lbl_group_ = nullptr;
    lv_obj_t* lbl_peers_ = nullptr;
    lv_obj_t* lbl_join_btn_ = nullptr;
};

} // namespace esperdu::ui
