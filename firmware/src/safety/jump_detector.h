#pragma once

#include <stdint.h>
#include <stdbool.h>

namespace esperdu {

/**
 * @brief MTB Jump Air-Time & Trail Roughness (Grit) Detector using QMI8658 IMU.
 *        Detects free-fall (<0.35G for >=220ms) followed by landing (>1.8G).
 */
class JumpDetector {
public:
    void feedAccelSample(float mag_g, float speed_kmh);
    void resetSession();

private:
    bool airborne_ = false;
    uint32_t takeoff_ms_ = 0;
    float rms_accum_ = 0.0f;
};

extern JumpDetector g_jump_detector;

} // namespace esperdu
