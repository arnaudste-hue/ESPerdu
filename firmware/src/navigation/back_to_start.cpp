#include "back_to_start.h"

#include <cmath>
#include <algorithm>
#include "../core/telemetry.h"

namespace esperdu {

BackToStartEngine g_back_to_start;

NavVector computeReturnToTrack(double lat, double lon,
                               const TrackPoint* gpxPts, size_t count) {
    NavVector vec{};
    if (!gpxPts || count == 0) return vec;

    // Fast Euclidean degree-squared pre-filter to avoid O(N) Haversine trig calls
    const double cosLat = std::cos(lat * 0.017453292519943295);
    double bestSq = 1e18;
    size_t bestIdx = 0;

    for (size_t i = 0; i < count; ++i) {
        const double dlat = gpxPts[i].lat - lat;
        const double dlon = (gpxPts[i].lon - lon) * cosLat;
        const double sq = dlat * dlat + dlon * dlon;
        if (sq < bestSq) {
            bestSq = sq;
            bestIdx = i;
        }
    }

    vec.valid = true;
    vec.nearestIdx = bestIdx;
    vec.targetLat = gpxPts[bestIdx].lat;
    vec.targetLon = gpxPts[bestIdx].lon;
    vec.distanceM = static_cast<float>(
        haversineDistanceM(lat, lon, vec.targetLat, vec.targetLon));
    vec.bearingDeg = initialBearingDeg(lat, lon, vec.targetLat, vec.targetLon);
    return vec;
}

NavVector computeReturnToTrack(double lat, double lon,
                               const std::vector<TrackPoint>& gpxPts) {
    return computeReturnToTrack(lat, lon,
                                gpxPts.empty() ? nullptr : gpxPts.data(),
                                gpxPts.size());
}

NavVector computeReturnToTrack(double lat, double lon,
                               const GpxTrack& track) {
    return computeReturnToTrack(lat, lon, track.points());
}

void BackToStartEngine::reset() {
    count_ = 0;
    total_dist_m_ = 0.0f;
    effective_spacing_m_ = BACK_TO_START_MIN_SPACING_M;
    mode_ = ReturnMode::OFF;
}

void BackToStartEngine::downsampleInPlace() {
    if (count_ < 4) return;

    // Keep index 0 (start point) and every even index; ensure last point is preserved
    size_t writeIdx = 1;
    for (size_t readIdx = 2; readIdx < count_; readIdx += 2) {
        breadcrumbs_[writeIdx++] = breadcrumbs_[readIdx];
    }
    if ((count_ - 1) % 2 != 0 && writeIdx < BACK_TO_START_MAX_POINTS) {
        breadcrumbs_[writeIdx++] = breadcrumbs_[count_ - 1];
    }
    count_ = writeIdx;

    if (effective_spacing_m_ < 800.0f) {
        effective_spacing_m_ *= 2.0f;
    }
}

bool BackToStartEngine::recordPoint(double lat, double lon, float altM) {
    if (!std::isfinite(lat) || !std::isfinite(lon)) return false;
    if (lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0) return false;

    if (count_ == 0) {
        breadcrumbs_[0] = {lat, lon, altM, 0.0f};
        count_ = 1;
        total_dist_m_ = 0.0f;
        return true;
    }

    const BreadcrumbPoint& prev = breadcrumbs_[count_ - 1];
    const float stepM = static_cast<float>(haversineDistanceM(prev.lat, prev.lon, lat, lon));
    if (stepM < effective_spacing_m_) {
        return false;
    }

    if (count_ >= BACK_TO_START_MAX_POINTS) {
        downsampleInPlace();
    }

    total_dist_m_ += stepM;
    breadcrumbs_[count_++] = {lat, lon, altM, total_dist_m_};
    return true;
}

size_t BackToStartEngine::buildTracBack(TrackPoint* outPts, size_t maxPts) const {
    if (!outPts || maxPts == 0 || count_ == 0) return 0;

    const size_t n = std::min(count_, maxPts);
    float cumDist = 0.0f;

    for (size_t i = 0; i < n; ++i) {
        // Sample reversed from newest (count_-1) back to start (0)
        size_t srcIdx = 0;
        if (n == count_) {
            srcIdx = (count_ - 1) - i;
        } else if (n > 1) {
            const size_t offset = (i * (count_ - 1)) / (n - 1);
            srcIdx = (count_ - 1) - offset;
        }

        const BreadcrumbPoint& bp = breadcrumbs_[srcIdx];
        if (i > 0) {
            cumDist += static_cast<float>(
                haversineDistanceM(outPts[i - 1].lat, outPts[i - 1].lon, bp.lat, bp.lon));
        }
        outPts[i] = {bp.lat, bp.lon, bp.altM, cumDist};
    }

    return n;
}

std::vector<TrackPoint> BackToStartEngine::buildTracBack() const {
    std::vector<TrackPoint> result;
    if (count_ == 0) return result;
    result.resize(count_);
    buildTracBack(result.data(), result.size());
    return result;
}

NavVector BackToStartEngine::computeDirectToStart(double currentLat, double currentLon) const {
    NavVector vec{};
    if (count_ == 0) return vec;

    const BreadcrumbPoint& start = breadcrumbs_[0];
    vec.valid = true;
    vec.nearestIdx = 0;
    vec.targetLat = start.lat;
    vec.targetLon = start.lon;
    vec.distanceM = static_cast<float>(
        haversineDistanceM(currentLat, currentLon, start.lat, start.lon));
    vec.bearingDeg = initialBearingDeg(currentLat, currentLon, start.lat, start.lon);
    return vec;
}

} // namespace esperdu
