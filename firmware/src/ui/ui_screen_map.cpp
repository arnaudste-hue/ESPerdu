#include "ui_screen_map.h"
#include <Arduino.h>
#include <stdio.h>
#include <math.h>
#include "ui_theme.h"
#include "boards/board_config.h"
#include "../storage/map_tiles.h"
#include "../storage/gpx_parser.h"
#include "../navigation/tbt_engine.h"
#include "../navigation/climb_pro.h"
#include "../navigation/waypoints.h"
#include "../navigation/back_to_start.h"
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

static void onTrackUpClick(lv_event_t* e) {
    auto* self = static_cast<ScreenMap*>(lv_event_get_user_data(e));
    if (self) {
        self->toggleTrackUp();
        g_buzzer.play(SoundPattern::CLICK);
    }
}

static void onRecenterClick(lv_event_t* e) {
    auto* self = static_cast<ScreenMap*>(lv_event_get_user_data(e));
    if (self) {
        self->recenterMap();
        g_buzzer.play(SoundPattern::CLICK);
    }
}

static void onAddPoiClick(lv_event_t* e) {
    auto* self = static_cast<ScreenMap*>(lv_event_get_user_data(e));
    if (self) {
        self->dropQuickPoi();
    }
}

static void onCanvasTouch(lv_event_t* e) {
    auto* self = static_cast<ScreenMap*>(lv_event_get_user_data(e));
    if (self) {
        self->handleCanvasTouch(e);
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
    lv_obj_add_flag(canvas_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(canvas_, onCanvasTouch, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(canvas_, onCanvasTouch, LV_EVENT_PRESSING, this);
    lv_obj_add_event_cb(canvas_, onCanvasTouch, LV_EVENT_RELEASED, this);

    // Scale bar pill (bottom-left of map, matching UI4.jpeg)
    scale_box_ = lv_obj_create(scr_);
    lv_obj_set_size(scale_box_, 88, 28);
    lv_obj_set_pos(scale_box_, 12, 42 + map_h_ - 40);
    lv_obj_set_style_bg_color(scale_box_, col(0x0A0C0E), 0);
    lv_obj_set_style_bg_opa(scale_box_, LV_OPA_70, 0);
    lv_obj_set_style_border_color(scale_box_, col(0x555E68), 0);
    lv_obj_set_style_border_width(scale_box_, 1, 0);
    lv_obj_set_style_radius(scale_box_, 6, 0);
    lv_obj_set_style_pad_all(scale_box_, 0, 0);
    lv_obj_clear_flag(scale_box_, LV_OBJ_FLAG_SCROLLABLE);

    lbl_scale_ = lv_label_create(scale_box_);
    lv_label_set_text(lbl_scale_, "100 m");
    lv_obj_set_style_text_font(lbl_scale_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_scale_, col(kColTextMain), 0);
    lv_obj_center(lbl_scale_);

    // Next POI pill (top-left below TBT banner)
    poi_pill_ = lv_obj_create(scr_);
    lv_obj_set_size(poi_pill_, 210, 30);
    lv_obj_set_pos(poi_pill_, 12, 102);
    lv_obj_set_style_bg_color(poi_pill_, col(0x0A0E14), 0);
    lv_obj_set_style_bg_opa(poi_pill_, LV_OPA_80, 0);
    lv_obj_set_style_border_color(poi_pill_, col(kColBlue), 0);
    lv_obj_set_style_border_width(poi_pill_, 1, 0);
    lv_obj_set_style_radius(poi_pill_, 8, 0);
    lv_obj_set_style_pad_hor(poi_pill_, 8, 0);
    lv_obj_set_style_pad_ver(poi_pill_, 0, 0);
    lv_obj_clear_flag(poi_pill_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(poi_pill_, LV_OBJ_FLAG_HIDDEN);

    lbl_poi_pill_ = lv_label_create(poi_pill_);
    lv_label_set_text(lbl_poi_pill_, "");
    lv_label_set_long_mode(lbl_poi_pill_, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(lbl_poi_pill_, 192);
    lv_obj_set_style_text_font(lbl_poi_pill_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_poi_pill_, col(kColTextMain), 0);
    lv_obj_align(lbl_poi_pill_, LV_ALIGN_LEFT_MID, 0, 0);

    // Floating Recenter button (shown only when map is panned)
    btn_recenter_ = lv_btn_create(scr_);
    lv_obj_set_size(btn_recenter_, 112, 36);
    lv_obj_set_pos(btn_recenter_, 112, 42 + map_h_ - 44);
    lv_obj_set_style_bg_color(btn_recenter_, col(0x0B1A24), 0);
    lv_obj_set_style_bg_opa(btn_recenter_, LV_OPA_90, 0);
    lv_obj_set_style_border_color(btn_recenter_, col(kColCyan), 0);
    lv_obj_set_style_border_width(btn_recenter_, 2, 0);
    lv_obj_set_style_radius(btn_recenter_, 10, 0);
    lv_obj_add_event_cb(btn_recenter_, onRecenterClick, LV_EVENT_CLICKED, this);
    lv_obj_add_flag(btn_recenter_, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t* lbl_rec = lv_label_create(btn_recenter_);
    lv_label_set_text(lbl_rec, "CENTRER");
    lv_obj_set_style_text_font(lbl_rec, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_rec, col(kColCyan), 0);
    lv_obj_center(lbl_rec);

    // Jalon 02: Floating Turn-By-Turn (TBT) / Off-Track / Back-to-Start Banner at top of map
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

    // Glove-friendly right-edge action buttons: Track-Up (N / ^), +POI, Zoom +, Zoom -
    auto makeMapBtn = [&](const char* txt, int y_pos, const lv_font_t* font,
                          uint32_t border_hex, lv_event_cb_t cb, lv_obj_t** out_lbl) -> lv_obj_t* {
        lv_obj_t* btn = lv_btn_create(scr_);
        lv_obj_set_size(btn, 48, 48);
        lv_obj_set_pos(btn, DISPLAY_WIDTH - 60, y_pos);
        lv_obj_set_style_bg_color(btn, col(0x161A20), 0);
        lv_obj_set_style_bg_opa(btn, LV_OPA_80, 0);
        lv_obj_set_style_border_color(btn, col(border_hex), 0);
        lv_obj_set_style_border_width(btn, 1, 0);
        lv_obj_set_style_radius(btn, 12, 0);
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, this);

        lv_obj_t* l = lv_label_create(btn);
        lv_label_set_text(l, txt);
        lv_obj_set_style_text_font(l, font, 0);
        lv_obj_set_style_text_color(l, col(kColTextMain), 0);
        lv_obj_center(l);
        if (out_lbl) *out_lbl = l;
        return btn;
    };

    btn_track_up_ = makeMapBtn("N", 102, &lv_font_montserrat_20, 0x3A424D,
                               onTrackUpClick, &lbl_track_up_);
    btn_add_poi_  = makeMapBtn("+POI", 42 + map_h_ - 170, &lv_font_montserrat_14, 0x3A424D,
                               onAddPoiClick, nullptr);
    makeMapBtn("+", 42 + map_h_ - 114, &lv_font_montserrat_28, 0x3A424D,
               onZoomInClick, nullptr);
    makeMapBtn("-", 42 + map_h_ - 58, &lv_font_montserrat_28, 0x3A424D,
               onZoomOutClick, nullptr);

    // ClimbPro live overlay banner at bottom of map (leaves room for right-edge buttons)
    climb_banner_.create(scr_, 10, 42 + map_h_ - 98, DISPLAY_WIDTH - 78, 90);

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

void ScreenMap::toggleTrackUp() {
    const bool next = !g_map_engine.isTrackUp();
    g_map_engine.setTrackUp(next);
    if (lbl_track_up_) {
        lv_label_set_text(lbl_track_up_, next ? "^" : "N");
        lv_obj_set_style_text_color(lbl_track_up_, col(next ? kColCyan : kColTextMain), 0);
    }
    if (btn_track_up_) {
        lv_obj_set_style_border_color(btn_track_up_, col(next ? kColCyan : 0x3A424D), 0);
    }
    map_dirty_ = true;
}

void ScreenMap::recenterMap() {
    g_map_engine.resetPan();
    if (btn_recenter_) {
        lv_obj_add_flag(btn_recenter_, LV_OBJ_FLAG_HIDDEN);
    }
    map_dirty_ = true;
}

void ScreenMap::dropQuickPoi() {
    char label[24];
    snprintf(label, sizeof(label), "POI #%u",
             static_cast<unsigned>(g_waypoints.userPoiCount() + 1));
    if (g_waypoints.addUserPoi(last_lat_, last_lon_, last_alt_m_, WaypointType::POI, label)) {
        g_buzzer.play(SoundPattern::GPS_FIX);
        poi_toast_until_ms_ = millis() + 2500;
        if (poi_pill_ && lbl_poi_pill_) {
            char msg[40];
            snprintf(msg, sizeof(msg), "[*] %s ajoute", label);
            lv_label_set_text(lbl_poi_pill_, msg);
            lv_obj_set_style_border_color(poi_pill_, col(kColNeonGreen), 0);
            lv_obj_clear_flag(poi_pill_, LV_OBJ_FLAG_HIDDEN);
        }
        map_dirty_ = true;
    } else {
        g_buzzer.play(SoundPattern::CLICK);
    }
}

void ScreenMap::handleCanvasTouch(lv_event_t* e) {
    lv_indev_t* indev = lv_indev_get_act();
    if (!indev) return;

    lv_point_t pt{};
    lv_indev_get_point(indev, &pt);

    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        dragging_ = true;
        last_touch_ = pt;
    } else if (code == LV_EVENT_PRESSING && dragging_) {
        const int16_t ddx = static_cast<int16_t>(pt.x - last_touch_.x);
        const int16_t ddy = static_cast<int16_t>(pt.y - last_touch_.y);
        if (abs(ddx) >= 2 || abs(ddy) >= 2) {
            g_map_engine.addPanOffsetPx(ddx, ddy);
            last_touch_ = pt;
            map_dirty_ = true;
            if (btn_recenter_ && g_map_engine.isPanned()) {
                lv_obj_clear_flag(btn_recenter_, LV_OBJ_FLAG_HIDDEN);
            }
        }
    } else if (code == LV_EVENT_RELEASED) {
        dragging_ = false;
    }
}

void ScreenMap::update(const TelemetrySnapshot& snap) {
    if (!scr_) return;
    status_bar_.update(snap);

    const bool track_up = g_map_engine.isTrackUp();
    const int16_t pan_x = g_map_engine.panOffsetX();
    const int16_t pan_y = g_map_engine.panOffsetY();
    const size_t wpt_count = g_waypoints.count();

    const bool moved = (fabs(snap.lat - last_lat_) > 0.00001) ||
                       (fabs(snap.lon - last_lon_) > 0.00001) ||
                       (fabsf(snap.heading_deg - last_heading_) > 2.0f) ||
                       (zoom_ != last_zoom_) ||
                       (snap.lora_peer_count != last_peers_) ||
                       (wpt_count != last_wpt_count_) ||
                       (track_up != last_track_up_) ||
                       (pan_x != last_pan_x_) ||
                       (pan_y != last_pan_y_) ||
                       snap.ghost_active;

    if (map_fb_ && (map_dirty_ || moved)) {
        g_map_engine.render(map_fb_, map_w_, map_h_,
                            snap.lat, snap.lon, zoom_, snap.heading_deg, track_up);
        lv_obj_invalidate(canvas_);
        last_lat_ = snap.lat;
        last_lon_ = snap.lon;
        last_alt_m_ = snap.altitude_m;
        last_heading_ = snap.heading_deg;
        last_zoom_ = zoom_;
        last_peers_ = snap.lora_peer_count;
        last_wpt_count_ = wpt_count;
        last_track_up_ = track_up;
        last_pan_x_ = pan_x;
        last_pan_y_ = pan_y;
        map_dirty_ = false;
    } else {
        last_alt_m_ = snap.altitude_m;
    }

    // Keep Recenter button visibility synced with pan state
    if (btn_recenter_) {
        if (g_map_engine.isPanned()) {
            lv_obj_clear_flag(btn_recenter_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(btn_recenter_, LV_OBJ_FLAG_HIDDEN);
        }
    }

    char buf[64];
    // Update Top Banner: Off-Track Return Vector > DirectToStart / TracBack > TBT
    if (snap.gpx_off_track_alert) {
        lv_obj_clear_flag(tbt_banner_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_border_color(tbt_banner_, col(kColRed), 0);
        lv_obj_set_style_text_color(lbl_tbt_, col(kColRed), 0);
        const NavVector ret = computeReturnToTrack(snap.lat, snap.lon, g_gpx_track);
        if (ret.valid) {
            snprintf(buf, sizeof(buf), "HORS TRACE · %.0f m · %03.0f deg",
                     ret.distanceM, ret.bearingDeg);
        } else {
            snprintf(buf, sizeof(buf), "HORS TRACE ! (%.0f m)", snap.gpx_off_track_m);
        }
        lv_label_set_text(lbl_tbt_, buf);
    } else if (g_back_to_start.mode() == ReturnMode::DIRECT_TO_START && g_back_to_start.hasStart()) {
        const NavVector ret = g_back_to_start.computeDirectToStart(snap.lat, snap.lon);
        lv_obj_clear_flag(tbt_banner_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_border_color(tbt_banner_, col(kColYellow), 0);
        lv_obj_set_style_text_color(lbl_tbt_, col(kColYellow), 0);
        if (ret.distanceM >= 1000.0f) {
            snprintf(buf, sizeof(buf), "DEPART · %.2f km · %03.0f deg",
                     ret.distanceM / 1000.0f, ret.bearingDeg);
        } else {
            snprintf(buf, sizeof(buf), "DEPART · %.0f m · %03.0f deg",
                     ret.distanceM, ret.bearingDeg);
        }
        lv_label_set_text(lbl_tbt_, buf);
    } else if (g_back_to_start.mode() == ReturnMode::TRACBACK && g_back_to_start.hasStart()) {
        lv_obj_clear_flag(tbt_banner_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_border_color(tbt_banner_, col(kColOrange), 0);
        lv_obj_set_style_text_color(lbl_tbt_, col(kColOrange), 0);
        snprintf(buf, sizeof(buf), "TRACBACK · %.2f km",
                 g_back_to_start.recordedDistanceM() / 1000.0f);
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

    // Update Next POI pill (unless showing temporary "+POI added" confirmation toast)
    if (poi_pill_ && lbl_poi_pill_ && millis() >= poi_toast_until_ms_) {
        WaypointMatch nextPoi = g_waypoints.findNearestAhead(snap.lat, snap.lon, 3000.0f, snap.heading_deg);
        if (!nextPoi.found) {
            nextPoi = g_waypoints.findNearestAhead(snap.lat, snap.lon, 3000.0f, -1.0f);
        }
        if (nextPoi.found) {
            if (nextPoi.distanceM >= 1000.0f) {
                snprintf(buf, sizeof(buf), "[%s] %s %.1fkm",
                         waypointTypeIcon(nextPoi.waypoint.type),
                         nextPoi.waypoint.label, nextPoi.distanceM / 1000.0f);
            } else {
                snprintf(buf, sizeof(buf), "[%s] %s %.0fm",
                         waypointTypeIcon(nextPoi.waypoint.type),
                         nextPoi.waypoint.label, nextPoi.distanceM);
            }
            lv_label_set_text(lbl_poi_pill_, buf);
            lv_obj_set_style_border_color(poi_pill_, col(kColBlue), 0);
            lv_obj_clear_flag(poi_pill_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(poi_pill_, LV_OBJ_FLAG_HIDDEN);
        }
    }

    // Update ClimbPro live overlay banner
    const ClimbLiveState& climb = g_climb_pro.lastState();
    climb_banner_.update(climb);
    if (scale_box_) {
        if (climb.active) {
            lv_obj_add_flag(scale_box_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_clear_flag(scale_box_, LV_OBJ_FLAG_HIDDEN);
        }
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
