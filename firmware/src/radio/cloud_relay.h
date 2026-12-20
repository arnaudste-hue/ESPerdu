#pragma once

#include <stdint.h>
#include <stdbool.h>

namespace esperdu {

/**
 * @brief Optional Online Kiroule Relay Client (Wi-Fi STA / Phone 4G Hotspot).
 *        Posts compact JSON beacon to https://rcztracker.duckdns.org/esperdu/api/kiroule/beacon
 *        and merges returned group peers directly into TelemetrySnapshot::lora_peers.
 */
class CloudRelayClient {
public:
    void update();
    bool sendBeaconNow(bool sos = false);

private:
    uint32_t last_tx_ms_ = 0;
};

extern CloudRelayClient g_cloud_relay;

} // namespace esperdu
