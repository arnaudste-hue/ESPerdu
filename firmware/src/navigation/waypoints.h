#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <vector>

namespace esperdu {

static constexpr size_t WAYPOINTS_MAX_COUNT = 64;
static constexpr size_t WAYPOINT_LABEL_LEN = 32;
static constexpr const char* USER_POIS_DEFAULT_PATH = "/pois.json";

enum class WaypointType : uint8_t {
    POI = 0,
    WATER = 1,
    SUMMIT = 2,
    SHELTER = 3,
    DANGER = 4
};

struct Waypoint {
    double lat = 0.0;
    double lon = 0.0;
    float altM = 0.0f;
    WaypointType type = WaypointType::POI;
    char label[WAYPOINT_LABEL_LEN] = "";
    bool isUserPoi = false;
};

struct WaypointMatch {
    bool found = false;
    Waypoint waypoint{};
    float distanceM = 0.0f;
    float bearingDeg = 0.0f;
    float relativeBearingDeg = 0.0f; // Signed [-180..+180] when heading is supplied
};

// Pure classification & formatting helpers (host-testable)
WaypointType waypointTypeFromString(const char* sym_or_type);
const char* waypointTypeToString(WaypointType type);
const char* waypointTypeIcon(WaypointType type);

/**
 * @brief Manages GPX <wpt> waypoints and user-created POIs persisted to /pois.json.
 */
class WaypointManager {
public:
    WaypointManager();

    void clearAll();
    void clearGpxWaypoints();

    // Parse <wpt> tags from an in-memory GPX XML buffer (replaces previous GPX waypoints)
    size_t parseFromGpxBuffer(const char* xml, size_t len);

    // Load <wpt> tags from a GPX file on SD (preferred) or LittleFS
    bool loadFromGpxFile(const char* path, bool preferLittleFs = false);

    // Quick in-ride POI drop; persists all user POIs to /pois.json on Arduino
    bool addUserPoi(double lat, double lon, float alt, WaypointType type, const char* label);

    // JSON persistence for user POIs (ArduinoJson v7)
    bool loadUserPois(const char* path = USER_POIS_DEFAULT_PATH);
    bool saveUserPois(const char* path = USER_POIS_DEFAULT_PATH) const;

    // Pure JSON helpers (host-testable)
    size_t serializeUserPoisJson(char* outBuf, size_t outLen) const;
    bool deserializeUserPoisJson(const char* jsonStr);

    // Spatial queries (zero heap allocation)
    WaypointMatch findNearestAhead(double lat, double lon, float maxDistM,
                                   float headingDeg = -1.0f) const;

    // Full list for map rendering and distance/bearing panels
    const std::vector<Waypoint>& listAll() const { return waypoints_; }
    size_t listAllWithMetrics(double lat, double lon,
                              WaypointMatch* out, size_t maxOut) const;

    size_t count() const { return waypoints_.size(); }
    size_t userPoiCount() const;

private:
    std::vector<Waypoint> waypoints_{};
};

extern WaypointManager g_waypoints;

} // namespace esperdu
