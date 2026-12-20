#include "ui_status_bar.h"
#include <stdio.h>
#include "ui_theme.h"
#include "boards/board_config.h"

namespace esperdu::ui {

void StatusBar::create(lv_obj_t* parent) {
    bar_ = lv_obj_create(parent);
    lv_obj_set_size(bar_, DISPLAY_WIDTH, 42);
    lv_obj_set_pos(bar_, 0, 0);
    lv_obj_set_style_bg_color(bar_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(bar_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bar_, 1, 0);
    lv_obj_set_style_border_side(bar_, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(bar_, col(kColDivider), 0);
    lv_obj_set_style_radius(bar_, 0, 0);
    lv_obj_set_style_pad_hor(bar_, 14, 0);
    lv_obj_set_style_pad_ver(bar_, 0, 0);
    lv_obj_clear_flag(bar_, LV_OBJ_FLAG_SCROLLABLE);

    lbl_left_ = lv_label_create(bar_);
    lv_obj_set_style_text_font(lbl_left_, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_left_, col(kColTextMuted), 0);
    lv_obj_align(lbl_left_, LV_ALIGN_LEFT_MID, 0, 0);

    lbl_clock_ = lv_label_create(bar_);
    lv_obj_set_style_text_font(lbl_clock_, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(lbl_clock_, col(kColTextMain), 0);
    lv_obj_align(lbl_clock_, LV_ALIGN_CENTER, 0, 0);

    lbl_batt_ = lv_label_create(bar_);
    lv_obj_set_style_text_font(lbl_batt_, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_batt_, col(kColGreenOk), 0);
    lv_obj_align(lbl_batt_, LV_ALIGN_RIGHT_MID, 0, 0);
}

void StatusBar::update(const TelemetrySnapshot& snap) {
    if (!bar_) return;

    // Skip redundant LVGL redraws when status bar content is unchanged
    const uint32_t state_hash =
        (static_cast<uint32_t>(snap.hour) << 24) |
        (static_cast<uint32_t>(snap.minute) << 16) |
        (static_cast<uint32_t>(snap.battery_pct) << 8) |
        (snap.gnss_fix ? 1U : 0U) |
        ((snap.hr_connected || snap.ebike_connected) ? 2U : 0U) |
        (snap.touch_locked ? 4U : 0U) |
        (snap.wifi_ap_active ? 8U : 0U) |
        (snap.usb_charging ? 16U : 0U) |
        ((snap.gnss_rate_hz >= 5) ? 32U : 0U);
    if (state_hash == last_state_hash_) return;
    last_state_hash_ = state_hash;

    char left[64];
    snprintf(left, sizeof(left), "%s %s%s %s%s",
             snap.gnss_fix ? LV_SYMBOL_GPS : "--",
             (snap.gnss_rate_hz >= 5) ? "5Hz " : "",
             (snap.hr_connected || snap.ebike_connected) ? LV_SYMBOL_BLUETOOTH : "",
             snap.touch_locked ? "[LOCK] " : "",
             snap.wifi_ap_active ? LV_SYMBOL_WIFI : "");
    lv_label_set_text(lbl_left_, left);
    lv_obj_set_style_text_color(lbl_left_,
        snap.gnss_fix ? col(kColCyan) : col(kColTextMuted), 0);

    char clk[16];
    snprintf(clk, sizeof(clk), "%02u:%02u", snap.hour, snap.minute);
    lv_label_set_text(lbl_clock_, clk);

    char bat[20];
    snprintf(bat, sizeof(bat), "%s %u%%",
             snap.usb_charging ? LV_SYMBOL_CHARGE : LV_SYMBOL_BATTERY_FULL,
             snap.battery_pct);
    lv_label_set_text(lbl_batt_, bat);

    uint32_t bat_col = kColGreenOk;
    if (snap.battery_pct <= 15) bat_col = kColRed;
    else if (snap.battery_pct <= 30) bat_col = kColOrange;
    lv_obj_set_style_text_color(lbl_batt_, col(bat_col), 0);
}

} // namespace esperdu::ui
