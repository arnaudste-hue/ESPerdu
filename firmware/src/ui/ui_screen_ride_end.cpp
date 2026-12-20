#include "ui_screen_ride_end.h"
#include <stdio.h>
#include <string.h>
#include "ui_theme.h"
#include "boards/board_config.h"
#include "../core/lap_manager.h"
#include "../core/ride_history.h"
#include "../safety/bike_alarm.h"
#include "../storage/gpx_recorder.h"

#ifdef ARDUINO
#include <Arduino.h>
#include "../core/buzzer.h"
#endif

namespace esperdu::ui {

static void formatCompactDuration(char* out, size_t out_len, uint32_t secs) {
    const uint32_t h = secs / 3600U;
    const uint32_t m = (secs % 3600U) / 60U;
    const uint32_t s = secs % 60U;
    if (h > 0) {
        snprintf(out, out_len, "%uh%02u", static_cast<unsigned>(h), static_cast<unsigned>(m));
    } else {
        snprintf(out, out_len, "%02u:%02u", static_cast<unsigned>(m), static_cast<unsigned>(s));
    }
}

uint32_t ScreenRideEnd::estimateCaloriesKcal(float distance_km, float elev_gain_m,
                                             uint32_t moving_s, uint16_t avg_hr_bpm) {
    if (distance_km <= 0.01f && moving_s == 0) return 0;
    float kcal = (distance_km * 32.0f) + (elev_gain_m * 0.45f);
    if (kcal < 1.0f && moving_s > 0) {
        kcal = (static_cast<float>(moving_s) / 60.0f) * 7.5f;
    }
    if (avg_hr_bpm >= 100 && avg_hr_bpm <= 210) {
        const float hr_factor = 0.85f + ((static_cast<float>(avg_hr_bpm) - 100.0f) / 110.0f) * 0.35f;
        kcal *= hr_factor;
    }
    return static_cast<uint32_t>(kcal + 0.5f);
}

void ScreenRideEnd::setCallbacks(ActionCallback on_resume,
                                 ActionCallback on_save,
                                 ActionCallback on_discard) {
    on_resume_ = on_resume;
    on_save_ = on_save;
    on_discard_ = on_discard;
}

void ScreenRideEnd::setSyncCallbacks(ActionCallback on_cloud_sync,
                                     ActionCallback on_local_portal,
                                     ActionCallback on_sync_later) {
    on_cloud_sync_ = on_cloud_sync;
    on_local_portal_ = on_local_portal;
    on_sync_later_ = on_sync_later;
}

void ScreenRideEnd::clearModal() {
    if (modal_) {
        lv_obj_del(modal_);
        modal_ = nullptr;
    }
    lbl_pause_dist_ = nullptr;
    lbl_pause_dplus_ = nullptr;
    lbl_pause_time_ = nullptr;
    btn_discard_ = nullptr;
    lbl_discard_ = nullptr;
    sync_card_ = nullptr;
    lbl_sync_status_ = nullptr;
    lbl_sync_detail_ = nullptr;
    bar_sync_ = nullptr;
    lbl_sync_pct_ = nullptr;
    btn_cloud_sync_ = nullptr;
    discard_armed_ = false;
}

void ScreenRideEnd::createBaseModal() {
    clearModal();
    modal_ = lv_obj_create(lv_layer_top());
    lv_obj_set_size(modal_, DISPLAY_WIDTH, DISPLAY_HEIGHT);
    lv_obj_set_pos(modal_, 0, 0);
    lv_obj_set_style_bg_color(modal_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(modal_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(modal_, 0, 0);
    lv_obj_set_style_radius(modal_, 0, 0);
    lv_obj_set_style_pad_all(modal_, 14, 0);
    lv_obj_clear_flag(modal_, LV_OBJ_FLAG_SCROLLABLE);
}

void ScreenRideEnd::populateSavedSummaryFromSnapshot(const TelemetrySnapshot& snap,
                                                     bool gpx_saved, bool fit_saved,
                                                     uint16_t avg_hr, uint16_t max_hr) {
    SavedRideSummary s{};
    snprintf(s.bikeName, sizeof(s.bikeName), "%s", snap.active_bike_name);
    s.distanceKm = snap.ride_distance_m / 1000.0f;
    s.ascentM = snap.elev_gain_m;
    s.descentM = snap.elev_loss_m;
    s.durationS = snap.ride_elapsed_s;
    s.movingTimeS = snap.ride_moving_s;
    s.avgSpeedKmh = snap.ride_avg_speed_kmh;
    s.maxSpeedKmh = snap.ride_max_speed_kmh;

    uint16_t resolved_avg_hr = avg_hr;
#ifdef ARDUINO
    if (resolved_avg_hr == 0) resolved_avg_hr = g_recorder.sessionAvgHr();
#endif
    if (resolved_avg_hr == 0) resolved_avg_hr = g_lap_manager.currentLap().avgHr;
    if (resolved_avg_hr == 0) resolved_avg_hr = snap.hr_bpm;

    uint16_t resolved_max_hr = max_hr;
#ifdef ARDUINO
    if (resolved_max_hr == 0) resolved_max_hr = g_recorder.sessionMaxHr();
#endif
    if (resolved_max_hr < resolved_avg_hr) resolved_max_hr = resolved_avg_hr;

    s.avgHr = resolved_avg_hr;
    s.maxHr = resolved_max_hr;
    s.caloriesKcal = estimateCaloriesKcal(s.distanceKm, s.ascentM, s.movingTimeS, s.avgHr);
    s.jumpCount = snap.jump_count;
    s.bestJumpM = snap.best_jump_dist_m;
    s.lapCount = (g_lap_manager.lapCount() > 0)
                     ? static_cast<uint16_t>(g_lap_manager.lapCount())
                     : snap.lap_count;
    s.gpxSaved = gpx_saved;
    s.fitSaved = fit_saved;
#ifdef ARDUINO
    if (g_recorder.currentPath()) {
        snprintf(s.gpxPath, sizeof(s.gpxPath), "%s", g_recorder.currentPath());
    }
    if (g_recorder.currentFitPath()) {
        snprintf(s.fitPath, sizeof(s.fitPath), "%s", g_recorder.currentFitPath());
    }
#endif
    saved_summary_ = s;
}

// ---------------------------------------------------------------------------
// Button callbacks
// ---------------------------------------------------------------------------
void ScreenRideEnd::onResumeBtn(lv_event_t* e) {
    auto* self = static_cast<ScreenRideEnd*>(lv_event_get_user_data(e));
    if (!self) return;
#ifdef ARDUINO
    g_buzzer.play(SoundPattern::CLICK);
#endif
    ActionCallback cb = self->on_resume_;
    self->hideSummary();
    if (cb) cb();
}

void ScreenRideEnd::onSaveBtn(lv_event_t* e) {
    auto* self = static_cast<ScreenRideEnd*>(lv_event_get_user_data(e));
    if (!self) return;
#ifdef ARDUINO
    g_buzzer.play(SoundPattern::REC_STOP);
#endif
    // Snapshot live metrics & paths BEFORE on_save_ resets recorder/lap state
    bool had_gpx = false;
    bool had_fit = false;
#ifdef ARDUINO
    had_gpx = (g_recorder.currentPath() && g_recorder.currentPath()[0] != '\0');
    had_fit = (g_recorder.currentFitPath() && g_recorder.currentFitPath()[0] != '\0');
    self->last_snap_ = g_telemetry.getSnapshot();
#endif
    self->populateSavedSummaryFromSnapshot(self->last_snap_, had_gpx, had_fit,
                                           self->summary_avg_hr_, 0);
    ActionCallback cb = self->on_save_;
    if (cb) cb();

    // Advance automatically to Step 2 unless callback already transitioned away
    if (self->step_ == RideEndStep::PAUSE_MENU) {
        self->showSavedSummary(self->saved_summary_);
    }
}

void ScreenRideEnd::onDiscardBtn(lv_event_t* e) {
    auto* self = static_cast<ScreenRideEnd*>(lv_event_get_user_data(e));
    if (!self) return;
#ifdef ARDUINO
    g_buzzer.play(SoundPattern::CLICK);
#endif
    if (!self->discard_armed_) {
        self->discard_armed_ = true;
        if (self->lbl_discard_) lv_label_set_text(self->lbl_discard_, "CONFIRMER SUPPRESSION ?");
        if (self->btn_discard_) {
            lv_obj_set_style_bg_color(self->btn_discard_, col(kColRed), 0);
        }
        return;
    }
    ActionCallback cb = self->on_discard_;
    self->hideSummary();
    if (cb) cb();
}

void ScreenRideEnd::onGoSyncBtn(lv_event_t* e) {
    auto* self = static_cast<ScreenRideEnd*>(lv_event_get_user_data(e));
    if (!self) return;
#ifdef ARDUINO
    g_buzzer.play(SoundPattern::CLICK);
#endif
    self->showSyncScreen(RideSyncUiState::IDLE, "Choisissez un mode de transfert");
}

void ScreenRideEnd::onCloseSummaryBtn(lv_event_t* e) {
    auto* self = static_cast<ScreenRideEnd*>(lv_event_get_user_data(e));
    if (!self) return;
#ifdef ARDUINO
    g_buzzer.play(SoundPattern::CLICK);
#endif
    self->hideSummary();
}

void ScreenRideEnd::onCloudSyncBtn(lv_event_t* e) {
    auto* self = static_cast<ScreenRideEnd*>(lv_event_get_user_data(e));
    if (!self) return;
#ifdef ARDUINO
    g_buzzer.play(SoundPattern::CLICK);
#endif
    if (self->on_cloud_sync_) {
        self->on_cloud_sync_();
    } else {
        self->setSyncState(RideSyncUiState::QUEUED, 0, "En attente (Cloud non configure)");
    }
}

void ScreenRideEnd::onLocalPortalBtn(lv_event_t* e) {
    auto* self = static_cast<ScreenRideEnd*>(lv_event_get_user_data(e));
    if (!self) return;
#ifdef ARDUINO
    g_buzzer.play(SoundPattern::CLICK);
#endif
    if (self->on_local_portal_) {
        self->on_local_portal_();
    }
}

void ScreenRideEnd::onSyncLaterBtn(lv_event_t* e) {
    auto* self = static_cast<ScreenRideEnd*>(lv_event_get_user_data(e));
    if (!self) return;
#ifdef ARDUINO
    g_buzzer.play(SoundPattern::CLICK);
#endif
    ActionCallback cb = self->on_sync_later_;
    self->hideSummary();
    if (cb) cb();
}

void ScreenRideEnd::onDisarmBtnEvent(lv_event_t* e) {
    auto* self = static_cast<ScreenRideEnd*>(lv_event_get_user_data(e));
    if (!self) return;
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING) {
        self->disarm_btn_pressed_ = true;
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        self->disarm_btn_pressed_ = false;
    }
}

// ---------------------------------------------------------------------------
// Step 1: Pause / End-of-Ride Menu
// ---------------------------------------------------------------------------
void ScreenRideEnd::showPauseMenu(const TelemetrySnapshot& snap) {
    last_snap_ = snap;
    step_ = RideEndStep::PAUSE_MENU;
    createBaseModal();

    lv_obj_t* title = lv_label_create(modal_);
    lv_label_set_text(title, "PAUSE / FIN DE SORTIE");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, col(kColYellow), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 4, 8);

    lv_obj_t* lbl_bike = lv_label_create(modal_);
    lv_label_set_text(lbl_bike, snap.active_bike_name);
    lv_obj_set_style_text_font(lbl_bike, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_bike, col(kColTextMuted), 0);
    lv_obj_align(lbl_bike, LV_ALIGN_TOP_LEFT, 4, 36);

    // Live preview 3-column card (km | D+ | Temps)
    const int full_w = DISPLAY_WIDTH - 28;
    const int col_w = (full_w - 16) / 3;
    const int preview_y = 74;

    auto makePreviewCard = [&](int idx, const char* cap, uint32_t accent, lv_obj_t*& out_lbl) {
        lv_obj_t* c = lv_obj_create(modal_);
        styleDarkCard(c, 14);
        lv_obj_set_size(c, col_w, 108);
        lv_obj_set_pos(c, idx * (col_w + 8), preview_y);

        lv_obj_t* lcap = lv_label_create(c);
        lv_label_set_text(lcap, cap);
        lv_obj_set_style_text_font(lcap, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lcap, col(kColTextMuted), 0);
        lv_obj_align(lcap, LV_ALIGN_TOP_LEFT, 2, 2);

        out_lbl = lv_label_create(c);
        lv_label_set_text(out_lbl, "--");
        lv_obj_set_style_text_font(out_lbl, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(out_lbl, col(accent), 0);
        lv_obj_align(out_lbl, LV_ALIGN_BOTTOM_LEFT, 2, -4);
    };

    makePreviewCard(0, "DISTANCE", kColNeonGreen, lbl_pause_dist_);
    makePreviewCard(1, "D+ CUMULE", kColCyan,     lbl_pause_dplus_);
    makePreviewCard(2, "TEMPS",     kColTextMain, lbl_pause_time_);

    // 3 explicit big action buttons
    auto makeStep1Btn = [&](int y_pos, const char* text, uint32_t bg_hex,
                            uint32_t border_hex, uint32_t txt_hex,
                            lv_event_cb_t cb, lv_obj_t** btn_out, lv_obj_t** lbl_out) {
        lv_obj_t* b = lv_btn_create(modal_);
        styleDarkCard(b, 16);
        lv_obj_set_size(b, full_w, 84);
        lv_obj_set_pos(b, 0, y_pos);
        lv_obj_set_style_bg_color(b, col(bg_hex), 0);
        lv_obj_set_style_border_color(b, col(border_hex), 0);
        lv_obj_set_style_border_width(b, 2, 0);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, this);

        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, text);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(l, col(txt_hex), 0);
        lv_obj_center(l);

        if (btn_out) *btn_out = b;
        if (lbl_out) *lbl_out = l;
    };

