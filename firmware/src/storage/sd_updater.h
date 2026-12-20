#pragma once

#include <stdbool.h>

namespace esperdu {

/**
 * @brief Drop-in MicroSD Firmware Updater.
 *        Place a compiled `update.bin` at SD root (`/update.bin`) and reboot:
 *        ESPerdu verifies the ESP32 image header (0xE9), flashes the OTA slot,
 *        removes `/update.bin` to prevent boot loops, and reboots automatically.
 */
class SdUpdater {
public:
    bool checkAndApply();
};

extern SdUpdater g_sd_updater;

} // namespace esperdu
