#pragma once

#include <lvgl.h>
#include <stdint.h>
#include <stdbool.h>
#include "../ble/radar_provider.h"
#include "../ble/phone_notify.h"
#include "../core/ride_alerts.h"

namespace esperdu::ui {

/**
 * @brief Global lightweight LVGL overlays (created on lv_layer_top() by default):
 *        1. Rear Radar right-edge sidebar (18px, threat color + vehicle dots by distance)
 *        2. Smartphone notification banner (Call/SMS/App, tap to dismiss)
 *        3. Ride alerts banner (Hydration / Nutrition / HR & Power zones, tap to acknowledge)
 */
class OverlayAlerts {
public:
    static constexpr int16_t kRadarBarWidthPx = 18;
    static constexpr float kRadarMaxRangeM = 140.0f;

    // Creates all overlay widgets on `parent` (defaults to lv_layer_top()).
    void init(lv_obj_t* parent = nullptr);

    // Refreshes all three overlays from g_radar, g_phone_notify, and g_ride_alerts.
    void update();

    // Explicit snapshot-based updaters (useful for testing or custom wiring).
    void updateRadar(const RadarSnapshot& radar);
    void updatePhoneNotification(const PhoneNotification* notif);
    void updateRideAlert(const ActiveRideAlert& alert);

    bool isRadarVisible() const;
    bool isPhoneBannerVisible() const;
    bool isRideAlertVisible() const;

private:
    static void onPhoneBannerClick(lv_event_t* e);
    static void onRideAlertBannerClick(lv_event_t* e);
    void layoutBanners();

    bool initialized_ = false;
    lv_obj_t* parent_ = nullptr;

    // 1. Rear Radar sidebar (right edge, 18px wide)
    lv_obj_t* radar_bar_ = nullptr;
    lv_obj_t* radar_dots_[MAX_RADAR_TARGETS] = {};

    // 2. Smartphone Notification banner
    lv_obj_t* phone_banner_ = nullptr;
    lv_obj_t* phone_badge_ = nullptr;
    lv_obj_t* phone_sender_ = nullptr;
    lv_obj_t* phone_msg_ = nullptr;

    // 3. Ride Alert (Hydration / Nutrition / Zones) banner
    lv_obj_t* alert_banner_ = nullptr;
    lv_obj_t* alert_badge_ = nullptr;
    lv_obj_t* alert_text_ = nullptr;
};

extern OverlayAlerts g_overlay_alerts;

} // namespace esperdu::ui
