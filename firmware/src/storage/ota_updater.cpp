#include "ota_updater.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <ArduinoJson.h>
#include "boards/board_config.h"

namespace esperdu {

OnlineOtaUpdater g_online_ota;

static constexpr const char* kManifestUrl = "https://rcztracker.duckdns.org/esperdu/firmware/latest.json";

static const char* currentTargetKey() {
#if defined(ESPERDU_VARIANT_ROUND)
    return "esperdu_round";
#elif defined(ESPERDU_VARIANT_ULTRARAID)
    return "esperdu_ultraraid";
#elif defined(ESPERDU_VARIANT_ENDURO)
    return "esperdu_enduro";
#elif defined(ESPERDU_DEMO_MODE) && ESPERDU_DEMO_MODE
    return "esperdu_slim_demo";
#else
    return "esperdu_slim";
#endif
}

OtaResult OnlineOtaUpdater::checkAndUpdate(const char* sta_ssid, const char* sta_pass, bool apply_now) {
    OtaResult res{};
    if (!sta_ssid || sta_ssid[0] == '\0') {
        res.message = "SSID Wi-Fi maison requis";
        return res;
    }

    // Keep AP active while connecting STA so user's phone stays connected
    WiFi.mode(WIFI_AP_STA);
    WiFi.begin(sta_ssid, sta_pass ? sta_pass : "");

    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - t0) < 12000) {
        delay(200);
    }
    if (WiFi.status() != WL_CONNECTED) {
        res.message = "Echec connexion Wi-Fi maison";
        return res;
    }

    WiFiClientSecure client;
    client.setInsecure(); // Works cleanly with Let's Encrypt / DuckDNS without root CA expiry
    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    if (!http.begin(client, kManifestUrl)) {
        res.message = "Erreur HTTP begin";
        return res;
    }

    const int code = http.GET();
    if (code != HTTP_CODE_OK) {
        res.message = String("Serveur MAJ indisponible (HTTP ") + code + ")";
        http.end();
        return res;
    }

    const String payload = http.getString();
    http.end();

    JsonDocument doc;
    if (deserializeJson(doc, payload)) {
        res.message = "Manifest latest.json invalide";
        return res;
    }

    const char* latest = doc["version"] | "";
    const char* target_key = currentTargetKey();
    const char* bin_url = doc["targets"][target_key]["url"] | "";

    res.latest_version = latest;
    res.ok = true;

    if (strcmp(latest, ESPERDU_FW_VERSION) == 0) {
        res.message = String("Deja a jour (v") + ESPERDU_FW_VERSION + ")";
        return res;
    }
    if (!apply_now) {
        res.message = String("Nouvelle version disponible : v") + latest + " (actuelle v" + ESPERDU_FW_VERSION + ")";
        return res;
    }
    if (bin_url[0] == '\0') {
        res.message = "URL binaire introuvable pour cette variante";
        res.ok = false;
        return res;
    }

    // Download and stream-flash firmware.bin directly into OTA partition
    if (!http.begin(client, bin_url)) {
        res.ok = false;
        res.message = "Erreur ouverture URL firmware";
        return res;
    }
    const int fcode = http.GET();
    const int flen = http.getSize();
    if (fcode != HTTP_CODE_OK || flen <= 65536) {
        res.ok = false;
        res.message = String("Echec telechargement (HTTP ") + fcode + ")";
        http.end();
        return res;
    }

    if (!Update.begin(static_cast<size_t>(flen))) {
        res.ok = false;
        res.message = "Espace OTA insuffisant";
        http.end();
        return res;
    }

    WiFiClient* stream = http.getStreamPtr();
    const size_t written = Update.writeStream(*stream);
    http.end();

    if (written == static_cast<size_t>(flen) && Update.end(true)) {
        res.updated = true;
        res.message = String("MAJ v") + latest + " installee ! Redemarrage...";
        return res;
    }

    Update.abort();
    res.ok = false;
    res.message = String("Erreur flash OTA: ") + Update.errorString();
    return res;
}

} // namespace esperdu
