#pragma once

#include <stdint.h>
#include <stdbool.h>

namespace esperdu {

/**
 * @brief Hysteresis-filtered D+/D- & slope estimator (pure math, host-testable).
 */
class AltimeterFilter {
public:
    void reset(float initial_alt_m);
    void recalibrate(float known_alt_m);
    void update(float baro_alt_m, float gnss_alt_m, bool gnss_valid, float delta_dist_m, bool recording);

    float altitudeM() const { return fused_alt_m_; }
    float gradePct() const { return grade_pct_; }
    float elevGainM() const { return elev_gain_m_; }
    float elevLossM() const { return elev_loss_m_; }

private:
    bool initialized_ = false;
    float fused_alt_m_ = 0.0f;
    float ref_alt_m_ = 0.0f;         // Hysteresis anchor (3.0 m deadband)
    float slope_alt_anchor_ = 0.0f;
    float slope_dist_accum_ = 0.0f;
    float grade_pct_ = 0.0f;
    float elev_gain_m_ = 0.0f;
    float elev_loss_m_ = 0.0f;
};

class BaroDriver {
public:
    bool init();
    void update();
    void resetSessionStats();

    void calibrateToAltitude(float knownAltM);
    void setCalibrationOffset(float offsetM);
    float calibrationOffset() const { return calib_offset_m_; }

private:
    bool ok_ = false;
    uint32_t last_read_ms_ = 0;
    float last_ride_dist_m_ = 0.0f;
    float last_raw_baro_alt_m_ = 0.0f;
    float calib_offset_m_ = 0.0f;
    AltimeterFilter filter_{};
};

extern BaroDriver g_baro;

} // namespace esperdu
