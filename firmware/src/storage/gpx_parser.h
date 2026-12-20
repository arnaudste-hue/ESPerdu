#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <vector>

namespace esperdu {

struct TrackPoint {
    double lat;
    double lon;
    float ele;
    float cum_dist_m;
};

struct TrackProjection {
    size_t nearest_idx = 0;
    float dist_to_track_m = 0.0f;
    float progress_m = 0.0f;
    float remaining_dplus_m = 0.0f;
};

class GpxTrack {
public:
    void clear();
    bool parseFromBuffer(const char* xml, size_t len, const char* track_name = "Trace GPX");
    bool loadFromSd(const char* path);
    bool loadNextFromSd();
    void loadSyntheticDemoTrack();

    bool isLoaded() const { return points_.size() >= 2; }
    const char* name() const { return name_; }
    const std::vector<TrackPoint>& points() const { return points_; }

    float totalDistanceM() const { return total_dist_m_; }
    float totalDPlusM() const { return total_dplus_m_; }
    float minEleM() const { return min_ele_m_; }
    float maxEleM() const { return max_ele_m_; }

    TrackProjection projectPosition(double lat, double lon) const;
    float remainingDPlusFrom(size_t idx) const;

private:
    void finalizeStats();

    char name_[40] = "";
    std::vector<TrackPoint> points_{};
    float total_dist_m_ = 0.0f;
    float total_dplus_m_ = 0.0f;
    float min_ele_m_ = 0.0f;
    float max_ele_m_ = 500.0f;
};

extern GpxTrack g_gpx_track;

} // namespace esperdu
