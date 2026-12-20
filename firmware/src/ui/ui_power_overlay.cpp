#include "ui_power_overlay.h"
#include <Arduino.h>
#include <stdio.h>
#include "ui_theme.h"
#include "boards/board_config.h"
#include "../core/buzzer.h"
#include "../core/power_manager.h"
#include "../storage/gpx_recorder.h"
#include "../storage/fit_writer.h"

namespace esperdu::ui {

static PowerOverlay* s_active_overlay = nullptr;

static void onOverlayTap(lv_event_t*) {
    if (s_active_overlay) {
        s_active_overlay->dismiss();
    }
}

void PowerOverlay::dismiss() {
    if (active_mode_ == Mode::CHARGING) {
        charging_dismissed_ = true;
        hide();
    } else if (active_mode_ == Mode::LOW_WARN) {
        low_warn_dismissed_ = true;
        hide();
    }
    // Critical shutdown screen cannot be dismissed without plugging in USB-C
}

void PowerOverlay::hide() {
    if (modal_) {
        lv_obj_del(modal_);
        modal_ = nullptr;
        arc_ = nullptr;
        lbl_pct_ = nullptr;
        lbl_title_ = nullptr;
        lbl_detail_ = nullptr;
    }
    active_mode_ = Mode::NONE;
}

void PowerOverlay::showCharging(const TelemetrySnapshot& snap) {
    if (active_mode_ != Mode::CHARGING) {
        hide();
        active_mode_ = Mode::CHARGING;
        s_active_overlay = this;

        modal_ = lv_obj_create(lv_layer_top());
        lv_obj_set_size(modal_, DISPLAY_WIDTH, DISPLAY_HEIGHT);
        lv_obj_set_pos(modal_, 0, 0);
        lv_obj_set_style_bg_color(modal_, col(kColBlack), 0);
        lv_obj_set_style_bg_opa(modal_, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(modal_, 0, 0);
        lv_obj_set_style_radius(modal_, 0, 0);
        lv_obj_clear_flag(modal_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(modal_, onOverlayTap, LV_EVENT_CLICKED, nullptr);

        // Glowing AMOLED circular charging ring
        arc_ = lv_arc_create(modal_);
        lv_obj_set_size(arc_, 270, 270);
        lv_obj_align(arc_, LV_ALIGN_CENTER, 0, -24);
        lv_arc_set_rotation(arc_, 270);
        lv_arc_set_bg_angles(arc_, 0, 360);
        lv_arc_set_range(arc_, 0, 100);
        lv_obj_remove_style(arc_, nullptr, LV_PART_KNOB);
        lv_obj_clear_flag(arc_, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_arc_width(arc_, 14, LV_PART_MAIN);
        lv_obj_set_style_arc_width(arc_, 14, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(arc_, col(0x16221A), LV_PART_MAIN);
        lv_obj_set_style_arc_color(arc_, col(kColNeonGreen), LV_PART_INDICATOR);

        lbl_pct_ = lv_label_create(modal_);
        lv_obj_set_style_text_font(lbl_pct_, &lv_font_montserrat_48, 0);
        lv_obj_set_style_text_color(lbl_pct_, col(kColTextMain), 0);
        lv_obj_align(lbl_pct_, LV_ALIGN_CENTER, 0, -34);

        lbl_title_ = lv_label_create(modal_);
        lv_obj_set_style_text_font(lbl_title_, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_color(lbl_title_, col(kColNeonGreen), 0);
        lv_obj_align(lbl_title_, LV_ALIGN_CENTER, 0, 26);

        lbl_detail_ = lv_label_create(modal_);
        lv_obj_set_style_text_font(lbl_detail_, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(lbl_detail_, col(kColTextMuted), 0);
        lv_obj_set_style_text_align(lbl_detail_, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(lbl_detail_, LV_ALIGN_BOTTOM_MID, 0, -48);
    }

    lv_arc_set_value(arc_, snap.battery_pct);
    char buf[96];
    snprintf(buf, sizeof(buf), "%u%%", snap.battery_pct);
    lv_label_set_text(lbl_pct_, buf);

    const bool full = (snap.battery_pct >= 99);
    lv_label_set_text(lbl_title_, full ? LV_SYMBOL_OK " CHARGE COMPLETE" : LV_SYMBOL_CHARGE " EN CHARGE");
    lv_obj_set_style_arc_color(arc_, full ? col(kColCyan) : col(kColNeonGreen), LV_PART_INDICATOR);

    snprintf(buf, sizeof(buf), "%.2f V · %02u:%02u\nAppuyez pour utiliser le GPS",
             snap.battery_mv / 1000.0f, snap.hour, snap.minute);
    lv_label_set_text(lbl_detail_, buf);
}

void PowerOverlay::showLowWarning(const TelemetrySnapshot& snap) {
    if (active_mode_ != Mode::LOW_WARN) {
        hide();
        active_mode_ = Mode::LOW_WARN;
        s_active_overlay = this;
        g_buzzer.play(SoundPattern::HR_ALERT);
        g_power.setPowerProfile(PowerProfile::TRAIL_ECO);

        modal_ = lv_obj_create(lv_layer_top());
        lv_obj_set_size(modal_, DISPLAY_WIDTH - 40, 230);
        lv_obj_center(modal_);
        lv_obj_set_style_bg_color(modal_, col(0x261704), 0);
        lv_obj_set_style_border_color(modal_, col(kColOrange), 0);
        lv_obj_set_style_border_width(modal_, 3, 0);
        lv_obj_set_style_radius(modal_, 18, 0);
        lv_obj_clear_flag(modal_, LV_OBJ_FLAG_SCROLLABLE);

        lbl_title_ = lv_label_create(modal_);
        lv_label_set_text(lbl_title_, LV_SYMBOL_WARNING " BATTERIE FAIBLE");
        lv_obj_set_style_text_font(lbl_title_, &lv_font_montserrat_22, 0);
        lv_obj_set_style_text_color(lbl_title_, col(kColOrange), 0);
        lv_obj_align(lbl_title_, LV_ALIGN_TOP_MID, 0, 14);

        lbl_detail_ = lv_label_create(modal_);
        lv_obj_set_style_text_font(lbl_detail_, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(lbl_detail_, col(kColTextMain), 0);
        lv_obj_set_style_text_align(lbl_detail_, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(lbl_detail_, LV_ALIGN_CENTER, 0, -6);

        lv_obj_t* btn = lv_btn_create(modal_);
        lv_obj_set_size(btn, 160, 48);
        lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, -10);
        lv_obj_set_style_bg_color(btn, col(kColOrange), 0);
        lv_obj_set_style_radius(btn, 12, 0);
        lv_obj_add_event_cb(btn, onOverlayTap, LV_EVENT_CLICKED, nullptr);
        lv_obj_t* bl = lv_label_create(btn);
        lv_label_set_text(bl, "OK (MODE ECO)");
        lv_obj_set_style_text_font(bl, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(bl, col(kColBlack), 0);
        lv_obj_center(bl);
    }

    char buf[96];
    snprintf(buf, sizeof(buf), "Batterie a %u%% (%.2f V)\nMode Trail Eco active automatiquement.",
             snap.battery_pct, snap.battery_mv / 1000.0f);
    lv_label_set_text(lbl_detail_, buf);
}

void PowerOverlay::showCritical(const TelemetrySnapshot& snap) {
    if (active_mode_ != Mode::CRITICAL_SHUTDOWN) {
        hide();
        active_mode_ = Mode::CRITICAL_SHUTDOWN;
        crit_start_ms_ = millis();
        gpx_saved_on_crit_ = false;
        g_buzzer.play(SoundPattern::CRASH_ALARM);

        // Protect active ride GPX & FIT immediately before battery cuts off!
        if (g_fit_writer.isOpen()) {
            g_recorder.setFitPath(g_fit_writer.currentPath());
        }
        if (g_recorder.isActive()) {
            g_recorder.stopAndClose();
            gpx_saved_on_crit_ = true;
        }
        if (g_fit_writer.isOpen()) {
            const uint32_t fit_ts = dateTimeToFitTimestamp(
                snap.year, snap.month, snap.day, snap.hour, snap.minute, snap.second);
            g_fit_writer.finish(fit_ts);
            gpx_saved_on_crit_ = true;
        }

        modal_ = lv_obj_create(lv_layer_top());
        lv_obj_set_size(modal_, DISPLAY_WIDTH, DISPLAY_HEIGHT);
        lv_obj_set_pos(modal_, 0, 0);
        lv_obj_set_style_bg_color(modal_, col(0x1E0202), 0);
        lv_obj_set_style_border_color(modal_, col(kColRed), 0);
        lv_obj_set_style_border_width(modal_, 4, 0);
        lv_obj_set_style_radius(modal_, 0, 0);
        lv_obj_clear_flag(modal_, LV_OBJ_FLAG_SCROLLABLE);

        lbl_title_ = lv_label_create(modal_);
        lv_label_set_text(lbl_title_, LV_SYMBOL_BATTERY_EMPTY " BATTERIE CRITIQUE");
        lv_obj_set_style_text_font(lbl_title_, &lv_font_montserrat_24, 0);
        lv_obj_set_style_text_color(lbl_title_, col(kColRed), 0);
        lv_obj_align(lbl_title_, LV_ALIGN_CENTER, 0, -56);

        lbl_detail_ = lv_label_create(modal_);
        lv_obj_set_style_text_font(lbl_detail_, &lv_font_montserrat_18, 0);
        lv_obj_set_style_text_color(lbl_detail_, col(kColTextMain), 0);
        lv_obj_set_style_text_align(lbl_detail_, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(lbl_detail_, LV_ALIGN_CENTER, 0, 24);
    }

    const uint32_t elapsed_s = (millis() - crit_start_ms_) / 1000;
    const uint32_t rem = (elapsed_s >= 10) ? 0 : (10 - elapsed_s);

    char buf[128];
    snprintf(buf, sizeof(buf),
             "%u%% (%.2f V)\n%s\nExtinction securisee dans %lu s...",
             snap.battery_pct, snap.battery_mv / 1000.0f,
             gpx_saved_on_crit_ ? "Sortie GPX sauvegardee !" : "Branchez le chargeur USB-C",
             static_cast<unsigned long>(rem));
    lv_label_set_text(lbl_detail_, buf);

    if (rem == 0) {
        g_power.enterDeepSleep();
    }
}

void PowerOverlay::update(const TelemetrySnapshot& snap) {
    // Crash alert always has higher priority than power overlays
    if (snap.crash_alert_active) {
        if (modal_) hide();
        return;
    }

    // Reset charging dismiss flag whenever USB-C is unplugged
    if (snap.usb_charging != prev_charging_) {
        prev_charging_ = snap.usb_charging;
        if (!snap.usb_charging) {
            charging_dismissed_ = false;
        }
    }

    // Reset low battery dismiss if battery rises above 20%
    if (snap.battery_pct > 20) {
        low_warn_dismissed_ = false;
    }

    // 1. Charging screen (when plugged in and not actively recording)
    if (snap.usb_charging) {
        if (!charging_dismissed_ && snap.ride_state != RideState::RECORDING) {
            showCharging(snap);
        } else if (active_mode_ != Mode::NONE) {
            hide();
        }
        return;
    }

    // 2. Critical battery (<= 5% and not in Demo mode)
    if (!snap.demo_mode && snap.battery_pct <= 5 && snap.battery_mv < 3520) {
        showCritical(snap);
        return;
    }

    // 3. Low battery warning (<= 15% and not in Demo mode)
    if (!snap.demo_mode && snap.battery_pct <= 15 && !low_warn_dismissed_) {
        showLowWarning(snap);
        return;
    }

    if (active_mode_ != Mode::NONE) {
        hide();
    }
}

} // namespace esperdu::ui
