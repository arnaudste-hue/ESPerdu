#include "ui_screen_map.h"
#include <Arduino.h>
#include <stdio.h>
#include <math.h>
#include "ui_theme.h"
#include "boards/board_config.h"
#include "../storage/map_tiles.h"
#include "../navigation/tbt_engine.h"
#include "../core/buzzer.h"

namespace esperdu::ui {

static void onZoomInClick(lv_event_t* e) {
    auto* self = static_cast<ScreenMap*>(lv_event_get_user_data(e));
    if (self) {
        self->zoomIn();
        g_buzzer.play(SoundPattern::CLICK);
    }
}

static void onZoomOutClick(lv_event_t* e) {
    auto* self = static_cast<ScreenMap*>(lv_event_get_user_data(e));
    if (self) {
        self->zoomOut();
        g_buzzer.play(SoundPattern::CLICK);
    }
}

lv_obj_t* ScreenMap::create() {
    scr_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr_, LV_OBJ_FLAG_SCROLLABLE);

    status_bar_.create(scr_);

    // Map Canvas (70% height = 416px) backed by PSRAM framebuffer
    map_w_ = DISPLAY_WIDTH;
    map_h_ = 416;
    map_fb_ = static_cast<uint16_t*>(ps_malloc(map_w_ * map_h_ * sizeof(uint16_t)));

    canvas_ = lv_canvas_create(scr_);
    if (map_fb_) {
        lv_canvas_set_buffer(canvas_, map_fb_, map_w_, map_h_, LV_IMG_CF_TRUE_COLOR);
    }
    lv_obj_set_pos(canvas_, 0, 42);

    // Scale bar pill (bottom-left of map, matching UI4.jpeg)
    lv_obj_t* scale_box = lv_obj_create(scr_);
    lv_obj_set_size(scale_box, 88, 28);
    lv_obj_set_pos(scale_box, 12, 42 + map_h_ - 40);
    lv_obj_set_style_bg_color(scale_box, col(0x0A0C0E), 0);
    lv_obj_set_style_bg_opa(scale_box, LV_OPA_70, 0);
    lv_obj_set_style_border_color(scale_box, col(0x555E68), 0);
    lv_obj_set_style_border_width(scale_box, 1, 0);
    lv_obj_set_style_radius(scale_box, 6, 0);
    lv_obj_set_style_pad_all(scale_box, 0, 0);
    lv_obj_clear_flag(scale_box, LV_OBJ_FLAG_SCROLLABLE);

    lbl_scale_ = lv_label_create(scale_box);
    lv_label_set_text(lbl_scale_, "100 m");
    lv_obj_set_style_text_font(lbl_scale_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_scale_, col(kColTextMain), 0);
    lv_obj_center(lbl_scale_);

