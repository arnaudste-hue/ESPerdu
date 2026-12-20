#include "ui_screen_kiroule.h"
#include <stdio.h>
#include <math.h>
#include "ui_theme.h"
#include "boards/board_config.h"
#include "../navigation/race_ghost.h"
#include "../radio/espnow_kiroule.h"
#include "../core/buzzer.h"

namespace esperdu::ui {

static void onRaceToggleClick(lv_event_t*) {
    g_race_ghost.toggleSegment();
    g_espnow.sendRaceTrigger(g_race_ghost.isActive());
}

static void onParkingJoinClick(lv_event_t*) {
    g_espnow.startParkingJoin(10);
}

lv_obj_t* ScreenKiroule::create() {
    scr_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr_, LV_OBJ_FLAG_SCROLLABLE);

    status_bar_.create(scr_);

    // --- TOP CARD: Mode Race Ghost / Spéciale Enduro ---
    lv_obj_t* c_race = lv_obj_create(scr_);
    styleDarkCard(c_race, 16);
    lv_obj_set_size(c_race, DISPLAY_WIDTH - 24, 240);
    lv_obj_set_pos(c_race, 12, 54);

    lv_obj_t* h_race = lv_label_create(c_race);
    lv_label_set_text(h_race, "MODE RACE · GHOST PR");
    lv_obj_set_style_text_font(h_race, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(h_race, col(kColCyan), 0);
    lv_obj_align(h_race, LV_ALIGN_TOP_LEFT, 4, 0);

    lbl_delta_ = lv_label_create(c_race);
    lv_label_set_text(lbl_delta_, "0.0 s");
    lv_obj_set_style_text_font(lbl_delta_, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(lbl_delta_, col(kColNeonGreen), 0);
    lv_obj_align(lbl_delta_, LV_ALIGN_CENTER, 0, -24);

    lbl_seg_time_ = lv_label_create(c_race);
    lv_label_set_text(lbl_seg_time_, "Chrono: 00:00.0  ·  Ref 22 km/h");
    lv_obj_set_style_text_font(lbl_seg_time_, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_seg_time_, col(kColTextMuted), 0);
    lv_obj_align(lbl_seg_time_, LV_ALIGN_CENTER, 0, 26);

    lv_obj_t* btn_race = lv_btn_create(c_race);
    lv_obj_set_size(btn_race, DISPLAY_WIDTH - 64, 54);
    lv_obj_align(btn_race, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(btn_race, col(0x18261E), 0);
    lv_obj_set_style_border_color(btn_race, col(kColNeonGreen), 0);
    lv_obj_set_style_border_width(btn_race, 2, 0);
    lv_obj_set_style_radius(btn_race, 12, 0);
    lv_obj_add_event_cb(btn_race, onRaceToggleClick, LV_EVENT_CLICKED, nullptr);

    lbl_race_btn_ = lv_label_create(btn_race);
    lv_label_set_text(lbl_race_btn_, "START SPECIALE GHOST");
    lv_obj_set_style_text_font(lbl_race_btn_, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_race_btn_, col(kColNeonGreen), 0);
    lv_obj_center(lbl_race_btn_);

    // --- BOTTOM CARD: Kiroule Group (ESP-NOW + LoRa) & Parking Join 10s ---
    lv_obj_t* c_kir = lv_obj_create(scr_);
    styleDarkCard(c_kir, 16);
    lv_obj_set_size(c_kir, DISPLAY_WIDTH - 24, 278);
    lv_obj_set_pos(c_kir, 12, 308);

    lbl_group_ = lv_label_create(c_kir);
    lv_label_set_text(lbl_group_, "KIROULE · GROUPE #4846 (0 potes)");
    lv_obj_set_style_text_font(lbl_group_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_group_, col(kColOrange), 0);
    lv_obj_align(lbl_group_, LV_ALIGN_TOP_LEFT, 4, 0);

    lbl_peers_ = lv_label_create(c_kir);
    lv_label_set_text(lbl_peers_, "Aucun pote detecte.\nAppuyez sur Parking Join au depart !");
    lv_obj_set_style_text_font(lbl_peers_, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_peers_, col(kColTextMain), 0);
    lv_obj_set_pos(lbl_peers_, 4, 34);

    lv_obj_t* btn_join = lv_btn_create(c_kir);
    lv_obj_set_size(btn_join, DISPLAY_WIDTH - 64, 56);
    lv_obj_align(btn_join, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(btn_join, col(0x2A1C0E), 0);
    lv_obj_set_style_border_color(btn_join, col(kColOrange), 0);
    lv_obj_set_style_border_width(btn_join, 2, 0);
    lv_obj_set_style_radius(btn_join, 12, 0);
    lv_obj_add_event_cb(btn_join, onParkingJoinClick, LV_EVENT_CLICKED, nullptr);

    lbl_join_btn_ = lv_label_create(btn_join);
    lv_label_set_text(lbl_join_btn_, "PARKING JOIN (10s)");
    lv_obj_set_style_text_font(lbl_join_btn_, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_join_btn_, col(kColOrange), 0);
    lv_obj_center(lbl_join_btn_);

    return scr_;
}

void ScreenKiroule::update(const TelemetrySnapshot& snap) {
    if (!scr_) return;
    status_bar_.update(snap);

    char buf[64];
    if (snap.ghost_active) {
        snprintf(buf, sizeof(buf), "%+.1f s", snap.ghost_delta_s);
        lv_label_set_text(lbl_delta_, buf);
        lv_obj_set_style_text_color(lbl_delta_,
            snap.ghost_delta_s <= 0.0f ? col(kColNeonGreen) : col(kColRed), 0);

        const uint32_t s = snap.segment_elapsed_ms / 1000;
        const uint32_t tenths = (snap.segment_elapsed_ms % 1000) / 100;
        snprintf(buf, sizeof(buf), "Chrono: %02lu:%02lu.%lu  ·  Ref %.0f km/h",
                 static_cast<unsigned long>(s / 60),
                 static_cast<unsigned long>(s % 60),
                 static_cast<unsigned long>(tenths),
                 g_race_ghost.referenceSpeedKmh());
        lv_label_set_text(lbl_seg_time_, buf);
        lv_label_set_text(lbl_race_btn_, "STOP SPECIALE");
    } else {
        lv_label_set_text(lbl_delta_, "PRET");
        lv_obj_set_style_text_color(lbl_delta_, col(kColCyan), 0);
        snprintf(buf, sizeof(buf), "Ghost PR : %.0f km/h moy.", g_race_ghost.referenceSpeedKmh());
        lv_label_set_text(lbl_seg_time_, buf);
        lv_label_set_text(lbl_race_btn_, "START SPECIALE GHOST");
    }

    snprintf(buf, sizeof(buf), "KIROULE · #%04X (%u potes)",
             snap.kiroule_group_id, snap.lora_peer_count);
    lv_label_set_text(lbl_group_, buf);

    if (snap.kiroule_join_active) {
        snprintf(buf, sizeof(buf), "SYNCHRO EN COURS... %us", snap.kiroule_join_rem_s);
        lv_label_set_text(lbl_join_btn_, buf);
    } else {
        lv_label_set_text(lbl_join_btn_, "PARKING JOIN (10s)");
    }

    char peers_txt[256] = "";
    int shown = 0;
    for (size_t i = 0; i < MAX_LORA_PEERS && shown < 4; ++i) {
        const auto& p = snap.lora_peers[i];
        if (!p.valid) continue;
        const double dist = haversineDistanceM(snap.lat, snap.lon, p.lat, p.lon);
        char line[64];
        snprintf(line, sizeof(line), "%s%-9s  %4.0f m  %d dBm\n",
                 p.sos ? "[SOS] " : "• ", p.callsign, dist, p.rssi);
        strncat(peers_txt, line, sizeof(peers_txt) - strlen(peers_txt) - 1);
        shown++;
    }
    if (shown == 0) {
        lv_label_set_text(lbl_peers_, "Aucun pote detecte.\nAppuyez sur Parking Join au depart !");
    } else {
        lv_label_set_text(lbl_peers_, peers_txt);
    }
}

} // namespace esperdu::ui
