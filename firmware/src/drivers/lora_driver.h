#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

namespace esperdu {

// Compact 28-byte binary Kiroule / SOS beacon frame over LoRa EU868
#pragma pack(push, 1)
struct KiroulePacket {
    uint16_t magic;       // 0xE5D0 ("ESPerdu")
    uint8_t  type;        // 0x01=Beacon, 0x02=SOS, 0x03=RaceStart, 0x04=RaceFinish
    uint8_t  flags;       // bit0=moving, bit1=ebike
    char     callsign[8]; // 8-char ASCII callsign
    int32_t  lat_e7;      // Latitude * 1e7
    int32_t  lon_e7;      // Longitude * 1e7
    int16_t  alt_m;       // Altitude in meters
    uint8_t  batt_pct;    // Battery %
    uint8_t  hr_bpm;      // Heart rate (0 if none)
    uint16_t crc16;       // CRC-16/CCITT-FALSE
};
#pragma pack(pop)

uint16_t kirouleCrc16(const uint8_t* data, size_t len);
bool kirouleEncode(KiroulePacket& pkt, uint8_t type, const char* callsign,
                   double lat, double lon, float alt_m, uint8_t batt_pct, uint8_t hr_bpm);
bool kirouleDecode(const uint8_t* buf, size_t len, KiroulePacket& out);

class LoRaDriver {
public:
    bool init();
    void update();
    bool sendBeacon(bool sos = false);
    bool isReady() const { return ok_; }

private:
    bool ok_ = false;
    uint32_t last_tx_ms_ = 0;
};

extern LoRaDriver g_lora;

} // namespace esperdu