    // Jalon 02: Floating Turn-By-Turn (TBT) / Off-Track Banner at top of map
    tbt_banner_ = lv_obj_create(scr_);
    lv_obj_set_size(tbt_banner_, DISPLAY_WIDTH - 24, 44);
    lv_obj_set_pos(tbt_banner_, 12, 50);
    lv_obj_set_style_bg_color(tbt_banner_, col(0x0B151D), 0);
    lv_obj_set_style_bg_opa(tbt_banner_, LV_OPA_90, 0);
    lv_obj_set_style_border_color(tbt_banner_, col(kColCyan), 0);
    lv_obj_set_style_border_width(tbt_banner_, 2, 0);
    lv_obj_set_style_radius(tbt_banner_, 12, 0);
    lv_obj_set_style_pad_all(tbt_banner_, 0, 0);
    lv_obj_clear_flag(tbt_banner_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(tbt_banner_, LV_OBJ_FLAG_HIDDEN);

    lbl_tbt_ = lv_label_create(tbt_banner_);
    lv_label_set_text(lbl_tbt_, "");
    lv_obj_set_style_text_font(lbl_tbt_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_tbt_, col(kColCyan), 0);
    lv_obj_center(lbl_tbt_);

    // Glove-friendly Zoom + / - buttons (bottom-right of map)
    auto makeZoomBtn = [&](const char* txt, int y_pos, lv_event_cb_t cb) {
        lv_obj_t* btn = lv_btn_create(scr_);
        lv_obj_set_size(btn, 48, 48);
        lv_obj_set_pos(btn, DISPLAY_WIDTH - 60, y_pos);
        lv_obj_set_style_bg_color(btn, col(0x161A20), 0);
        lv_obj_set_style_bg_opa(btn, LV_OPA_80, 0);
        lv_obj_set_style_border_color(btn, col(0x3A424D), 0);
        lv_obj_set_style_border_width(btn, 1, 0);
        lv_obj_set_style_radius(btn, 12, 0);
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, this);

        lv_obj_t* l = lv_label_create(btn);
        lv_label_set_text(l, txt);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_28, 0);
        lv_obj_set_style_text_color(l, col(kColTextMain), 0);
        lv_obj_center(l);
    };
    makeZoomBtn("+", 42 + map_h_ - 114, onZoomInClick);
    makeZoomBtn("-", 42 + map_h_ - 58, onZoomOutClick);

    // Bottom 3 Telemetry Cards (SPEED | HEART | E-BIKE, matching UI4.jpeg)
    const int card_y = 466;
    const int card_h = 124;
    const int card_w = 138;
    const int gap = 10;
    const int start_x = 8;

    // Card 1: SPEED
    lv_obj_t* c_spd = lv_obj_create(scr_);
    styleDarkCard(c_spd, 14);
    lv_obj_set_size(c_spd, card_w, card_h);
    lv_obj_set_pos(c_spd, start_x, card_y);

    lv_obj_t* t_spd = lv_label_create(c_spd);
    lv_label_set_text(t_spd, "SPEED");
    lv_obj_set_style_text_font(t_spd, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(t_spd, col(kColTextMuted), 0);
    lv_obj_align(t_spd, LV_ALIGN_TOP_MID, 0, 0);

    lbl_speed_ = lv_label_create(c_spd);
    lv_label_set_text(lbl_speed_, "0.0");
    lv_obj_set_style_text_font(lbl_speed_, &lv_font_montserrat_36, 0);
    lv_obj_set_style_text_color(lbl_speed_, col(kColTextMain), 0);
    lv_obj_align(lbl_speed_, LV_ALIGN_CENTER, 0, 2);

    lv_obj_t* u_spd = lv_label_create(c_spd);
    lv_label_set_text(u_spd, "km/h");
    lv_obj_set_style_text_font(u_spd, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(u_spd, col(kColTextMuted), 0);
    lv_obj_align(u_spd, LV_ALIGN_BOTTOM_MID, 0, 0);

    // Card 2: HEART
    lv_obj_t* c_hr = lv_obj_create(scr_);
    styleDarkCard(c_hr, 14);
    lv_obj_set_size(c_hr, card_w, card_h);
    lv_obj_set_pos(c_hr, start_x + card_w + gap, card_y);

    lv_obj_t* t_hr = lv_label_create(c_hr);
    lv_label_set_text(t_hr, "HEART");
    lv_obj_set_style_text_font(t_hr, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(t_hr, col(kColTextMuted), 0);
    lv_obj_align(t_hr, LV_ALIGN_TOP_MID, 0, 0);

    lbl_hr_ = lv_label_create(c_hr);
    lv_label_set_text(lbl_hr_, "--");
    lv_obj_set_style_text_font(lbl_hr_, &lv_font_montserrat_36, 0);
    lv_obj_set_style_text_color(lbl_hr_, col(kColTextMain), 0);
    lv_obj_align(lbl_hr_, LV_ALIGN_CENTER, 0, 2);

    lv_obj_t* u_hr = lv_label_create(c_hr);
    lv_label_set_text(u_hr, "bpm");
    lv_obj_set_style_text_font(u_hr, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(u_hr, col(kColRed), 0);
    lv_obj_align(u_hr, LV_ALIGN_BOTTOM_MID, 0, 0);

    // Card 3: E-BIKE
    lv_obj_t* c_eb = lv_obj_create(scr_);
    styleDarkCard(c_eb, 14);
    lv_obj_set_size(c_eb, card_w, card_h);
    lv_obj_set_pos(c_eb, start_x + 2 * (card_w + gap), card_y);

    lv_obj_t* t_eb = lv_label_create(c_eb);
    lv_label_set_text(t_eb, "E-BIKE");
    lv_obj_set_style_text_font(t_eb, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(t_eb, col(kColTextMuted), 0);
    lv_obj_align(t_eb, LV_ALIGN_TOP_MID, 0, 0);

    lbl_ebike_pct_ = lv_label_create(c_eb);
    lv_label_set_text(lbl_ebike_pct_, "--%");
    lv_obj_set_style_text_font(lbl_ebike_pct_, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(lbl_ebike_pct_, col(kColTextMain), 0);
    lv_obj_align(lbl_ebike_pct_, LV_ALIGN_CENTER, 0, -4);

    lbl_ebike_mode_ = lv_label_create(c_eb);
    lv_label_set_text(lbl_ebike_mode_, "TRAIL");
    lv_obj_set_style_text_font(lbl_ebike_mode_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_ebike_mode_, col(kColNeonGreen), 0);
    lv_obj_align(lbl_ebike_mode_, LV_ALIGN_BOTTOM_MID, 0, -14);

    bar_ebike_ = lv_bar_create(c_eb);
    lv_obj_set_size(bar_ebike_, card_w - 24, 8);
    lv_obj_align(bar_ebike_, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_bar_set_range(bar_ebike_, 0, 100);
    lv_obj_set_style_bg_color(bar_ebike_, col(0x262B33), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar_ebike_, col(kColNeonGreen), LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar_ebike_, 4, LV_PART_MAIN);
    lv_obj_set_style_radius(bar_ebike_, 4, LV_PART_INDICATOR);

    return scr_;
}

void ScreenMap::zoomIn()  { if (zoom_ < 17) { zoom_++; map_dirty_ = true; } }
void ScreenMap::zoomOut() { if (zoom_ > 11) { zoom_--; map_dirty_ = true; } }

void ScreenMap::update(const TelemetrySnapshot& snap) {
    if (!scr_) return;
    status_bar_.update(snap);

    const bool moved = (fabs(snap.lat - last_lat_) > 0.00001) ||
                       (fabs(snap.lon - last_lon_) > 0.00001) ||
                       (fabsf(snap.heading_deg - last_heading_) > 2.0f) ||
                       (zoom_ != last_zoom_) ||
                       (snap.lora_peer_count != last_peers_) ||
                       snap.ghost_active;

    if (map_fb_ && (map_dirty_ || moved)) {
        g_map_engine.render(map_fb_, map_w_, map_h_,
                            snap.lat, snap.lon, zoom_, snap.heading_deg, false);
        lv_obj_invalidate(canvas_);
        last_lat_ = snap.lat;
        last_lon_ = snap.lon;
        last_heading_ = snap.heading_deg;
        last_zoom_ = zoom_;
        last_peers_ = snap.lora_peer_count;
        map_dirty_ = false;
    }

    char buf[48];
    // Update TBT / Off-Track Banner
    if (snap.gpx_off_track_alert) {
        lv_obj_clear_flag(tbt_banner_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_border_color(tbt_banner_, col(kColRed), 0);
        lv_obj_set_style_text_color(lbl_tbt_, col(kColRed), 0);
        snprintf(buf, sizeof(buf), "HORS TRACE ! (%.0f m)", snap.gpx_off_track_m);
        lv_label_set_text(lbl_tbt_, buf);
    } else if (snap.tbt_alert_active && snap.tbt_turn != TurnType::NONE) {
        lv_obj_clear_flag(tbt_banner_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_border_color(tbt_banner_, col(kColCyan), 0);
        lv_obj_set_style_text_color(lbl_tbt_, col(kColCyan), 0);
        snprintf(buf, sizeof(buf), "%s  %.0f m  ·  %s",
                 turnTypeArrow(snap.tbt_turn), snap.tbt_dist_m, turnTypeLabel(snap.tbt_turn));
        lv_label_set_text(lbl_tbt_, buf);
    } else {
        lv_obj_add_flag(tbt_banner_, LV_OBJ_FLAG_HIDDEN);
    }

    const int scale_m = static_cast<int>(metersPerPixel(snap.lat, zoom_) * 72.0);
    if (scale_m >= 1000) snprintf(buf, sizeof(buf), "%.1f km", scale_m / 1000.0f);
    else snprintf(buf, sizeof(buf), "%d m", scale_m);
    lv_label_set_text(lbl_scale_, buf);

    snprintf(buf, sizeof(buf), "%.1f", snap.speed_kmh);
    lv_label_set_text(lbl_speed_, buf);

    if (snap.hr_connected && snap.hr_bpm > 0) snprintf(buf, sizeof(buf), "%u", snap.hr_bpm);
    else strcpy(buf, "--");
    lv_label_set_text(lbl_hr_, buf);

    if (snap.ebike_connected) {
        snprintf(buf, sizeof(buf), "%u%%", snap.ebike_battery_pct);
        lv_label_set_text(lbl_ebike_pct_, buf);
        lv_label_set_text(lbl_ebike_mode_, ebikeModeToString(snap.ebike_mode));
        lv_bar_set_value(bar_ebike_, snap.ebike_battery_pct, LV_ANIM_OFF);
    } else {
        lv_label_set_text(lbl_ebike_pct_, "--%");
        lv_label_set_text(lbl_ebike_mode_, "OFFLINE");
        lv_bar_set_value(bar_ebike_, 0, LV_ANIM_OFF);
    }
}

} // namespace esperdu::ui
