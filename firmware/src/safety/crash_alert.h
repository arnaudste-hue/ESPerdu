#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "../core/telemetry.h"

namespace esperdu {

// Threshold helper (0=XC 4.5G, 1=Trail 5.5G, 2=Enduro 6.5G)
float crashThresholdG(uint8_t sensitivity);

/**
 * @brief 3-stage MTB Crash Detection, False-Positive Filtering & SOS Rescue System.
 *        Stage 1: High-G Impact -> Stage 2: 5s Immobility Check ->
 *        Stage 3: 30s Audible/Visual Countdown -> Stage 4: ESP-NOW + LoRa SOS + ICE Card.
 */
class CrashAlertSystem {
public:
    void feedAccelSample(float mag_g, float speed_kmh);
    void update();
    void cancel();
    void triggerTestCrash();
    CrashState state() const { return state_; }

private:
    void dispatchSos();

    CrashState state_ = CrashState::IDLE;
    uint32_t state_enter_ms_ = 0;
    uint32_t last_beep_ms_ = 0;
    uint32_t last_sos_tx_ms_ = 0;
};

extern CrashAlertSystem g_crash_alert;

} // namespace esperdu
