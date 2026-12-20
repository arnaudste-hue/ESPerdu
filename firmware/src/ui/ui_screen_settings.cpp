#include "ui_screen_settings.h"
#include <stdio.h>
#include <string.h>
#include "ui_theme.h"
#include "boards/board_config.h"
#include "../storage/wifi_sync.h"
#include "../storage/gpx_parser.h"
#include "../storage/gpx_recorder.h"
#include "../core/power_manager.h"
#include "../core/demo_simulator.h"
#include "../core/config_manager.h"
#include "../core/bike_garage.h"
#include "../core/buzzer.h"
#include "../safety/crash_alert.h"

namespace esperdu::ui {

static void onBikeCycle(lv_event_t*) {
    g_garage.selectNext();
    g_buzzer.play(SoundPattern::CLICK);
}

static void onGpxCycle(lv_event_t*) {
    if (g_gpx_track.loadNextFromSd()) {
        g_buzzer.play(SoundPattern::GPS_FIX);
    } else {
        g_buzzer.play(SoundPattern::CLICK);
    }
}

static void onWifiToggle(lv_event_t*) {
    if (g_wifi_sync.isRunning()) g_wifi_sync.stop();
    else g_wifi_sync.start();
    g_buzzer.play(SoundPattern::CLICK);
}

static void onCrashCycle(lv_event_t*) {
    auto& c = g_config.get();
    if (!c.crash_detect_enabled) {
        c.crash_detect_enabled = true;
        c.crash_sensitivity = 0; // XC 4.5G
    } else if (c.crash_sensitivity < 2) {
        c.crash_sensitivity++;
    } else {
        c.crash_detect_enabled = false;
    }
    g_config.save();
    g_buzzer.play(SoundPattern::CLICK);
}

static void onCrashTestClick(lv_event_t*) {
    g_crash_alert.triggerTestCrash();
}

static void onAutoPauseToggle(lv_event_t*) {
    g_config.get().auto_pause_enabled = !g_config.get().auto_pause_enabled;
    g_config.save();
    g_buzzer.play(SoundPattern::CLICK);
}

static void onBuzzerToggle(lv_event_t*) {
    g_config.get().buzzer_enabled = !g_config.get().buzzer_enabled;
    g_config.save();
    g_buzzer.play(SoundPattern::CLICK);
}

static void onDemoToggle(lv_event_t*) {
    g_demo.setEnabled(!g_demo.isEnabled());
    g_buzzer.play(SoundPattern::CLICK);
}

static void onProfileCycle(lv_event_t*) {
    auto next = static_cast<uint8_t>(g_config.get().power_profile);
    next = (next + 1) % 3;
    g_power.setPowerProfile(static_cast<PowerProfile>(next));
    g_config.save();
    g_buzzer.play(SoundPattern::CLICK);
}

static void onBrightnessChange(lv_event_t* e) {
    lv_obj_t* sl = lv_event_get_target(e);
    const uint8_t val = static_cast<uint8_t>(lv_slider_get_value(sl));
    g_power.setBrightness(val);
    g_config.get().brightness = val;
}

static void onStopSaveClick(lv_event_t*) {
    g_recorder.stopAndClose();
}

static void onSleepClick(lv_event_t*) {
    g_power.enterDeepSleep();
}

lv_obj_t* ScreenSettings::create() {
    scr_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr_, LV_OBJ_FLAG_SCROLLABLE);

    status_bar_.create(scr_);