    makeStep1Btn(226, "REPRENDRE LA SORTIE",    0x0B2430, kColCyan,      kColCyan,      onResumeBtn,  nullptr,       nullptr);
    makeStep1Btn(326, "ENREGISTRER LA SORTIE",  0x0D2E16, kColNeonGreen, kColNeonGreen, onSaveBtn,    nullptr,       nullptr);
    makeStep1Btn(426, "SUPPRIMER LA SORTIE",    0x240D0D, kColRed,       kColTextMain,  onDiscardBtn, &btn_discard_, &lbl_discard_);

    // Update live preview values
    lv_label_set_text_fmt(lbl_pause_dist_, "%.2f km", static_cast<double>(snap.ride_distance_m / 1000.0f));
    lv_label_set_text_fmt(lbl_pause_dplus_, "+%.0f m", static_cast<double>(snap.elev_gain_m));
    char tbuf[16];
    formatCompactDuration(tbuf, sizeof(tbuf), snap.ride_elapsed_s);
    lv_label_set_text(lbl_pause_time_, tbuf);
}

// ---------------------------------------------------------------------------
// Step 2: Saved Ride Summary
// ---------------------------------------------------------------------------
void ScreenRideEnd::showSavedSummary(const TelemetrySnapshot& snap, bool gpx_saved, bool fit_saved,
                                     uint16_t avg_hr, uint16_t max_hr) {
    populateSavedSummaryFromSnapshot(snap, gpx_saved, fit_saved, avg_hr, max_hr);
    showSavedSummary(saved_summary_);
}

