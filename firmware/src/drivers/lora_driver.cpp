#include "lora_driver.h"
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#include "boards/board_config.h"
#include "../core/telemetry.h"
#include "../core/config_manager.h"
#if defined(HAS_LORA_SX1262)
    #include <SPI.h>
    #include <RadioLib.h>
#endif
#endif

namespace esperdu {

static constexpr uint16_t kKirouleMagic = 0xE5D0;

uint16_t kirouleCrc16(const uint8_t* data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint16_t>(data[i]) << 8;
        for (int b = 0; b < 8; ++b) {
            if (crc & 0x8000) crc = static_cast<uint16_t>((crc << 1) ^ 0x1021);
            else crc <<= 1;
        }
    }
    return crc;
}

bool kirouleEncode(KiroulePacket& pkt, uint8_t type, const char* callsign,
                   double lat, double lon, float alt_m, uint8_t batt_pct, uint8_t hr_bpm) {
    memset(&pkt, 0, sizeof(pkt));
    pkt.magic = kKirouleMagic;
    pkt.type = type;
    pkt.flags = 0;
    if (callsign) {
        strncpy(pkt.callsign, callsign, sizeof(pkt.callsign));
    }
    pkt.lat_e7 = static_cast<int32_t>(lat * 1e7);
    pkt.lon_e7 = static_cast<int32_t>(lon * 1e7);
    pkt.alt_m = static_cast<int16_t>(alt_m);
    pkt.batt_pct = batt_pct;
    pkt.hr_bpm = hr_bpm;
    pkt.crc16 = kirouleCrc16(reinterpret_cast<const uint8_t*>(&pkt),
                             sizeof(KiroulePacket) - sizeof(uint16_t));
    return true;
}

bool kirouleDecode(const uint8_t* buf, size_t len, KiroulePacket& out) {
    if (!buf || len != sizeof(KiroulePacket)) return false;
    memcpy(&out, buf, sizeof(KiroulePacket));
    if (out.magic != kKirouleMagic) return false;
    const uint16_t expected = kirouleCrc16(buf, sizeof(KiroulePacket) - sizeof(uint16_t));
    return out.crc16 == expected;
}

#ifdef ARDUINO

LoRaDriver g_lora;

#if defined(HAS_LORA_SX1262)

static SPIClass s_lora_spi(FSPI);
static SX1262* s_radio = nullptr;
static volatile bool s_rx_flag = false;

static void IRAM_ATTR onLoraDio1() {
    s_rx_flag = true;
}

bool LoRaDriver::init() {
    s_lora_spi.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_CS);
    Module* mod = new Module(PIN_LORA_CS, PIN_LORA_DIO1, PIN_LORA_RST, PIN_LORA_BUSY, s_lora_spi);
    s_radio = new SX1262(mod);

    int state = s_radio->begin(LORA_FREQ_MHZ, LORA_BW_KHZ, LORA_SF, LORA_CR,
                               RADIOLIB_SX126X_SYNC_WORD_PRIVATE, LORA_TX_DBM, 8);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[LORA] SX1262 init failed (%d)\n", state);
        ok_ = false;
        return false;
    }

    s_radio->setDio1Action(onLoraDio1);
    s_radio->startReceive();
    ok_ = true;

    g_telemetry.update([](TelemetrySnapshot& t) { t.lora_ok = true; });
    Serial.printf("[LORA] SX1262 ready @ %.3f MHz (EU868, +%d dBm)\n", LORA_FREQ_MHZ, LORA_TX_DBM);
    return true;
}

bool LoRaDriver::sendBeacon(bool sos) {
    if (!ok_ || !s_radio) return false;

    const auto snap = g_telemetry.getSnapshot();
    KiroulePacket pkt;
    kirouleEncode(pkt, sos ? 0x02 : 0x01, g_config.get().rider_callsign,
                  snap.lat, snap.lon, snap.altitude_m, snap.battery_pct,
                  static_cast<uint8_t>(snap.hr_bpm > 255 ? 255 : snap.hr_bpm));

    int state = s_radio->transmit(reinterpret_cast<uint8_t*>(&pkt), sizeof(pkt));
    s_radio->startReceive();
    last_tx_ms_ = millis();

    if (sos) {
        g_telemetry.update([](TelemetrySnapshot& t) { t.lora_sos_active = true; });
    }
    return state == RADIOLIB_ERR_NONE;
}

void LoRaDriver::update() {
    if (!ok_ || !s_radio) return;

    if (s_rx_flag) {
        s_rx_flag = false;
        uint8_t buf[64];
        int len = s_radio->getPacketLength();
        if (len == sizeof(KiroulePacket)) {
            int state = s_radio->readData(buf, len);
            if (state == RADIOLIB_ERR_NONE) {
                KiroulePacket pkt;
                if (kirouleDecode(buf, len, pkt)) {
                    const int16_t rssi = static_cast<int16_t>(s_radio->getRSSI());
                    const uint32_t now = millis();
                    g_telemetry.update([&](TelemetrySnapshot& t) {
                        t.lora_last_rssi = rssi;
                        // Update existing peer or insert into first free slot
                        int slot = -1;
                        for (size_t i = 0; i < MAX_LORA_PEERS; ++i) {
                            if (t.lora_peers[i].valid &&
                                strncmp(t.lora_peers[i].callsign, pkt.callsign, 8) == 0) {
                                slot = static_cast<int>(i);
                                break;
                            }
                            if (!t.lora_peers[i].valid && slot < 0) {
                                slot = static_cast<int>(i);
                            }
                        }
                        if (slot >= 0) {
                            auto& p = t.lora_peers[slot];
                            memcpy(p.callsign, pkt.callsign, 8);
                            p.callsign[8] = '\0';
                            p.lat = pkt.lat_e7 * 1e-7;
                            p.lon = pkt.lon_e7 * 1e-7;
                            p.alt_m = static_cast<float>(pkt.alt_m);
                            p.rssi = rssi;
                            p.last_seen_ms = now;
                            p.sos = (pkt.type == 0x02);
                            p.valid = true;
                        }
                        uint8_t cnt = 0;
                        for (size_t i = 0; i < MAX_LORA_PEERS; ++i) {
                            if (t.lora_peers[i].valid && (now - t.lora_peers[i].last_seen_ms) < 300000) {
                                cnt++;
                            }
                        }
                        t.lora_peer_count = cnt;
                    });
                }
            }
        }
        s_radio->startReceive();
    }

    // Auto-beacon every 30 seconds while riding
    const uint32_t now = millis();
    if (now - last_tx_ms_ >= 30000) {
        const auto snap = g_telemetry.getSnapshot();
        if (snap.gnss_fix && snap.ride_state == RideState::RECORDING) {
            sendBeacon(snap.crash_alert_active && snap.crash_countdown_s == 0);
        }
    }
}

#else // !HAS_LORA_SX1262

bool LoRaDriver::init() { return false; }
void LoRaDriver::update() {}
bool LoRaDriver::sendBeacon(bool) { return false; }

#endif // HAS_LORA_SX1262

#endif // ARDUINO

} // namespace esperdu
