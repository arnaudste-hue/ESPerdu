#include "ui_screen_history.h"
#include <stdio.h>
#include "ui_theme.h"
#include "boards/board_config.h"

#ifdef ARDUINO
#include "../core/buzzer.h"
#endif

namespace esperdu::ui {

void ScreenHistory::setCallbacks(RideActionCallback on_load_track,
                                 RideActionCallback on_start_ghost) {
    on_load_track_ = on_load_track;
    on_start_ghost_ = on_start_ghost;
}

void ScreenHistory::onRefreshClick(lv_event_t* e) {
    auto* self = static_cast<ScreenHistory*>(lv_event_get_user_data(e));
    if (!self) return;
#ifdef ARDUINO
    g_buzzer.play(SoundPattern::CLICK);
#endif
    self->refresh();
}

void ScreenHistory::onRowClick(lv_event_t* e) {
    auto* self = static_cast<ScreenHistory*>(lv_event_get_user_data(e));
    if (!self) return;
    lv_obj_t* target = lv_event_get_target(e);
    for (size_t i = 0; i < self->row_count_; ++i) {
        if (self->row_btns_[i] == target) {
#ifdef ARDUINO
            g_buzzer.play(SoundPattern::CLICK);
#endif
            self->selectRow(static_cast<int>(i));
            break;
        }
    }
}

void ScreenHistory::onLoadTrackClick(lv_event_t* e) {
    auto* self = static_cast<ScreenHistory*>(lv_event_get_user_data(e));
    if (!self || self->selected_idx_ < 0) return;
    const RideHistoryEntry* entry = g_ride_history.get(static_cast<size_t>(self->selected_idx_));
    if (!entry) return;
#ifdef ARDUINO
    g_buzzer.play(SoundPattern::GPS_FIX);
#endif
    if (self->on_load_track_) {
        self->on_load_track_(*entry);
    }
}

void ScreenHistory::onStartGhostClick(lv_event_t* e) {
    auto* self = static_cast<ScreenHistory*>(lv_event_get_user_data(e));
    if (!self || self->selected_idx_ < 0) return;
    const RideHistoryEntry* entry = g_ride_history.get(static_cast<size_t>(self->selected_idx_));
    if (!entry) return;
#ifdef ARDUINO
    g_buzzer.play(SoundPattern::REC_START);
#endif
    if (self->on_start_ghost_) {
        self->on_start_ghost_(*entry);
    }
}

lv_obj_t* ScreenHistory::create() {
    scr_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr_, LV_OBJ_FLAG_SCROLLABLE);

    status_bar_.create(scr_);

    // Header row (y=48..84)
    lv_obj_t* title = lv_label_create(scr_);
    lv_label_set_text(title, "HISTORIQUE SORTIES");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(title, col(kColCyan), 0);
    lv_obj_set_pos(title, 14, 54);

    lv_obj_t* btn_ref = lv_btn_create(scr_);
    styleDarkCard(btn_ref, 10);
    lv_obj_set_size(btn_ref, 114, 34);
    lv_obj_set_pos(btn_ref, DISPLAY_WIDTH - 128, 48);
    lv_obj_set_style_pad_all(btn_ref, 4, 0);
    lv_obj_set_style_border_color(btn_ref, col(kColCyan), 0);
    lv_obj_add_event_cb(btn_ref, onRefreshClick, LV_EVENT_CLICKED, this);

    lv_obj_t* lbl_ref = lv_label_create(btn_ref);
    lv_label_set_text(lbl_ref, "Actualiser");
    lv_obj_set_style_text_font(lbl_ref, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_ref, col(kColCyan), 0);
    lv_obj_center(lbl_ref);

    // Totals header (3 cards: Semaine / Mois / Total) y=90..176
    const int tot_w = (DISPLAY_WIDTH - 24 - 16) / 3;
    const int tot_h = 84;
    const int tot_y = 90;

