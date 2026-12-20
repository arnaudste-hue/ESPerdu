#include "waypoints.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include <cmath>
#include <algorithm>
#include "../core/telemetry.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include "../storage/sd_manager.h"
#endif

namespace esperdu {

WaypointManager g_waypoints;

namespace {

static bool containsCaseInsensitive(const char* haystack, const char* needle) {
    if (!haystack || !needle || !*needle) return false;
    const size_t nlen = strlen(needle);
    for (const char* p = haystack; *p; ++p) {
        size_t i = 0;
        while (i < nlen && p[i] != '\0' &&
               tolower(static_cast<unsigned char>(p[i])) ==
                   tolower(static_cast<unsigned char>(needle[i]))) {
            ++i;
        }
        if (i == nlen) return true;
    }
    return false;
}

static bool extractAttrDouble(const char* tagStart, const char* tagEnd,
                              const char* attr, double& out) {
    const size_t alen = strlen(attr);
    const char* p = tagStart;
    while (p < tagEnd) {
        const char* found = strstr(p, attr);
        if (!found || found >= tagEnd) return false;
        const char* q = found + alen;
        while (q < tagEnd && (*q == ' ' || *q == '\t' || *q == '=')) ++q;
        if (q < tagEnd && (*q == '"' || *q == '\'')) {
            ++q;
            out = strtod(q, nullptr);
            return true;
        }
        p = found + alen;
    }
    return false;
}

static bool extractTagText(const char* blockStart, const char* blockEnd,
                           const char* openTag, const char* closeTag,
                           char* outBuf, size_t outLen) {
    if (!outBuf || outLen == 0) return false;
    outBuf[0] = '\0';

    const char* open = strstr(blockStart, openTag);
    if (!open || open >= blockEnd) return false;
    const char* valStart = open + strlen(openTag);
    const char* close = strstr(valStart, closeTag);
    if (!close || close > blockEnd) return false;

    // Strip optional <![CDATA[ ... ]]>
    if (static_cast<size_t>(close - valStart) >= 12 &&
        strncmp(valStart, "<![CDATA[", 9) == 0) {
        valStart += 9;
        if (close - valStart >= 3 && strncmp(close - 3, "]]>", 3) == 0) {
            close -= 3;
        }
    }

    // Trim leading/trailing whitespace
    while (valStart < close && isspace(static_cast<unsigned char>(*valStart))) ++valStart;
    while (close > valStart && isspace(static_cast<unsigned char>(*(close - 1)))) --close;

    size_t dst = 0;
    for (const char* p = valStart; p < close && dst + 1 < outLen; ++p) {
        if (*p == '&') {
            if (strncmp(p, "&amp;", 5) == 0) { outBuf[dst++] = '&'; p += 4; continue; }
            if (strncmp(p, "&lt;", 4) == 0) { outBuf[dst++] = '<'; p += 3; continue; }
            if (strncmp(p, "&gt;", 4) == 0) { outBuf[dst++] = '>'; p += 3; continue; }
            if (strncmp(p, "&quot;", 6) == 0) { outBuf[dst++] = '"'; p += 5; continue; }
            if (strncmp(p, "&apos;", 6) == 0) { outBuf[dst++] = '\''; p += 5; continue; }
        }
        outBuf[dst++] = *p;
    }
    outBuf[dst] = '\0';
    return dst > 0;
}

static void copyLabelSafe(char* dst, size_t dstSize, const char* src, const char* fallback) {
    if (!dst || dstSize == 0) return;
    const char* s = (src && src[0] != '\0') ? src : fallback;
    if (!s) s = "POI";
    size_t i = 0;
    while (i + 1 < dstSize && s[i] != '\0') {
        dst[i] = s[i];
        ++i;
    }
    dst[i] = '\0';
}

static float normalizeSignedAngleDeg(float deg) {
    while (deg > 180.0f) deg -= 360.0f;
    while (deg < -180.0f) deg += 360.0f;
    return deg;
}

#ifdef ARDUINO
static bool s_littlefs_ready = false;

static bool ensureLittleFsReady() {
    if (s_littlefs_ready) return true;
    s_littlefs_ready = LittleFS.begin(true);
    return s_littlefs_ready;
}
#endif

} // namespace

WaypointType waypointTypeFromString(const char* sym_or_type) {
    if (!sym_or_type || sym_or_type[0] == '\0') return WaypointType::POI;

    if (containsCaseInsensitive(sym_or_type, "water") ||
        containsCaseInsensitive(sym_or_type, "fountain") ||
        containsCaseInsensitive(sym_or_type, "spring") ||
        containsCaseInsensitive(sym_or_type, "source") ||
        containsCaseInsensitive(sym_or_type, "drinking") ||
        containsCaseInsensitive(sym_or_type, "eau")) {
        return WaypointType::WATER;
    }
    if (containsCaseInsensitive(sym_or_type, "summit") ||
        containsCaseInsensitive(sym_or_type, "peak") ||
        containsCaseInsensitive(sym_or_type, "sommet") ||
        containsCaseInsensitive(sym_or_type, "mountain") ||
        containsCaseInsensitive(sym_or_type, "col") ||
        containsCaseInsensitive(sym_or_type, "pass")) {
        return WaypointType::SUMMIT;
    }
    if (containsCaseInsensitive(sym_or_type, "shelter") ||
        containsCaseInsensitive(sym_or_type, "refuge") ||
        containsCaseInsensitive(sym_or_type, "hut") ||
        containsCaseInsensitive(sym_or_type, "cabane") ||
        containsCaseInsensitive(sym_or_type, "bivouac") ||
        containsCaseInsensitive(sym_or_type, "camp") ||
        containsCaseInsensitive(sym_or_type, "lodging")) {
        return WaypointType::SHELTER;
    }
    if (containsCaseInsensitive(sym_or_type, "danger") ||
        containsCaseInsensitive(sym_or_type, "hazard") ||
        containsCaseInsensitive(sym_or_type, "warning") ||
        containsCaseInsensitive(sym_or_type, "caution") ||
        containsCaseInsensitive(sym_or_type, "cliff") ||
        containsCaseInsensitive(sym_or_type, "attention")) {
        return WaypointType::DANGER;
    }
    return WaypointType::POI;
}

const char* waypointTypeToString(WaypointType type) {
    switch (type) {
        case WaypointType::WATER:   return "WATER";
        case WaypointType::SUMMIT:  return "SUMMIT";
        case WaypointType::SHELTER: return "SHELTER";
        case WaypointType::DANGER:  return "DANGER";
        case WaypointType::POI:
        default:                    return "POI";
    }
}

const char* waypointTypeIcon(WaypointType type) {
    switch (type) {
        case WaypointType::WATER:   return "W";
        case WaypointType::SUMMIT:  return "^";
        case WaypointType::SHELTER: return "H";
        case WaypointType::DANGER:  return "!";
        case WaypointType::POI:
        default:                    return "*";
    }
}

WaypointManager::WaypointManager() {
    waypoints_.reserve(WAYPOINTS_MAX_COUNT);
}

void WaypointManager::clearAll() {
    waypoints_.clear();
}

void WaypointManager::clearGpxWaypoints() {
    waypoints_.erase(
        std::remove_if(waypoints_.begin(), waypoints_.end(),
                       [](const Waypoint& w) { return !w.isUserPoi; }),
        waypoints_.end());
}

size_t WaypointManager::parseFromGpxBuffer(const char* xml, size_t len) {
    clearGpxWaypoints();
    if (!xml || len < 12) return 0;

    const char* cursor = xml;
    const char* end = xml + len;
    size_t added = 0;

    while (cursor < end && waypoints_.size() < WAYPOINTS_MAX_COUNT) {
        const char* wpt = strstr(cursor, "<wpt");
        if (!wpt || wpt >= end) break;
        const char* tagEnd = strchr(wpt, '>');
        if (!tagEnd || tagEnd >= end) break;

        double lat = 0.0;
        double lon = 0.0;
        const bool okLat = extractAttrDouble(wpt, tagEnd, "lat", lat);
        const bool okLon = extractAttrDouble(wpt, tagEnd, "lon", lon);

        const bool selfClosing = (tagEnd > wpt && *(tagEnd - 1) == '/');
        const char* wptClose = selfClosing ? tagEnd : strstr(tagEnd + 1, "</wpt>");
        if (!wptClose || wptClose > end) {
            cursor = tagEnd + 1;
            continue;
        }

        if (okLat && okLon) {
            Waypoint w{};
            w.lat = lat;
            w.lon = lon;
            w.isUserPoi = false;

            if (!selfClosing) {
                char eleBuf[24] = "";
                if (extractTagText(tagEnd + 1, wptClose, "<ele>", "</ele>", eleBuf, sizeof(eleBuf))) {
                    w.altM = strtof(eleBuf, nullptr);
                }

                char nameBuf[WAYPOINT_LABEL_LEN] = "";
                extractTagText(tagEnd + 1, wptClose, "<name>", "</name>", nameBuf, sizeof(nameBuf));

                char symBuf[32] = "";
                char typeBuf[32] = "";
                const bool hasSym = extractTagText(tagEnd + 1, wptClose, "<sym>", "</sym>", symBuf, sizeof(symBuf));
                const bool hasType = extractTagText(tagEnd + 1, wptClose, "<type>", "</type>", typeBuf, sizeof(typeBuf));

                WaypointType parsedType = WaypointType::POI;
                if (hasSym) {
                    parsedType = waypointTypeFromString(symBuf);
                }
                if (parsedType == WaypointType::POI && hasType) {
                    parsedType = waypointTypeFromString(typeBuf);
                }
                if (parsedType == WaypointType::POI && nameBuf[0] != '\0') {
                    parsedType = waypointTypeFromString(nameBuf);
                }
                w.type = parsedType;
                copyLabelSafe(w.label, sizeof(w.label), nameBuf, waypointTypeToString(w.type));
            } else {
                w.type = WaypointType::POI;
                copyLabelSafe(w.label, sizeof(w.label), nullptr, "POI");
            }

            waypoints_.push_back(w);
            ++added;
        }

        cursor = selfClosing ? (tagEnd + 1) : (wptClose + 6);
    }

    return added;
}

bool WaypointManager::addUserPoi(double lat, double lon, float alt,
                                 WaypointType type, const char* label) {
    if (waypoints_.size() >= WAYPOINTS_MAX_COUNT) {
        // Evict oldest GPX waypoint first if full, otherwise fail
        auto it = std::find_if(waypoints_.begin(), waypoints_.end(),
                               [](const Waypoint& w) { return !w.isUserPoi; });
        if (it == waypoints_.end()) return false;
        waypoints_.erase(it);
    }

    Waypoint w{};
    w.lat = lat;
    w.lon = lon;
    w.altM = alt;
    w.type = type;
    w.isUserPoi = true;
    copyLabelSafe(w.label, sizeof(w.label), label, waypointTypeToString(type));

    waypoints_.push_back(w);

#ifdef ARDUINO
    saveUserPois(USER_POIS_DEFAULT_PATH);
#endif
    return true;
}

WaypointMatch WaypointManager::findNearestAhead(double lat, double lon,
                                                float maxDistM,
                                                float headingDeg) const {
    WaypointMatch best{};
    if (waypoints_.empty() || maxDistM <= 0.0f) return best;

    const bool filterAhead = (headingDeg >= 0.0f && headingDeg <= 360.0f);
    float bestDist = maxDistM + 1.0f;

    for (size_t i = 0; i < waypoints_.size(); ++i) {
        const Waypoint& w = waypoints_[i];
        const float distM = static_cast<float>(haversineDistanceM(lat, lon, w.lat, w.lon));
        if (distM > maxDistM || distM >= bestDist) continue;

        const float brg = initialBearingDeg(lat, lon, w.lat, w.lon);
        float relBrg = 0.0f;
        if (filterAhead) {
            relBrg = normalizeSignedAngleDeg(brg - headingDeg);
            if (std::fabs(relBrg) > 90.0f) continue;
        }

        bestDist = distM;
        best.found = true;
        best.waypoint = w;
        best.distanceM = distM;
        best.bearingDeg = brg;
        best.relativeBearingDeg = relBrg;
    }

    return best;
}

size_t WaypointManager::listAllWithMetrics(double lat, double lon,
                                           WaypointMatch* out, size_t maxOut) const {
    if (!out || maxOut == 0 || waypoints_.empty()) return 0;

    const size_t n = std::min(waypoints_.size(), maxOut);
    for (size_t i = 0; i < n; ++i) {
        const Waypoint& w = waypoints_[i];
        out[i].found = true;
        out[i].waypoint = w;
        out[i].distanceM = static_cast<float>(haversineDistanceM(lat, lon, w.lat, w.lon));
        out[i].bearingDeg = initialBearingDeg(lat, lon, w.lat, w.lon);
        out[i].relativeBearingDeg = 0.0f;
    }

    std::sort(out, out + n, [](const WaypointMatch& a, const WaypointMatch& b) {
        return a.distanceM < b.distanceM;
    });
    return n;
}

size_t WaypointManager::userPoiCount() const {
    size_t c = 0;
    for (const auto& w : waypoints_) {
        if (w.isUserPoi) ++c;
    }
    return c;
}

#ifdef ARDUINO

bool WaypointManager::loadFromGpxFile(const char* path, bool preferLittleFs) {
    if (!path || path[0] == '\0') return false;

    auto readFromFs = [&](fs::FS& fs) -> bool {
        if (!fs.exists(path)) return false;
        File f = fs.open(path, FILE_READ);
        if (!f) return false;
        const size_t sz = f.size();
        if (sz == 0 || sz > 2 * 1024 * 1024) {
            f.close();
            return false;
        }
        char* buf = static_cast<char*>(ps_malloc(sz + 1));
        if (!buf) {
            buf = static_cast<char*>(malloc(sz + 1));
        }
        if (!buf) {
            f.close();
            return false;
        }
        const size_t rd = f.readBytes(buf, sz);
        buf[rd] = '\0';
        f.close();

        const size_t parsed = parseFromGpxBuffer(buf, rd);
        free(buf);
        Serial.printf("[WPT] Parsed %u waypoints from %s\n",
                      static_cast<unsigned>(parsed), path);
        return true;
    };

    if (preferLittleFs) {
        if (ensureLittleFsReady() && readFromFs(LittleFS)) return true;
        if (g_sd.isReady() && readFromFs(g_sd.fs())) return true;
    } else {
        if (g_sd.isReady() && readFromFs(g_sd.fs())) return true;
        if (ensureLittleFsReady() && readFromFs(LittleFS)) return true;
    }
    return false;
}

size_t WaypointManager::serializeUserPoisJson(char* outBuf, size_t outLen) const {
    if (!outBuf || outLen == 0) return 0;
    JsonDocument doc;
    JsonArray arr = doc["pois"].to<JsonArray>();

    for (const auto& w : waypoints_) {
        if (!w.isUserPoi) continue;
        JsonObject obj = arr.add<JsonObject>();
        obj["lat"] = w.lat;
        obj["lon"] = w.lon;
        obj["alt"] = w.altM;
        obj["type"] = waypointTypeToString(w.type);
        obj["label"] = w.label;
    }
    return serializeJson(doc, outBuf, outLen);
}

bool WaypointManager::deserializeUserPoisJson(const char* jsonStr) {
    if (!jsonStr || jsonStr[0] == '\0') return false;
    JsonDocument doc;
    if (deserializeJson(doc, jsonStr)) return false;

    JsonArray arr = doc["pois"].as<JsonArray>();
    if (arr.isNull()) return false;

    // Remove previous user POIs while keeping GPX waypoints
    waypoints_.erase(
        std::remove_if(waypoints_.begin(), waypoints_.end(),
                       [](const Waypoint& w) { return w.isUserPoi; }),
        waypoints_.end());

    for (JsonObject obj : arr) {
        if (waypoints_.size() >= WAYPOINTS_MAX_COUNT) break;
        if (!obj["lat"].is<double>() || !obj["lon"].is<double>()) continue;

        Waypoint w{};
        w.lat = obj["lat"].as<double>();
        w.lon = obj["lon"].as<double>();
        w.altM = obj["alt"] | 0.0f;
        const char* tStr = obj["type"] | "POI";
        w.type = waypointTypeFromString(tStr);
        const char* lbl = obj["label"] | waypointTypeToString(w.type);
        copyLabelSafe(w.label, sizeof(w.label), lbl, waypointTypeToString(w.type));
        w.isUserPoi = true;
        waypoints_.push_back(w);
    }
    return true;
}

bool WaypointManager::loadUserPois(const char* path) {
    const char* p = (path && path[0] != '\0') ? path : USER_POIS_DEFAULT_PATH;

    if (g_sd.isReady() && g_sd.exists(p)) {
        String content = g_sd.readTextFile(p, 16384);
        if (content.length() > 2 && deserializeUserPoisJson(content.c_str())) {
            Serial.printf("[WPT] Loaded %u user POIs from SD %s\n",
                          static_cast<unsigned>(userPoiCount()), p);
            return true;
        }
    }

    if (ensureLittleFsReady() && LittleFS.exists(p)) {
        File f = LittleFS.open(p, FILE_READ);
        if (f) {
            String content = f.readString();
            f.close();
            if (content.length() > 2 && deserializeUserPoisJson(content.c_str())) {
                Serial.printf("[WPT] Loaded %u user POIs from LittleFS %s\n",
                              static_cast<unsigned>(userPoiCount()), p);
                return true;
            }
        }
    }
    return false;
}

bool WaypointManager::saveUserPois(const char* path) const {
    const char* p = (path && path[0] != '\0') ? path : USER_POIS_DEFAULT_PATH;

    JsonDocument doc;
    JsonArray arr = doc["pois"].to<JsonArray>();
    for (const auto& w : waypoints_) {
        if (!w.isUserPoi) continue;
        JsonObject obj = arr.add<JsonObject>();
        obj["lat"] = w.lat;
        obj["lon"] = w.lon;
        obj["alt"] = w.altM;
        obj["type"] = waypointTypeToString(w.type);
        obj["label"] = w.label;
    }

    bool ok = false;
    if (g_sd.isReady()) {
        File f = g_sd.fs().open(p, FILE_WRITE);
        if (f) {
            ok = (serializeJson(doc, f) > 0) || ok;
            f.close();
        }
    }
    if (ensureLittleFsReady()) {
        File f = LittleFS.open(p, FILE_WRITE);
        if (f) {
            ok = (serializeJson(doc, f) > 0) || ok;
            f.close();
        }
    }
    return ok;
}

#else

bool WaypointManager::loadFromGpxFile(const char* path, bool preferLittleFs) {
    (void)path;
    (void)preferLittleFs;
    return false;
}

size_t WaypointManager::serializeUserPoisJson(char* outBuf, size_t outLen) const {
    if (!outBuf || outLen < 12) return 0;
    size_t pos = static_cast<size_t>(snprintf(outBuf, outLen, "{\"pois\":["));
    bool first = true;
    for (const auto& w : waypoints_) {
        if (!w.isUserPoi) continue;
        if (pos + 96 >= outLen) break;
        pos += static_cast<size_t>(snprintf(
            outBuf + pos, outLen - pos,
            "%s{\"lat\":%.6f,\"lon\":%.6f,\"alt\":%.1f,\"type\":\"%s\",\"label\":\"%s\"}",
            first ? "" : ",",
            w.lat, w.lon, static_cast<double>(w.altM),
            waypointTypeToString(w.type), w.label));
        first = false;
    }
    if (pos + 3 <= outLen) {
        pos += static_cast<size_t>(snprintf(outBuf + pos, outLen - pos, "]}"));
    }
    return pos;
}

bool WaypointManager::deserializeUserPoisJson(const char* jsonStr) {
    (void)jsonStr;
    return false;
}

bool WaypointManager::loadUserPois(const char* path) {
    (void)path;
    return false;
}

bool WaypointManager::saveUserPois(const char* path) const {
    (void)path;
    return false;
}

#endif

} // namespace esperdu
