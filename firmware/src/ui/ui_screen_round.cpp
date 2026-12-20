#include "ui_screen_round.h"
#include <stdio.h>
#include "ui_theme.h"
#include "boards/board_config.h"

namespace esperdu::ui {

lv_obj_t* ScreenRound::create() {
    scr_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr_, LV_OBJ_FLAG_SCROLLABLE);

    // Outer 360-degree AMOLED ring (e-Bike battery / HR intensity)
    arc_outer_ = lv_arc_create(scr_);
    lv_obj_set_size(arc_outer_, 446, 446);
    lv_obj_center(arc_outer_);
    lv_arc_set_rotation(arc_outer_, 135);
    lv_arc_set_bg_angles(arc_outer_, 0, 270);
    lv_arc_set_range(arc_outer_, 0, 100);
    lv_arc_set_value(arc_outer_, 75);
    lv_obj_remove_style(arc_outer_, nullptr, LV_PART_KNOB);
    lv_obj_clear_flag(arc_outer_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(arc_outer_, 12, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc_outer_, 12, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc_outer_, col(0x1E232A), LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc_outer_, col(kColNeonGreen), LV_PART_INDICATOR);

    // Top clock + GPS indicator
    lbl_clock_ = lv_label_create(scr_);
    lv_label_set_text(lbl_clock_, "10:42 · 87%");
    lv_obj_set_style_text_font(lbl_clock_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_clock_, col(kColTextMuted), 0);
    lv_obj_align(lbl_clock_, LV_ALIGN_TOP_MID, 0, 48);

    // Center huge speed
    lbl_speed_ = lv_label_create(scr_);
    lv_label_set_text(lbl_speed_, "0.0");
    lv_obj_set_style_text_font(lbl_speed_, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(lbl_speed_, col(kColTextMain), 0);
    lv_obj_set_style_transform_zoom(lbl_speed_, 380, 0);
    lv_obj_align(lbl_speed_, LV_ALIGN_CENTER, -24, -42);

    lbl_unit_ = lv_label_create(scr_);
    lv_label_set_text(lbl_unit_, "km/h");
    lv_obj_set_style_text_font(lbl_unit_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_unit_, col(kColCyan), 0);
    lv_obj_align(lbl_unit_, LV_ALIGN_CENTER, 0, 42);

    // Left / Right peripheral metrics
    lbl_left_ = lv_label_create(scr_);
    lv_label_set_text(lbl_left_, "152 bpm");
    lv_obj_set_style_text_font(lbl_left_, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(lbl_left_, col(kColRed), 0);
    lv_obj_align(lbl_left_, LV_ALIGN_BOTTOM_LEFT, 68, -110);

    lbl_right_ = lv_label_create(scr_);
    lv_label_set_text(lbl_right_, "74% TRAIL");
    lv_obj_set_style_text_font(lbl_right_, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(lbl_right_, col(kColNeonGreen), 0);
    lv_obj_align(lbl_right_, LV_ALIGN_BOTTOM_RIGHT, -68, -110);

    // Bottom pod (D+ / Grade / Distance)
    lbl_bottom_ = lv_label_create(scr_);
    lv_label_set_text(lbl_bottom_, "D+ 420m · +7.5%");
    lv_obj_set_style_text_font(lbl_bottom_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_bottom_, col(kColOrange), 0);
    lv_obj_align(lbl_bottom_, LV_ALIGN_BOTTOM_MID, 0, -54);

    return scr_;
}

void ScreenRound::cycleSubMode() {
    sub_mode_ = (sub_mode_ + 1) % 3;
}

void ScreenRound::update(const TelemetrySnapshot& snap) {
    if (!scr_) return;

    char buf[48];
    snprintf(buf, sizeof(buf), "%02u:%02u · %u%%", snap.hour, snap.minute, snap.battery_pct);
    lv_label_set_text(lbl_clock_, buf);

    if (sub_mode_ == 0) {
        snprintf(buf, sizeof(buf), "%.1f", snap.speed_kmh);
        lv_label_set_text(lbl_speed_, buf);
        lv_label_set_text(lbl_unit_, "km/h");
        lv_arc_set_value(arc_outer_, snap.ebike_connected ? snap.ebike_battery_pct : snap.battery_pct);
        lv_obj_set_style_arc_color(arc_outer_, col(kColNeonGreen), LV_PART_INDICATOR);
    } else if (sub_mode_ == 1) {
        snprintf(buf, sizeof(buf), "%+.1f%%", snap.grade_pct);
        lv_label_set_text(lbl_speed_, buf);
        snprintf(buf, sizeof(buf), "Alt %.0f m", snap.altitude_m);
        lv_label_set_text(lbl_unit_, buf);
        int g_val = static_cast<int>((snap.grade_pct + 15.0f) * 3.3f);
        if (g_val < 0) g_val = 0;
        if (g_val > 100) g_val = 100;
        lv_arc_set_value(arc_outer_, g_val);
        lv_obj_set_style_arc_color(arc_outer_, col(kColOrange), LV_PART_INDICATOR);
    } else {
        snprintf(buf, sizeof(buf), "%.0f°", snap.heading_deg);
        lv_label_set_text(lbl_speed_, buf);
        snprintf(buf, sizeof(buf), "Reste D+ %.0f m", snap.gpx_remaining_dplus_m);
        lv_label_set_text(lbl_unit_, buf);
        lv_arc_set_value(arc_outer_, static_cast<int>(snap.heading_deg * 100.0f / 360.0f));
        lv_obj_set_style_arc_color(arc_outer_, col(kColCyan), LV_PART_INDICATOR);
    }

    if (snap.hr_connected && snap.hr_bpm > 0) snprintf(buf, sizeof(buf), "%u bpm", snap.hr_bpm);
    else strcpy(buf, "-- bpm");
    lv_label_set_text(lbl_left_, buf);

    if (snap.ebike_connected) {
        snprintf(buf, sizeof(buf), "%u%% %s", snap.ebike_battery_pct, ebikeModeToString(snap.ebike_mode));
    } else {
        snprintf(buf, sizeof(buf), "%.1f km", snap.ride_distance_m / 1000.0f);
    }
    lv_label_set_text(lbl_right_, buf);

    snprintf(buf, sizeof(buf), "D+ %.0fm · %+.1f%%", snap.elev_gain_m, snap.grade_pct);
    lv_label_set_text(lbl_bottom_, buf);
}

} // namespace esperdu::ui