void ScreenRideEnd::showSavedSummary(const SavedRideSummary& s) {
    saved_summary_ = s;
    step_ = RideEndStep::SAVED_SUMMARY;
    createBaseModal();

    lv_obj_t* title = lv_label_create(modal_);
    lv_label_set_text(title, "SORTIE SAUVEGARDEE");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, col(kColNeonGreen), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 4, 4);

    lv_obj_t* lbl_bike = lv_label_create(modal_);
    lv_label_set_text(lbl_bike, s.bikeName[0] ? s.bikeName : "Velo");
    lv_obj_set_style_text_font(lbl_bike, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_bike, col(kColTextMuted), 0);
    lv_obj_align(lbl_bike, LV_ALIGN_TOP_RIGHT, -4, 8);

    // 2x4 metrics grid
    const int full_w = DISPLAY_WIDTH - 28;
    const int card_w = (full_w - 10) / 2;
    const int card_h = 78;
    const int start_y = 38;
    const int gap = 10;

    auto makeStatCard = [&](int row, int col_idx, const char* cap, const char* val, uint32_t accent) {
        lv_obj_t* card = lv_obj_create(modal_);
        styleDarkCard(card, 14);
        lv_obj_set_size(card, card_w, card_h);
        lv_obj_set_pos(card, col_idx * (card_w + gap), start_y + row * (card_h + gap));

        lv_obj_t* lcap = lv_label_create(card);
        lv_label_set_text(lcap, cap);
        lv_obj_set_style_text_font(lcap, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lcap, col(kColTextMuted), 0);
        lv_obj_align(lcap, LV_ALIGN_TOP_LEFT, 2, 0);

        lv_obj_t* lval = lv_label_create(card);
        lv_label_set_text(lval, val);
        lv_obj_set_style_text_font(lval, &lv_font_montserrat_18, 0);
        lv_obj_set_style_text_color(lval, col(accent), 0);
        lv_obj_align(lval, LV_ALIGN_BOTTOM_LEFT, 2, 0);
    };

    char b0[32], b1[32], b2[32], b3[32], b4[32], b5[32], b6[32], b7[32];
    snprintf(b0, sizeof(b0), "%.2f km", static_cast<double>(s.distanceKm));
    snprintf(b1, sizeof(b1), "+%.0f / -%.0f m", static_cast<double>(s.ascentM), static_cast<double>(s.descentM));

    char t_mov[12], t_tot[12];
    formatCompactDuration(t_mov, sizeof(t_mov), s.movingTimeS);
    formatCompactDuration(t_tot, sizeof(t_tot), s.durationS);
    snprintf(b2, sizeof(b2), "%s / %s", t_mov, t_tot);

    snprintf(b3, sizeof(b3), "%.1f / %.1f", static_cast<double>(s.avgSpeedKmh), static_cast<double>(s.maxSpeedKmh));

    if (s.avgHr > 0) {
        snprintf(b4, sizeof(b4), "%u / %u bpm", static_cast<unsigned>(s.avgHr), static_cast<unsigned>(s.maxHr));
    } else {
        snprintf(b4, sizeof(b4), "-- bpm");
    }
    snprintf(b5, sizeof(b5), "%lu kcal", static_cast<unsigned long>(s.caloriesKcal));
    if (s.jumpCount > 0) {
        snprintf(b6, sizeof(b6), "%u (%.1fm)", static_cast<unsigned>(s.jumpCount), static_cast<double>(s.bestJumpM));
    } else {
        snprintf(b6, sizeof(b6), "0");
    }
    snprintf(b7, sizeof(b7), "%u", static_cast<unsigned>(s.lapCount));

    makeStatCard(0, 0, "DISTANCE",        b0, kColNeonGreen);
    makeStatCard(0, 1, "D+ / D-",         b1, kColCyan);
    makeStatCard(1, 0, "MOUV / TOTAL",    b2, kColTextMain);
    makeStatCard(1, 1, "VMOY / VMAX",     b3, kColTextMain);
    makeStatCard(2, 0, "FC MOY / MAX",    b4, kColRed);
    makeStatCard(2, 1, "CALORIES EST.",   b5, kColOrange);
    makeStatCard(3, 0, "SAUTS MTB",       b6, kColYellow);
    makeStatCard(3, 1, "TOURS (LAPS)",    b7, kColBlue);

    // File save confirmation banner
    lv_obj_t* file_pill = lv_obj_create(modal_);
    styleDarkCard(file_pill, 12);
    lv_obj_set_size(file_pill, full_w, 46);
    lv_obj_set_pos(file_pill, 0, 396);
    lv_obj_set_style_border_color(file_pill, col(kColNeonGreen), 0);

    lv_obj_t* lbl_files = lv_label_create(file_pill);
    if (s.gpxSaved && s.fitSaved) {
        lv_label_set_text(lbl_files, LV_SYMBOL_OK " Fichiers SD : .GPX + .FIT enregistres");
    } else if (s.fitSaved) {
        lv_label_set_text(lbl_files, LV_SYMBOL_OK " Fichier SD : .FIT enregistre");
    } else {
        lv_label_set_text(lbl_files, LV_SYMBOL_OK " Fichier SD : .GPX enregistre");
    }
    lv_obj_set_style_text_font(lbl_files, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_files, col(kColNeonGreen), 0);
    lv_obj_center(lbl_files);

    // Bottom buttons: Synchroniser -> (primary) + Fermer
    lv_obj_t* btn_sync = lv_btn_create(modal_);
    styleDarkCard(btn_sync, 14);
    lv_obj_set_size(btn_sync, full_w, 60);
    lv_obj_align(btn_sync, LV_ALIGN_BOTTOM_MID, 0, -56);
    lv_obj_set_style_bg_color(btn_sync, col(0x0B2430), 0);
    lv_obj_set_style_border_color(btn_sync, col(kColCyan), 0);
    lv_obj_set_style_border_width(btn_sync, 2, 0);
    lv_obj_add_event_cb(btn_sync, onGoSyncBtn, LV_EVENT_CLICKED, this);

    lv_obj_t* lbl_sync = lv_label_create(btn_sync);
    lv_label_set_text(lbl_sync, "SYNCHRONISER ->");
    lv_obj_set_style_text_font(lbl_sync, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_sync, col(kColCyan), 0);
    lv_obj_center(lbl_sync);

    lv_obj_t* btn_close = lv_btn_create(modal_);
    styleDarkCard(btn_close, 12);
    lv_obj_set_size(btn_close, full_w, 46);
    lv_obj_align(btn_close, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_event_cb(btn_close, onCloseSummaryBtn, LV_EVENT_CLICKED, this);

    lv_obj_t* lbl_close = lv_label_create(btn_close);
    lv_label_set_text(lbl_close, "FERMER");
    lv_obj_set_style_text_font(lbl_close, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_close, col(kColTextMuted), 0);
    lv_obj_center(lbl_close);
}