    auto makeTotalCard = [&](int idx, const char* cap, uint32_t accent,
                             lv_obj_t*& val_out, lv_obj_t*& sub_out) {
        lv_obj_t* c = lv_obj_create(scr_);
        styleDarkCard(c, 12);
        lv_obj_set_size(c, tot_w, tot_h);
        lv_obj_set_pos(c, 12 + idx * (tot_w + 8), tot_y);
        lv_obj_set_style_pad_all(c, 8, 0);

        lv_obj_t* lcap = lv_label_create(c);
        lv_label_set_text(lcap, cap);
        lv_obj_set_style_text_font(lcap, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lcap, col(kColTextMuted), 0);
        lv_obj_align(lcap, LV_ALIGN_TOP_LEFT, 0, 0);

        val_out = lv_label_create(c);
        lv_label_set_text(val_out, "0 km");
        lv_obj_set_style_text_font(val_out, &lv_font_montserrat_18, 0);
        lv_obj_set_style_text_color(val_out, col(accent), 0);
        lv_obj_align(val_out, LV_ALIGN_LEFT_MID, 0, 4);

        sub_out = lv_label_create(c);
        lv_label_set_text(sub_out, "+0m · 0");
        lv_obj_set_style_text_font(sub_out, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(sub_out, col(kColTextMuted), 0);
        lv_obj_align(sub_out, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    };

    makeTotalCard(0, "SEMAINE", kColNeonGreen, lbl_week_val_,  lbl_week_sub_);
    makeTotalCard(1, "MOIS",    kColCyan,      lbl_month_val_, lbl_month_sub_);
    makeTotalCard(2, "TOTAL",   kColOrange,    lbl_all_val_,   lbl_all_sub_);

    // Scrollable rides list (y=182 .. DISPLAY_HEIGHT - 104)
    const int action_bar_h = 96;
    const int list_y = 182;
    const int list_h = DISPLAY_HEIGHT - list_y - action_bar_h - 6;

    list_container_ = lv_obj_create(scr_);
    lv_obj_set_size(list_container_, DISPLAY_WIDTH, list_h);
    lv_obj_set_pos(list_container_, 0, list_y);
    lv_obj_set_style_bg_color(list_container_, col(kColBlack), 0);
    lv_obj_set_style_border_width(list_container_, 0, 0);
    lv_obj_set_style_pad_left(list_container_, 12, 0);
    lv_obj_set_style_pad_right(list_container_, 12, 0);
    lv_obj_set_style_pad_top(list_container_, 4, 0);
    lv_obj_set_style_pad_bottom(list_container_, 6, 0);
    lv_obj_set_style_pad_row(list_container_, 8, 0);
    lv_obj_set_flex_flow(list_container_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list_container_, LV_DIR_VER);

    // Bottom Action Bar (y = DISPLAY_HEIGHT - action_bar_h)
    action_bar_ = lv_obj_create(scr_);
    styleDarkCard(action_bar_, 0);
    lv_obj_set_size(action_bar_, DISPLAY_WIDTH, action_bar_h);
    lv_obj_set_pos(action_bar_, 0, DISPLAY_HEIGHT - action_bar_h);
    lv_obj_set_style_border_side(action_bar_, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_pad_all(action_bar_, 10, 0);

    lbl_selected_ = lv_label_create(action_bar_);
    lv_label_set_text(lbl_selected_, "Selectionnez une sortie");
    lv_obj_set_style_text_font(lbl_selected_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_selected_, col(kColTextMuted), 0);
    lv_obj_align(lbl_selected_, LV_ALIGN_TOP_LEFT, 4, 0);

    const int btn_w = (DISPLAY_WIDTH - 24 - 10) / 2;

    btn_load_ = lv_btn_create(action_bar_);
    styleDarkCard(btn_load_, 12);
    lv_obj_set_size(btn_load_, btn_w, 48);
    lv_obj_align(btn_load_, LV_ALIGN_BOTTOM_LEFT, 2, 0);
    lv_obj_set_style_border_color(btn_load_, col(kColCyan), 0);
    lv_obj_set_style_border_width(btn_load_, 2, 0);
    lv_obj_add_event_cb(btn_load_, onLoadTrackClick, LV_EVENT_CLICKED, this);

    lv_obj_t* lbl_load = lv_label_create(btn_load_);
    lv_label_set_text(lbl_load, "CHARGER TRACE");
    lv_obj_set_style_text_font(lbl_load, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_load, col(kColCyan), 0);
    lv_obj_center(lbl_load);

    btn_ghost_ = lv_btn_create(action_bar_);
    styleDarkCard(btn_ghost_, 12);
    lv_obj_set_size(btn_ghost_, btn_w, 48);
    lv_obj_align(btn_ghost_, LV_ALIGN_BOTTOM_RIGHT, -2, 0);
    lv_obj_set_style_border_color(btn_ghost_, col(kColNeonGreen), 0);
    lv_obj_set_style_border_width(btn_ghost_, 2, 0);
    lv_obj_add_event_cb(btn_ghost_, onStartGhostClick, LV_EVENT_CLICKED, this);

    lv_obj_t* lbl_ghost = lv_label_create(btn_ghost_);
    lv_label_set_text(lbl_ghost, "MODE GHOST");
    lv_obj_set_style_text_font(lbl_ghost, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_ghost, col(kColNeonGreen), 0);
    lv_obj_center(lbl_ghost);

    updateTotalsUi();
    rebuildList();
    updateActionBar();

    return scr_;
}

void ScreenHistory::refresh() {
    g_ride_history.scan();
    selected_idx_ = (g_ride_history.count() > 0) ? 0 : -1;
    updateTotalsUi();
    rebuildList();
    updateActionBar();
}

void ScreenHistory::updateTotalsUi() {
    if (!lbl_week_val_) return;

    const auto& w = g_ride_history.weekTotals();
    const auto& m = g_ride_history.monthTotals();
    const auto& a = g_ride_history.allTimeTotals();

    lv_label_set_text_fmt(lbl_week_val_, "%.0f km", static_cast<double>(w.distanceKm));
    lv_label_set_text_fmt(lbl_week_sub_, "+%.0fm · %u",
                          static_cast<double>(w.ascentM), static_cast<unsigned>(w.rideCount));

    lv_label_set_text_fmt(lbl_month_val_, "%.0f km", static_cast<double>(m.distanceKm));
    lv_label_set_text_fmt(lbl_month_sub_, "+%.0fm · %u",
                          static_cast<double>(m.ascentM), static_cast<unsigned>(m.rideCount));

    lv_label_set_text_fmt(lbl_all_val_, "%.0f km", static_cast<double>(a.distanceKm));
    lv_label_set_text_fmt(lbl_all_sub_, "+%.0fm · %u",
                          static_cast<double>(a.ascentM), static_cast<unsigned>(a.rideCount));
}

void ScreenHistory::rebuildList() {
    if (!list_container_) return;
    lv_obj_clean(list_container_);
    row_count_ = 0;

    const size_t n = g_ride_history.count();
    if (n == 0) {
        lv_obj_t* empty = lv_label_create(list_container_);
        lv_label_set_text(empty, "Aucune sortie trouvee sur la carte SD\n(/rides ou /tracks)");
        lv_obj_set_style_text_font(empty, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(empty, col(kColTextMuted), 0);
        lv_obj_set_style_text_align(empty, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_width(empty, DISPLAY_WIDTH - 28);
        return;
    }

    for (size_t i = 0; i < n && i < MAX_RIDE_HISTORY; ++i) {
        const RideHistoryEntry* e = g_ride_history.get(i);
        if (!e) continue;

        lv_obj_t* row = lv_btn_create(list_container_);
        styleDarkCard(row, 12);
        lv_obj_set_size(row, DISPLAY_WIDTH - 24, 74);
        lv_obj_add_event_cb(row, onRowClick, LV_EVENT_CLICKED, this);

        const bool is_sel = (static_cast<int>(i) == selected_idx_);
        lv_obj_set_style_border_color(row, col(is_sel ? kColNeonGreen : kColCardBorder), 0);
        lv_obj_set_style_border_width(row, is_sel ? 2 : 1, 0);

        lv_obj_t* lbl_top = lv_label_create(row);
        lv_label_set_text_fmt(lbl_top, "%s · %s",
                              e->dateStr[0] ? e->dateStr : e->filename,
                              e->bikeName[0] ? e->bikeName : "Velo");
        lv_obj_set_style_text_font(lbl_top, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(lbl_top, col(kColTextMain), 0);
        lv_obj_set_width(lbl_top, DISPLAY_WIDTH - 122);
        lv_label_set_long_mode(lbl_top, LV_LABEL_LONG_CLIP);
        lv_obj_align(lbl_top, LV_ALIGN_TOP_LEFT, 2, 0);

        lv_obj_t* lbl_sync = lv_label_create(row);
        lv_label_set_text(lbl_sync, e->synced ? (LV_SYMBOL_OK " SYNC") : "A SYNC");
        lv_obj_set_style_text_font(lbl_sync, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lbl_sync, col(e->synced ? kColNeonGreen : kColOrange), 0);
        lv_obj_align(lbl_sync, LV_ALIGN_TOP_RIGHT, -2, 2);

        const uint32_t h = e->durationS / 3600U;
        const uint32_t m = (e->durationS % 3600U) / 60U;

        lv_obj_t* lbl_bot = lv_label_create(row);
        if (e->jumpCount > 0) {
            lv_label_set_text_fmt(lbl_bot, "%.1f km · +%.0fm · %uh%02u · %.1f km/h · %u sauts",
                                  static_cast<double>(e->distanceKm),
                                  static_cast<double>(e->ascentM),
                                  static_cast<unsigned>(h),
                                  static_cast<unsigned>(m),
                                  static_cast<double>(e->avgSpeedKmh),
                                  static_cast<unsigned>(e->jumpCount));
        } else {
            lv_label_set_text_fmt(lbl_bot, "%.1f km · +%.0fm · %uh%02u · %.1f km/h",
                                  static_cast<double>(e->distanceKm),
                                  static_cast<double>(e->ascentM),
                                  static_cast<unsigned>(h),
                                  static_cast<unsigned>(m),
                                  static_cast<double>(e->avgSpeedKmh));
        }
        lv_obj_set_style_text_font(lbl_bot, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lbl_bot, col(kColCyan), 0);
        lv_obj_align(lbl_bot, LV_ALIGN_BOTTOM_LEFT, 2, 0);

        row_btns_[row_count_++] = row;
    }
}

void ScreenHistory::selectRow(int index) {
    if (index < 0 || static_cast<size_t>(index) >= row_count_) return;
    selected_idx_ = index;
    for (size_t i = 0; i < row_count_; ++i) {
        const bool is_sel = (static_cast<int>(i) == selected_idx_);
        lv_obj_set_style_border_color(row_btns_[i],
                                      col(is_sel ? kColNeonGreen : kColCardBorder), 0);
        lv_obj_set_style_border_width(row_btns_[i], is_sel ? 2 : 1, 0);
    }
    updateActionBar();
}

void ScreenHistory::updateActionBar() {
    if (!lbl_selected_) return;
    const RideHistoryEntry* e = (selected_idx_ >= 0)
                                    ? g_ride_history.get(static_cast<size_t>(selected_idx_))
                                    : nullptr;
    if (!e) {
        lv_label_set_text(lbl_selected_, "Selectionnez une sortie");
        lv_obj_add_state(btn_load_, LV_STATE_DISABLED);
        lv_obj_add_state(btn_ghost_, LV_STATE_DISABLED);
        lv_obj_set_style_opa(btn_load_, LV_OPA_40, 0);
        lv_obj_set_style_opa(btn_ghost_, LV_OPA_40, 0);
        return;
    }

    lv_label_set_text_fmt(lbl_selected_, "Selection : %s (%.1f km)",
                          e->dateStr[0] ? e->dateStr : e->filename,
                          static_cast<double>(e->distanceKm));
    lv_obj_clear_state(btn_load_, LV_STATE_DISABLED);
    lv_obj_clear_state(btn_ghost_, LV_STATE_DISABLED);
    lv_obj_set_style_opa(btn_load_, LV_OPA_COVER, 0);
    lv_obj_set_style_opa(btn_ghost_, LV_OPA_COVER, 0);
}

void ScreenHistory::update(const TelemetrySnapshot& snap) {
    status_bar_.update(snap);
}

} // namespace esperdu::ui
