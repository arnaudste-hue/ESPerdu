#include "espnow_kiroule.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <string.h>
#include "../core/telemetry.h"
#include "../core/config_manager.h"
#include "../core/buzzer.h"
#include "../drivers/lora_driver.h"
#include "../storage/wifi_sync.h"
#include "../navigation/race_ghost.h"

namespace esperdu {

EspNowKiroule g_espnow;

static constexpr uint8_t kBroadcastMac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static constexpr uint8_t kPktTypeJoin = 0x05;

static void onEspNowRecv(const uint8_t* /*mac*/, const uint8_t* data, int len) {
    KiroulePacket pkt;
    if (!kirouleDecode(data, static_cast<size_t>(len), pkt)) return;

    if (pkt.type == 0x03) {
        // Remote Race Start trigger (Mode Race Haut -> Bas)
        g_race_ghost.startSegment();
        return;
    } else if (pkt.type == 0x04) {
        g_race_ghost.stopSegment();
        return;
    }

    const uint32_t now = millis();
    g_telemetry.update([&](TelemetrySnapshot& t) {
        if (pkt.type == kPktTypeJoin && t.kiroule_join_active) {
            // Adopt peer's group ID if lower (deterministic group convergence)
            const uint16_t peer_gid = static_cast<uint16_t>(pkt.alt_m);
            if (peer_gid != 0 && peer_gid < t.kiroule_group_id) {
                t.kiroule_group_id = peer_gid;
            }
        }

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
            p.rssi = -65;
            p.last_seen_ms = now;
            p.sos = (pkt.type == 0x02);
            p.valid = true;
        }

        uint8_t cnt = 0;
        for (size_t i = 0; i < MAX_LORA_PEERS; ++i) {
            if (t.lora_peers[i].valid && (now - t.lora_peers[i].last_seen_ms) < 180000) {
                cnt++;
            }
        }
        t.lora_peer_count = cnt;
    });
}

bool EspNowKiroule::init() {
    if (active_ || g_wifi_sync.isRunning()) return false;

    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    if (esp_now_init() != ESP_OK) {
        Serial.println("[ESPNOW] Init failed");
        return false;
    }

    esp_now_register_recv_cb(onEspNowRecv);

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, kBroadcastMac, 6);
    peer.channel = 0;
    peer.encrypt = false;
    if (!esp_now_is_peer_exist(kBroadcastMac)) {
        esp_now_add_peer(&peer);
    }

    active_ = true;
    g_telemetry.update([this](TelemetrySnapshot& t) {
        t.espnow_ok = true;
        t.kiroule_group_id = group_id_;
    });
    Serial.println("[ESPNOW] Kiroule mesh ready (broadcast 2.4 GHz)");
    return true;
}

void EspNowKiroule::stop() {
    if (!active_) return;
    esp_now_deinit();
    active_ = false;
    join_active_ = false;
    g_telemetry.update([](TelemetrySnapshot& t) {
        t.espnow_ok = false;
        t.kiroule_join_active = false;
        t.kiroule_join_rem_s = 0;
    });
}

void EspNowKiroule::startParkingJoin(uint8_t duration_s) {
    if (!active_ && !init()) return;
    join_active_ = true;
    join_end_ms_ = millis() + (static_cast<uint32_t>(duration_s) * 1000UL);
    g_buzzer.play(SoundPattern::GPS_FIX);
    g_telemetry.update([duration_s](TelemetrySnapshot& t) {
        t.kiroule_join_active = true;
        t.kiroule_join_rem_s = duration_s;
    });
    Serial.printf("[ESPNOW] Parking Join started (%us)\n", duration_s);
}

bool EspNowKiroule::sendBeacon(bool sos) {
    if (!active_) return false;
    const auto snap = g_telemetry.getSnapshot();
    KiroulePacket pkt;
    const uint8_t type = sos ? 0x02 : (join_active_ ? kPktTypeJoin : 0x01);
    const float alt_or_gid = join_active_ ? static_cast<float>(snap.kiroule_group_id) : snap.altitude_m;
    kirouleEncode(pkt, type, g_config.get().rider_callsign,
                  snap.lat, snap.lon, alt_or_gid, snap.battery_pct,
                  static_cast<uint8_t>(snap.hr_bpm > 255 ? 255 : snap.hr_bpm));
    last_tx_ms_ = millis();
    return esp_now_send(kBroadcastMac, reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt)) == ESP_OK;
}

bool EspNowKiroule::sendRaceTrigger(bool is_start) {
    if (!active_) return false;
    const auto snap = g_telemetry.getSnapshot();
    KiroulePacket pkt;
    kirouleEncode(pkt, is_start ? 0x03 : 0x04, g_config.get().rider_callsign,
                  snap.lat, snap.lon, snap.altitude_m, snap.battery_pct, 0);
    return esp_now_send(kBroadcastMac, reinterpret_cast<const uint8_t*>(&pkt), sizeof(pkt)) == ESP_OK;
}

void EspNowKiroule::update() {
    if (g_wifi_sync.isRunning()) {
        if (active_) stop();
        return;
    }
    if (!active_) return;

    const uint32_t now = millis();
    if (join_active_) {
        if (now >= join_end_ms_) {
            join_active_ = false;
            g_buzzer.play(SoundPattern::LOCK_TOGGLE);
            g_telemetry.update([](TelemetrySnapshot& t) {
                t.kiroule_join_active = false;
                t.kiroule_join_rem_s = 0;
            });
        } else {
            const uint8_t rem = static_cast<uint8_t>((join_end_ms_ - now + 999) / 1000);
            g_telemetry.update([rem](TelemetrySnapshot& t) { t.kiroule_join_rem_s = rem; });
            if (now - last_tx_ms_ >= 1000) {
                sendBeacon(false);
            }
        }
        return;
    }

    // Normal group beacon every 5 seconds while riding
    if (now - last_tx_ms_ >= 5000) {
        const auto snap = g_telemetry.getSnapshot();
        if (snap.gnss_fix) {
            sendBeacon(snap.crash_alert_active && snap.crash_countdown_s == 0);
        }
    }
}

} // namespace esperdu
