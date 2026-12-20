#include "map_tiles.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#ifdef ARDUINO
#include <Arduino.h>
#include "sd_manager.h"
#include "gpx_parser.h"
#include "../core/telemetry.h"
#include "../navigation/waypoints.h"
#include "../navigation/back_to_start.h"
#endif

namespace esperdu {

static constexpr double kPi = 3.14159265358979323846;

// Byte-swapped RGB565 helper matching LV_COLOR_16_SWAP=1
static inline uint16_t rgb565Swap(uint8_t r, uint8_t g, uint8_t b) {
    const uint16_t c = static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    return static_cast<uint16_t>((c >> 8) | (c << 8));
}

void latLonToWorldPx(double lat, double lon, uint8_t zoom, double& wx, double& wy) {
    if (lat > 85.05112878) lat = 85.05112878;
    if (lat < -85.05112878) lat = -85.05112878;
    const double n = static_cast<double>(1UL << zoom) * 256.0;
    wx = ((lon + 180.0) / 360.0) * n;
    const double lat_rad = lat * kPi / 180.0;
    wy = (1.0 - log(tan(lat_rad) + 1.0 / cos(lat_rad)) / kPi) * 0.5 * n;
}

double metersPerPixel(double lat, uint8_t zoom) {
    const double lat_rad = lat * kPi / 180.0;
    return 156543.03392 * cos(lat_rad) / static_cast<double>(1UL << zoom);
}

#ifdef ARDUINO

MapTileEngine g_map_engine;

#pragma pack(push, 1)
struct EmapHeader {
    char magic[4];       // "EMAP"
    uint16_t version;    // 1
    uint16_t flags;      // 0 = RGB565 big-endian 256x256
    uint32_t tile_count;
    uint32_t reserved;
};
struct EmapIndexEntry {
    uint8_t z;
    uint8_t pad[3];
    int32_t x;
    int32_t y;
    uint32_t offset;
};
#pragma pack(pop)

struct LoadedEmapPack {
    String path;
    uint32_t tile_count = 0;
    EmapIndexEntry* index = nullptr; // Cached in PSRAM (16 bytes/tile -> 8 KB for 500 tiles)
};

static std::vector<LoadedEmapPack> s_emap_packs;

void MapTileEngine::reloadPacks() {
    for (auto& p : s_emap_packs) {
        if (p.index) free(p.index);
    }
    s_emap_packs.clear();
    for (int i = 0; i < kCacheSize; ++i) cache_[i].loaded = false;
    if (!g_sd.isReady()) return;

    for (const auto& f : g_sd.listDir("/maps", ".emap")) {
        String full = "/maps/" + f.name;
        File fp = g_sd.fs().open(full.c_str(), FILE_READ);
        if (!fp) continue;
        EmapHeader hdr{};
        if (fp.read(reinterpret_cast<uint8_t*>(&hdr), sizeof(hdr)) == sizeof(hdr) &&
            memcmp(hdr.magic, "EMAP", 4) == 0 && hdr.tile_count > 0 && hdr.tile_count <= 20000) {
            const size_t idx_bytes = hdr.tile_count * sizeof(EmapIndexEntry);
            auto* idx_mem = static_cast<EmapIndexEntry*>(ps_malloc(idx_bytes));
            if (idx_mem && fp.read(reinterpret_cast<uint8_t*>(idx_mem), idx_bytes) == idx_bytes) {
                s_emap_packs.push_back({full, hdr.tile_count, idx_mem});
            } else if (idx_mem) {
                free(idx_mem);
            }
        }
        fp.close();
    }
    Serial.printf("[MAP] Loaded %u .emap packs (PSRAM index cached)\n",
                  static_cast<unsigned>(s_emap_packs.size()));
}

bool MapTileEngine::readTileFromEmap(uint8_t z, int32_t tx, int32_t ty, uint16_t* dst) {
    if (!g_sd.isReady() || s_emap_packs.empty() || !dst) return false;

    for (const auto& pack : s_emap_packs) {
        if (!pack.index || pack.tile_count == 0) continue;

        // O(log N) binary search purely in PSRAM (zero SD seeks!)
        int32_t lo = 0;
        int32_t hi = static_cast<int32_t>(pack.tile_count) - 1;
        while (lo <= hi) {
            const int32_t mid = lo + ((hi - lo) >> 1);
            const auto& ent = pack.index[mid];

            int cmp = 0;
            if (ent.z != z) cmp = (ent.z < z) ? -1 : 1;
            else if (ent.x != tx) cmp = (ent.x < tx) ? -1 : 1;
            else if (ent.y != ty) cmp = (ent.y < ty) ? -1 : 1;

            if (cmp == 0) {
                File f = g_sd.fs().open(pack.path.c_str(), FILE_READ);
                if (!f) return false;
                f.seek(ent.offset);
                const size_t expected = 256 * 256 * sizeof(uint16_t);
                const size_t rd = f.read(reinterpret_cast<uint8_t*>(dst), expected);
                f.close();
                return rd == expected;
            }
            if (cmp < 0) lo = mid + 1;
            else hi = mid - 1;
        }
    }
    return false;
}

bool MapTileEngine::init(uint16_t /*width*/, uint16_t /*height*/) {
    if (initialized_) return true;
    for (int i = 0; i < kCacheSize; ++i) {
        cache_[i].pixels = static_cast<uint16_t*>(ps_malloc(256 * 256 * sizeof(uint16_t)));
        cache_[i].loaded = false;
    }
    reloadPacks();
    initialized_ = true;
    Serial.println("[MAP] Tile engine initialized (12-tile PSRAM LRU + .emap packs)");
    return true;
}

const uint16_t* MapTileEngine::getTile(uint8_t z, int32_t tx, int32_t ty) {
    if (!g_sd.isReady()) return nullptr;

    // 1. Check LRU cache
    for (int i = 0; i < kCacheSize; ++i) {
        if (cache_[i].loaded && cache_[i].z == z && cache_[i].x == tx && cache_[i].y == ty) {
            cache_[i].last_used = ++use_counter_;
            return cache_[i].pixels;
        }
    }

    // 2. Evict oldest slot
    int victim = 0;
    uint32_t oldest = UINT32_MAX;
    for (int i = 0; i < kCacheSize; ++i) {
        if (!cache_[i].loaded) {
            victim = i;
            break;
        }
        if (cache_[i].last_used < oldest) {
            oldest = cache_[i].last_used;
            victim = i;
        }
    }
    if (!cache_[victim].pixels) return nullptr;

    // 3. Try single-file .emap pack first, then fallback to loose /maps/{z}/{x}/{y}.bin
    bool loaded_ok = readTileFromEmap(z, tx, ty, cache_[victim].pixels);
    if (!loaded_ok) {
        char path[64];
        snprintf(path, sizeof(path), "/maps/%u/%ld/%ld.bin", z,
                 static_cast<long>(tx), static_cast<long>(ty));
        if (g_sd.exists(path)) {
            File f = g_sd.fs().open(path, FILE_READ);
            if (f) {
                const size_t expected = 256 * 256 * sizeof(uint16_t);
                const size_t rd = f.read(reinterpret_cast<uint8_t*>(cache_[victim].pixels), expected);
                f.close();
                loaded_ok = (rd == expected);
            }
        }
    }
    if (!loaded_ok) return nullptr;

    cache_[victim].z = z;
    cache_[victim].x = tx;
    cache_[victim].y = ty;
    cache_[victim].last_used = ++use_counter_;
    cache_[victim].loaded = true;
    return cache_[victim].pixels;
}

void MapTileEngine::drawPixel(uint16_t* fb, uint16_t w, uint16_t h, int x, int y, uint16_t color) {
    if (x >= 0 && x < w && y >= 0 && y < h) {
        fb[y * w + x] = color;
    }
}

void MapTileEngine::drawThickLine(uint16_t* fb, uint16_t w, uint16_t h,
                                  int x0, int y0, int x1, int y1, uint16_t color, int radius) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    while (true) {
        for (int oy = -radius; oy <= radius; ++oy) {
            for (int ox = -radius; ox <= radius; ++ox) {
                if (ox * ox + oy * oy <= radius * radius + 1) {
                    drawPixel(fb, w, h, x0 + ox, y0 + oy, color);
                }
            }
        }
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void MapTileEngine::setPanOffsetPx(int16_t dx, int16_t dy) {
    if (dx > 2000) dx = 2000;
    if (dx < -2000) dx = -2000;
    if (dy > 2000) dy = 2000;
    if (dy < -2000) dy = -2000;
    pan_dx_ = dx;
    pan_dy_ = dy;
}

void MapTileEngine::addPanOffsetPx(int16_t ddx, int16_t ddy) {
    setPanOffsetPx(static_cast<int16_t>(pan_dx_ + ddx),
                   static_cast<int16_t>(pan_dy_ + ddy));
}

void MapTileEngine::projectToScreen(double wx, double wy, const ViewTransform& vt,
                                    int& sx, int& sy) const {
    const float rx = static_cast<float>(wx - vt.rider_wx);
    const float ry = static_cast<float>(wy - vt.rider_wy);
    if (vt.rotated) {
        sx = vt.cx + static_cast<int>(rx * vt.cos_r - ry * vt.sin_r);
        sy = vt.cy + static_cast<int>(rx * vt.sin_r + ry * vt.cos_r);
    } else {
        sx = vt.cx + static_cast<int>(rx);
        sy = vt.cy + static_cast<int>(ry);
    }
}

void MapTileEngine::drawDashedLine(uint16_t* fb, uint16_t w, uint16_t h,
                                   int x0, int y0, int x1, int y1, uint16_t color, int radius) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    int step = 0;

    while (true) {
        // 8px dash, 6px gap
        if ((step % 14) < 8) {
            for (int oy = -radius; oy <= radius; ++oy) {
                for (int ox = -radius; ox <= radius; ++ox) {
                    if (ox * ox + oy * oy <= radius * radius + 1) {
                        drawPixel(fb, w, h, x0 + ox, y0 + oy, color);
                    }
                }
            }
        }
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
        if (++step > 2000) break;
    }
}

void MapTileEngine::drawProceduralTopo(uint16_t* fb, uint16_t w, uint16_t h,
                                       const ViewTransform& vt) {
    const uint16_t bg = rgb565Swap(8, 10, 10);
    const uint16_t contour_col = rgb565Swap(32, 38, 34);
    const uint16_t grid_col = rgb565Swap(20, 24, 24);

    if (!vt.rotated) {
        // Fast North-Up path
        const int base_x = static_cast<int>(vt.rider_wx) - vt.cx;
        const int base_y = static_cast<int>(vt.rider_wy) - vt.cy;

        for (uint16_t y = 0; y < h; ++y) {
            const float wy = static_cast<float>(base_y + y) * 0.018f;
            uint16_t* row = fb + y * w;
            const bool grid_y = ((base_y + y) & 127) == 0;

            for (uint16_t x = 0; x < w; ++x) {
                const float wx = static_cast<float>(base_x + x) * 0.018f;
                if (grid_y || (((base_x + x) & 127) == 0)) {
                    row[x] = grid_col;
                } else {
                    const float elev = sinf(wx) * cosf(wy) + 0.5f * sinf(wx * 1.7f + wy * 0.9f);
                    const float band = fabsf(fmodf(elev + 10.0f, 0.32f));
                    row[x] = (band < 0.022f) ? contour_col : bg;
                }
            }
        }
        return;
    }

    // Track-Up rotated procedural topo (inverse rotation: +heading_deg)
    const float inv_c = vt.cos_r;
    const float inv_s = -vt.sin_r;
    const float rwx = static_cast<float>(vt.rider_wx);
    const float rwy = static_cast<float>(vt.rider_wy);

    for (uint16_t y = 0; y < h; ++y) {
        const float dy = static_cast<float>(static_cast<int>(y) - vt.cy);
        float cur_wx = rwx + (-static_cast<float>(vt.cx) * inv_c - dy * inv_s);
        float cur_wy = rwy + (-static_cast<float>(vt.cx) * inv_s + dy * inv_c);
        uint16_t* row = fb + y * w;

        for (uint16_t x = 0; x < w; ++x) {
            const int iwx = static_cast<int>(cur_wx);
            const int iwy = static_cast<int>(cur_wy);
            if (((iwx & 127) == 0) || ((iwy & 127) == 0)) {
                row[x] = grid_col;
            } else {
                const float wx = cur_wx * 0.018f;
                const float wy = cur_wy * 0.018f;
                const float elev = sinf(wx) * cosf(wy) + 0.5f * sinf(wx * 1.7f + wy * 0.9f);
                const float band = fabsf(fmodf(elev + 10.0f, 0.32f));
                row[x] = (band < 0.022f) ? contour_col : bg;
            }
            cur_wx += inv_c;
            cur_wy += inv_s;
        }
    }
}

void MapTileEngine::drawGpxOverlay(uint16_t* fb, uint16_t w, uint16_t h,
                                   const ViewTransform& vt, uint8_t zoom) {
    if (!g_gpx_track.isLoaded()) return;
    const auto& pts = g_gpx_track.points();
    const uint16_t glow_col = rgb565Swap(12, 95, 28);
    const uint16_t track_col = rgb565Swap(34, 255, 85); // Neon green matching UI4.jpeg

    int prev_x = 0, prev_y = 0;
    bool has_prev = false;

    for (size_t i = 0; i < pts.size(); ++i) {
        double wx = 0, wy = 0;
        latLonToWorldPx(pts[i].lat, pts[i].lon, zoom, wx, wy);
        int sx = 0, sy = 0;
        projectToScreen(wx, wy, vt, sx, sy);

        if (has_prev) {
            // Coarse viewport culling
            if (!((prev_x < -20 && sx < -20) || (prev_x > w + 20 && sx > w + 20) ||
                  (prev_y < -20 && sy < -20) || (prev_y > h + 20 && sy > h + 20))) {
                drawThickLine(fb, w, h, prev_x, prev_y, sx, sy, glow_col, 4);
                drawThickLine(fb, w, h, prev_x, prev_y, sx, sy, track_col, 2);
            }
        }
        prev_x = sx;
        prev_y = sy;
        has_prev = true;
    }
}

void MapTileEngine::drawWaypointsOverlay(uint16_t* fb, uint16_t w, uint16_t h,
                                         const ViewTransform& vt, uint8_t zoom) {
    const auto& wpts = g_waypoints.listAll();
    if (wpts.empty()) return;

    const uint16_t white = rgb565Swap(255, 255, 255);
    const uint16_t colWater   = rgb565Swap(43, 149, 255);
    const uint16_t colSummit  = rgb565Swap(255, 214, 10);
    const uint16_t colShelter = rgb565Swap(50, 215, 75);
    const uint16_t colDanger  = rgb565Swap(255, 59, 48);
    const uint16_t colPoi     = rgb565Swap(0, 229, 255);

    for (size_t i = 0; i < wpts.size(); ++i) {
        const Waypoint& wp = wpts[i];
        double wx = 0, wy = 0;
        latLonToWorldPx(wp.lat, wp.lon, zoom, wx, wy);
        int sx = 0, sy = 0;
        projectToScreen(wx, wy, vt, sx, sy);

        if (sx < -12 || sx > static_cast<int>(w) + 12 ||
            sy < -12 || sy > static_cast<int>(h) + 12) {
            continue;
        }

        uint16_t fill = colPoi;
        switch (wp.type) {
            case WaypointType::WATER:   fill = colWater; break;
            case WaypointType::SUMMIT:  fill = colSummit; break;
            case WaypointType::SHELTER: fill = colShelter; break;
            case WaypointType::DANGER:  fill = colDanger; break;
            case WaypointType::POI:
            default:                    fill = colPoi; break;
        }

        if (wp.type == WaypointType::SUMMIT || wp.type == WaypointType::DANGER) {
            // Upward triangle with white outline
            const int r = 8;
            for (int oy = -r; oy <= r; ++oy) {
                const int halfW = ((oy + r) * r) / (2 * r);
                for (int ox = -halfW - 1; ox <= halfW + 1; ++ox) {
                    const bool border = (oy == -r || oy == r || abs(ox) >= halfW);
                    drawPixel(fb, w, h, sx + ox, sy + oy, border ? white : fill);
                }
            }
        } else if (wp.type == WaypointType::SHELTER) {
            // Square house marker with white outline
            const int r = 6;
            for (int oy = -r - 1; oy <= r + 1; ++oy) {
                for (int ox = -r - 1; ox <= r + 1; ++ox) {
                    const bool border = (abs(ox) > r || abs(oy) > r);
                    drawPixel(fb, w, h, sx + ox, sy + oy, border ? white : fill);
                }
            }
        } else if (wp.type == WaypointType::WATER) {
            // Diamond / droplet marker
            const int r = 7;
            for (int oy = -r - 1; oy <= r + 1; ++oy) {
                for (int ox = -r - 1; ox <= r + 1; ++ox) {
                    const int m = abs(ox) + abs(oy);
                    if (m <= r) drawPixel(fb, w, h, sx + ox, sy + oy, fill);
                    else if (m <= r + 2) drawPixel(fb, w, h, sx + ox, sy + oy, white);
                }
            }
        } else {
            // Circle POI marker
            const int r = 6;
            for (int oy = -r - 2; oy <= r + 2; ++oy) {
                for (int ox = -r - 2; ox <= r + 2; ++ox) {
                    const int d2 = ox * ox + oy * oy;
                    if (d2 <= r * r) drawPixel(fb, w, h, sx + ox, sy + oy, fill);
                    else if (d2 <= (r + 2) * (r + 2)) drawPixel(fb, w, h, sx + ox, sy + oy, white);
                }
            }
        }
    }
}

void MapTileEngine::drawReturnOverlay(uint16_t* fb, uint16_t w, uint16_t h,
                                      const ViewTransform& vt, uint8_t zoom,
                                      double center_lat, double center_lon,
                                      bool off_track_alert) {
    // 1. TracBack breadcrumb trail in bright orange/cyan when active
    if (g_back_to_start.mode() == ReturnMode::TRACBACK && g_back_to_start.pointCount() >= 2) {
        const BreadcrumbPoint* pts = g_back_to_start.points();
        const size_t n = g_back_to_start.pointCount();
        const uint16_t tb_col = rgb565Swap(255, 165, 0);
        int prev_x = 0, prev_y = 0;
        for (size_t i = 0; i < n; ++i) {
            double wx = 0, wy = 0;
            latLonToWorldPx(pts[i].lat, pts[i].lon, zoom, wx, wy);
            int sx = 0, sy = 0;
            projectToScreen(wx, wy, vt, sx, sy);
            if (i > 0) {
                if (!((prev_x < -20 && sx < -20) || (prev_x > w + 20 && sx > w + 20) ||
                      (prev_y < -20 && sy < -20) || (prev_y > h + 20 && sy > h + 20))) {
                    drawThickLine(fb, w, h, prev_x, prev_y, sx, sy, tb_col, 2);
                }
            }
            prev_x = sx;
            prev_y = sy;
        }
    }

    // 2. Direct-to-Start or Off-Track dashed return vector
    NavVector vec{};
    uint16_t vec_col = rgb565Swap(255, 59, 48);

    if (off_track_alert && g_gpx_track.isLoaded()) {
        vec = computeReturnToTrack(center_lat, center_lon, g_gpx_track);
        vec_col = rgb565Swap(255, 59, 48); // Red dashed return-to-track
    } else if (g_back_to_start.mode() == ReturnMode::DIRECT_TO_START && g_back_to_start.hasStart()) {
        vec = g_back_to_start.computeDirectToStart(center_lat, center_lon);
        vec_col = rgb565Swap(255, 214, 10); // Yellow dashed direct-to-start
    }

    if (!vec.valid || vec.distanceM < 5.0f) return;

    double tx_w = 0, ty_w = 0;
    latLonToWorldPx(vec.targetLat, vec.targetLon, zoom, tx_w, ty_w);
    int tx = 0, ty = 0;
    projectToScreen(tx_w, ty_w, vt, tx, ty);

    // Clamp target endpoint to viewport bounds so long vectors remain visible
    const int rx = vt.cx;
    const int ry = vt.cy;
    int ex = tx;
    int ey = ty;
    const float dx = static_cast<float>(tx - rx);
    const float dy = static_cast<float>(ty - ry);
    const float len = sqrtf(dx * dx + dy * dy);
    if (len > 1.0f && (ex < 8 || ex > static_cast<int>(w) - 8 ||
                       ey < 8 || ey > static_cast<int>(h) - 8)) {
        const float maxSpan = static_cast<float>(min(w, h)) * 0.44f;
        const float scale = maxSpan / len;
        ex = rx + static_cast<int>(dx * scale);
        ey = ry + static_cast<int>(dy * scale);
    }

    drawDashedLine(fb, w, h, rx, ry, ex, ey, vec_col, 2);

    // Target dot at endpoint
    const uint16_t white = rgb565Swap(255, 255, 255);
    for (int oy = -5; oy <= 5; ++oy) {
        for (int ox = -5; ox <= 5; ++ox) {
            const int d2 = ox * ox + oy * oy;
            if (d2 <= 12) drawPixel(fb, w, h, ex + ox, ey + oy, vec_col);
            else if (d2 <= 25) drawPixel(fb, w, h, ex + ox, ey + oy, white);
        }
    }
}

void MapTileEngine::drawNavArrow(uint16_t* fb, uint16_t w, uint16_t h,
                                 int cx, int cy, float heading_deg) {
    if (cx < -24 || cx > static_cast<int>(w) + 24 ||
        cy < -24 || cy > static_cast<int>(h) + 24) {
        return;
    }
    const float rad = heading_deg * static_cast<float>(kPi) / 180.0f;
    const float s = sinf(rad);
    const float c = cosf(rad);

    auto rotX = [&](float x, float y) { return cx + static_cast<int>(x * c - y * s); };
    auto rotY = [&](float x, float y) { return cy + static_cast<int>(x * s + y * c); };

    // Sleek chevron arrow matching UI4.jpeg (cyan fill, crisp white border)
    const int tip_x = rotX(0, -18),  tip_y = rotY(0, -18);
    const int lft_x = rotX(-13, 14), lft_y = rotY(-13, 14);
    const int mid_x = rotX(0, 7),    mid_y = rotY(0, 7);
    const int rgt_x = rotX(13, 14),  rgt_y = rotY(13, 14);

    const uint16_t cyan = rgb565Swap(0, 229, 255);
    const uint16_t white = rgb565Swap(255, 255, 255);

    // Fill via thick radial spokes from center to outline
    for (int step = 0; step <= 10; ++step) {
        const float f = step / 10.0f;
        const int lx = lft_x + static_cast<int>((mid_x - lft_x) * f);
        const int ly = lft_y + static_cast<int>((mid_y - lft_y) * f);
        const int rx = rgt_x + static_cast<int>((mid_x - rgt_x) * f);
        const int ry = rgt_y + static_cast<int>((mid_y - rgt_y) * f);
        drawThickLine(fb, w, h, tip_x, tip_y, lx, ly, cyan, 1);
        drawThickLine(fb, w, h, tip_x, tip_y, rx, ry, cyan, 1);
    }

    // Crisp white border
    drawThickLine(fb, w, h, tip_x, tip_y, lft_x, lft_y, white, 1);
    drawThickLine(fb, w, h, lft_x, lft_y, mid_x, mid_y, white, 1);
    drawThickLine(fb, w, h, mid_x, mid_y, rgt_x, rgt_y, white, 1);
    drawThickLine(fb, w, h, rgt_x, rgt_y, tip_x, tip_y, white, 1);
}

void MapTileEngine::render(uint16_t* fb, uint16_t w, uint16_t h,
                           double center_lat, double center_lon,
                           uint8_t zoom, float heading_deg, bool heading_up) {
    if (!fb || w == 0 || h == 0) return;

    const bool use_track_up = heading_up || track_up_;

    ViewTransform vt{};
    latLonToWorldPx(center_lat, center_lon, zoom, vt.rider_wx, vt.rider_wy);
    vt.cx = static_cast<int16_t>(w / 2 + pan_dx_);
    vt.cy = static_cast<int16_t>(h / 2 + pan_dy_);
    vt.rotated = use_track_up;
    if (vt.rotated) {
        const float rad = -heading_deg * static_cast<float>(kPi) / 180.0f;
        vt.cos_r = cosf(rad);
        vt.sin_r = sinf(rad);
    }

    bool any_tile = false;
    if (!vt.rotated) {
        // Ultra-fast scanline memcpy tile blit for North-Up
        const int32_t top_left_wx = static_cast<int32_t>(vt.rider_wx) - vt.cx;
        const int32_t top_left_wy = static_cast<int32_t>(vt.rider_wy) - vt.cy;

        const int32_t tx_start = top_left_wx >> 8;
        const int32_t ty_start = top_left_wy >> 8;
        const int32_t tx_end = (top_left_wx + w - 1) >> 8;
        const int32_t ty_end = (top_left_wy + h - 1) >> 8;

        for (int32_t ty = ty_start; ty <= ty_end; ++ty) {
            for (int32_t tx = tx_start; tx <= tx_end; ++tx) {
                const uint16_t* tile = getTile(zoom, tx, ty);
                if (!tile) continue;
                any_tile = true;

                const int32_t tile_wx = tx << 8;
                const int32_t tile_wy = ty << 8;

                const int32_t dst_x0 = max<int32_t>(0, tile_wx - top_left_wx);
                const int32_t dst_y0 = max<int32_t>(0, tile_wy - top_left_wy);
                const int32_t dst_x1 = min<int32_t>(w, tile_wx + 256 - top_left_wx);
                const int32_t dst_y1 = min<int32_t>(h, tile_wy + 256 - top_left_wy);

                const int32_t copy_w = dst_x1 - dst_x0;
                if (copy_w <= 0) continue;

                for (int32_t y = dst_y0; y < dst_y1; ++y) {
                    const int32_t sy = (top_left_wy + y) - tile_wy;
                    const int32_t sx = (top_left_wx + dst_x0) - tile_wx;
                    memcpy(&fb[y * w + dst_x0], &tile[sy * 256 + sx], copy_w * sizeof(uint16_t));
                }
            }
        }
    } else if (g_sd.isReady()) {
        // Fast Track-Up fixed-point tile sampling over a 4x4 pre-fetched tile neighborhood
        const float inv_c = vt.cos_r;
        const float inv_s = -vt.sin_r;
        const double view_mid_wx = vt.rider_wx + (static_cast<double>(w / 2 - vt.cx) * inv_c -
                                                  static_cast<double>(h / 2 - vt.cy) * inv_s);
        const double view_mid_wy = vt.rider_wy + (static_cast<double>(w / 2 - vt.cx) * inv_s +
                                                  static_cast<double>(h / 2 - vt.cy) * inv_c);
        const int32_t base_tx = (static_cast<int32_t>(view_mid_wx) >> 8) - 1;
        const int32_t base_ty = (static_cast<int32_t>(view_mid_wy) >> 8) - 1;

        const uint16_t* grid[4][4] = {};
        for (int gy = 0; gy < 4; ++gy) {
            for (int gx = 0; gx < 4; ++gx) {
                grid[gy][gx] = getTile(zoom, base_tx + gx, base_ty + gy);
                if (grid[gy][gx]) any_tile = true;
            }
        }

        if (any_tile) {
            const uint16_t bg = rgb565Swap(8, 10, 10);
            const int32_t step_x_fp = static_cast<int32_t>(inv_c * 65536.0f);
            const int32_t step_y_fp = static_cast<int32_t>(inv_s * 65536.0f);
            const double rel_rwx = vt.rider_wx - static_cast<double>(base_tx << 8);
            const double rel_rwy = vt.rider_wy - static_cast<double>(base_ty << 8);

            for (uint16_t y = 0; y < h; ++y) {
                const float dy = static_cast<float>(static_cast<int>(y) - vt.cy);
                int32_t wx_fp = static_cast<int32_t>(
                    (rel_rwx + (-static_cast<float>(vt.cx) * inv_c - dy * inv_s)) * 65536.0);
                int32_t wy_fp = static_cast<int32_t>(
                    (rel_rwy + (-static_cast<float>(vt.cx) * inv_s + dy * inv_c)) * 65536.0);
                uint16_t* row = fb + y * w;

                for (uint16_t x = 0; x < w; ++x) {
                    const int32_t px = wx_fp >> 16;
                    const int32_t py = wy_fp >> 16;
                    const int32_t gx = px >> 8;
                    const int32_t gy = py >> 8;
                    if (gx >= 0 && gx < 4 && gy >= 0 && gy < 4 && grid[gy][gx]) {
                        row[x] = grid[gy][gx][((py & 255) << 8) | (px & 255)];
                    } else {
                        row[x] = bg;
                    }
                    wx_fp += step_x_fp;
                    wy_fp += step_y_fp;
                }
            }
        }
    }

    if (!any_tile) {
        drawProceduralTopo(fb, w, h, vt);
    }

    drawGpxOverlay(fb, w, h, vt, zoom);

    const auto snap = g_telemetry.getSnapshot();
    drawReturnOverlay(fb, w, h, vt, zoom, center_lat, center_lon, snap.gpx_off_track_alert);
    drawWaypointsOverlay(fb, w, h, vt, zoom);

    // Draw Kiroule peers (orange/red) and Race Ghost (magenta) on map
    const uint16_t peer_col = rgb565Swap(255, 149, 0);
    const uint16_t sos_col  = rgb565Swap(255, 59, 48);
    const uint16_t ghost_col = rgb565Swap(216, 112, 255);
    const uint16_t white_col = rgb565Swap(255, 255, 255);

    auto drawDot = [&](double lat, double lon, uint16_t fill, int rad) {
        double px = 0, py = 0;
        latLonToWorldPx(lat, lon, zoom, px, py);
        int sx = 0, sy = 0;
        projectToScreen(px, py, vt, sx, sy);
        if (sx < -rad || sx > static_cast<int>(w) + rad ||
            sy < -rad || sy > static_cast<int>(h) + rad) return;
        for (int oy = -rad - 2; oy <= rad + 2; ++oy) {
            for (int ox = -rad - 2; ox <= rad + 2; ++ox) {
                const int d2 = ox * ox + oy * oy;
                if (d2 <= rad * rad) drawPixel(fb, w, h, sx + ox, sy + oy, fill);
                else if (d2 <= (rad + 2) * (rad + 2)) drawPixel(fb, w, h, sx + ox, sy + oy, white_col);
            }
        }
    };

    for (size_t i = 0; i < MAX_LORA_PEERS; ++i) {
        if (snap.lora_peers[i].valid) {
            drawDot(snap.lora_peers[i].lat, snap.lora_peers[i].lon,
                    snap.lora_peers[i].sos ? sos_col : peer_col, 6);
        }
    }
    if (snap.ghost_active && snap.ghost_has_pos) {
        drawDot(snap.ghost_lat, snap.ghost_lon, ghost_col, 6);
    }

    drawNavArrow(fb, w, h, vt.cx, vt.cy, vt.rotated ? 0.0f : heading_deg);
}

#endif // ARDUINO

} // namespace esperdu
