#pragma once

#include <stdint.h>
#include <stdbool.h>

namespace esperdu {

class ImuRtcDriver {
public:
    bool init();
    void update();
    void enterSleep();
    void cancelCrashAlert();
    void syncRtcFromTelemetry();

private:
    bool initQmi8658();
    bool readAccelG(float& ax, float& ay, float& az);
    bool initPcf85063();
    bool readRtc();

    bool imu_ok_ = false;
    bool rtc_ok_ = false;
    uint32_t last_imu_ms_ = 0;
    uint32_t last_rtc_ms_ = 0;
};

extern ImuRtcDriver g_imu_rtc;

} // namespace esperdu
