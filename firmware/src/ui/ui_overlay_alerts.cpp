#include "ui_overlay_alerts.h"
#include "ui_theme.h"

#include <stdio.h>

namespace esperdu::ui {

OverlayAlerts g_overlay_alerts;

namespace {

constexpr int16_t kTopBarOffsetY = 38;
constexpr int16_t kBannerHeightPx = 62;
constexpr int16_t kBannerGapPx = 8;

const char* phoneIconForType(PhoneNotifyType type) {
    switch (type) {
        case PhoneNotifyType::CALL: return LV_SYMBOL_CALL;
        case PhoneNotifyType::SMS:  return LV_SYMBOL_ENVELOPE;
        case PhoneNotifyType::APP:  return LV_SYMBOL_BELL;
        default:                    return LV_SYMBOL_BELL;
    }
}

uint32_t phoneColorForType(PhoneNotifyType type) {
    switch (type) {
        case PhoneNotifyType::CALL: return kColGreenOk;
        case PhoneNotifyType::SMS:  return kColCyan;
        case PhoneNotifyType::APP:  return kColBlue;
        default:                    return kColBlue;
    }
}

const char* rideAlertIconGlyph(RideAlertIcon icon) {
    switch (icon) {
        case RideAlertIcon::WATER: return LV_SYMBOL_TINT;
        case RideAlertIcon::FOOD:  return LV_SYMBOL_CHARGE;
        case RideAlertIcon::HEART: return LV_SYMBOL_WARNING;
        case RideAlertIcon::POWER: return LV_SYMBOL_CHARGE;
        default:                   return LV_SYMBOL_BELL;
    }
}

uint32_t rideAlertColor(RideAlertIcon icon) {
    switch (icon) {
        case RideAlertIcon::WATER: return kColCyan;
        case RideAlertIcon::FOOD:  return kColOrange;
        case RideAlertIcon::HEART: return kColRed;
        case RideAlertIcon::POWER: return kColYellow;
        default:                   return kColOrange;
    }
}

} // namespace

void OverlayAlerts::init(lv_obj_t* parent) {
    if (initialized_) return;
    parent_ = parent ? parent : lv_layer_top();

    const lv_coord_t scrW = lv_disp_get_hor_res(nullptr);
    const lv_coord_t scrH = lv_disp_get_ver_res(nullptr);
    const lv_coord_t bannerW = scrW - 36;

    // -------------------------------------------------------------------------
    // 1. Rear Radar right-edge sidebar (18px wide)
    // -------------------------------------------------------------------------
    const lv_coord_t radarH = scrH - kTopBarOffsetY - 12;
    radar_bar_ = lv_obj_create(parent_);
    lv_obj_set_size(radar_bar_, kRadarBarWidthPx, radarH);
    lv_obj_align(radar_bar_, LV_ALIGN_TOP_RIGHT, 0, kTopBarOffsetY);
    lv_obj_set_style_bg_color(radar_bar_, col(kColOrange), 0);
    lv_obj_set_style_bg_opa(radar_bar_, LV_OPA_90, 0);
    lv_obj_set_style_border_width(radar_bar_, 0, 0);
    lv_obj_set_style_radius(radar_bar_, 6, 0);
    lv_obj_set_style_pad_all(radar_bar_, 0, 0);
    lv_obj_clear_flag(radar_bar_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(radar_bar_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(radar_bar_, LV_OBJ_FLAG_HIDDEN);

    for (size_t i = 0; i < MAX_RADAR_TARGETS; ++i) {
        lv_obj_t* dot = lv_obj_create(radar_bar_);
        lv_obj_set_size(dot, 12, 12);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, col(kColTextMain), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(dot, col(kColBlack), 0);
        lv_obj_set_style_border_width(dot, 2, 0);
        lv_obj_set_style_pad_all(dot, 0, 0);
        lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(dot, LV_OBJ_FLAG_HIDDEN);
        radar_dots_[i] = dot;
    }

    // -------------------------------------------------------------------------
    // 2. Smartphone Notification Banner (top below status bar, tap to dismiss)
    // -------------------------------------------------------------------------
    phone_banner_ = lv_obj_create(parent_);
    lv_obj_set_size(phone_banner_, bannerW, kBannerHeightPx);
    lv_obj_align(phone_banner_, LV_ALIGN_TOP_MID, 0, kTopBarOffsetY);
    styleDarkCard(phone_banner_, 14);
    lv_obj_set_style_border_width(phone_banner_, 2, 0);
    lv_obj_set_style_border_color(phone_banner_, col(kColBlue), 0);
    lv_obj_set_style_pad_hor(phone_banner_, 12, 0);
    lv_obj_set_style_pad_ver(phone_banner_, 6, 0);
    lv_obj_add_flag(phone_banner_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(phone_banner_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(phone_banner_, onPhoneBannerClick, LV_EVENT_CLICKED, this);

    phone_badge_ = lv_label_create(phone_banner_);
    lv_obj_set_style_text_font(phone_badge_, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(phone_badge_, col(kColBlue), 0);
    lv_obj_align(phone_badge_, LV_ALIGN_LEFT_MID, 0, 0);
    lv_label_set_text(phone_badge_, LV_SYMBOL_BELL);

    phone_sender_ = lv_label_create(phone_banner_);
    lv_obj_set_width(phone_sender_, bannerW - 64);
    lv_label_set_long_mode(phone_sender_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(phone_sender_, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(phone_sender_, col(kColTextMain), 0);
    lv_obj_align(phone_sender_, LV_ALIGN_TOP_LEFT, 36, 2);
    lv_label_set_text(phone_sender_, "");

    phone_msg_ = lv_label_create(phone_banner_);
    lv_obj_set_width(phone_msg_, bannerW - 64);
    lv_label_set_long_mode(phone_msg_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(phone_msg_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(phone_msg_, col(kColTextMuted), 0);
    lv_obj_align(phone_msg_, LV_ALIGN_BOTTOM_LEFT, 36, -2);
    lv_label_set_text(phone_msg_, "");

    // -------------------------------------------------------------------------
    // 3. Ride Alerts Banner (Hydration / Nutrition / HR & Power Zones)
    // -------------------------------------------------------------------------
    alert_banner_ = lv_obj_create(parent_);
    lv_obj_set_size(alert_banner_, bannerW, 54);
    lv_obj_align(alert_banner_, LV_ALIGN_TOP_MID, 0, kTopBarOffsetY);
    styleDarkCard(alert_banner_, 14);
    lv_obj_set_style_border_width(alert_banner_, 2, 0);
    lv_obj_set_style_border_color(alert_banner_, col(kColCyan), 0);
    lv_obj_set_style_pad_hor(alert_banner_, 12, 0);
    lv_obj_set_style_pad_ver(alert_banner_, 6, 0);
    lv_obj_add_flag(alert_banner_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(alert_banner_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(alert_banner_, onRideAlertBannerClick, LV_EVENT_CLICKED, this);

    alert_badge_ = lv_label_create(alert_banner_);
    lv_obj_set_style_text_font(alert_badge_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(alert_badge_, col(kColCyan), 0);
    lv_obj_align(alert_badge_, LV_ALIGN_LEFT_MID, 0, 0);
    lv_label_set_text(alert_badge_, LV_SYMBOL_TINT);

    alert_text_ = lv_label_create(alert_banner_);
    lv_obj_set_width(alert_text_, bannerW - 64);
    lv_label_set_long_mode(alert_text_, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(alert_text_, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(alert_text_, col(kColTextMain), 0);
    lv_obj_align(alert_text_, LV_ALIGN_LEFT_MID, 34, 0);
    lv_label_set_text(alert_text_, "");

    initialized_ = true;
}

void OverlayAlerts::update() {
    if (!initialized_) return;

    updateRadar(g_radar.getSnapshot());

    PhoneNotification notif{};
    if (g_phone_notify.getCurrent(notif)) {
        updatePhoneNotification(&notif);
    } else {
        updatePhoneNotification(nullptr);
    }

    updateRideAlert(g_ride_alerts.activeAlert());
}

void OverlayAlerts::updateRadar(const RadarSnapshot& radar) {
    if (!initialized_ || !radar_bar_) return;

    if (!radar.connected || radar.vehicleCount == 0) {
        lv_obj_add_flag(radar_bar_, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    const uint32_t barCol = (radar.maxThreat >= 2) ? kColRed : kColOrange;
    lv_obj_set_style_bg_color(radar_bar_, col(barCol), 0);
    lv_obj_clear_flag(radar_bar_, LV_OBJ_FLAG_HIDDEN);

    const lv_coord_t barH = lv_obj_get_height(radar_bar_);
    const lv_coord_t usableH = (barH > 20) ? (barH - 16) : 1;

    for (size_t i = 0; i < MAX_RADAR_TARGETS; ++i) {
        if (!radar_dots_[i]) continue;
        if (i < radar.vehicleCount) {
            float ratio = radar.targets[i].distanceM / kRadarMaxRangeM;
            if (ratio < 0.0f) ratio = 0.0f;
            if (ratio > 1.0f) ratio = 1.0f;
            // Closer vehicles appear higher (closer to rider at top)
            const lv_coord_t yPos = static_cast<lv_coord_t>(4 + ratio * static_cast<float>(usableH));
            lv_obj_set_pos(radar_dots_[i], (kRadarBarWidthPx - 12) / 2, yPos);
            lv_obj_clear_flag(radar_dots_[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(radar_dots_[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void OverlayAlerts::updatePhoneNotification(const PhoneNotification* notif) {
    if (!initialized_ || !phone_banner_) return;

    if (!notif || !notif->active) {
        lv_obj_add_flag(phone_banner_, LV_OBJ_FLAG_HIDDEN);
        layoutBanners();
        return;
    }

    const uint32_t accent = phoneColorForType(notif->type);
    lv_obj_set_style_border_color(phone_banner_, col(accent), 0);
    lv_obj_set_style_text_color(phone_badge_, col(accent), 0);
    lv_label_set_text(phone_badge_, phoneIconForType(notif->type));
    lv_label_set_text(phone_sender_, notif->sender[0] ? notif->sender : phoneNotifyTypeToString(notif->type));
    lv_label_set_text(phone_msg_, notif->message);
    lv_obj_clear_flag(phone_banner_, LV_OBJ_FLAG_HIDDEN);
    layoutBanners();
}

void OverlayAlerts::updateRideAlert(const ActiveRideAlert& alert) {
    if (!initialized_ || !alert_banner_) return;

    if (!alert.active || alert.acknowledged || alert.type == RideAlertType::NONE) {
        lv_obj_add_flag(alert_banner_, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    const uint32_t accent = rideAlertColor(alert.icon);
    lv_obj_set_style_border_color(alert_banner_, col(accent), 0);
    lv_obj_set_style_text_color(alert_badge_, col(accent), 0);
    lv_label_set_text(alert_badge_, rideAlertIconGlyph(alert.icon));
    lv_label_set_text(alert_text_, alert.text);
    lv_obj_clear_flag(alert_banner_, LV_OBJ_FLAG_HIDDEN);
    layoutBanners();
}

void OverlayAlerts::layoutBanners() {
    if (!alert_banner_) return;
    const bool phoneVis = isPhoneBannerVisible();
    const lv_coord_t alertY = phoneVis ? (kTopBarOffsetY + kBannerHeightPx + kBannerGapPx) : kTopBarOffsetY;
    lv_obj_align(alert_banner_, LV_ALIGN_TOP_MID, 0, alertY);
}

bool OverlayAlerts::isRadarVisible() const {
    return radar_bar_ && !lv_obj_has_flag(radar_bar_, LV_OBJ_FLAG_HIDDEN);
}

bool OverlayAlerts::isPhoneBannerVisible() const {
    return phone_banner_ && !lv_obj_has_flag(phone_banner_, LV_OBJ_FLAG_HIDDEN);
}

bool OverlayAlerts::isRideAlertVisible() const {
    return alert_banner_ && !lv_obj_has_flag(alert_banner_, LV_OBJ_FLAG_HIDDEN);
}

void OverlayAlerts::onPhoneBannerClick(lv_event_t* e) {
    auto* self = static_cast<OverlayAlerts*>(lv_event_get_user_data(e));
    g_phone_notify.dismissCurrent();
    if (self) {
        self->updatePhoneNotification(nullptr);
    }
}

void OverlayAlerts::onRideAlertBannerClick(lv_event_t* e) {
    auto* self = static_cast<OverlayAlerts*>(lv_event_get_user_data(e));
    g_ride_alerts.acknowledge();
    if (self && self->alert_banner_) {
        lv_obj_add_flag(self->alert_banner_, LV_OBJ_FLAG_HIDDEN);
    }
}

} // namespace esperdu::ui
