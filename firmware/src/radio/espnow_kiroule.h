#pragma once

#include <stdint.h>
#include <stdbool.h>

namespace esperdu {

/**
 * @brief ESP-NOW 2.4 GHz peer-to-peer group riding ("Kiroule") + "Parking Join 10s".
 *        Available on ALL 4 ESPerdu variants without requiring LoRa hardware.
 */
class EspNowKiroule {
public:
    bool init();
    void stop();
    void update();

    void startParkingJoin(uint8_t duration_s = 10);
    bool sendBeacon(bool sos = false);
    bool sendRaceTrigger(bool is_start);
    bool isActive() const { return active_; }

private:
    bool active_ = false;
    bool join_active_ = false;
    uint32_t join_end_ms_ = 0;
    uint32_t last_tx_ms_ = 0;
    uint16_t group_id_ = 0x4846; // Default "HF"
};

extern EspNowKiroule g_espnow;

} // namespace esperdu
