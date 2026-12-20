#include "ui_screen_profile.h"
#include <stdio.h>
#include "ui_theme.h"
#include "boards/board_config.h"
#include "../drivers/touch_driver.h"
#include "../ble/ble_manager.h"
#include "../storage/gpx_parser.h"
#include "../storage/gpx_recorder.h"
#include "../core/buzzer.h"

namespace esperdu::ui {

static void onLockCardClick(lv_event_t*) {
    g_touch.setLocked(!g_touch.isLocked());
    g_buzzer.play(SoundPattern::LOCK_TOGGLE);
}

static void onBleScanClick(lv_event_t*) {
    g_ble.startScan(6);
    g_buzzer.play(SoundPattern::CLICK);
}

static void onRecToggleClick(lv_event_t*) {
    g_recorder.togglePause();
}

lv_obj_t* ScreenProfile::create() {
    scr_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr_, LV_OBJ_FLAG_SCROLLABLE);

    status_bar_.create(scr_);

    // --- Header: PENTE +X.X% | RESTE D+ XXX m (matching UI3.jpeg) ---
    lv_obj_t* t_grade = lv_label_create(scr_);
    lv_label_set_text(t_grade, "PENTE");
    lv_obj_set_style_text_font(t_grade, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(t_grade, col(kColOrange), 0);
    lv_obj_set_pos(t_grade, 18, 56);

    lbl_grade_ = lv_label_create(scr_);
    lv_label_set_text(lbl_grade_, "+0.0%");
    lv_obj_set_style_text_font(lbl_grade_, &lv_font_montserrat_36, 0);
    lv_obj_set_style_text_color(lbl_grade_, col(kColOrange), 0);
    lv_obj_set_pos(lbl_grade_, 18, 80);

    lv_obj_t* t_rem = lv_label_create(scr_);
    lv_label_set_text(t_rem, "RESTE D+");
    lv_obj_set_style_text_font(t_rem, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(t_rem, col(kColTextMuted), 0);
    lv_obj_align(t_rem, LV_ALIGN_TOP_RIGHT, -18, 56);

    lbl_rem_dplus_ = lv_label_create(scr_);
    lv_label_set_text(lbl_rem_dplus_, "0 m");
    lv_obj_set_style_text_font(lbl_rem_dplus_, &lv_font_montserrat_36, 0);
    lv_obj_set_style_text_color(lbl_rem_dplus_, col(kColTextMain), 0);
    lv_obj_align(lbl_rem_dplus_, LV_ALIGN_TOP_RIGHT, -18, 80);

    lbl_pos_alt_ = lv_label_create(scr_);
    lv_label_set_text(lbl_pos_alt_, "Position: 0 m");
    lv_obj_set_style_text_font(lbl_pos_alt_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_pos_alt_, col(kColNeonGreen), 0);
    lv_obj_align(lbl_pos_alt_, LV_ALIGN_TOP_RIGHT, -18, 128);

    // --- Elevation Profile Chart (y: 150..314) ---
    chart_ = lv_chart_create(scr_);
    lv_obj_set_size(chart_, DISPLAY_WIDTH - 24, 160);
    lv_obj_set_pos(chart_, 12, 150);
    lv_chart_set_type(chart_, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart_, 48);
    lv_chart_set_div_line_count(chart_, 3, 0);
    lv_obj_set_style_bg_color(chart_, col(kColBlack), 0);
    lv_obj_set_style_border_width(chart_, 0, 0);
    lv_obj_set_style_line_color(chart_, col(0x232830), LV_PART_MAIN);
    lv_obj_set_style_size(chart_, 0, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(chart_, 3, LV_PART_ITEMS);

    ser_rem_ = lv_chart_add_series(chart_, col(kColCyan), LV_CHART_AXIS_PRIMARY_Y);
    ser_done_ = lv_chart_add_series(chart_, col(kColNeonGreen), LV_CHART_AXIS_PRIMARY_Y);

    // --- Bottom 2x2 Glove-Friendly Quick Control Cards (y: 332..590) ---
    const int cw = 208;
    const int ch = 118;
    const int gx = 12;
    const int gy = 12;
    const int x0 = 11;
    const int y0 = 336;

    auto makeTile = [&](int x, int y, const char* title, const char* initial_val,
                        uint32_t accent, lv_obj_t*& val_out, lv_obj_t** badge_out,
                        lv_event_cb_t cb) {
        lv_obj_t* btn = lv_btn_create(scr_);
        styleDarkCard(btn, 16);
        lv_obj_set_size(btn, cw, ch);
        lv_obj_set_pos(btn, x, y);
        lv_obj_set_style_pad_all(btn, 14, 0);
        if (cb) lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, nullptr);

        lv_obj_t* hdr = lv_label_create(btn);
        lv_label_set_text(hdr, title);
        lv_obj_set_style_text_font(hdr, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(hdr, col(kColTextMuted), 0);
        lv_obj_align(hdr, LV_ALIGN_TOP_LEFT, 0, 2);

        if (badge_out) {
            *badge_out = lv_label_create(btn);
            lv_label_set_text(*badge_out, "");
            lv_obj_set_style_text_font(*badge_out, &lv_font_montserrat_12, 0);
            lv_obj_set_style_text_color(*badge_out, col(kColGreenOk), 0);
            lv_obj_align(*badge_out, LV_ALIGN_TOP_RIGHT, 0, 2);
        }

        val_out = lv_label_create(btn);
        lv_label_set_text(val_out, initial_val);
        lv_obj_set_style_text_font(val_out, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(val_out, col(accent), 0);
        lv_obj_align(val_out, LV_ALIGN_BOTTOM_LEFT, 0, -4);
    };

    makeTile(x0,          y0,          "TACTILE", "ACTIF",      kColOrange,  lbl_lock_val_, nullptr,       onLockCardClick);
    makeTile(x0 + cw + gx, y0,         "CARDIO",  "Scanner...", kColTextMain, lbl_hr_val_,  &lbl_hr_badge_, onBleScanClick);
    makeTile(x0,          y0 + ch + gy,"VAE",     "Hors ligne", kColTextMain, lbl_eb_val_,  &lbl_eb_badge_, onBleScanClick);
    makeTile(x0 + cw + gx, y0 + ch + gy,"GPX",    "DEMARRER",   kColYellow,   lbl_gpx_val_, nullptr,       onRecToggleClick);

    return scr_;
}

void ScreenProfile::update(const TelemetrySnapshot& snap) {
    if (!scr_) return;
    status_bar_.update(snap);

    char buf[36];
    snprintf(buf, sizeof(buf), "%+.1f%%", snap.grade_pct);
    lv_label_set_text(lbl_grade_, buf);
    lv_obj_set_style_text_color(lbl_grade_,
        snap.grade_pct >= 6.0f ? col(kColOrange) :
        (snap.grade_pct <= -4.0f ? col(kColCyan) : col(kColNeonGreen)), 0);

    snprintf(buf, sizeof(buf), "%.0f m", snap.gpx_remaining_dplus_m);
    lv_label_set_text(lbl_rem_dplus_, buf);

    snprintf(buf, sizeof(buf), "Alt: %.0f m", snap.altitude_m);
    lv_label_set_text(lbl_pos_alt_, buf);

    // Update elevation profile chart only when GPX changes or rider moves to a new bucket
    if (g_gpx_track.isLoaded()) {
        const auto& pts = g_gpx_track.points();
        const float frac_done = (snap.gpx_total_dist_m > 1.0f)
            ? (snap.gpx_progress_m / snap.gpx_total_dist_m) : 0.0f;
        const int split_idx = static_cast<int>(frac_done * 47.0f);

        if (split_idx != last_split_idx_ || pts.size() != last_gpx_pts_) {
            const int min_e = static_cast<int>(g_gpx_track.minEleM()) - 20;
            const int max_e = static_cast<int>(g_gpx_track.maxEleM()) + 20;
            lv_chart_set_range(chart_, LV_CHART_AXIS_PRIMARY_Y, min_e, max_e > min_e ? max_e : min_e + 100);

            for (int i = 0; i < 48; ++i) {
                const size_t p_idx = (static_cast<size_t>(i) * (pts.size() - 1)) / 47;
                const lv_coord_t val = static_cast<lv_coord_t>(pts[p_idx].ele);
                ser_rem_->y_points[i] = val;
                ser_done_->y_points[i] = (i <= split_idx) ? val : LV_CHART_POINT_NONE;
            }
            lv_chart_refresh(chart_);
            last_split_idx_ = split_idx;
            last_gpx_pts_ = pts.size();
        }
    }

    // Quick Control Cards status
    lv_label_set_text(lbl_lock_val_, snap.touch_locked ? "VERROUILLE" : "DEVERROUILLE");
    lv_obj_set_style_text_color(lbl_lock_val_,
        snap.touch_locked ? col(kColOrange) : col(kColGreenOk), 0);

    lv_label_set_text(lbl_hr_val_, snap.hr_connected ? snap.hr_device_name : "Scanner BLE");
    lv_label_set_text(lbl_hr_badge_, snap.hr_connected ? "CONNECTE" : "");

    lv_label_set_text(lbl_eb_val_, snap.ebike_connected ? snap.ebike_provider_name : "Scanner VAE");
    lv_label_set_text(lbl_eb_badge_, snap.ebike_connected ? "CONNECTE" : "");

    if (snap.ride_state == RideState::RECORDING) {
        lv_label_set_text(lbl_gpx_val_, "PAUSE GPX");
        lv_obj_set_style_text_color(lbl_gpx_val_, col(kColYellow), 0);
    } else if (snap.ride_state == RideState::PAUSED) {
        lv_label_set_text(lbl_gpx_val_, "REPRENDRE");
        lv_obj_set_style_text_color(lbl_gpx_val_, col(kColNeonGreen), 0);
    } else {
        lv_label_set_text(lbl_gpx_val_, "DEMARRER");
        lv_obj_set_style_text_color(lbl_gpx_val_, col(kColNeonGreen), 0);
    }
}

} // namespace esperdu::ui
