#pragma once

#include <lvgl.h>
#include <stdint.h>
#include "../core/telemetry.h"
#include "../core/ride_history.h"
#include "ui_status_bar.h"

namespace esperdu::ui {

/**
 * @brief AMOLED Ride History Screen driven by g_ride_history.
 *        Displays Week / Month / Global totals, scrollable SD rides list,
 *        and selection actions ("Charger Trace" / "Mode Ghost").
 */
class ScreenHistory {
public:
    using RideActionCallback = void (*)(const RideHistoryEntry& entry);

    lv_obj_t* create();
    void update(const TelemetrySnapshot& snap);
    void refresh();

    void setCallbacks(RideActionCallback on_load_track,
                      RideActionCallback on_start_ghost);
    void setOnLoadTrack(RideActionCallback cb) { on_load_track_ = cb; }
    void setOnStartGhost(RideActionCallback cb) { on_start_ghost_ = cb; }

    int selectedIndex() const { return selected_idx_; }

private:
    void rebuildList();
    void updateTotalsUi();
    void updateActionBar();
    void selectRow(int index);

    static void onRefreshClick(lv_event_t* e);
    static void onRowClick(lv_event_t* e);
    static void onLoadTrackClick(lv_event_t* e);
    static void onStartGhostClick(lv_event_t* e);

    lv_obj_t* scr_ = nullptr;
    StatusBar status_bar_{};

    lv_obj_t* lbl_week_val_ = nullptr;
    lv_obj_t* lbl_week_sub_ = nullptr;
    lv_obj_t* lbl_month_val_ = nullptr;
    lv_obj_t* lbl_month_sub_ = nullptr;
    lv_obj_t* lbl_all_val_ = nullptr;
    lv_obj_t* lbl_all_sub_ = nullptr;

    lv_obj_t* list_container_ = nullptr;
    lv_obj_t* row_btns_[MAX_RIDE_HISTORY] = {};
    size_t row_count_ = 0;

    lv_obj_t* action_bar_ = nullptr;
    lv_obj_t* lbl_selected_ = nullptr;
    lv_obj_t* btn_load_ = nullptr;
    lv_obj_t* btn_ghost_ = nullptr;

    int selected_idx_ = -1;
    RideActionCallback on_load_track_ = nullptr;
    RideActionCallback on_start_ghost_ = nullptr;
};

} // namespace esperdu::ui