// ---------------------------------------------------------------------------
// Step 3: Post-Ride Synchronization Screen
// ---------------------------------------------------------------------------
void ScreenRideEnd::showSyncScreen(RideSyncUiState initial_state, const char* detail) {
    step_ = RideEndStep::POST_SYNC;
    sync_state_ = initial_state;
    sync_progress_pct_ = (initial_state == RideSyncUiState::DONE) ? 100 : 0;
    snprintf(sync_detail_, sizeof(sync_detail_), "%s",
             (detail && detail[0] != '\0') ? detail : "Transfert .FIT / .GPX");
    createBaseModal();

    const int full_w = DISPLAY_WIDTH - 28;

    lv_obj_t* title = lv_label_create(modal_);
    lv_label_set_text(title, "SYNCHRONISATION");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, col(kColCyan), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 4, 6);

    const size_t pending = g_ride_history.pendingSyncCount();
    lv_obj_t* lbl_pend = lv_label_create(modal_);
    lv_label_set_text_fmt(lbl_pend, "File : %u", static_cast<unsigned>(pending));
    lv_obj_set_style_text_font(lbl_pend, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_pend, col(pending > 0 ? kColOrange : kColNeonGreen), 0);
    lv_obj_align(lbl_pend, LV_ALIGN_TOP_RIGHT, -4, 10);

    // Live sync status card + progress bar
    sync_card_ = lv_obj_create(modal_);
    styleDarkCard(sync_card_, 16);
    lv_obj_set_size(sync_card_, full_w, 184);
    lv_obj_set_pos(sync_card_, 0, 50);
    lv_obj_set_style_border_width(sync_card_, 2, 0);

    lbl_sync_status_ = lv_label_create(sync_card_);
    lv_obj_set_style_text_font(lbl_sync_status_, &lv_font_montserrat_20, 0);
    lv_obj_align(lbl_sync_status_, LV_ALIGN_TOP_LEFT, 4, 6);

    lbl_sync_pct_ = lv_label_create(sync_card_);
    lv_obj_set_style_text_font(lbl_sync_pct_, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_sync_pct_, col(kColTextMain), 0);
    lv_obj_align(lbl_sync_pct_, LV_ALIGN_TOP_RIGHT, -4, 8);

    bar_sync_ = lv_bar_create(sync_card_);
    lv_obj_set_size(bar_sync_, full_w - 32, 16);
    lv_obj_align(bar_sync_, LV_ALIGN_CENTER, 0, -4);
    lv_bar_set_range(bar_sync_, 0, 100);
    lv_obj_set_style_bg_color(bar_sync_, col(kColCardBorder), LV_PART_MAIN);
    lv_obj_set_style_radius(bar_sync_, 8, LV_PART_MAIN);
    lv_obj_set_style_radius(bar_sync_, 8, LV_PART_INDICATOR);

    lbl_sync_detail_ = lv_label_create(sync_card_);
    lv_obj_set_width(lbl_sync_detail_, full_w - 32);
    lv_label_set_long_mode(lbl_sync_detail_, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(lbl_sync_detail_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_sync_detail_, col(kColTextMuted), 0);
    lv_obj_align(lbl_sync_detail_, LV_ALIGN_BOTTOM_LEFT, 4, -8);

    // 3 action buttons
    auto makeSyncBtn = [&](int y_pos, const char* txt, uint32_t bg_hex,
                           uint32_t border_hex, uint32_t txt_hex,
                           lv_event_cb_t cb, lv_obj_t** out_btn) {
        lv_obj_t* b = lv_btn_create(modal_);
        styleDarkCard(b, 14);
        lv_obj_set_size(b, full_w, 78);
        lv_obj_set_pos(b, 0, y_pos);
        lv_obj_set_style_bg_color(b, col(bg_hex), 0);
        lv_obj_set_style_border_color(b, col(border_hex), 0);
        lv_obj_set_style_border_width(b, 2, 0);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, this);

        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, txt);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_18, 0);
        lv_obj_set_style_text_color(l, col(txt_hex), 0);
        lv_obj_center(l);
        if (out_btn) *out_btn = b;
    };

    makeSyncBtn(262, "SYNC CLOUD WI-FI",             0x0D2E16, kColNeonGreen, kColNeonGreen, onCloudSyncBtn,   &btn_cloud_sync_);
    makeSyncBtn(356, "PORTAIL WI-FI (esperdu.local)", 0x0B2430, kColCyan,      kColCyan,      onLocalPortalBtn, nullptr);
    makeSyncBtn(450, "PLUS TARD (FILE D'ATTENTE)",    0x1B160C, kColOrange,    kColOrange,    onSyncLaterBtn,   nullptr);

    applySyncStateUi();
}

