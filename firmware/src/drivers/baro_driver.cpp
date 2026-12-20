#include "baro_driver.h"
#include <math.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <Adafruit_BMP280.h>
#include "boards/board_config.h"
#include "../core/telemetry.h"
#include "../core/demo_simulator.h"
#endif

namespace esperdu {

void AltimeterFilter::reset(float initial_alt_m) {
    initialized_ = true;
    fused_alt_m_ = initial_alt_m;
    ref_alt_m_ = initial_alt_m;
    slope_alt_anchor_ = initial_alt_m;
    slope_dist_accum_ = 0.0f;
    grade_pct_ = 0.0f;
    elev_gain_m_ = 0.0f;
    elev_loss_m_ = 0.0f;
}

void AltimeterFilter::recalibrate(float known_alt_m) {
    initialized_ = true;
    fused_alt_m_ = known_alt_m;
    ref_alt_m_ = known_alt_m;
    slope_alt_anchor_ = known_alt_m;
    slope_dist_accum_ = 0.0f;
}

void AltimeterFilter::update(float baro_alt_m, float gnss_alt_m, bool gnss_valid,
                             float delta_dist_m, bool recording) {
    if (!initialized_) {
        reset(gnss_valid ? gnss_alt_m : baro_alt_m);
        return;
    }

    // Smooth baro reading (low-pass EMA)
    fused_alt_m_ = fused_alt_m_ * 0.85f + baro_alt_m * 0.15f;

    // Gentle complementary GNSS drift correction (compensates weather pressure changes)
    if (gnss_valid) {
        const float err = gnss_alt_m - fused_alt_m_;
        fused_alt_m_ += err * 0.005f;
    }

    // Hysteresis D+/D- accumulator (3.0m threshold prevents barometric jitter inflation)
    constexpr float kHysteresisM = 3.0f;
    const float diff = fused_alt_m_ - ref_alt_m_;
    if (diff >= kHysteresisM) {
        if (recording) elev_gain_m_ += diff;
        ref_alt_m_ = fused_alt_m_;
    } else if (diff <= -kHysteresisM) {
        if (recording) elev_loss_m_ += (-diff);
        ref_alt_m_ = fused_alt_m_;
    }

    // Instantaneous slope (%) over ~15m horizontal window
    if (delta_dist_m > 0.0f) {
        slope_dist_accum_ += delta_dist_m;
        if (slope_dist_accum_ >= 15.0f) {
            const float d_alt = fused_alt_m_ - slope_alt_anchor_;
            float raw_grade = (d_alt / slope_dist_accum_) * 100.0f;
            if (raw_grade > 35.0f) raw_grade = 35.0f;
            if (raw_grade < -35.0f) raw_grade = -35.0f;
            grade_pct_ = grade_pct_ * 0.5f + raw_grade * 0.5f;
            slope_alt_anchor_ = fused_alt_m_;
            slope_dist_accum_ = 0.0f;
        }
    }
}

#ifdef ARDUINO

BaroDriver g_baro;
static Adafruit_BMP280 s_bmp;

bool BaroDriver::init() {
    if (s_bmp.begin(I2C_ADDR_BMP280_PRI) || s_bmp.begin(I2C_ADDR_BMP280_SEC)) {
        s_bmp.setSampling(Adafruit_BMP280::MODE_NORMAL,
                          Adafruit_BMP280::SAMPLING_X2,
                          Adafruit_BMP280::SAMPLING_X16,
                          Adafruit_BMP280::FILTER_X16,
                          Adafruit_BMP280::STANDBY_MS_250);
        ok_ = true;
        last_raw_baro_alt_m_ = s_bmp.readAltitude(1013.25f);
        filter_.reset(last_raw_baro_alt_m_ + calib_offset_m_);
        g_telemetry.update([](TelemetrySnapshot& t) { t.baro_ok = true; });
        Serial.println("[BARO] BMP280/BME280 initialized");
        return true;
    }
    Serial.println("[BARO] BMP280 not detected on I2C (using GNSS altitude)");
    return false;
}

void BaroDriver::resetSessionStats() {
    filter_.reset(filter_.altitudeM());
}

void BaroDriver::calibrateToAltitude(float knownAltM) {
    if (ok_) {
        last_raw_baro_alt_m_ = s_bmp.readAltitude(1013.25f);
    }
    calib_offset_m_ = knownAltM - last_raw_baro_alt_m_;
    filter_.recalibrate(knownAltM);
    g_telemetry.update([knownAltM](TelemetrySnapshot& t) {
        t.altitude_m = knownAltM;
    });
    Serial.printf("[BARO] Calibrated to %.1f m (offset %+.1f m)\n", knownAltM, calib_offset_m_);
}

void BaroDriver::setCalibrationOffset(float offsetM) {
    calib_offset_m_ = offsetM;
    if (ok_) {
        last_raw_baro_alt_m_ = s_bmp.readAltitude(1013.25f);
        const float cal_alt = last_raw_baro_alt_m_ + calib_offset_m_;
        filter_.recalibrate(cal_alt);
        g_telemetry.update([cal_alt](TelemetrySnapshot& t) {
            t.altitude_m = cal_alt;
        });
    }
}

void BaroDriver::update() {
    if (!ok_ || g_demo.isEnabled()) return;
    const uint32_t now = millis();
    if (now - last_read_ms_ < 500) return;
    last_read_ms_ = now;

    const float pressure_hpa = s_bmp.readPressure() / 100.0f;
    const float temp_c = s_bmp.readTemperature();
    last_raw_baro_alt_m_ = s_bmp.readAltitude(1013.25f);
    const float baro_alt = last_raw_baro_alt_m_ + calib_offset_m_;

    const TelemetrySnapshot snap = g_telemetry.getSnapshot();
    float delta_dist = snap.ride_distance_m - last_ride_dist_m_;
    if (delta_dist < 0.0f) delta_dist = 0.0f;
    last_ride_dist_m_ = snap.ride_distance_m;

    filter_.update(baro_alt, snap.gnss_alt_m, snap.gnss_fix,
                   delta_dist, snap.ride_state == RideState::RECORDING);

    g_telemetry.update([&](TelemetrySnapshot& t) {
        t.baro_ok = true;
        t.pressure_hpa = pressure_hpa;
        t.temperature_c = temp_c;
        t.altitude_m = filter_.altitudeM();
        t.grade_pct = filter_.gradePct();
        t.elev_gain_m = filter_.elevGainM();
        t.elev_loss_m = filter_.elevLossM();
    });
}

#endif // ARDUINO

} // namespace esperdu
