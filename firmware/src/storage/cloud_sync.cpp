#include "cloud_sync.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <vector>
#include <WiFi.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "sd_manager.h"
#endif

namespace esperdu {

namespace {

void copyStr(char* dst, size_t dstLen, const char* src) {
    if (!dst || dstLen == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    for (; i + 1 < dstLen && src[i] != '\0'; ++i) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

bool endsWithCaseInsensitive(const char* str, const char* suffix) {
    if (!str || !suffix) return false;
    const size_t slen = strlen(str);
    const size_t xlen = strlen(suffix);
    if (slen < xlen) return false;
    const char* p = str + (slen - xlen);
    for (size_t i = 0; i < xlen; ++i) {
        if (tolower(static_cast<unsigned char>(p[i])) != tolower(static_cast<unsigned char>(suffix[i]))) {
            return false;
        }
    }
    return true;
}

#ifdef ARDUINO
struct ParsedUrl {
    bool isHttps = true;
    char host[96] = "";
    uint16_t port = 443;
    char path[160] = "/";
};

bool parseHttpUrl(const char* url, ParsedUrl& out) {
    if (!url) return false;
    out = ParsedUrl{};

    const char* p = url;
    if (strncmp(p, "https://", 8) == 0) {
        out.isHttps = true;
        out.port = 443;
        p += 8;
    } else if (strncmp(p, "http://", 7) == 0) {
        out.isHttps = false;
        out.port = 80;
        p += 7;
    } else {
        return false;
    }

    const char* slash = strchr(p, '/');
    const char* hostEnd = slash ? slash : (p + strlen(p));
    const char* colon = static_cast<const char*>(memchr(p, ':', static_cast<size_t>(hostEnd - p)));

    const char* hostLimit = colon ? colon : hostEnd;
    const size_t hostLen = static_cast<size_t>(hostLimit - p);
    if (hostLen == 0 || hostLen >= sizeof(out.host)) return false;
    memcpy(out.host, p, hostLen);
    out.host[hostLen] = '\0';

    if (colon && colon + 1 < hostEnd) {
        const long parsedPort = strtol(colon + 1, nullptr, 10);
        if (parsedPort > 0 && parsedPort <= 65535) {
            out.port = static_cast<uint16_t>(parsedPort);
        }
    }

    if (slash) {
        copyStr(out.path, sizeof(out.path), slash);
    } else {
        copyStr(out.path, sizeof(out.path), "/");
    }
    return true;
}

void base64Encode(const char* in, char* out, size_t outLen) {
    static constexpr char kTable[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (!in || !out || outLen == 0) return;
    const size_t len = strlen(in);
    size_t w = 0;
    for (size_t i = 0; i < len && w + 4 < outLen; i += 3) {
        const uint32_t b0 = static_cast<uint8_t>(in[i]);
        const uint32_t b1 = (i + 1 < len) ? static_cast<uint8_t>(in[i + 1]) : 0;
        const uint32_t b2 = (i + 2 < len) ? static_cast<uint8_t>(in[i + 2]) : 0;
        const uint32_t triple = (b0 << 16) | (b1 << 8) | b2;

        out[w++] = kTable[(triple >> 18) & 0x3F];
        out[w++] = kTable[(triple >> 12) & 0x3F];
        out[w++] = (i + 1 < len) ? kTable[(triple >> 6) & 0x3F] : '=';
        out[w++] = (i + 2 < len) ? kTable[triple & 0x3F] : '=';
    }
    out[w] = '\0';
}

const char* baseName(const char* path) {
    if (!path) return "ride.fit";
    const char* slash = strrchr(path, '/');
    return (slash && slash[1] != '\0') ? (slash + 1) : path;
}
#endif // ARDUINO

} // namespace

const char* cloudProviderToString(CloudProvider provider) {
    switch (provider) {
        case CloudProvider::STRAVA:         return "Strava";
        case CloudProvider::INTERVALS_ICU:  return "Intervals.icu";
        case CloudProvider::CUSTOM_WEBHOOK: return "Webhook";
        default:                            return "Unknown";
    }
}

const char* detectRideDataType(const char* filePath) {
    if (endsWithCaseInsensitive(filePath, ".gpx")) {
        return "gpx";
    }
    return "fit";
}

bool sanitizeGpxFilename(const char* urlOrName, char* outFilename, size_t outLen) {
    if (!outFilename || outLen < 6) return false;
    outFilename[0] = '\0';

    if (!urlOrName || urlOrName[0] == '\0') {
        copyStr(outFilename, outLen, "download.gpx");
        return true;
    }

    // Strip query string / fragment first
    const char* end = urlOrName + strlen(urlOrName);
    const char* q = strchr(urlOrName, '?');
    if (q && q < end) end = q;
    const char* hash = strchr(urlOrName, '#');
    if (hash && hash < end) end = hash;

    // Extract segment after last '/'
    const char* start = urlOrName;
    for (const char* p = urlOrName; p < end; ++p) {
        if (*p == '/' || *p == '\\') {
            start = p + 1;
        }
    }

    // Keep only safe filename characters
    char clean[64] = "";
    size_t w = 0;
    for (const char* p = start; p < end && w + 1 < sizeof(clean); ++p) {
        const unsigned char c = static_cast<unsigned char>(*p);
        if (isalnum(c) || c == '-' || c == '_' || c == '.') {
            clean[w++] = static_cast<char>(c);
        } else if (c == ' ') {
            clean[w++] = '_';
        }
    }
    clean[w] = '\0';

    // Trim leading dots
    const char* trimmed = clean;
    while (*trimmed == '.') ++trimmed;

    if (trimmed[0] == '\0') {
        copyStr(outFilename, outLen, "download.gpx");
        return true;
    }

    if (endsWithCaseInsensitive(trimmed, ".gpx")) {
        copyStr(outFilename, outLen, trimmed);
    } else {
        snprintf(outFilename, outLen, "%s.gpx", trimmed);
    }
    return true;
}

CloudSyncClient g_cloud_sync;

void CloudSyncClient::setConfig(const CloudSyncConfig& cfg) {
    cfg_ = cfg;
}

bool CloudSyncClient::isConfigured() const {
    if (cfg_.wifiSsid[0] == '\0') return false;
    switch (cfg_.provider) {
        case CloudProvider::STRAVA:
            return cfg_.bearerToken[0] != '\0';
        case CloudProvider::INTERVALS_ICU:
            return (cfg_.bearerToken[0] != '\0') || (cfg_.apiKey[0] != '\0');
        case CloudProvider::CUSTOM_WEBHOOK:
            return cfg_.endpointUrl[0] != '\0';
        default:
            return false;
    }
}

#ifdef ARDUINO

bool CloudSyncClient::loadConfig(const char* path) {
    if (!g_sd.isReady() || !path || !g_sd.exists(path)) return false;
    const String json = g_sd.readTextFile(path, 2048);
    if (json.isEmpty()) return false;

    JsonDocument doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok) {
        return false;
    }

    copyStr(cfg_.wifiSsid, sizeof(cfg_.wifiSsid), doc["wifi_ssid"] | cfg_.wifiSsid);
    copyStr(cfg_.wifiPass, sizeof(cfg_.wifiPass), doc["wifi_pass"] | cfg_.wifiPass);
    cfg_.provider = static_cast<CloudProvider>(doc["provider"] | static_cast<int>(cfg_.provider));
    copyStr(cfg_.endpointUrl, sizeof(cfg_.endpointUrl), doc["endpoint_url"] | cfg_.endpointUrl);
    copyStr(cfg_.bearerToken, sizeof(cfg_.bearerToken), doc["bearer_token"] | cfg_.bearerToken);
    copyStr(cfg_.apiKey, sizeof(cfg_.apiKey), doc["api_key"] | cfg_.apiKey);
    cfg_.insecureTls = doc["insecure_tls"] | cfg_.insecureTls;
    return true;
}

bool CloudSyncClient::saveConfig(const char* path) const {
    if (!g_sd.isReady() || !path) return false;
    if (!g_sd.fs().exists("/config")) {
        g_sd.fs().mkdir("/config");
    }

    JsonDocument doc;
    doc["wifi_ssid"] = cfg_.wifiSsid;
    doc["wifi_pass"] = cfg_.wifiPass;
    doc["provider"] = static_cast<int>(cfg_.provider);
    doc["endpoint_url"] = cfg_.endpointUrl;
    doc["bearer_token"] = cfg_.bearerToken;
    doc["api_key"] = cfg_.apiKey;
    doc["insecure_tls"] = cfg_.insecureTls;

    char buf[1024];
    serializeJsonPretty(doc, buf, sizeof(buf));
    return g_sd.writeTextFile(path, buf);
}

bool CloudSyncClient::connectWifi(uint32_t timeoutMs) {
    if (WiFi.status() == WL_CONNECTED) return true;
    if (cfg_.wifiSsid[0] == '\0') return false;

    WiFi.mode(WIFI_STA);
    WiFi.begin(cfg_.wifiSsid, cfg_.wifiPass);

    const uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - t0) < timeoutMs) {
        delay(100);
    }
    const bool ok = (WiFi.status() == WL_CONNECTED);
    if (ok) {
        Serial.printf("[SYNC] Wi-Fi connected (%s) IP=%s\n", cfg_.wifiSsid, WiFi.localIP().toString().c_str());
    } else {
        Serial.printf("[SYNC] Wi-Fi connect failed (%s)\n", cfg_.wifiSsid);
    }
    return ok;
}

void CloudSyncClient::disconnectWifi() {
    WiFi.disconnect(true, false);
}

bool CloudSyncClient::isWifiConnected() const {
    return WiFi.status() == WL_CONNECTED;
}

CloudSyncResult CloudSyncClient::uploadRideFile(const char* sdFilePath, const char* activityName) {
    CloudSyncResult res{};
    if (!g_sd.isReady() || !sdFilePath || !g_sd.exists(sdFilePath)) {
        copyStr(res.message, sizeof(res.message), "File not found on SD");
        return res;
    }
    if (!isWifiConnected() && !connectWifi()) {
        copyStr(res.message, sizeof(res.message), "Wi-Fi not connected");
        return res;
    }

    const char* targetUrl = cfg_.endpointUrl;
    if (!targetUrl || targetUrl[0] == '\0') {
        targetUrl = (cfg_.provider == CloudProvider::INTERVALS_ICU)
                        ? kIntervalsUploadUrl
                        : kStravaUploadUrl;
    }

    ParsedUrl url{};
    if (!parseHttpUrl(targetUrl, url)) {
        copyStr(res.message, sizeof(res.message), "Invalid endpoint URL");
        return res;
    }

    File f = g_sd.fs().open(sdFilePath, FILE_READ);
    if (!f) {
        copyStr(res.message, sizeof(res.message), "Failed to open ride file");
        return res;
    }
    const size_t fileSize = f.size();
    const char* fileName = baseName(sdFilePath);
    const char* dataType = detectRideDataType(sdFilePath);
    const char* rideName = (activityName && activityName[0]) ? activityName : fileName;

    static constexpr const char* kBoundary = "----ESPerduFitSyncBoundary7A3F";

    // Build multipart preamble & epilogue
    char preamble[512];
    int preambleLen = 0;
    if (cfg_.provider == CloudProvider::STRAVA || cfg_.provider == CloudProvider::CUSTOM_WEBHOOK) {
        preambleLen = snprintf(
            preamble, sizeof(preamble),
            "--%s\r\n"
            "Content-Disposition: form-data; name=\"data_type\"\r\n\r\n"
            "%s\r\n"
            "--%s\r\n"
            "Content-Disposition: form-data; name=\"name\"\r\n\r\n"
            "%s\r\n"
            "--%s\r\n"
            "Content-Disposition: form-data; name=\"file\"; filename=\"%s\"\r\n"
            "Content-Type: application/octet-stream\r\n\r\n",
            kBoundary, dataType, kBoundary, rideName, kBoundary, fileName);
    } else {
        // Intervals.icu accepts multipart "file" directly
        preambleLen = snprintf(
            preamble, sizeof(preamble),
            "--%s\r\n"
            "Content-Disposition: form-data; name=\"file\"; filename=\"%s\"\r\n"
            "Content-Type: application/octet-stream\r\n\r\n",
            kBoundary, fileName);
    }

    char epilogue[64];
    const int epilogueLen = snprintf(epilogue, sizeof(epilogue), "\r\n--%s--\r\n", kBoundary);
    const size_t contentLength = static_cast<size_t>(preambleLen) + fileSize + static_cast<size_t>(epilogueLen);

    WiFiClient plainClient;
    WiFiClientSecure tlsClient;
    if (cfg_.insecureTls) {
        tlsClient.setInsecure();
    }
    Client* client = url.isHttps ? static_cast<Client*>(&tlsClient) : static_cast<Client*>(&plainClient);

    if (!client->connect(url.host, url.port)) {
        f.close();
        copyStr(res.message, sizeof(res.message), "TLS/TCP connect failed");
        return res;
    }

    // Write HTTP request headers
    client->printf("POST %s HTTP/1.1\r\n", url.path);
    client->printf("Host: %s\r\n", url.host);
    client->print("User-Agent: ESPerdu-OS/1.0\r\n");
    client->print("Connection: close\r\n");

    if (cfg_.bearerToken[0] != '\0') {
        client->printf("Authorization: Bearer %s\r\n", cfg_.bearerToken);
    } else if (cfg_.apiKey[0] != '\0') {
        char rawCred[80];
        char b64Cred[128];
        snprintf(rawCred, sizeof(rawCred), "API_KEY:%s", cfg_.apiKey);
        base64Encode(rawCred, b64Cred, sizeof(b64Cred));
        client->printf("Authorization: Basic %s\r\n", b64Cred);
    }

    client->printf("Content-Type: multipart/form-data; boundary=%s\r\n", kBoundary);
    client->printf("Content-Length: %lu\r\n\r\n", static_cast<unsigned long>(contentLength));

    // Stream preamble + file + epilogue
    client->write(reinterpret_cast<const uint8_t*>(preamble), static_cast<size_t>(preambleLen));

    uint8_t chunk[1024];
    size_t sentBytes = 0;
    while (f.available()) {
        const size_t n = f.read(chunk, sizeof(chunk));
        if (n == 0) break;
        if (client->write(chunk, n) != n) {
            f.close();
            client->stop();
            copyStr(res.message, sizeof(res.message), "Socket write error");
            return res;
        }
        sentBytes += n;
        yield();
    }
    f.close();
    client->write(reinterpret_cast<const uint8_t*>(epilogue), static_cast<size_t>(epilogueLen));

    // Read HTTP status line
    const uint32_t waitStart = millis();
    while (client->connected() && !client->available() && (millis() - waitStart) < 15000) {
        delay(10);
    }

    if (client->available()) {
        const String statusLine = client->readStringUntil('\n');
        int code = 0;
        const int sp = statusLine.indexOf(' ');
        if (sp > 0) {
            code = statusLine.substring(sp + 1).toInt();
        }
        res.httpStatus = code;
        res.bytesTransferred = sentBytes;
        res.ok = (code >= 200 && code < 300);
        snprintf(res.message, sizeof(res.message), "HTTP %d (%lu B)",
                 code, static_cast<unsigned long>(sentBytes));
    } else {
        copyStr(res.message, sizeof(res.message), "HTTP response timeout");
    }

    client->stop();
    Serial.printf("[SYNC] Upload %s -> %s: %s\n", sdFilePath, cloudProviderToString(cfg_.provider), res.message);
    return res;
}

CloudSyncResult CloudSyncClient::downloadGpxToSd(const char* url, const char* targetFilename) {
    CloudSyncResult res{};
    if (!g_sd.isReady()) {
        copyStr(res.message, sizeof(res.message), "SD card not ready");
        return res;
    }
    if (!url || url[0] == '\0') {
        copyStr(res.message, sizeof(res.message), "Empty GPX URL");
        return res;
    }
    if (!isWifiConnected() && !connectWifi()) {
        copyStr(res.message, sizeof(res.message), "Wi-Fi not connected");
        return res;
    }

    if (!g_sd.fs().exists("/gpx")) {
        g_sd.fs().mkdir("/gpx");
    }

    char cleanName[64];
    sanitizeGpxFilename((targetFilename && targetFilename[0]) ? targetFilename : url, cleanName, sizeof(cleanName));
    snprintf(res.savedPath, sizeof(res.savedPath), "/gpx/%s", cleanName);

    HTTPClient http;
    WiFiClientSecure tlsClient;
    WiFiClient plainClient;
    const bool isHttps = (strncmp(url, "https://", 8) == 0);
    if (isHttps) {
        if (cfg_.insecureTls) tlsClient.setInsecure();
        if (!http.begin(tlsClient, url)) {
            copyStr(res.message, sizeof(res.message), "HTTPS init failed");
            return res;
        }
    } else {
        if (!http.begin(plainClient, url)) {
            copyStr(res.message, sizeof(res.message), "HTTP init failed");
            return res;
        }
    }

    http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    http.setRedirectLimit(4);
    http.setTimeout(15000);
    http.addHeader("User-Agent", "ESPerdu-OS/1.0");
    if (cfg_.bearerToken[0] != '\0') {
        String auth = "Bearer ";
        auth += cfg_.bearerToken;
        http.addHeader("Authorization", auth);
    }

    const int httpCode = http.GET();
    res.httpStatus = httpCode;
    if (httpCode < 200 || httpCode >= 300) {
        snprintf(res.message, sizeof(res.message), "Download HTTP %d", httpCode);
        http.end();
        return res;
    }

    File out = g_sd.fs().open(res.savedPath, FILE_WRITE);
    if (!out) {
        copyStr(res.message, sizeof(res.message), "Failed to create SD file");
        http.end();
        return res;
    }

    WiFiClient* stream = http.getStreamPtr();
    int remaining = http.getSize(); // -1 for chunked transfer encoding
    uint8_t buf[1024];
    size_t totalBytes = 0;
    uint32_t lastReadMs = millis();

    while (http.connected() && (remaining > 0 || remaining == -1)) {
        const size_t avail = stream->available();
        if (avail > 0) {
            const size_t toRead = avail > sizeof(buf) ? sizeof(buf) : avail;
            const int got = stream->readBytes(buf, toRead);
            if (got > 0) {
                if (out.write(buf, static_cast<size_t>(got)) != static_cast<size_t>(got)) {
                    out.close();
                    g_sd.removeFile(res.savedPath);
                    http.end();
                    copyStr(res.message, sizeof(res.message), "SD write error");
                    return res;
                }
                totalBytes += static_cast<size_t>(got);
                if (remaining > 0) remaining -= got;
                lastReadMs = millis();
            }
        } else if ((millis() - lastReadMs) > 10000) {
            break;
        } else {
            delay(5);
        }
        yield();
    }

    out.flush();
    out.close();
    http.end();

    if (totalBytes == 0) {
        g_sd.removeFile(res.savedPath);
        copyStr(res.message, sizeof(res.message), "Empty GPX response");
        return res;
    }

    res.ok = true;
    res.bytesTransferred = totalBytes;
    snprintf(res.message, sizeof(res.message), "Saved %lu B to %s",
             static_cast<unsigned long>(totalBytes), res.savedPath);
    Serial.printf("[SYNC] Downloaded GPX: %s\n", res.message);
    return res;
}

CloudSyncBatchResult CloudSyncClient::syncPendingRides(SyncProgressCb cb, void* ctx) {
    CloudSyncBatchResult res{};
    auto report = [&](uint8_t pct, const char* txt) {
        if (cb) cb(pct, txt, ctx);
    };

    if (!isConfigured()) {
        loadConfig();
    }
    if (!isConfigured()) {
        copyStr(res.message, sizeof(res.message), "Cloud Sync non configure (Wi-Fi/Token)");
        report(0, res.message);
        return res;
    }
    if (!g_sd.isReady()) {
        copyStr(res.message, sizeof(res.message), "Carte SD indisponible");
        report(0, res.message);
        return res;
    }

    report(5, "Analyse des sorties en attente...");

    struct PendingItem {
        String summaryPath;
        String uploadPath;
        String rideName;
    };
    std::vector<PendingItem> pending;

    const char* dirs[2] = {"/rides", "/tracks"};
    for (int d = 0; d < 2; ++d) {
        const auto files = g_sd.listDir(dirs[d], ".json");
        for (const auto& entry : files) {
            String sumPath = String(dirs[d]) + "/" + entry.name;
            String txt = g_sd.readTextFile(sumPath.c_str(), 2048);
            if (txt.length() < 2) continue;

            JsonDocument doc;
            if (deserializeJson(doc, txt) != DeserializationError::Ok) continue;
            if (doc["synced"].is<bool>() && doc["synced"].as<bool>()) continue;

            const char* fitRaw = doc["fitPath"] | "";
            if (!fitRaw[0]) fitRaw = doc["fit_path"] | "";
            String fitPath = fitRaw;

            const char* gpxRaw = doc["gpxPath"] | "";
            if (!gpxRaw[0]) gpxRaw = doc["gpx_path"] | "";
            String gpxPath = gpxRaw;

            // Fallback: derive sibling .fit / .gpx path from summary filename
            if (gpxPath.isEmpty()) {
                int dot = sumPath.lastIndexOf('.');
                if (dot > 0) {
                    String candGpx = sumPath.substring(0, dot) + ".gpx";
                    if (g_sd.exists(candGpx.c_str())) gpxPath = candGpx;
                }
            }
            if (fitPath.isEmpty()) {
                int dot = sumPath.lastIndexOf('.');
                if (dot > 0) {
                    String candFit = sumPath.substring(0, dot) + ".fit";
                    if (g_sd.exists(candFit.c_str())) fitPath = candFit;
                }
            }

            String target;
            if (!fitPath.isEmpty() && g_sd.exists(fitPath.c_str())) {
                target = fitPath;
            } else if (!gpxPath.isEmpty() && g_sd.exists(gpxPath.c_str())) {
                target = gpxPath;
            }
            if (target.isEmpty()) continue;

            // Avoid duplicate upload of the same target file
            bool dup = false;
            for (const auto& it : pending) {
                if (it.uploadPath == target) {
                    dup = true;
                    break;
                }
            }
            if (dup) continue;

            PendingItem item;
            item.summaryPath = sumPath;
            item.uploadPath = target;
            const char* bike = doc["bikeName"] | "";
            if (!bike[0]) bike = doc["bike"] | "";
            item.rideName = bike[0] ? String("ESPerdu - ") + bike : entry.name;
            pending.push_back(item);
            yield();
        }
    }

    if (pending.empty()) {
        res.wifiOk = true;
        copyStr(res.message, sizeof(res.message), "Aucune sortie en attente");
        report(100, res.message);
        return res;
    }

    report(10, "Connexion Wi-Fi...");
    if (!isWifiConnected() && !connectWifi()) {
        res.wifiOk = false;
        res.remainingCount = static_cast<uint16_t>(pending.size());
        copyStr(res.message, sizeof(res.message), "Echec connexion Wi-Fi");
        report(0, res.message);
        return res;
    }
    res.wifiOk = true;

    const size_t total = pending.size();
    for (size_t i = 0; i < total; ++i) {
        const auto& item = pending[i];
        const uint8_t pct = static_cast<uint8_t>(15 + (i * 80) / total);
        char stepMsg[64];
        snprintf(stepMsg, sizeof(stepMsg), "Envoi sortie %u/%u...",
                 static_cast<unsigned>(i + 1), static_cast<unsigned>(total));
        report(pct, stepMsg);
        yield();

        const CloudSyncResult up = uploadRideFile(item.uploadPath.c_str(), item.rideName.c_str());
        if (up.ok) {
            res.uploadedCount++;
            // Mark summary JSON as synced: true
            String txt = g_sd.readTextFile(item.summaryPath.c_str(), 2048);
            JsonDocument doc;
            if (deserializeJson(doc, txt) == DeserializationError::Ok) {
                doc["synced"] = true;
                char outBuf[1024];
                serializeJsonPretty(doc, outBuf, sizeof(outBuf));
                g_sd.writeTextFile(item.summaryPath.c_str(), outBuf);
            }
        } else {
            res.failedCount++;
        }
        yield();
    }

    res.remainingCount = res.failedCount;
    if (res.failedCount == 0) {
        snprintf(res.message, sizeof(res.message), "%u sortie(s) synchronisee(s)",
                 static_cast<unsigned>(res.uploadedCount));
        report(100, res.message);
    } else {
        snprintf(res.message, sizeof(res.message), "%u envoyee(s), %u en echec",
                 static_cast<unsigned>(res.uploadedCount),
                 static_cast<unsigned>(res.failedCount));
        report(90, res.message);
    }
    Serial.printf("[SYNC] Batch complete: %s\n", res.message);
    return res;
}

#else

bool CloudSyncClient::loadConfig(const char* /*path*/) { return false; }
bool CloudSyncClient::saveConfig(const char* /*path*/) const { return false; }
bool CloudSyncClient::connectWifi(uint32_t /*timeoutMs*/) { return false; }
void CloudSyncClient::disconnectWifi() {}
bool CloudSyncClient::isWifiConnected() const { return false; }

CloudSyncResult CloudSyncClient::uploadRideFile(const char* /*sdFilePath*/, const char* /*activityName*/) {
    CloudSyncResult res{};
    copyStr(res.message, sizeof(res.message), "Host build: Wi-Fi unavailable");
    return res;
}

CloudSyncResult CloudSyncClient::downloadGpxToSd(const char* /*url*/, const char* /*targetFilename*/) {
    CloudSyncResult res{};
    copyStr(res.message, sizeof(res.message), "Host build: Wi-Fi unavailable");
    return res;
}

CloudSyncBatchResult CloudSyncClient::syncPendingRides(SyncProgressCb cb, void* ctx) {
    CloudSyncBatchResult res{};
    copyStr(res.message, sizeof(res.message), "Host build: Wi-Fi unavailable");
    if (cb) cb(0, res.message, ctx);
    return res;
}

#endif // ARDUINO

} // namespace esperdu
