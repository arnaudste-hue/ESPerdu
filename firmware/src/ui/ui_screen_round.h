#pragma once

#include <lvgl.h>
#include "../core/telemetry.h"

namespace esperdu::ui {

/**
 * @brief Native circular AMOLED 466x466 cockpit UI for Version D (Top-Cap Round).
 */
class ScreenRound {
public:
    lv_obj_t* create();
    void update(const TelemetrySnapshot& snap);
    void cycleSubMode();

private:
    lv_obj_t* scr_ = nullptr;
    lv_obj_t* arc_outer_ = nullptr;
    lv_obj_t* lbl_clock_ = nullptr;
    lv_obj_t* lbl_speed_ = nullptr;
    lv_obj_t* lbl_unit_ = nullptr;
    lv_obj_t* lbl_left_ = nullptr;
    lv_obj_t* lbl_right_ = nullptr;
    lv_obj_t* lbl_bottom_ = nullptr;
    uint8_t sub_mode_ = 0; // 0=Speed+VAE, 1=Climb/D+, 2=Compass/GPX
};

} // namespace esperdu::ui