void ScreenRideEnd::applySyncStateUi() {
    if (step_ != RideEndStep::POST_SYNC || !lbl_sync_status_) return;

    uint32_t accent = kColCyan;
    const char* title = "PRETE A SYNCHRONISER";
    bool busy = false;

    switch (sync_state_) {
        case RideSyncUiState::IDLE:
            accent = kColCyan;
            title = "PRETE A SYNCHRONISER";
            break;
        case RideSyncUiState::CONNECTING_WIFI:
            accent = kColYellow;
            title = "CONNEXION WI-FI...";
            busy = true;
            break;
        case RideSyncUiState::UPLOADING:
            accent = kColCyan;
            title = "ENVOI EN COURS...";
            busy = true;
            break;
        case RideSyncUiState::DONE:
            accent = kColNeonGreen;
            title = LV_SYMBOL_OK " SYNCHRONISEE !";
            break;
        case RideSyncUiState::ERROR:
            accent = kColRed;
            title = "ERREUR SYNCHRO";
            break;
        case RideSyncUiState::QUEUED:
            accent = kColOrange;
            title = "EN FILE D'ATTENTE";
            break;
    }

    lv_label_set_text(lbl_sync_status_, title);
    lv_obj_set_style_text_color(lbl_sync_status_, col(accent), 0);
    lv_obj_set_style_border_color(sync_card_, col(accent), 0);
    lv_obj_set_style_bg_color(bar_sync_, col(accent), LV_PART_INDICATOR);
    lv_bar_set_value(bar_sync_, sync_progress_pct_, LV_ANIM_OFF);
    lv_label_set_text_fmt(lbl_sync_pct_, "%u%%", static_cast<unsigned>(sync_progress_pct_));
    lv_label_set_text(lbl_sync_detail_, sync_detail_);

    if (btn_cloud_sync_) {
        if (busy) {
            lv_obj_add_state(btn_cloud_sync_, LV_STATE_DISABLED);
            lv_obj_set_style_opa(btn_cloud_sync_, LV_OPA_50, 0);
        } else {
            lv_obj_clear_state(btn_cloud_sync_, LV_STATE_DISABLED);
            lv_obj_set_style_opa(btn_cloud_sync_, LV_OPA_COVER, 0);
        }
    }
}

