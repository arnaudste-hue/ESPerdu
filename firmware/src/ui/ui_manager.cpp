#include "ui_manager.h"
#include <Arduino.h>
#include "boards/board_config.h"
#include "ui_theme.h"
#include "../core/telemetry.h"
#include "../core/config_manager.h"
#include "../core/lap_manager.h"
#include "../core/ride_history.h"
#include "../core/buzzer.h"
#include "../core/power_manager.h"
#include "../drivers/display_driver.h"
#include "../drivers/touch_driver.h"
#include "../drivers/imu_rtc_driver.h"
#include "../safety/crash_alert.h"
#include "../navigation/climb_pro.h"
#include "../navigation/waypoints.h"
#include "../navigation/race_ghost.h"
#include "../navigation/back_to_start.h"
#include "../storage/gpx_parser.h"
#include "../storage/gpx_recorder.h"
#include "../storage/fit_writer.h"
#include "../storage/cloud_sync.h"
#include "../storage/wifi_sync.h"
#include "../storage/sd_manager.h"
#include "../storage/map_tiles.h"

namespace esperdu::ui {

UiManager g_ui;

static lv_disp_draw_buf_t s_draw_buf;
static lv_disp_drv_t s_disp_drv;
static lv_indev_drv_t s_indev_drv;
static lv_color_t* s_buf1 = nullptr;
static lv_color_t* s_buf2 = nullptr;

static void lvglFlushCb(lv_disp_drv_t* disp, const lv_area_t* area, lv_color_t* color_p) {
    g_display.flush(area, color_p);
    lv_disp_flush_ready(disp);
}

static void lvglTouchReadCb(lv_indev_drv_t* drv, lv_indev_data_t* data) {
    g_touch.lvglReadCb(drv, data);
}

#if !defined(DISPLAY_IS_ROUND) || !DISPLAY_IS_ROUND
static void onGestureEvent(lv_event_t* /*e*/) {
    if (g_touch.isLocked()) return;
    const lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
    if (dir == LV_DIR_LEFT) {
        g_ui.nextScreen();
    } else if (dir == LV_DIR_RIGHT) {
        g_ui.prevScreen();
    }
}

static void onHistoryLoadTrack(const RideHistoryEntry& entry) {
    if (entry.gpxPath[0] != '\0' && g_gpx_track.loadFromSd(entry.gpxPath)) {
        g_climb_pro.analyze(g_gpx_track);
        g_waypoints.loadFromGpxFile(entry.gpxPath);
        g_buzzer.play(SoundPattern::GPS_FIX);
        g_ui.switchScreen(ActiveScreen::MAP);
    }
}

static void onHistoryStartGhost(const RideHistoryEntry& entry) {
    if (entry.gpxPath[0] != '\0' && g_gpx_track.loadFromSd(entry.gpxPath)) {
        g_climb_pro.analyze(g_gpx_track);
        g_waypoints.loadFromGpxFile(entry.gpxPath);
    }
    if (entry.avgSpeedKmh >= 3.0f) {
        g_race_ghost.setReferenceSpeedKmh(entry.avgSpeedKmh);
    }
    g_race_ghost.startSegment();
    g_buzzer.play(SoundPattern::REC_START);
    g_ui.switchScreen(ActiveScreen::MAP);
}

static void onRequestRideEnd() {
    g_ui.openRideEndSummary();
}
#endif

// Thread-safe shared state for non-blocking post-ride Cloud Sync (Core 0 -> LVGL Core 1)
struct AsyncSyncState {
    bool running = false;
    bool dirty = false;
    bool completed_rescan = false;
    RideSyncUiState ui_state = RideSyncUiState::IDLE;
    uint8_t progress_pct = 0;
    char detail[96] = "";
};

static portMUX_TYPE s_sync_mux = portMUX_INITIALIZER_UNLOCKED;
static AsyncSyncState s_sync_state{};

static void cloudSyncProgressCb(uint8_t pct, const char* statusText, void* /*ctx*/) {
    portENTER_CRITICAL(&s_sync_mux);
    s_sync_state.progress_pct = pct;
    s_sync_state.ui_state = (pct < 20) ? RideSyncUiState::CONNECTING_WIFI : RideSyncUiState::UPLOADING;
    if (statusText) {
        strlcpy(s_sync_state.detail, statusText, sizeof(s_sync_state.detail));
    }
    s_sync_state.dirty = true;
    portEXIT_CRITICAL(&s_sync_mux);
}

static void cloudSyncTask(void* /*param*/) {
    const CloudSyncBatchResult res = g_cloud_sync.syncPendingRides(cloudSyncProgressCb, nullptr);

    portENTER_CRITICAL(&s_sync_mux);
    if (res.wifiOk && res.failedCount == 0) {
        s_sync_state.ui_state = RideSyncUiState::DONE;
        s_sync_state.progress_pct = 100;
    } else if (!res.wifiOk) {
        s_sync_state.ui_state = RideSyncUiState::ERROR;
        s_sync_state.progress_pct = 0;
    } else {
        s_sync_state.ui_state = (res.uploadedCount > 0) ? RideSyncUiState::DONE : RideSyncUiState::ERROR;
        s_sync_state.progress_pct = 100;
    }
    strlcpy(s_sync_state.detail, res.message, sizeof(s_sync_state.detail));
    s_sync_state.running = false;
    s_sync_state.dirty = true;
    s_sync_state.completed_rescan = true;
    portEXIT_CRITICAL(&s_sync_mux);

    vTaskDelete(nullptr);
}

static void onRideResume() {
    g_recorder.resume();
    if (g_fit_writer.isOpen() && g_fit_writer.isPaused()) {
        const auto snap = g_telemetry.getSnapshot();
        const uint32_t fitTs = dateTimeToFitTimestamp(
            snap.year, snap.month, snap.day, snap.hour, snap.minute, snap.second);
        g_fit_writer.resume(fitTs);
    }
    g_buzzer.play(SoundPattern::CLICK);
}

static void onRideSave() {
    const auto snap = g_telemetry.getSnapshot();
    const uint16_t avgHr = g_recorder.sessionAvgHr();
    const uint16_t maxHr = g_recorder.sessionMaxHr();
    const bool hadFit = g_fit_writer.isOpen();
    if (hadFit) {
        g_recorder.setFitPath(g_fit_writer.currentPath());
    }

    const bool gpxSaved = g_recorder.stopAndClose();
    bool fitSaved = false;
    if (hadFit) {
        const uint32_t fitTs = dateTimeToFitTimestamp(
            snap.year, snap.month, snap.day, snap.hour, snap.minute, snap.second);
        fitSaved = g_fit_writer.finish(fitTs);
    }

    g_lap_manager.reset();
    g_back_to_start.reset();
    g_ride_history.scan();
    g_buzzer.play(SoundPattern::REC_STOP);

    g_ui.rideEnd().showSavedSummary(snap, gpxSaved, fitSaved, avgHr, maxHr);
}

static void onRideDiscard() {
    g_recorder.discardAndDelete();
    g_fit_writer.discardAndDelete();
    g_lap_manager.reset();
    g_back_to_start.reset();
    g_ride_history.scan();
    g_buzzer.play(SoundPattern::CLICK);
}

static void onCloudSync() {
    if (!g_cloud_sync.isConfigured()) {
        g_ui.rideEnd().setSyncState(RideSyncUiState::QUEUED, 0,
                                    "Configure Wi-Fi/Cloud sur esperdu.local");
        g_buzzer.play(SoundPattern::CLICK);
        return;
    }

    bool already_running = false;
    portENTER_CRITICAL(&s_sync_mux);
    if (s_sync_state.running) {
        already_running = true;
    } else {
        s_sync_state.running = true;
        s_sync_state.dirty = true;
        s_sync_state.completed_rescan = false;
        s_sync_state.ui_state = RideSyncUiState::CONNECTING_WIFI;
        s_sync_state.progress_pct = 5;
        strlcpy(s_sync_state.detail, "Connexion Wi-Fi...", sizeof(s_sync_state.detail));
    }
    portEXIT_CRITICAL(&s_sync_mux);

    if (already_running) return;

    g_buzzer.play(SoundPattern::CLICK);
    const BaseType_t ok = xTaskCreatePinnedToCore(
        cloudSyncTask, "esperdu_sync", 8192, nullptr, 1, nullptr, 0);
    if (ok != pdPASS) {
        portENTER_CRITICAL(&s_sync_mux);
        s_sync_state.running = false;
        s_sync_state.ui_state = RideSyncUiState::ERROR;
        s_sync_state.progress_pct = 0;
        strlcpy(s_sync_state.detail, "Erreur demarrage tache sync", sizeof(s_sync_state.detail));
        s_sync_state.dirty = true;
        portEXIT_CRITICAL(&s_sync_mux);
    }
}

static void onLocalPortal() {
    if (!g_wifi_sync.isRunning()) {
        g_wifi_sync.start();
    }
    g_ui.rideEnd().setSyncState(RideSyncUiState::DONE, 100,
                                "Portail http://esperdu.local actif");
    g_buzzer.play(SoundPattern::GPS_FIX);
}

static void onSyncLater() {
    g_ui.rideEnd().hideSummary();
    g_buzzer.play(SoundPattern::CLICK);
}

void UiManager::initLvglDrivers() {
    lv_init();

    // Double-buffered 40-line strips in PSRAM (~36 KB each)
    constexpr size_t kBufLines = 40;
    const size_t buf_pixels = DISPLAY_WIDTH * kBufLines;
    s_buf1 = static_cast<lv_color_t*>(ps_malloc(buf_pixels * sizeof(lv_color_t)));
    s_buf2 = static_cast<lv_color_t*>(ps_malloc(buf_pixels * sizeof(lv_color_t)));
    lv_disp_draw_buf_init(&s_draw_buf, s_buf1, s_buf2, buf_pixels);

    lv_disp_drv_init(&s_disp_drv);
    s_disp_drv.hor_res = DISPLAY_WIDTH;
    s_disp_drv.ver_res = DISPLAY_HEIGHT;
    s_disp_drv.flush_cb = lvglFlushCb;
    s_disp_drv.rounder_cb = DisplayDriver::rounderCb;
    s_disp_drv.draw_buf = &s_draw_buf;
    lv_disp_drv_register(&s_disp_drv);

    lv_indev_drv_init(&s_indev_drv);
    s_indev_drv.type = LV_INDEV_TYPE_POINTER;
    s_indev_drv.read_cb = lvglTouchReadCb;
    lv_indev_drv_register(&s_indev_drv);
}

bool UiManager::init() {
    initLvglDrivers();
    g_map_engine.init(DISPLAY_WIDTH, 416);

#if defined(DISPLAY_IS_ROUND) && DISPLAY_IS_ROUND
    screens_[0] = scr_round_.create();
    lv_scr_load(screens_[0]);
#else
    screens_[0] = scr_map_.create();
    screens_[1] = scr_telem_.create();
    screens_[2] = scr_profile_.create();
    screens_[3] = scr_kiroule_.create();
    screens_[4] = scr_custom_.create();
    screens_[5] = scr_settings_.create();
    screens_[6] = scr_history_.create();

    scr_history_.setCallbacks(onHistoryLoadTrack, onHistoryStartGhost);
    scr_settings_.setOnRequestRideEnd(onRequestRideEnd);

    for (uint8_t i = 0; i < kScreenCount; ++i) {
        lv_obj_add_event_cb(screens_[i], onGestureEvent, LV_EVENT_GESTURE, nullptr);
    }
    current_ = ActiveScreen::MAP;
    lv_scr_load(screens_[0]);
#endif

    scr_ride_end_.setCallbacks(onRideResume, onRideSave, onRideDiscard);
    scr_ride_end_.setSyncCallbacks(onCloudSync, onLocalPortal, onSyncLater);
    g_overlay_alerts.init(lv_layer_top());

    Serial.println("[UI] LVGL 8.3 AMOLED interface ready");
    return true;
}

void UiManager::openRideEndSummary() {
    const auto snap = g_telemetry.getSnapshot();
    if (g_recorder.isRecording()) {
        g_recorder.pause();
    }
    if (g_fit_writer.isOpen() && !g_fit_writer.isPaused()) {
        const uint32_t fitTs = dateTimeToFitTimestamp(
            snap.year, snap.month, snap.day, snap.hour, snap.minute, snap.second);
        g_fit_writer.pause(fitTs);
    }
    scr_ride_end_.showPauseMenu(snap);
}

void UiManager::switchScreen(ActiveScreen target) {
#if !defined(DISPLAY_IS_ROUND) || !DISPLAY_IS_ROUND
    const uint8_t idx = static_cast<uint8_t>(target);
    if (idx < kScreenCount && screens_[idx]) {
        current_ = target;
        if (target == ActiveScreen::HISTORY) {
            scr_history_.refresh();
        }
        lv_scr_load_anim(screens_[idx], LV_SCR_LOAD_ANIM_FADE_ON, 120, 0, false);
    }
#else
    (void)target;
#endif
}

void UiManager::nextScreen() {
#if defined(DISPLAY_IS_ROUND) && DISPLAY_IS_ROUND
    scr_round_.cycleSubMode();
#else
    const size_t n_custom = g_custom_screens.enabledCount();
    if (current_ == ActiveScreen::KIROULE && n_custom > 0) {
        active_custom_slot_ = 0;
        scr_custom_.setPageIndex(static_cast<size_t>(g_custom_screens.nthEnabledPageIndex(0)));
        switchScreen(ActiveScreen::CUSTOM);
        return;
    }
    if (current_ == ActiveScreen::CUSTOM) {
        if (active_custom_slot_ + 1 < n_custom) {
            active_custom_slot_++;
            scr_custom_.setPageIndex(static_cast<size_t>(g_custom_screens.nthEnabledPageIndex(active_custom_slot_)));
            return;
        }
        switchScreen(ActiveScreen::SETTINGS);
        return;
    }
    if (current_ == ActiveScreen::KIROULE && n_custom == 0) {
        switchScreen(ActiveScreen::SETTINGS);
        return;
    }
    uint8_t idx = (static_cast<uint8_t>(current_) + 1) % kScreenCount;
    if (idx == static_cast<uint8_t>(ActiveScreen::CUSTOM) && n_custom == 0) idx = static_cast<uint8_t>(ActiveScreen::SETTINGS);
    switchScreen(static_cast<ActiveScreen>(idx));
#endif
}

void UiManager::prevScreen() {
#if defined(DISPLAY_IS_ROUND) && DISPLAY_IS_ROUND
    scr_round_.cycleSubMode();
#else
    const size_t n_custom = g_custom_screens.enabledCount();
    if (current_ == ActiveScreen::SETTINGS && n_custom > 0) {
        active_custom_slot_ = n_custom - 1;
        scr_custom_.setPageIndex(static_cast<size_t>(g_custom_screens.nthEnabledPageIndex(active_custom_slot_)));
        switchScreen(ActiveScreen::CUSTOM);
        return;
    }
    if (current_ == ActiveScreen::CUSTOM) {
        if (active_custom_slot_ > 0) {
            active_custom_slot_--;
            scr_custom_.setPageIndex(static_cast<size_t>(g_custom_screens.nthEnabledPageIndex(active_custom_slot_)));
            return;
        }
        switchScreen(ActiveScreen::KIROULE);
        return;
    }
    if (current_ == ActiveScreen::SETTINGS && n_custom == 0) {
        switchScreen(ActiveScreen::KIROULE);
        return;
    }
    uint8_t idx = (static_cast<uint8_t>(current_) + kScreenCount - 1) % kScreenCount;
    if (idx == static_cast<uint8_t>(ActiveScreen::CUSTOM) && n_custom == 0) idx = static_cast<uint8_t>(ActiveScreen::KIROULE);
    switchScreen(static_cast<ActiveScreen>(idx));
#endif
}

void UiManager::handleButton(ButtonEvent evt) {
    if (evt == ButtonEvent::NONE) return;

    // Any button cancels active crash alert or dismisses charging/low-batt overlay
    const auto snap = g_telemetry.getSnapshot();
    if (snap.crash_alert_active) {
        g_imu_rtc.cancelCrashAlert();
        return;
    }
    if (power_overlay_.isVisible()) {
        power_overlay_.dismiss();
        return;
    }

    switch (evt) {
        case ButtonEvent::BTN1_SHORT:
            nextScreen();
            break;
        case ButtonEvent::BTN1_LONG:
            switchScreen(ActiveScreen::SETTINGS);
            break;
        case ButtonEvent::BTN2_SHORT:
            if (current_ == ActiveScreen::MAP) scr_map_.zoomIn();
            else g_recorder.togglePause();
            break;
        case ButtonEvent::BTN2_LONG:
            g_touch.setLocked(!g_touch.isLocked());
            break;
        case ButtonEvent::BTN3_SHORT:
            if (current_ == ActiveScreen::MAP) scr_map_.zoomIn();
            else prevScreen();
            break;
        case ButtonEvent::BTN4_SHORT:
            if (current_ == ActiveScreen::MAP) scr_map_.zoomOut();
            else g_recorder.togglePause();
            break;
        case ButtonEvent::BTN4_LONG:
            g_recorder.togglePause();
            break;
        default:
            break;
    }
}

static void onCrashCancelBtn(lv_event_t*) {
    g_crash_alert.cancel();
}

void UiManager::updateCrashOverlay(const TelemetrySnapshot& snap) {
    if (snap.crash_alert_active) {
        if (!crash_modal_) {
            crash_modal_ = lv_obj_create(lv_layer_top());
            lv_obj_set_size(crash_modal_, DISPLAY_WIDTH - 24, 340);
            lv_obj_center(crash_modal_);
            lv_obj_set_style_bg_color(crash_modal_, col(0x300505), 0);
            lv_obj_set_style_border_color(crash_modal_, col(kColRed), 0);
            lv_obj_set_style_border_width(crash_modal_, 3, 0);
            lv_obj_set_style_radius(crash_modal_, 18, 0);
            lv_obj_clear_flag(crash_modal_, LV_OBJ_FLAG_SCROLLABLE);

            crash_lbl_ = lv_label_create(crash_modal_);
            lv_obj_set_style_text_font(crash_lbl_, &lv_font_montserrat_20, 0);
            lv_obj_set_style_text_color(crash_lbl_, col(kColTextMain), 0);
            lv_obj_set_style_text_align(crash_lbl_, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_align(crash_lbl_, LV_ALIGN_TOP_MID, 0, 14);

            lv_obj_t* btn_ok = lv_btn_create(crash_modal_);
            lv_obj_set_size(btn_ok, DISPLAY_WIDTH - 80, 64);
            lv_obj_align(btn_ok, LV_ALIGN_BOTTOM_MID, 0, -10);
            lv_obj_set_style_bg_color(btn_ok, col(kColGreenOk), 0);
            lv_obj_set_style_radius(btn_ok, 14, 0);
            lv_obj_add_event_cb(btn_ok, onCrashCancelBtn, LV_EVENT_CLICKED, nullptr);

            lv_obj_t* l_ok = lv_label_create(btn_ok);
            lv_label_set_text(l_ok, "JE VAIS BIEN (ANNULER)");
            lv_obj_set_style_text_font(l_ok, &lv_font_montserrat_18, 0);
            lv_obj_set_style_text_color(l_ok, col(kColBlack), 0);
            lv_obj_center(l_ok);
        }

        if (snap.crash_state == CrashState::SOS_SENT) {
            const auto& c = g_config.get();
            lv_obj_set_style_bg_color(crash_modal_, col(0x4A0000), 0);
            lv_label_set_text_fmt(crash_lbl_,
                "SOS ENVOYE · FICHE ICE\n\n"
                "%s (Groupe %s)\n"
                "ICE: %s\n"
                "%s\n\n"
                "GPS: %.5f, %.5f (%.0fm)",
                c.ice_name, c.ice_blood, c.ice_phone, c.ice_notes,
                snap.lat, snap.lon, snap.altitude_m);
        } else {
            lv_label_set_text_fmt(crash_lbl_,
                "CHUTE DETECTEE !\n\n"
                "Envoi SOS (ESP-NOW + LoRa)\n"
                "dans %u secondes...\n\n"
                "Appuyez ci-dessous ou sur\nun bouton pour annuler.",
                snap.crash_countdown_s);
        }
    } else if (crash_modal_) {
        lv_obj_del(crash_modal_);
        crash_modal_ = nullptr;
        crash_lbl_ = nullptr;
    }

    // Live MTB Jump Air-Time Toast (visible for 4s after landing)
    const bool show_jump = (snap.jump_count > 0 && (millis() - snap.last_jump_ms) < 4000);
    if (show_jump) {
        if (!jump_toast_) {
            jump_toast_ = lv_obj_create(lv_layer_top());
            lv_obj_set_size(jump_toast_, DISPLAY_WIDTH - 48, 54);
            lv_obj_align(jump_toast_, LV_ALIGN_TOP_MID, 0, 56);
            lv_obj_set_style_bg_color(jump_toast_, col(0x161E14), 0);
            lv_obj_set_style_border_color(jump_toast_, col(kColNeonGreen), 0);
            lv_obj_set_style_border_width(jump_toast_, 2, 0);
            lv_obj_set_style_radius(jump_toast_, 14, 0);
            jump_lbl_ = lv_label_create(jump_toast_);
            lv_obj_set_style_text_font(jump_lbl_, &lv_font_montserrat_20, 0);
            lv_obj_set_style_text_color(jump_lbl_, col(kColNeonGreen), 0);
            lv_obj_center(jump_lbl_);
        }
        char jbuf[48];
        snprintf(jbuf, sizeof(jbuf), "SAUT #%u ! %.2fs · %.1fm",
                 snap.jump_count, snap.last_jump_air_s, snap.last_jump_dist_m);
        lv_label_set_text(jump_lbl_, jbuf);
    } else if (jump_toast_) {
        lv_obj_del(jump_toast_);
        jump_toast_ = nullptr;
        jump_lbl_ = nullptr;
    }

    // Brief GNSS auto-fallback indicator ("5Hz -> 1Hz") for 4s
    const bool show_gnss_fallback =
        (snap.gnss_fallback_ms > 0 && (millis() - snap.gnss_fallback_ms) < 4000);
    if (show_gnss_fallback && !show_jump) {
        if (!gnss_toast_) {
            gnss_toast_ = lv_obj_create(lv_layer_top());
            lv_obj_set_size(gnss_toast_, DISPLAY_WIDTH - 96, 44);
            lv_obj_align(gnss_toast_, LV_ALIGN_TOP_MID, 0, 56);
            lv_obj_set_style_bg_color(gnss_toast_, col(0x161E24), 0);
            lv_obj_set_style_border_color(gnss_toast_, col(kColCyan), 0);
            lv_obj_set_style_border_width(gnss_toast_, 2, 0);
            lv_obj_set_style_radius(gnss_toast_, 12, 0);
            gnss_lbl_ = lv_label_create(gnss_toast_);
            lv_obj_set_style_text_font(gnss_lbl_, &lv_font_montserrat_18, 0);
            lv_obj_set_style_text_color(gnss_lbl_, col(kColCyan), 0);
            lv_obj_center(gnss_lbl_);
            lv_label_set_text(gnss_lbl_, "GNSS 5Hz -> 1Hz");
        }
    } else if (gnss_toast_) {
        lv_obj_del(gnss_toast_);
        gnss_toast_ = nullptr;
        gnss_lbl_ = nullptr;
    }
}

void UiManager::update() {
    // Keep AMOLED completely quiet during SCREEN_ECO_OFF (no unnecessary LVGL redraws)
    if (!g_power.isScreenEcoOff()) {
        lv_timer_handler();
    }

    const uint32_t now = millis();
    if (now - last_refresh_ms_ < 250) return;
    last_refresh_ms_ = now;

    const auto snap = g_telemetry.getSnapshot();
    if (g_power.isScreenEcoOff() && !snap.crash_alert_active) {
        return;
    }

    updateCrashOverlay(snap);
    power_overlay_.update(snap);
    g_overlay_alerts.update();

    // Deliver asynchronous Cloud Sync progress safely on LVGL thread
    {
        bool dirty = false;
        bool rescan = false;
        RideSyncUiState st = RideSyncUiState::IDLE;
        uint8_t pct = 0;
        char detail[96] = "";

        portENTER_CRITICAL(&s_sync_mux);
        if (s_sync_state.dirty) {
            dirty = true;
            rescan = s_sync_state.completed_rescan;
            st = s_sync_state.ui_state;
            pct = s_sync_state.progress_pct;
            strlcpy(detail, s_sync_state.detail, sizeof(detail));
            s_sync_state.dirty = false;
            s_sync_state.completed_rescan = false;
        }
        portEXIT_CRITICAL(&s_sync_mux);

        if (dirty) {
            scr_ride_end_.setSyncState(st, pct, detail);
        }
        if (rescan) {
            g_ride_history.scan();
#if !defined(DISPLAY_IS_ROUND) || !DISPLAY_IS_ROUND
            if (current_ == ActiveScreen::HISTORY) {
                scr_history_.refresh();
            }
#endif
        }
    }

    scr_ride_end_.update(snap);

#if defined(DISPLAY_IS_ROUND) && DISPLAY_IS_ROUND
    scr_round_.update(snap);
#else
    switch (current_) {
        case ActiveScreen::MAP:       scr_map_.update(snap); break;
        case ActiveScreen::TELEMETRY: scr_telem_.update(snap); break;
        case ActiveScreen::PROFILE:   scr_profile_.update(snap); break;
        case ActiveScreen::KIROULE:   scr_kiroule_.update(snap); break;
        case ActiveScreen::CUSTOM:    scr_custom_.update(snap); break;
        case ActiveScreen::SETTINGS:  scr_settings_.update(snap); break;
        case ActiveScreen::HISTORY:   scr_history_.update(snap); break;
    }
#endif
}

} // namespace esperdu::ui
