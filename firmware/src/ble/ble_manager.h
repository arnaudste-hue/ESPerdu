#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "ebike_provider.h"
#include "radar_provider.h"
#include "drivetrain_provider.h"
#include "phone_notify.h"

namespace esperdu {

// Pure Bluetooth SIG Heart Rate Measurement (0x2A37) parser (host-testable)
uint16_t parseHeartRateMeasurement(const uint8_t* data, size_t len);

class BleManager {
public:
    bool init();
    void update();
    void startScan(uint32_t duration_s = 6);
    void disconnectAll();
    bool isScanning() const { return scanning_; }

private:
    bool initialized_ = false;
    bool scanning_ = false;
    uint32_t last_scan_ms_ = 0;

    GenericCscEBikeProvider csc_provider_{};
    SpecializedTurboProvider turbo_provider_{};
    ShimanoStepsProvider shimano_provider_{};
    GiantRideControlProvider giant_provider_{};
    GenericPowerMeterProvider power_provider_{};
};

extern BleManager g_ble;

} // namespace esperdu
