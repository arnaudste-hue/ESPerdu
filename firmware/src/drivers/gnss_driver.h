#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <TinyGPSPlus.h>

namespace esperdu {

class GnssDriver {
public:
    static constexpr float kAutoFallbackSpeedKmh = 1.5f;
    static constexpr uint32_t kAutoFallbackStopMs = 30000UL;   // 30 s stopped / auto-pause
    static constexpr uint32_t kAutoFallbackMaxMs = 900000UL;   // 15 min continuous high-rate

    bool init();
    void update();
    void setUpdateRateHz(uint8_t hz);
    void requestUpdateRateHz(uint8_t hz);
    uint8_t getUpdateRateHz() const { return current_rate_hz_; }
    bool isHighRate() const { return current_rate_hz_ > 1; }
    uint32_t getHighRateStartMs() const { return high_rate_since_ms_; }
    void markAutoFallback();
    void enterBackupMode();
    void wakeFromBackup();

private:
    void sendUbx(uint8_t cls, uint8_t id, const uint8_t* payload, uint16_t len);
    void configureM10(uint8_t rate_hz);

    TinyGPSPlus gps_{};
    bool initialized_ = false;
    bool had_fix_ = false;
    bool posix_clock_synced_ = false;
    double last_lat_ = 0.0;
    double last_lon_ = 0.0;
    bool has_last_pos_ = false;
    uint32_t last_publish_ms_ = 0;

    volatile uint8_t current_rate_hz_ = 1;
    volatile uint32_t high_rate_since_ms_ = 0;
    volatile bool pending_rate_change_ = false;
    volatile uint8_t pending_rate_hz_ = 1;
    volatile bool pending_fallback_notice_ = false;
};

extern GnssDriver g_gnss;

} // namespace esperdu