    // Scrollable vertical list container for rich local settings
    lv_obj_t* list = lv_obj_create(scr_);
    lv_obj_set_size(list, DISPLAY_WIDTH, DISPLAY_HEIGHT - 44);
    lv_obj_set_pos(list, 0, 44);
    lv_obj_set_style_bg_color(list, col(kColBlack), 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 12, 0);
    lv_obj_set_style_pad_row(list, 10, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    // Header
    lv_obj_t* title = lv_label_create(list);
    lv_label_set_text_fmt(title, "REGLAGES LOCAUX · ESPerdu %s", ESPERDU_FW_VERSION);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(title, col(kColCyan), 0);

    // 1. Active Bike Card (1-tap switcher + PSI/bar/maintenance memo)
    lv_obj_t* bike_card = lv_btn_create(list);
    styleDarkCard(bike_card, 14);
    lv_obj_set_size(bike_card, DISPLAY_WIDTH - 24, 82);
    lv_obj_set_style_border_color(bike_card, col(kColNeonGreen), 0);
    lv_obj_add_event_cb(bike_card, onBikeCycle, LV_EVENT_CLICKED, nullptr);

    lbl_bike_ = lv_label_create(bike_card);
    lv_label_set_text(lbl_bike_, "Velo : SC Tallboy 29");
    lv_obj_set_style_text_font(lbl_bike_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_bike_, col(kColNeonGreen), 0);
    lv_obj_align(lbl_bike_, LV_ALIGN_TOP_LEFT, 4, 2);

    lbl_bike_memo_ = lv_label_create(bike_card);
    lv_label_set_text(lbl_bike_memo_, "Fourche 92 PSI · Pneus 1.4/1.6 bar");
    lv_obj_set_style_text_font(lbl_bike_memo_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_bike_memo_, col(kColTextMuted), 0);
    lv_obj_align(lbl_bike_memo_, LV_ALIGN_BOTTOM_LEFT, 4, -2);

    auto makeRowBtn = [&](const char* label, lv_obj_t*& status_out, lv_event_cb_t cb) {
        lv_obj_t* b = lv_btn_create(list);
        styleDarkCard(b, 14);
        lv_obj_set_size(b, DISPLAY_WIDTH - 24, 56);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);

        lv_obj_t* l = lv_label_create(b);
        lv_label_set_text(l, label);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_18, 0);
        lv_obj_set_style_text_color(l, col(kColTextMain), 0);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 6, 0);

        status_out = lv_label_create(b);
        lv_label_set_text(status_out, "");
        lv_obj_set_style_text_font(status_out, &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(status_out, col(kColNeonGreen), 0);
        lv_obj_align(status_out, LV_ALIGN_RIGHT_MID, -6, 0);
    };

    // 2. Active GPX Track 1-Tap Switcher + Wi-Fi Portal + QR Code panel
    makeRowBtn("Trace GPX Active", lbl_gpx_active_, onGpxCycle);
    makeRowBtn("Portail Wi-Fi (Garage/GPX)", lbl_wifi_, onWifiToggle);

    qr_panel_ = lv_obj_create(list);
    styleDarkCard(qr_panel_, 14);
    lv_obj_set_size(qr_panel_, DISPLAY_WIDTH - 24, 110);
    lv_obj_set_style_border_color(qr_panel_, col(kColNeonGreen), 0);
    lv_obj_add_flag(qr_panel_, LV_OBJ_FLAG_HIDDEN);

    qr_obj_ = lv_qrcode_create(qr_panel_, 88, col(kColBlack), col(kColTextMain));
    lv_obj_align(qr_obj_, LV_ALIGN_LEFT_MID, 4, 0);
    char qr_payload[128];
    snprintf(qr_payload, sizeof(qr_payload), "WIFI:T:WPA;S:%s;P:%s;;",
             g_config.get().wifi_ssid, g_config.get().wifi_pass);
    lv_qrcode_update(qr_obj_, qr_payload, strlen(qr_payload));

    lv_obj_t* qr_txt = lv_label_create(qr_panel_);
    lv_label_set_text_fmt(qr_txt, "Scanner pour Wi-Fi\nSSID: %s\nhttp://esperdu.local",
                          g_config.get().wifi_ssid);
    lv_obj_set_style_text_font(qr_txt, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(qr_txt, col(kColTextMain), 0);
    lv_obj_align(qr_txt, LV_ALIGN_LEFT_MID, 108, 0);

    // 3. Local MTB Settings
    makeRowBtn("Alerte Chute + ICE", lbl_crash_, onCrashCycle);
    makeRowBtn("Auto-Pause (<1.5 km/h)", lbl_autopause_, onAutoPauseToggle);
    makeRowBtn("Buzzer Piezo", lbl_buzzer_, onBuzzerToggle);
    makeRowBtn("Profil Batterie", lbl_prof_, onProfileCycle);
    makeRowBtn("Mode Demo", lbl_demo_, onDemoToggle);

    // 4. AMOLED Brightness Slider Card
    lv_obj_t* b_card = lv_obj_create(list);
    styleDarkCard(b_card, 14);
    lv_obj_set_size(b_card, DISPLAY_WIDTH - 24, 78);

    lv_obj_t* b_lbl = lv_label_create(b_card);
    lv_label_set_text(b_lbl, "Luminosite AMOLED");
    lv_obj_set_style_text_font(b_lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(b_lbl, col(kColTextMuted), 0);
    lv_obj_align(b_lbl, LV_ALIGN_TOP_LEFT, 4, 0);

    slider_bright_ = lv_slider_create(b_card);
    lv_obj_set_size(slider_bright_, DISPLAY_WIDTH - 70, 12);
    lv_obj_align(slider_bright_, LV_ALIGN_BOTTOM_MID, 0, -6);
    lv_slider_set_range(slider_bright_, 40, 255);
    lv_slider_set_value(slider_bright_, g_config.get().brightness, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(slider_bright_, col(0x282E36), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider_bright_, col(kColCyan), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider_bright_, col(kColTextMain), LV_PART_KNOB);
    lv_obj_add_event_cb(slider_bright_, onBrightnessChange, LV_EVENT_VALUE_CHANGED, nullptr);

    // 5. Test Crash Alert Button
    lv_obj_t* btn_test = lv_btn_create(list);
    styleDarkCard(btn_test, 14);
    lv_obj_set_size(btn_test, DISPLAY_WIDTH - 24, 54);
    lv_obj_set_style_border_color(btn_test, col(kColRed), 0);
    lv_obj_add_event_cb(btn_test, onCrashTestClick, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* l_test = lv_label_create(btn_test);
    lv_label_set_text(l_test, "TESTER ALERTE CHUTE / FICHE ICE");
    lv_obj_set_style_text_font(l_test, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(l_test, col(kColRed), 0);
    lv_obj_center(l_test);

    // 6. Bottom Actions Row: Stop & Save GPX | Deep Sleep
    lv_obj_t* row = lv_obj_create(list);
    lv_obj_set_size(row, DISPLAY_WIDTH - 24, 64);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, 10, 0);

    lv_obj_t* btn_stop = lv_btn_create(row);
    styleDarkCard(btn_stop, 14);
    lv_obj_set_size(btn_stop, 208, 60);
    lv_obj_set_style_border_color(btn_stop, col(kColRed), 0);
    lv_obj_add_event_cb(btn_stop, onStopSaveClick, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* l_stop = lv_label_create(btn_stop);
    lv_label_set_text(l_stop, "STOP & SAUVER");
    lv_obj_set_style_text_font(l_stop, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(l_stop, col(kColRed), 0);
    lv_obj_center(l_stop);

    lv_obj_t* btn_slp = lv_btn_create(row);
    styleDarkCard(btn_slp, 14);
    lv_obj_set_size(btn_slp, 208, 60);
    lv_obj_set_style_border_color(btn_slp, col(kColOrange), 0);
    lv_obj_add_event_cb(btn_slp, onSleepClick, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* l_slp = lv_label_create(btn_slp);
    lv_label_set_text(l_slp, "VEILLE PROFONDE");
    lv_obj_set_style_text_font(l_slp, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(l_slp, col(kColOrange), 0);
    lv_obj_center(l_slp);

    return scr_;
}

void ScreenSettings::update(const TelemetrySnapshot& snap) {
    if (!scr_) return;
    status_bar_.update(snap);

    const auto& bike = g_garage.activeBike();
    char buf[96];
    snprintf(buf, sizeof(buf), "Velo : %s%s", bike.name, bike.is_ebike ? " (VAE)" : "");
    lv_label_set_text(lbl_bike_, buf);

    snprintf(buf, sizeof(buf), "F:%u / A:%u PSI · %.1f/%.1f bar · %.0f km%s",
             bike.fork_psi, bike.shock_psi,
             bike.tire_front_bar, bike.tire_rear_bar,
             bike.odo_km,
             g_garage.needsMaintenance() ? " [ENTRETIEN!]" : "");
    lv_label_set_text(lbl_bike_memo_, buf);
    lv_obj_set_style_text_color(lbl_bike_memo_,
        g_garage.needsMaintenance() ? col(kColOrange) : col(kColTextMuted), 0);

    lv_label_set_text(lbl_gpx_active_,
        (snap.gpx_loaded && snap.gpx_name[0]) ? snap.gpx_name : "Aucune (SD:/gpx)");
    lv_obj_set_style_text_color(lbl_gpx_active_,
        snap.gpx_loaded ? col(kColCyan) : col(kColTextMuted), 0);

    lv_label_set_text(lbl_wifi_, snap.wifi_ap_active ? "esperdu.local" : "INACTIF");
    lv_obj_set_style_text_color(lbl_wifi_,
        snap.wifi_ap_active ? col(kColNeonGreen) : col(kColTextMuted), 0);

    if (qr_panel_) {
        if (snap.wifi_ap_active) lv_obj_clear_flag(qr_panel_, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(qr_panel_, LV_OBJ_FLAG_HIDDEN);
    }

    const auto& cfg = g_config.get();
    if (!cfg.crash_detect_enabled) {
        lv_label_set_text(lbl_crash_, "OFF");
        lv_obj_set_style_text_color(lbl_crash_, col(kColTextMuted), 0);
    } else {
        const char* s = (cfg.crash_sensitivity == 0) ? "XC 4.5G" :
                        (cfg.crash_sensitivity == 2) ? "Enduro 6.5G" : "Trail 5.5G";
        lv_label_set_text(lbl_crash_, s);
        lv_obj_set_style_text_color(lbl_crash_, col(kColRed), 0);
    }

    lv_label_set_text(lbl_autopause_, cfg.auto_pause_enabled ? "ACTIF" : "OFF");
    lv_obj_set_style_text_color(lbl_autopause_,
        cfg.auto_pause_enabled ? col(kColNeonGreen) : col(kColTextMuted), 0);

    lv_label_set_text(lbl_buzzer_, cfg.buzzer_enabled ? "ACTIF" : "MUET");
    lv_obj_set_style_text_color(lbl_buzzer_,
        cfg.buzzer_enabled ? col(kColNeonGreen) : col(kColTextMuted), 0);

    const char* prof_str = "Trail Eco";
    if (snap.power_profile == PowerProfile::PERFORMANCE) prof_str = "Perf 5Hz";
    else if (snap.power_profile == PowerProfile::RAID_SLEEP) prof_str = "Raid Sleep";
    lv_label_set_text(lbl_prof_, prof_str);

    lv_label_set_text(lbl_demo_, snap.demo_mode ? "ACTIF" : "OFF");
    lv_obj_set_style_text_color(lbl_demo_,
        snap.demo_mode ? col(kColCyan) : col(kColTextMuted), 0);
}

} // namespace esperdu::ui
