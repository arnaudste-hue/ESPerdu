#pragma once

#include <lvgl.h>
#include "../core/telemetry.h"

namespace esperdu::ui {

class StatusBar {
public:
    void create(lv_obj_t* parent);
    void update(const TelemetrySnapshot& snap);

private:
    lv_obj_t* bar_ = nullptr;
    lv_obj_t* lbl_left_ = nullptr;
    lv_obj_t* lbl_clock_ = nullptr;
    lv_obj_t* lbl_batt_ = nullptr;
    uint32_t last_state_hash_ = 0xFFFFFFFF;
};

} // namespace esperdu::ui
