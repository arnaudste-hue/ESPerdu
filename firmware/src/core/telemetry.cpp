#include "telemetry.h"

namespace esperdu {

TelemetryStore g_telemetry;

static constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
static constexpr double kRadToDeg = 180.0 / 3.14159265358979323846;
static constexpr double kEarthRadiusM = 6371000.0;

uint8_t computeHrZone(uint16_t bpm, uint16_t max_hr) {
    if (bpm == 0 || max_hr < 100) return 0;
    const float pct = (100.0f * static_cast<float>(bpm)) / static_cast<float>(max_hr);
    if (pct < 60.0f) return 1;
    if (pct < 70.0f) return 2;
    if (pct < 80.0f) return 3;
    if (pct < 90.0f) return 4;
    return 5;
}

const char* ebikeModeToString(EBikeMode mode) {
    switch (mode) {
        case EBikeMode::OFF:   return "OFF";
        case EBikeMode::ECO:   return "ECO";
        case EBikeMode::TRAIL: return "TRAIL";
        case EBikeMode::BOOST: return "BOOST";
        case EBikeMode::WALK:  return "WALK";
        default:               return "---";
    }
}

double haversineDistanceM(double lat1, double lon1, double lat2, double lon2) {
    const double dLat = (lat2 - lat1) * kDegToRad;
    const double dLon = (lon2 - lon1) * kDegToRad;
    const double rLat1 = lat1 * kDegToRad;
    const double rLat2 = lat2 * kDegToRad;
    const double sinLat = sin(dLat * 0.5);
    const double sinLon = sin(dLon * 0.5);
    const double a = sinLat * sinLat + cos(rLat1) * cos(rLat2) * sinLon * sinLon;
    const double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
    return kEarthRadiusM * c;
}

float initialBearingDeg(double lat1, double lon1, double lat2, double lon2) {
    const double rLat1 = lat1 * kDegToRad;
    const double rLat2 = lat2 * kDegToRad;
    const double dLon = (lon2 - lon1) * kDegToRad;
    const double y = sin(dLon) * cos(rLat2);
    const double x = cos(rLat1) * sin(rLat2) - sin(rLat1) * cos(rLat2) * cos(dLon);
    double brng = atan2(y, x) * kRadToDeg;
    if (brng < 0.0) brng += 360.0;
    return static_cast<float>(brng);
}

uint8_t lipoVoltageToPercent(uint16_t mv) {
    // Non-linear 1S LiPo discharge lookup table (under light load)
    static constexpr uint16_t kVolts[] = {
        3300, 3500, 3600, 3680, 3730, 3770, 3820, 3870, 3950, 4060, 4180
    };
    static constexpr uint8_t kPct[] = {
        0, 5, 10, 20, 30, 40, 50, 65, 80, 92, 100
    };
    constexpr size_t kN = sizeof(kVolts) / sizeof(kVolts[0]);

    if (mv <= kVolts[0]) return 0;
    if (mv >= kVolts[kN - 1]) return 100;

    for (size_t i = 0; i < kN - 1; ++i) {
        if (mv >= kVolts[i] && mv <= kVolts[i + 1]) {
            const float t = static_cast<float>(mv - kVolts[i]) /
                            static_cast<float>(kVolts[i + 1] - kVolts[i]);
            return static_cast<uint8_t>(kPct[i] + t * (kPct[i + 1] - kPct[i]) + 0.5f);
        }
    }
    return 100;
}

void TelemetryStore::init() {
#ifdef ARDUINO
    if (!mutex_) {
        mutex_ = xSemaphoreCreateMutex();
    }
#endif
}

TelemetrySnapshot TelemetryStore::getSnapshot() const {
    lock();
    TelemetrySnapshot copy = data_;
    unlock();
    return copy;
}

void TelemetryStore::lock() const {
#ifdef ARDUINO
    if (mutex_) {
        xSemaphoreTake(mutex_, portMAX_DELAY);
    }
#endif
}

void TelemetryStore::unlock() const {
#ifdef ARDUINO
    if (mutex_) {
        xSemaphoreGive(mutex_);
    }
#endif
}

} // namespace esperdu
