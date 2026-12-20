#include "cloud_relay.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "../core/telemetry.h"
#include "../core/config_manager.h"
#include "../core/bike_garage.h"

namespace esperdu {

CloudRelayClient g_cloud_relay;

static constexpr const char* kRelayBeaconUrl =
    "https://rcztracker.duckdns.org/esperdu/api/kiroule/beacon";

bool CloudRelayClient::sendBeaconNow(bool sos) {
    // Only transmit if Wi-Fi STA is connected (e.g. phone 4G hotspot or trailhead Wi-Fi)
    if (WiFi.status() != WL_CONNECTED) return false;

    const auto snap = g_telemetry.getSnapshot();
    char gid_buf[8];
    snprintf(gid_buf, sizeof(gid_buf), "%04X", snap.kiroule_group_id);

    JsonDocument req;
    req["group_id"] = gid_buf;
    req["callsign"] = g_config.get().rider_callsign;
    req["lat"] = snap.lat;
    req["lon"] = snap.lon;
    req["alt_m"] = snap.altitude_m;
    req["speed_kmh"] = snap.speed_kmh;
    req["hr_bpm"] = snap.hr_bpm;
    req["batt_pct"] = snap.battery_pct;
    req["ebike_pct"] = snap.ebike_battery_pct;
    req["bike"] = g_garage.activeBike().name;
    req["sos"] = sos || snap.lora_sos_active;

    String body;
    serializeJson(req, body);

    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(3500);
    if (!http.begin(client, kRelayBeaconUrl)) return false;
    http.addHeader("Content-Type", "application/json");
    const int code = http.POST(body);
    last_tx_ms_ = millis();

    if (code != HTTP_CODE_OK) {
        http.end();
        return false;
    }

    const String resp = http.getString();
    http.end();

    JsonDocument doc;
    if (deserializeJson(doc, resp)) return true;

    JsonArray peers = doc["peers"].as<JsonArray>();
    if (!peers.isNull()) {
        const uint32_t now = millis();
        g_telemetry.update([&](TelemetrySnapshot& t) {
            for (JsonObject p : peers) {
                const char* cs = p["callsign"] | "";
                if (!cs[0]) continue;
                int slot = -1;
                for (size_t i = 0; i < MAX_LORA_PEERS; ++i) {
                    if (t.lora_peers[i].valid && strncmp(t.lora_peers[i].callsign, cs, 8) == 0) {
                        slot = static_cast<int>(i);
                        break;
                    }
                    if (!t.lora_peers[i].valid && slot < 0) slot = static_cast<int>(i);
                }
                if (slot >= 0) {
                    auto& dst = t.lora_peers[slot];
                    strlcpy(dst.callsign, cs, sizeof(dst.callsign));
                    dst.lat = p["lat"] | 0.0;
                    dst.lon = p["lon"] | 0.0;
                    dst.alt_m = p["alt_m"] | 0.0f;
                    dst.rssi = -50; // Online relay indicator
                    dst.sos = p["sos"] | false;
                    dst.last_seen_ms = now;
                    dst.valid = true;
                }
            }
            uint8_t cnt = 0;
            for (size_t i = 0; i < MAX_LORA_PEERS; ++i) {
                if (t.lora_peers[i].valid && (now - t.lora_peers[i].last_seen_ms) < 300000) cnt++;
            }
            t.lora_peer_count = cnt;
        });
    }
    return true;
}

void CloudRelayClient::update() {
    if (WiFi.status() != WL_CONNECTED) return;
    const uint32_t now = millis();
    if (now - last_tx_ms_ >= 15000) {
        const auto snap = g_telemetry.getSnapshot();
        if (snap.gnss_fix) {
            sendBeaconNow(snap.lora_sos_active);
        }
    }
}

} // namespace esperdu
