#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

namespace esperdu {

enum class CloudProvider : uint8_t {
    STRAVA = 0,
    INTERVALS_ICU = 1,
    CUSTOM_WEBHOOK = 2
};

const char* cloudProviderToString(CloudProvider provider);

struct CloudSyncConfig {
    char wifiSsid[32] = "";
    char wifiPass[64] = "";
    CloudProvider provider = CloudProvider::STRAVA;
    char endpointUrl[160] = "https://www.strava.com/api/v3/uploads";
    char bearerToken[128] = "";
    char apiKey[64] = "";        // Optional Basic auth key (e.g. Intervals.icu API_KEY)
    bool insecureTls = true;     // Skip CA verification on embedded device by default
};

struct CloudSyncResult {
    bool ok = false;
    int httpStatus = 0;
    size_t bytesTransferred = 0;
    char savedPath[96] = "";
    char message[96] = "";
};

using SyncProgressCb = void (*)(uint8_t pct, const char* statusText, void* ctx);

struct CloudSyncBatchResult {
    bool wifiOk = false;
    uint16_t uploadedCount = 0;
    uint16_t failedCount = 0;
    uint16_t remainingCount = 0;
    char message[96] = "";
};

// Pure host-testable URL & filename helpers
bool sanitizeGpxFilename(const char* urlOrName, char* outFilename, size_t outLen);
const char* detectRideDataType(const char* filePath);

/**
 * @brief Wi-Fi HTTPS client for ride upload (Strava / Intervals.icu / Custom Webhook)
 *        and direct GPX download (Komoot / VisuGPX / direct URL) to /gpx/ on SD.
 */
class CloudSyncClient {
public:
    static constexpr const char* kDefaultConfigPath = "/config/cloud_sync.json";
    static constexpr const char* kStravaUploadUrl   = "https://www.strava.com/api/v3/uploads";
    static constexpr const char* kIntervalsUploadUrl = "https://intervals.icu/api/v1/athlete/0/activities";

    void setConfig(const CloudSyncConfig& cfg);
    const CloudSyncConfig& config() const { return cfg_; }
    CloudSyncConfig& config() { return cfg_; }

    bool loadConfig(const char* path = kDefaultConfigPath);
    bool saveConfig(const char* path = kDefaultConfigPath) const;

    bool connectWifi(uint32_t timeoutMs = 15000);
    void disconnectWifi();
    bool isWifiConnected() const;
    bool isConfigured() const;

    // Streams a .fit or .gpx file from SD via multipart/form-data HTTPS POST
    CloudSyncResult uploadRideFile(const char* sdFilePath, const char* activityName = nullptr);

    // Scans /rides/ and /tracks/ for unsynced ride summaries (.json) and uploads them in one Wi-Fi session
    CloudSyncBatchResult syncPendingRides(SyncProgressCb cb = nullptr, void* ctx = nullptr);

    // Downloads a GPX track from a direct HTTP/HTTPS URL into /gpx/<name>.gpx on SD
    CloudSyncResult downloadGpxToSd(const char* url, const char* targetFilename = nullptr);

private:
    CloudSyncConfig cfg_{};
};

extern CloudSyncClient g_cloud_sync;

} // namespace esperdu
