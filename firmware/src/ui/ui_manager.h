#pragma once

#include <stdint.h>
#include <lvgl.h>
#include "../drivers/input_driver.h"
#include "ui_screen_map.h"
#include "ui_screen_telemetry.h"
#include "ui_screen_profile.h"
#include "ui_screen_kiroule.h"
#include "ui_screen_custom.h"
#include "ui_screen_settings.h"
#include "ui_screen_round.h"
#include "ui_power_overlay.h"

namespace esperdu::ui {

enum class ActiveScreen : uint8_t {
    MAP = 0,
    TELEMETRY = 1,
    PROFILE = 2,
    KIROULE = 3,
    CUSTOM = 4,
    SETTINGS = 5
};

class UiManager {
public:
    bool init();
    void update();
    void handleButton(ButtonEvent evt);
    void switchScreen(ActiveScreen target);
    void nextScreen();
    void prevScreen();

private:
    void initLvglDrivers();
    void updateCrashOverlay(const TelemetrySnapshot& snap);

    ActiveScreen current_ = ActiveScreen::MAP;
    uint32_t last_refresh_ms_ = 0;

    lv_obj_t* screens_[6] = {};
    ScreenMap scr_map_{};
    ScreenTelemetry scr_telem_{};
    ScreenProfile scr_profile_{};
    ScreenKiroule scr_kiroule_{};
    ScreenCustom scr_custom_{};
    ScreenSettings scr_settings_{};
    ScreenRound scr_round_{};
    size_t active_custom_slot_ = 0;

    lv_obj_t* crash_modal_ = nullptr;
    lv_obj_t* crash_lbl_ = nullptr;
    lv_obj_t* jump_toast_ = nullptr;
    lv_obj_t* jump_lbl_ = nullptr;
    PowerOverlay power_overlay_{};
};

extern UiManager g_ui;

} // namespace esperdu::ui
