#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

namespace esperdu {

// Web Mercator projection helpers (256x256 tile space, host-testable)
void latLonToWorldPx(double lat, double lon, uint8_t zoom, double& wx, double& wy);
double metersPerPixel(double lat, uint8_t zoom);

/**
 * @brief Offline Slippy-Map tile renderer + GPX polyline + heading arrow
 *        Renders directly into an RGB565 (byte-swapped for LVGL) PSRAM framebuffer.
 */
class MapTileEngine {
public:
    bool init(uint16_t width, uint16_t height);
    void render(uint16_t* fb, uint16_t w, uint16_t h,
                double center_lat, double center_lon,
                uint8_t zoom, float heading_deg, bool heading_up);
    void reloadPacks();

    // Track-Up (Heading-Up) mode
    void setTrackUp(bool enabled) { track_up_ = enabled; }
    bool isTrackUp() const { return track_up_; }

    // Touch Pan offset in screen pixels
    void setPanOffsetPx(int16_t dx, int16_t dy);
    void addPanOffsetPx(int16_t ddx, int16_t ddy);
    void resetPan() { pan_dx_ = 0; pan_dy_ = 0; }
    bool isPanned() const { return pan_dx_ != 0 || pan_dy_ != 0; }
    int16_t panOffsetX() const { return pan_dx_; }
    int16_t panOffsetY() const { return pan_dy_; }

private:
    bool readTileFromEmap(uint8_t z, int32_t tx, int32_t ty, uint16_t* dst);
    struct TileSlot {
        int32_t x = -1;
        int32_t y = -1;
        uint8_t z = 0;
        uint32_t last_used = 0;
        bool loaded = false;
        uint16_t* pixels = nullptr; // 256*256*2 = 131 KB in PSRAM
    };

    struct ViewTransform {
        double rider_wx = 0.0;
        double rider_wy = 0.0;
        int16_t cx = 0;
        int16_t cy = 0;
        float cos_r = 1.0f;
        float sin_r = 0.0f;
        bool rotated = false;
    };

    static constexpr int kCacheSize = 12; // ~1.5 MB of 8 MB PSRAM
    TileSlot cache_[kCacheSize] = {};
    uint32_t use_counter_ = 0;
    bool initialized_ = false;
    bool track_up_ = false;
    int16_t pan_dx_ = 0;
    int16_t pan_dy_ = 0;

    const uint16_t* getTile(uint8_t z, int32_t tx, int32_t ty);
    void projectToScreen(double wx, double wy, const ViewTransform& vt,
                         int& sx, int& sy) const;
    void drawProceduralTopo(uint16_t* fb, uint16_t w, uint16_t h,
                            const ViewTransform& vt);
    void drawGpxOverlay(uint16_t* fb, uint16_t w, uint16_t h,
                        const ViewTransform& vt, uint8_t zoom);
    void drawWaypointsOverlay(uint16_t* fb, uint16_t w, uint16_t h,
                              const ViewTransform& vt, uint8_t zoom);
    void drawReturnOverlay(uint16_t* fb, uint16_t w, uint16_t h,
                           const ViewTransform& vt, uint8_t zoom,
                           double center_lat, double center_lon, bool off_track_alert);
    void drawDashedLine(uint16_t* fb, uint16_t w, uint16_t h,
                        int x0, int y0, int x1, int y1, uint16_t color, int radius);
    void drawNavArrow(uint16_t* fb, uint16_t w, uint16_t h,
                      int cx, int cy, float heading_deg);
    void drawThickLine(uint16_t* fb, uint16_t w, uint16_t h,
                       int x0, int y0, int x1, int y1, uint16_t color, int radius);
    void drawPixel(uint16_t* fb, uint16_t w, uint16_t h, int x, int y, uint16_t color);
};

extern MapTileEngine g_map_engine;

} // namespace esperdu
