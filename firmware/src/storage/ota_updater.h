#pragma once

#include <stdbool.h>
#include <Arduino.h>

namespace esperdu {

struct OtaResult {
    bool ok = false;
    bool updated = false;
    String message;
    String latest_version;
};

/**
 * @brief Online 1-Click HTTPS OTA Updater.
 *        Connects temporarily to home Wi-Fi, fetches
 *        https://rcztracker.duckdns.org/esperdu/firmware/latest.json,
 *        compares version with ESPERDU_FW_VERSION, and flashes automatically.
 */
class OnlineOtaUpdater {
public:
    OtaResult checkAndUpdate(const char* sta_ssid, const char* sta_pass, bool apply_now);
};

extern OnlineOtaUpdater g_online_ota;

} // namespace esperdu
