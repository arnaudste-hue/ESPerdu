#pragma once

#include <lvgl.h>
#include "../core/telemetry.h"

namespace esperdu::ui {

/**
 * @brief AMOLED Pure-Black Charging Screen & Low/Critical Battery Protection Overlay.
 *        Works on both 2.41" (450x600) and 1.75" Round (466x466) displays.
 */
class PowerOverlay {
public:
    void update(const TelemetrySnapshot& snap);
    void dismiss();
    bool isVisible() const { return modal_ != nullptr; }

private:
    enum class Mode : uint8_t {
        NONE = 0,
        CHARGING,
        LOW_WARN,
        CRITICAL_SHUTDOWN
    };

    void showCharging(const TelemetrySnapshot& snap);
    void showLowWarning(const TelemetrySnapshot& snap);
    void showCritical(const TelemetrySnapshot& snap);
    void hide();

    lv_obj_t* modal_ = nullptr;
    lv_obj_t* arc_ = nullptr;
    lv_obj_t* lbl_pct_ = nullptr;
    lv_obj_t* lbl_title_ = nullptr;
    lv_obj_t* lbl_detail_ = nullptr;

    Mode active_mode_ = Mode::NONE;
    bool charging_dismissed_ = false;
    bool low_warn_dismissed_ = false;
    bool prev_charging_ = false;
    uint32_t crit_start_ms_ = 0;
    bool gpx_saved_on_crit_ = false;
};

} // namespace esperdu::ui
