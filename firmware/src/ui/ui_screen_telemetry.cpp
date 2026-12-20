#include "ui_screen_telemetry.h"
#include <stdio.h>
#include "ui_theme.h"
#include "boards/board_config.h"

namespace esperdu::ui {

lv_obj_t* ScreenTelemetry::create() {
    scr_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr_, LV_OBJ_FLAG_SCROLLABLE);

    status_bar_.create(scr_);

    // --- 1. Huge SPEED Block (y: 44..220, matching UI2.jpeg) ---
    lv_obj_t* l_spd_hdr = lv_label_create(scr_);
    lv_label_set_text(l_spd_hdr, "SPEED");
    lv_obj_set_style_text_font(l_spd_hdr, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(l_spd_hdr, col(kColTextMuted), 0);
    lv_obj_set_pos(l_spd_hdr, 20, 56);

    lbl_speed_ = lv_label_create(scr_);
    lv_label_set_text(lbl_speed_, "0.0");
    lv_obj_set_style_text_font(lbl_speed_, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(lbl_speed_, col(kColTextMain), 0);
    lv_obj_set_style_transform_zoom(lbl_speed_, 420, 0); // Crisp oversized AMOLED speed
    lv_obj_set_pos(lbl_speed_, 24, 92);

    lv_obj_t* l_kmh = lv_label_create(scr_);
    lv_label_set_text(l_kmh, "km/h");
    lv_obj_set_style_text_font(l_kmh, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(l_kmh, col(kColTextMuted), 0);
    lv_obj_set_pos(l_kmh, 336, 154);

    // Horizontal divider
    auto addHLine = [&](int y) {
        lv_obj_t* ln = lv_obj_create(scr_);
        lv_obj_set_size(ln, DISPLAY_WIDTH, 1);
        lv_obj_set_pos(ln, 0, y);
        lv_obj_set_style_bg_color(ln, col(kColDivider), 0);
        lv_obj_set_style_border_width(ln, 0, 0);
        lv_obj_set_style_radius(ln, 0, 0);
    };
    addHLine(228);

    // --- 2. Middle 2-Column Section (y: 229..396) ---
    // Vertical divider
    lv_obj_t* vdiv1 = lv_obj_create(scr_);
    lv_obj_set_size(vdiv1, 1, 168);
    lv_obj_set_pos(vdiv1, DISPLAY_WIDTH / 2, 229);
    lv_obj_set_style_bg_color(vdiv1, col(kColDivider), 0);
    lv_obj_set_style_border_width(vdiv1, 0, 0);

    // Left: HEART RATE + 5-zone segmented bar
    lv_obj_t* l_hr_hdr = lv_label_create(scr_);
    lv_label_set_text(l_hr_hdr, "HEART RATE");
    lv_obj_set_style_text_font(l_hr_hdr, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(l_hr_hdr, col(kColTextMuted), 0);
    lv_obj_set_pos(l_hr_hdr, 20, 244);

    lbl_hr_ = lv_label_create(scr_);
    lv_label_set_text(lbl_hr_, "--");
    lv_obj_set_style_text_font(lbl_hr_, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(lbl_hr_, col(kColTextMain), 0);
    lv_obj_set_pos(lbl_hr_, 20, 274);

    lv_obj_t* l_bpm = lv_label_create(scr_);
    lv_label_set_text(l_bpm, "bpm");
    lv_obj_set_style_text_font(l_bpm, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(l_bpm, col(kColTextMuted), 0);
    lv_obj_set_pos(l_bpm, 134, 302);

    const uint32_t zone_cols[5] = {0x6C7A89, kColBlue, kColYellow, kColOrange, kColRed};
    for (int i = 0; i < 5; ++i) {
        zone_segs_[i] = lv_obj_create(scr_);
        lv_obj_set_size(zone_segs_[i], 34, 10);
        lv_obj_set_pos(zone_segs_[i], 18 + i * 38, 344);
        lv_obj_set_style_bg_color(zone_segs_[i], col(zone_cols[i]), 0);
        lv_obj_set_style_bg_opa(zone_segs_[i], LV_OPA_30, 0);
        lv_obj_set_style_border_width(zone_segs_[i], 0, 0);
        lv_obj_set_style_radius(zone_segs_[i], 4, 0);
    }

    lbl_hr_zone_ = lv_label_create(scr_);
    lv_label_set_text(lbl_hr_zone_, "ZONE --");
    lv_obj_set_style_text_font(lbl_hr_zone_, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_hr_zone_, col(kColOrange), 0);
    lv_obj_set_pos(lbl_hr_zone_, 74, 364);

    // Right: e-BIKE
    lv_obj_t* l_eb_hdr = lv_label_create(scr_);
    lv_label_set_text(l_eb_hdr, "e-BIKE");
    lv_obj_set_style_text_font(l_eb_hdr, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(l_eb_hdr, col(kColTextMuted), 0);
    lv_obj_set_pos(l_eb_hdr, 244, 244);

    lbl_ebike_pct_ = lv_label_create(scr_);
    lv_label_set_text(lbl_ebike_pct_, "--%");
    lv_obj_set_style_text_font(lbl_ebike_pct_, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(lbl_ebike_pct_, col(kColTextMain), 0);
    lv_obj_set_pos(lbl_ebike_pct_, 244, 274);

    bar_ebike_ = lv_bar_create(scr_);
    lv_obj_set_size(bar_ebike_, 186, 10);
    lv_obj_set_pos(bar_ebike_, 244, 336);
    lv_bar_set_range(bar_ebike_, 0, 100);
    lv_obj_set_style_bg_color(bar_ebike_, col(0x262B33), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar_ebike_, col(kColGreenOk), LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar_ebike_, 5, LV_PART_MAIN);
    lv_obj_set_style_radius(bar_ebike_, 5, LV_PART_INDICATOR);

    pill_mode_ = lv_obj_create(scr_);
    lv_obj_set_size(pill_mode_, 78, 28);
    lv_obj_set_pos(pill_mode_, 244, 358);
    lv_obj_set_style_bg_color(pill_mode_, col(kColGreenOk), 0);
    lv_obj_set_style_border_width(pill_mode_, 0, 0);
    lv_obj_set_style_radius(pill_mode_, 14, 0);
    lv_obj_set_style_pad_all(pill_mode_, 0, 0);
    lv_obj_clear_flag(pill_mode_, LV_OBJ_FLAG_SCROLLABLE);

    lbl_mode_ = lv_label_create(pill_mode_);
    lv_label_set_text(lbl_mode_, "TRAIL");
    lv_obj_set_style_text_font(lbl_mode_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_mode_, col(kColBlack), 0);
    lv_obj_center(lbl_mode_);

    lbl_range_ = lv_label_create(scr_);
    lv_label_set_text(lbl_range_, "-- km");
    lv_obj_set_style_text_font(lbl_range_, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_range_, col(kColTextMain), 0);
    lv_obj_set_pos(lbl_range_, 332, 362);

    addHLine(398);

    // --- 3. Bottom 3-Column Metrics (y: 400..514) ---
    auto makeMetricCol = [&](int x, const char* title, lv_obj_t*& val_lbl) {
        val_lbl = lv_label_create(scr_);
        lv_label_set_text(val_lbl, "--");
        lv_obj_set_style_text_font(val_lbl, &lv_font_montserrat_24, 0);
        lv_obj_set_style_text_color(val_lbl, col(kColTextMain), 0);
        lv_obj_set_pos(val_lbl, x, 434);

        lv_obj_t* sub = lv_label_create(scr_);
        lv_label_set_text(sub, title);
        lv_obj_set_style_text_font(sub, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(sub, col(kColTextMuted), 0);
        lv_obj_set_pos(sub, x, 474);
    };

    makeMetricCol(16,  "ELEV. GAIN", lbl_dplus_);
    makeMetricCol(168, "CADENCE",    lbl_cadence_);
    makeMetricCol(314, "DISTANCE",   lbl_distance_);

    addHLine(516);

    // --- 4. Footer Bar: REC + Chrono (y: 518..600) ---
    lbl_rec_ = lv_label_create(scr_);
    lv_label_set_text(lbl_rec_, "REC");
    lv_obj_set_style_text_font(lbl_rec_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_rec_, col(kColRed), 0);
    lv_obj_align(lbl_rec_, LV_ALIGN_BOTTOM_LEFT, 20, -28);

    lbl_timer_ = lv_label_create(scr_);
    lv_label_set_text(lbl_timer_, "00:00:00");
    lv_obj_set_style_text_font(lbl_timer_, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_color(lbl_timer_, col(kColTextMain), 0);
    lv_obj_align(lbl_timer_, LV_ALIGN_BOTTOM_MID, 0, -18);

    lv_obj_t* l_tmr = lv_label_create(scr_);
    lv_label_set_text(l_tmr, "TIMER");
    lv_obj_set_style_text_font(l_tmr, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(l_tmr, col(kColTextMuted), 0);
    lv_obj_align(l_tmr, LV_ALIGN_BOTTOM_RIGHT, -18, -32);

    return scr_;
}

void ScreenTelemetry::update(const TelemetrySnapshot& snap) {
    if (!scr_) return;
    status_bar_.update(snap);

    char buf[32];
    snprintf(buf, sizeof(buf), "%.1f", snap.speed_kmh);
    lv_label_set_text(lbl_speed_, buf);

    if (snap.hr_connected && snap.hr_bpm > 0) {
        snprintf(buf, sizeof(buf), "%u", snap.hr_bpm);
        lv_label_set_text(lbl_hr_, buf);
        snprintf(buf, sizeof(buf), "ZONE %u", snap.hr_zone);
        lv_label_set_text(lbl_hr_zone_, buf);
    } else {
        lv_label_set_text(lbl_hr_, "--");
        lv_label_set_text(lbl_hr_zone_, "OFFLINE");
    }

    for (int i = 0; i < 5; ++i) {
        const bool active = (snap.hr_zone == (i + 1));
        lv_obj_set_style_bg_opa(zone_segs_[i], active ? LV_OPA_COVER : LV_OPA_30, 0);
        lv_obj_set_height(zone_segs_[i], active ? 14 : 10);
    }

    if (snap.ebike_connected) {
        snprintf(buf, sizeof(buf), "%u%%", snap.ebike_battery_pct);
        lv_label_set_text(lbl_ebike_pct_, buf);
        lv_bar_set_value(bar_ebike_, snap.ebike_battery_pct, LV_ANIM_OFF);
        lv_label_set_text(lbl_mode_, ebikeModeToString(snap.ebike_mode));
        snprintf(buf, sizeof(buf), "%u km", snap.ebike_range_km);
        lv_label_set_text(lbl_range_, buf);
    } else {
        lv_label_set_text(lbl_ebike_pct_, "--%");
        lv_bar_set_value(bar_ebike_, 0, LV_ANIM_OFF);
        lv_label_set_text(lbl_mode_, "OFF");
        lv_label_set_text(lbl_range_, "-- km");
    }

    snprintf(buf, sizeof(buf), "D+ %.0f m", snap.elev_gain_m);
    lv_label_set_text(lbl_dplus_, buf);

    snprintf(buf, sizeof(buf), "%u rpm", snap.cadence_rpm);
    lv_label_set_text(lbl_cadence_, buf);

    snprintf(buf, sizeof(buf), "%.1f km", snap.ride_distance_m / 1000.0f);
    lv_label_set_text(lbl_distance_, buf);

    const uint32_t hrs = snap.ride_elapsed_s / 3600;
    const uint32_t mins = (snap.ride_elapsed_s % 3600) / 60;
    const uint32_t secs = snap.ride_elapsed_s % 60;
    snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu",
             static_cast<unsigned long>(hrs),
             static_cast<unsigned long>(mins),
             static_cast<unsigned long>(secs));
    lv_label_set_text(lbl_timer_, buf);

    if (snap.ride_state == RideState::RECORDING) {
        lv_label_set_text(lbl_rec_, LV_SYMBOL_STOP " REC");
        lv_obj_set_style_text_color(lbl_rec_, col(kColRed), 0);
    } else if (snap.ride_state == RideState::PAUSED) {
        lv_label_set_text(lbl_rec_, LV_SYMBOL_PAUSE " PAUSE");
        lv_obj_set_style_text_color(lbl_rec_, col(kColYellow), 0);
    } else {
        lv_label_set_text(lbl_rec_, "STOP");
        lv_obj_set_style_text_color(lbl_rec_, col(kColTextMuted), 0);
    }
}

} // namespace esperdu::ui
