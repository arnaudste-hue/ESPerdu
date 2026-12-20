#include "sd_updater.h"
#include <Arduino.h>
#include <Update.h>
#include "sd_manager.h"
#include "../core/buzzer.h"

namespace esperdu {

SdUpdater g_sd_updater;
static constexpr const char* kUpdatePath = "/update.bin";

bool SdUpdater::checkAndApply() {
    if (!g_sd.isReady() || !g_sd.exists(kUpdatePath)) return false;

    File f = g_sd.fs().open(kUpdatePath, FILE_READ);
    if (!f) return false;

    const size_t sz = f.size();
    if (sz < 65536 || sz > 4194304) {
        Serial.printf("[SD-OTA] Invalid /update.bin size (%u bytes), ignoring\n", static_cast<unsigned>(sz));
        f.close();
        return false;
    }

    // Verify ESP32 image magic byte (0xE9)
    const int magic = f.peek();
    if (magic != 0xE9) {
        Serial.printf("[SD-OTA] Invalid ESP32 image magic (0x%02X), aborting\n", magic);
        f.close();
        return false;
    }

    Serial.printf("[SD-OTA] Applying firmware update (%u bytes)...\n", static_cast<unsigned>(sz));
    if (!Update.begin(sz)) {
        Serial.println("[SD-OTA] Update.begin failed");
        f.close();
        return false;
    }

    const size_t written = Update.writeStream(f);
    f.close();

    if (written == sz && Update.end(true)) {
        // Delete /update.bin before rebooting so we never boot-loop
        g_sd.removeFile(kUpdatePath);
        Serial.println("[SD-OTA] Update SUCCESS! Rebooting...");
        g_buzzer.play(SoundPattern::GPS_FIX);
        delay(300);
        ESP.restart();
        return true;
    }

    Serial.printf("[SD-OTA] Update failed (written %u/%u): %s\n",
                  static_cast<unsigned>(written), static_cast<unsigned>(sz), Update.errorString());
    Update.abort();
    return false;
}

} // namespace esperdu
