#include "gpx_parser.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "../core/telemetry.h"
#include "../navigation/tbt_engine.h"

#ifdef ARDUINO
#include <Arduino.h>
#include "sd_manager.h"
#endif

namespace esperdu {

GpxTrack g_gpx_track;

void GpxTrack::clear() {
    points_.clear();
    name_[0] = '\0';
    total_dist_m_ = 0.0f;
    total_dplus_m_ = 0.0f;
    min_ele_m_ = 0.0f;
    max_ele_m_ = 500.0f;
}

static bool extractAttrDouble(const char* tag_start, const char* tag_end, const char* attr, double& out) {
    const size_t alen = strlen(attr);
    const char* p = tag_start;
    while (p < tag_end) {
        const char* found = strstr(p, attr);
        if (!found || found >= tag_end) return false;
        const char* q = found + alen;
        while (q < tag_end && (*q == ' ' || *q == '=')) q++;
        if (q < tag_end && (*q == '"' || *q == '\'')) {
            q++;
            out = strtod(q, nullptr);
            return true;
        }
        p = found + alen;
    }
    return false;
}

bool GpxTrack::parseFromBuffer(const char* xml, size_t len, const char* track_name) {
    clear();
    if (!xml || len < 20) return false;

    strncpy(name_, track_name ? track_name : "Trace GPX", sizeof(name_) - 1);
    name_[sizeof(name_) - 1] = '\0';

    // Try to extract <name>...</name>
    const char* name_open = strstr(xml, "<name>");
    if (name_open) {
        const char* name_close = strstr(name_open + 6, "</name>");
        if (name_close && name_close > name_open + 6) {
            size_t nlen = static_cast<size_t>(name_close - (name_open + 6));
            if (nlen >= sizeof(name_)) nlen = sizeof(name_) - 1;
            memcpy(name_, name_open + 6, nlen);
            name_[nlen] = '\0';
        }
    }

    const char* cursor = xml;
    const char* end = xml + len;
    points_.reserve(512);

    while (cursor < end) {
        const char* trkpt = strstr(cursor, "<trkpt");
        if (!trkpt || trkpt >= end) break;
        const char* tag_end = strchr(trkpt, '>');
        if (!tag_end || tag_end >= end) break;

        double lat = 0.0, lon = 0.0;
        const bool ok_lat = extractAttrDouble(trkpt, tag_end, "lat", lat);
        const bool ok_lon = extractAttrDouble(trkpt, tag_end, "lon", lon);

        float ele = 0.0f;
        const char* pt_close = strstr(tag_end, "</trkpt>");
        if (pt_close && pt_close < end) {
            const char* ele_open = strstr(tag_end, "<ele>");
            if (ele_open && ele_open < pt_close) {
                ele = strtof(ele_open + 5, nullptr);
            }
            cursor = pt_close + 8;
        } else {
            cursor = tag_end + 1;
        }

        if (ok_lat && ok_lon) {
            // Decimate points closer than 4m to keep PSRAM footprint tiny
            if (!points_.empty()) {
                const double d = haversineDistanceM(points_.back().lat, points_.back().lon, lat, lon);
                if (d < 4.0) continue;
            }
            points_.push_back({lat, lon, ele, 0.0f});
            if (points_.size() >= 8000) break; // Safety cap
        }
    }

    finalizeStats();
    return points_.size() >= 2;
}

void GpxTrack::finalizeStats() {
    if (points_.empty()) return;

    total_dist_m_ = 0.0f;
    total_dplus_m_ = 0.0f;
    min_ele_m_ = points_[0].ele;
    max_ele_m_ = points_[0].ele;
    points_[0].cum_dist_m = 0.0f;

    float ref_ele = points_[0].ele;
    for (size_t i = 1; i < points_.size(); ++i) {
        const float d = static_cast<float>(
            haversineDistanceM(points_[i - 1].lat, points_[i - 1].lon,
                               points_[i].lat, points_[i].lon));
        total_dist_m_ += d;
        points_[i].cum_dist_m = total_dist_m_;

        if (points_[i].ele < min_ele_m_) min_ele_m_ = points_[i].ele;
        if (points_[i].ele > max_ele_m_) max_ele_m_ = points_[i].ele;

        // 2.5m hysteresis for clean GPX D+ estimation
        const float de = points_[i].ele - ref_ele;
        if (de >= 2.5f) {
            total_dplus_m_ += de;
            ref_ele = points_[i].ele;
        } else if (de <= -2.5f) {
            ref_ele = points_[i].ele;
        }
    }
    g_tbt.buildFromTrack(*this);
}

TrackProjection GpxTrack::projectPosition(double lat, double lon) const {
    TrackProjection proj{};
    if (points_.empty()) return proj;

    // Fast Euclidean degree-squared pre-filter avoids 8000x Haversine trig calls
    const double cos_lat = cos(lat * 0.017453292519943295);
    double best_sq = 1e18;
    size_t best_i = 0;

    for (size_t i = 0; i < points_.size(); ++i) {
        const double dlat = points_[i].lat - lat;
        const double dlon = (points_[i].lon - lon) * cos_lat;
        const double sq = dlat * dlat + dlon * dlon;
        if (sq < best_sq) {
            best_sq = sq;
            best_i = i;
        }
    }

    proj.nearest_idx = best_i;
    proj.dist_to_track_m = static_cast<float>(
        haversineDistanceM(lat, lon, points_[best_i].lat, points_[best_i].lon));
    proj.progress_m = points_[best_i].cum_dist_m;
    proj.remaining_dplus_m = remainingDPlusFrom(best_i);
    return proj;
}

float GpxTrack::remainingDPlusFrom(size_t idx) const {
    if (idx + 1 >= points_.size()) return 0.0f;
    float dplus = 0.0f;
    float ref = points_[idx].ele;
    for (size_t i = idx + 1; i < points_.size(); ++i) {
        const float de = points_[i].ele - ref;
        if (de >= 2.5f) {
            dplus += de;
            ref = points_[i].ele;
        } else if (de <= -2.5f) {
            ref = points_[i].ele;
        }
    }
    return dplus;
}

void GpxTrack::loadSyntheticDemoTrack() {
    clear();
    strncpy(name_, "Singletrack Bois du Cerf", sizeof(name_) - 1);

    // 120-point winding MTB loop around Vosges trailhead (48.0793, 6.8453)
    constexpr int kPts = 120;
    const double base_lat = 48.0793;
    const double base_lon = 6.8453;
    points_.reserve(kPts);

    for (int i = 0; i < kPts; ++i) {
        const double t = (2.0 * 3.1415926535 * i) / kPts;
        const double r = 0.008 + 0.003 * sin(3.0 * t);
        const double lat = base_lat + r * cos(t) + 0.0015 * sin(5.0 * t);
        const double lon = base_lon + r * 1.45 * sin(t) + 0.0015 * cos(4.0 * t);
        // Realistic undulating elevation profile (140m -> 430m)
        const float ele = 165.0f + 135.0f * (0.5f - 0.5f * cosf(static_cast<float>(t)))
                          + 45.0f * sinf(static_cast<float>(3.0 * t))
                          + 22.0f * sinf(static_cast<float>(7.0 * t));
        points_.push_back({lat, lon, ele, 0.0f});
    }
    finalizeStats();
}

#ifdef ARDUINO
static int s_sd_gpx_idx = -1;

bool GpxTrack::loadNextFromSd() {
    if (!g_sd.isReady()) return false;
    auto files = g_sd.listDir("/gpx", ".gpx");
    if (files.empty()) return false;
    s_sd_gpx_idx = (s_sd_gpx_idx + 1) % static_cast<int>(files.size());
    String full = "/gpx/" + files[s_sd_gpx_idx].name;
    return loadFromSd(full.c_str());
}

bool GpxTrack::loadFromSd(const char* path) {
    if (!g_sd.isReady() || !g_sd.exists(path)) return false;
    File f = g_sd.fs().open(path, FILE_READ);
    if (!f) return false;
    const size_t sz = f.size();
    if (sz == 0 || sz > 2 * 1024 * 1024) {
        f.close();
        return false;
    }

    char* buf = static_cast<char*>(ps_malloc(sz + 1));
    if (!buf) {
        f.close();
        return false;
    }
    const size_t rd = f.readBytes(buf, sz);
    buf[rd] = '\0';
    f.close();

    const bool ok = parseFromBuffer(buf, rd, path);
    free(buf);
    if (ok) {
        Serial.printf("[GPX] Loaded '%s': %u pts, %.2f km, D+ %.0f m\n",
                      name_, static_cast<unsigned>(points_.size()),
                      total_dist_m_ / 1000.0f, total_dplus_m_);
        g_telemetry.update([&](TelemetrySnapshot& t) {
            t.gpx_loaded = true;
            strlcpy(t.gpx_name, name_, sizeof(t.gpx_name));
            t.gpx_total_dist_m = total_dist_m_;
            t.gpx_remaining_dplus_m = total_dplus_m_;
        });
    }
    return ok;
}
#endif

} // namespace esperdu
