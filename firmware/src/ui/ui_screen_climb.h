#pragma once

#include <lvgl.h>
#include "../core/telemetry.h"
#include "../navigation/climb_pro.h"
#include "ui_status_bar.h"

namespace esperdu::ui {

// Slope-to-color mapping: <4% green, 4-7% yellow, 7-10% orange, >=10% red
lv_color_t climbGradeToColor(float gradePct);

/**
 * @brief Compact AMOLED ClimbPro overlay banner (embeddable on ScreenMap or any screen).
 *        Displays "Côte X/Y", 24 slope-colored profile bars, remaining distance,
 *        remaining D+, remaining average grade, and progress percentage.
 */
class ClimbProBanner {
public:
    lv_obj_t* create(lv_obj_t* parent, int x, int y, int w, int h = 92);
    void update(const ClimbLiveState& state);
    void setVisible(bool visible);
    bool isVisible() const;
    lv_obj_t* root() const { return root_; }

private:
    lv_obj_t* root_ = nullptr;
    lv_obj_t* lbl_title_ = nullptr;
    lv_obj_t* lbl_grade_ = nullptr;
    lv_obj_t* lbl_progress_ = nullptr;
    lv_obj_t* lbl_metrics_ = nullptr;
    lv_obj_t* bars_container_ = nullptr;
    lv_obj_t* bars_[CLIMB_PRO_PROFILE_BINS] = {};
    int bars_area_h_ = 36;
};

/**
 * @brief Standalone full-screen ClimbPro view (pure black AMOLED, 450x600).
 */
class ScreenClimb {
public:
    lv_obj_t* create();
    void update(const TelemetrySnapshot& snap);

private:
    lv_obj_t* scr_ = nullptr;
    StatusBar status_bar_{};
    ClimbProBanner banner_{};
    lv_obj_t* lbl_header_ = nullptr;
    lv_obj_t* lbl_dist_val_ = nullptr;
    lv_obj_t* lbl_gain_val_ = nullptr;
    lv_obj_t* lbl_grade_val_ = nullptr;
    lv_obj_t* lbl_max_val_ = nullptr;
    lv_obj_t* bar_progress_ = nullptr;
    lv_obj_t* lbl_next_info_ = nullptr;
};

} // namespace esperdu::ui