void ScreenRideEnd::setSyncState(RideSyncUiState state, uint8_t progress_pct, const char* detail) {
    sync_state_ = state;
    sync_progress_pct_ = (progress_pct > 100U) ? 100U : progress_pct;
    if (detail) {
        snprintf(sync_detail_, sizeof(sync_detail_), "%s", detail);
    }
    if (step_ == RideEndStep::POST_SYNC) {
        applySyncStateUi();
    }
}

// Backward-compatible entry point
void ScreenRideEnd::showSummary(const TelemetrySnapshot& snap, uint16_t avg_hr_bpm) {
    summary_avg_hr_ = avg_hr_bpm;
    showPauseMenu(snap);
}

void ScreenRideEnd::hideSummary() {
    clearModal();
    step_ = RideEndStep::HIDDEN;
}

// ---------------------------------------------------------------------------
// Coffee-Stop Anti-Theft Alarm Modal
// ---------------------------------------------------------------------------
void ScreenRideEnd::showAlarmModal() {
    if (alarm_modal_) return;

    alarm_modal_ = lv_obj_create(lv_layer_top());
    lv_obj_set_size(alarm_modal_, DISPLAY_WIDTH, DISPLAY_HEIGHT);
    lv_obj_set_pos(alarm_modal_, 0, 0);
    lv_obj_set_style_bg_color(alarm_modal_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(alarm_modal_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(alarm_modal_, 0, 0);
    lv_obj_set_style_radius(alarm_modal_, 0, 0);
    lv_obj_set_style_pad_all(alarm_modal_, 18, 0);
    lv_obj_clear_flag(alarm_modal_, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* hdr = lv_label_create(alarm_modal_);
    lv_label_set_text(hdr, "PAUSE CAFE · ALARME ANTIVOL");
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(hdr, col(kColCyan), 0);
    lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 12);

    alarm_card_ = lv_obj_create(alarm_modal_);
    styleDarkCard(alarm_card_, 18);
    lv_obj_set_size(alarm_card_, DISPLAY_WIDTH - 36, 260);
    lv_obj_align(alarm_card_, LV_ALIGN_CENTER, 0, -40);
    lv_obj_set_style_border_width(alarm_card_, 2, 0);

    lbl_alarm_state_ = lv_label_create(alarm_card_);
    lv_label_set_text(lbl_alarm_state_, "ARMEE");
    lv_obj_set_style_text_font(lbl_alarm_state_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_alarm_state_, col(kColNeonGreen), 0);
    lv_obj_align(lbl_alarm_state_, LV_ALIGN_TOP_MID, 0, 16);

    lbl_alarm_countdown_ = lv_label_create(alarm_card_);
    lv_label_set_text(lbl_alarm_countdown_, "");
    lv_obj_set_style_text_font(lbl_alarm_countdown_, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(lbl_alarm_countdown_, col(kColTextMain), 0);
    lv_obj_align(lbl_alarm_countdown_, LV_ALIGN_CENTER, 0, 0);

    lbl_alarm_sub_ = lv_label_create(alarm_card_);
    lv_label_set_text(lbl_alarm_sub_, "Surveillance IMU active");
    lv_obj_set_style_text_font(lbl_alarm_sub_, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_alarm_sub_, col(kColTextMuted), 0);
    lv_obj_align(lbl_alarm_sub_, LV_ALIGN_BOTTOM_MID, 0, -18);

    bar_disarm_ = lv_bar_create(alarm_modal_);
    lv_obj_set_size(bar_disarm_, DISPLAY_WIDTH - 56, 14);
    lv_obj_align(bar_disarm_, LV_ALIGN_BOTTOM_MID, 0, -104);
    lv_bar_set_range(bar_disarm_, 0, 100);
    lv_bar_set_value(bar_disarm_, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar_disarm_, col(kColCardBorder), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar_disarm_, col(kColNeonGreen), LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar_disarm_, 7, LV_PART_MAIN);
    lv_obj_set_style_radius(bar_disarm_, 7, LV_PART_INDICATOR);

    lv_obj_t* btn_disarm = lv_btn_create(alarm_modal_);
    styleDarkCard(btn_disarm, 16);
    lv_obj_set_size(btn_disarm, DISPLAY_WIDTH - 36, 76);
    lv_obj_align(btn_disarm, LV_ALIGN_BOTTOM_MID, 0, -14);
    lv_obj_set_style_border_color(btn_disarm, col(kColOrange), 0);
    lv_obj_set_style_border_width(btn_disarm, 2, 0);
    lv_obj_add_event_cb(btn_disarm, onDisarmBtnEvent, LV_EVENT_ALL, this);

    lbl_disarm_hint_ = lv_label_create(btn_disarm);
    lv_label_set_text(lbl_disarm_hint_, "MAINTENIR 3s POUR DESARMER");
    lv_obj_set_style_text_font(lbl_disarm_hint_, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_disarm_hint_, col(kColTextMain), 0);
    lv_obj_center(lbl_disarm_hint_);
}

void ScreenRideEnd::hideAlarmModal() {
    if (alarm_modal_) {
        lv_obj_del(alarm_modal_);
        alarm_modal_ = nullptr;
        alarm_card_ = nullptr;
        lbl_alarm_state_ = nullptr;
        lbl_alarm_sub_ = nullptr;
        lbl_alarm_countdown_ = nullptr;
        bar_disarm_ = nullptr;
        lbl_disarm_hint_ = nullptr;
    }
    disarm_btn_pressed_ = false;
}

void ScreenRideEnd::updateAlarmOverlay() {
#ifdef ARDUINO
    const uint32_t now_ms = millis();
#else
    const uint32_t now_ms = 0;
#endif

    if (!g_bike_alarm.isActive()) {
        hideAlarmModal();
        return;
    }

    if (!alarm_modal_) {
        showAlarmModal();
    }

    g_bike_alarm.feedLongPress(disarm_btn_pressed_, now_ms);
    if (!g_bike_alarm.isActive()) {
        hideAlarmModal();
        return;
    }

    const BikeAlarmState st = g_bike_alarm.state();
    uint32_t accent = kColNeonGreen;
    switch (st) {
        case BikeAlarmState::ARMING:
            accent = kColCyan;
            lv_label_set_text(lbl_alarm_state_, "ARMEMENT EN COURS");
            lv_label_set_text_fmt(lbl_alarm_countdown_, "%u s",
                                  static_cast<unsigned>(g_bike_alarm.armingCountdownS(now_ms)));
            lv_label_set_text(lbl_alarm_sub_, "Stabilisez le velo...");
            break;

        case BikeAlarmState::ARMED:
            accent = kColNeonGreen;
            lv_label_set_text(lbl_alarm_state_, "VELO SURVEILLE");
            lv_label_set_text(lbl_alarm_countdown_, "OK");
            lv_label_set_text_fmt(lbl_alarm_sub_, "IMU actif · Alertes : %u",
                                  static_cast<unsigned>(g_bike_alarm.warningCount()));
            break;

        case BikeAlarmState::WARNING:
            accent = kColYellow;
            lv_label_set_text(lbl_alarm_state_, "SECOUSSE DETECTEE");
            lv_label_set_text(lbl_alarm_countdown_, "!");
            lv_label_set_text_fmt(lbl_alarm_sub_, "Delta %.2f G · 2 bips",
                                  static_cast<double>(g_bike_alarm.lastDeltaG()));
            break;

        case BikeAlarmState::TRIGGERED:
            accent = kColRed;
            lv_label_set_text(lbl_alarm_state_, "ALARME VOL DECLENCHEE");
            lv_label_set_text(lbl_alarm_countdown_, "SOS");
            lv_label_set_text(lbl_alarm_sub_, "Sirene + Alerte LoRa / Relay");
            break;

        default:
            break;
    }

    lv_obj_set_style_border_color(alarm_card_, col(accent), 0);
    lv_obj_set_style_text_color(lbl_alarm_state_, col(accent), 0);

    const int pct = static_cast<int>(g_bike_alarm.disarmHoldProgress(now_ms) * 100.0f);
    lv_bar_set_value(bar_disarm_, pct, LV_ANIM_OFF);
}

void ScreenRideEnd::update(const TelemetrySnapshot& snap) {
    last_snap_ = snap;
    if (step_ == RideEndStep::PAUSE_MENU && lbl_pause_dist_) {
        lv_label_set_text_fmt(lbl_pause_dist_, "%.2f km", static_cast<double>(snap.ride_distance_m / 1000.0f));
        lv_label_set_text_fmt(lbl_pause_dplus_, "+%.0f m", static_cast<double>(snap.elev_gain_m));
        char tbuf[16];
        formatCompactDuration(tbuf, sizeof(tbuf), snap.ride_elapsed_s);
        lv_label_set_text(lbl_pause_time_, tbuf);
    }
    updateAlarmOverlay();
}

} // namespace esperdu::ui
