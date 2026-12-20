#pragma once

#include <lvgl.h>
#include <stdint.h>
#include <stdbool.h>
#include "../core/telemetry.h"

namespace esperdu::ui {

enum class RideEndStep : uint8_t {
    HIDDEN = 0,
    PAUSE_MENU = 1,     // Step 1: Pause / Resume / Save / Discard + live preview
    SAVED_SUMMARY = 2,  // Step 2: Saved ride full stats + file confirmation + Sync ->
    POST_SYNC = 3       // Step 3: Post-ride Cloud / Portal / Later sync screen
};

enum class RideSyncUiState : uint8_t {
    IDLE = 0,
    CONNECTING_WIFI = 1,
    UPLOADING = 2,
    DONE = 3,
    ERROR = 4,
    QUEUED = 5
};

struct SavedRideSummary {
    char bikeName[24] = "";
    float distanceKm = 0.0f;
    float ascentM = 0.0f;
    float descentM = 0.0f;
    uint32_t durationS = 0;
    uint32_t movingTimeS = 0;
    float avgSpeedKmh = 0.0f;
    float maxSpeedKmh = 0.0f;
    uint16_t avgHr = 0;
    uint16_t maxHr = 0;
    uint32_t caloriesKcal = 0;
    uint16_t jumpCount = 0;
    float bestJumpM = 0.0f;
    uint16_t lapCount = 0;
    bool gpxSaved = false;
    bool fitSaved = false;
    char gpxPath[80] = "";
    char fitPath[80] = "";
};

/**
 * @brief AMOLED 3-Step End-of-Ride Flow (Pause Menu -> Saved Summary -> Post-Ride Sync)
 *        + Coffee-Stop Anti-Theft Bike Alarm Modal driven by g_bike_alarm.
 *        Designed for 450x600 AMOLED display.
 */
class ScreenRideEnd {
public:
    using ActionCallback = void (*)();

    void setCallbacks(ActionCallback on_resume,
                      ActionCallback on_save,
                      ActionCallback on_discard);
    void setOnResume(ActionCallback cb) { on_resume_ = cb; }
    void setOnSave(ActionCallback cb) { on_save_ = cb; }
    void setOnDiscard(ActionCallback cb) { on_discard_ = cb; }

    void setSyncCallbacks(ActionCallback on_cloud_sync,
                          ActionCallback on_local_portal,
                          ActionCallback on_sync_later);

    // Step 1 -> Step 2 -> Step 3 navigation
    void showPauseMenu(const TelemetrySnapshot& snap);
    void showSavedSummary(const SavedRideSummary& summary);
    void showSavedSummary(const TelemetrySnapshot& snap, bool gpx_saved, bool fit_saved,
                          uint16_t avg_hr = 0, uint16_t max_hr = 0);
    void showSyncScreen(RideSyncUiState initial_state = RideSyncUiState::IDLE,
                        const char* detail = nullptr);

    // Backward-compatible entry point (opens Step 1 Pause/End menu)
    void showSummary(const TelemetrySnapshot& snap, uint16_t avg_hr_bpm = 0);
    void hideSummary();
    bool isSummaryVisible() const { return modal_ != nullptr; }
    RideEndStep currentStep() const { return step_; }

    // Asynchronous post-ride sync UI control (Step 3)
    void setSyncState(RideSyncUiState state, uint8_t progress_pct, const char* detail = nullptr);
    RideSyncUiState syncState() const { return sync_state_; }

    // Periodic update: refreshes live pause preview (if Step 1) and manages anti-theft alarm modal
    void update(const TelemetrySnapshot& snap);
    void updateAlarmOverlay();
    bool isAlarmVisible() const { return alarm_modal_ != nullptr; }

    // Pure helper: estimates ride calories (kcal) from ride metrics
    static uint32_t estimateCaloriesKcal(float distance_km, float elev_gain_m,
                                         uint32_t moving_s, uint16_t avg_hr_bpm);

private:
    void clearModal();
    void createBaseModal();
    void populateSavedSummaryFromSnapshot(const TelemetrySnapshot& snap,
                                          bool gpx_saved, bool fit_saved,
                                          uint16_t avg_hr, uint16_t max_hr);
    void applySyncStateUi();
    void showAlarmModal();
    void hideAlarmModal();

    static void onResumeBtn(lv_event_t* e);
    static void onSaveBtn(lv_event_t* e);
    static void onDiscardBtn(lv_event_t* e);
    static void onGoSyncBtn(lv_event_t* e);
    static void onCloseSummaryBtn(lv_event_t* e);
    static void onCloudSyncBtn(lv_event_t* e);
    static void onLocalPortalBtn(lv_event_t* e);
    static void onSyncLaterBtn(lv_event_t* e);
    static void onDisarmBtnEvent(lv_event_t* e);

    ActionCallback on_resume_ = nullptr;
    ActionCallback on_save_ = nullptr;
    ActionCallback on_discard_ = nullptr;
    ActionCallback on_cloud_sync_ = nullptr;
    ActionCallback on_local_portal_ = nullptr;
    ActionCallback on_sync_later_ = nullptr;

    RideEndStep step_ = RideEndStep::HIDDEN;
    lv_obj_t* modal_ = nullptr;

    // Step 1 (Pause / End menu) live preview widgets
    lv_obj_t* lbl_pause_dist_ = nullptr;
    lv_obj_t* lbl_pause_dplus_ = nullptr;
    lv_obj_t* lbl_pause_time_ = nullptr;
    lv_obj_t* btn_discard_ = nullptr;
    lv_obj_t* lbl_discard_ = nullptr;
    bool discard_armed_ = false;
    uint16_t summary_avg_hr_ = 0;
    TelemetrySnapshot last_snap_{};
    SavedRideSummary saved_summary_{};

    // Step 3 (Post-ride sync) widgets
    RideSyncUiState sync_state_ = RideSyncUiState::IDLE;
    uint8_t sync_progress_pct_ = 0;
    char sync_detail_[96] = "";
    lv_obj_t* sync_card_ = nullptr;
    lv_obj_t* lbl_sync_status_ = nullptr;
    lv_obj_t* lbl_sync_detail_ = nullptr;
    lv_obj_t* bar_sync_ = nullptr;
    lv_obj_t* lbl_sync_pct_ = nullptr;
    lv_obj_t* btn_cloud_sync_ = nullptr;

    // Anti-theft alarm modal widgets
    lv_obj_t* alarm_modal_ = nullptr;
    lv_obj_t* alarm_card_ = nullptr;
    lv_obj_t* lbl_alarm_state_ = nullptr;
    lv_obj_t* lbl_alarm_sub_ = nullptr;
    lv_obj_t* lbl_alarm_countdown_ = nullptr;
    lv_obj_t* bar_disarm_ = nullptr;
    lv_obj_t* lbl_disarm_hint_ = nullptr;
    bool disarm_btn_pressed_ = false;
};

} // namespace esperdu::ui
