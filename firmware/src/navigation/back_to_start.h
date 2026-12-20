#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <vector>
#include "../storage/gpx_parser.h"

namespace esperdu {

static constexpr size_t BACK_TO_START_MAX_POINTS = 512;
static constexpr float BACK_TO_START_MIN_SPACING_M = 25.0f;

enum class ReturnMode : uint8_t {
    OFF = 0,
    TRACBACK = 1,
    DIRECT_TO_START = 2
};

struct BreadcrumbPoint {
    double lat = 0.0;
    double lon = 0.0;
    float altM = 0.0f;
    float cumDistM = 0.0f;
};

struct NavVector {
    bool valid = false;
    float distanceM = 0.0f;
    float bearingDeg = 0.0f;     // [0..360) degrees true north
    double targetLat = 0.0;
    double targetLon = 0.0;
    size_t nearestIdx = 0;       // Nearest point index (for return-to-track)
};

// Pure off-track recovery helper (zero heap allocation, host-testable)
NavVector computeReturnToTrack(double lat, double lon,
                               const TrackPoint* gpxPts, size_t count);
NavVector computeReturnToTrack(double lat, double lon,
                               const std::vector<TrackPoint>& gpxPts);
NavVector computeReturnToTrack(double lat, double lon,
                               const GpxTrack& track);

/**
 * @brief Lightweight RAM breadcrumb recorder (up to 512 downsampled points, >=25m spacing)
 *        with TracBack (reversed path) and DirectToStart (bearing + distance) modes.
 */
class BackToStartEngine {
public:
    void reset();

    // Record a live GNSS position; returns true if accepted into breadcrumb trail
    bool recordPoint(double lat, double lon, float altM);

    void setMode(ReturnMode mode) { mode_ = mode; }
    ReturnMode mode() const { return mode_; }
    bool isActive() const { return mode_ != ReturnMode::OFF; }

    bool hasStart() const { return count_ > 0; }
    BreadcrumbPoint startPoint() const {
        return (count_ > 0) ? breadcrumbs_[0] : BreadcrumbPoint{};
    }

    size_t pointCount() const { return count_; }
    const BreadcrumbPoint* points() const { return breadcrumbs_; }
    float recordedDistanceM() const { return total_dist_m_; }
    float currentSpacingM() const { return effective_spacing_m_; }

    // Mode TracBack: generate reversed TrackPoint path back to start (cum_dist_m recomputed)
    size_t buildTracBack(TrackPoint* outPts, size_t maxPts) const;
    std::vector<TrackPoint> buildTracBack() const;

    // Mode DirectToStart: bearing (deg) and straight-line distance (m) to start
    NavVector computeDirectToStart(double currentLat, double currentLon) const;

private:
    void downsampleInPlace();

    BreadcrumbPoint breadcrumbs_[BACK_TO_START_MAX_POINTS] = {};
    size_t count_ = 0;
    float total_dist_m_ = 0.0f;
    float effective_spacing_m_ = BACK_TO_START_MIN_SPACING_M;
    ReturnMode mode_ = ReturnMode::OFF;
};

extern BackToStartEngine g_back_to_start;

} // namespace esperdu
