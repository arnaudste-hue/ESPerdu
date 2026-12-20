#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <vector>
#include "../storage/gpx_parser.h"

namespace esperdu {

static constexpr size_t CLIMB_PRO_MAX_CLIMBS = 16;
static constexpr size_t CLIMB_PRO_PROFILE_BINS = 24;

struct ClimbDetectorConfig {
    float minGainM = 30.0f;         // Minimum D+ to qualify as a climb
    float minAvgGradePct = 3.0f;    // Minimum average slope (%)
    float minLengthM = 300.0f;      // Minimum horizontal length (m)
    float maxFlatMergeM = 150.0f;   // Merge flats/dips shorter than this (m)
};

struct ClimbSegment {
    size_t startIdx = 0;
    size_t endIdx = 0;
    float startDistM = 0.0f;
    float endDistM = 0.0f;
    float lengthM = 0.0f;
    float gainM = 0.0f;
    float avgGradePct = 0.0f;
    float maxGradePct = 0.0f;
    float startAltM = 0.0f;
    float summitAltM = 0.0f;
    float profileGrades[CLIMB_PRO_PROFILE_BINS] = {};
};

struct ClimbLiveState {
    bool active = false;
    uint8_t climbIndex = 0;         // 0-based index when active
    uint8_t totalClimbs = 0;
    float distRemainingM = 0.0f;
    float gainRemainingM = 0.0f;
    float avgGradeRemainingPct = 0.0f;
    float progressPct = 0.0f;
    ClimbSegment currentSegment{};
};

/**
 * @brief Automatic GPX climb detector and live ClimbPro progress tracker.
 *        Zero dynamic heap allocation during live update().
 */
class ClimbProEngine {
public:
    void clear();

    size_t analyze(const TrackPoint* pts, size_t count,
                   const ClimbDetectorConfig& cfg = ClimbDetectorConfig{});
    size_t analyze(const std::vector<TrackPoint>& pts,
                   const ClimbDetectorConfig& cfg = ClimbDetectorConfig{});
    size_t analyze(const GpxTrack& track,
                   const ClimbDetectorConfig& cfg = ClimbDetectorConfig{});

    ClimbLiveState update(float currentDistOnTrackM, float currentAltM);

    size_t climbCount() const { return climb_count_; }
    const ClimbSegment* climbs() const { return climbs_; }
    const ClimbSegment* climbAt(size_t idx) const {
        return (idx < climb_count_) ? &climbs_[idx] : nullptr;
    }
    const ClimbLiveState& lastState() const { return last_state_; }

    int nextClimbIndex(float currentDistOnTrackM) const;
    float distanceToNextClimbM(float currentDistOnTrackM) const;

private:
    ClimbSegment climbs_[CLIMB_PRO_MAX_CLIMBS] = {};
    size_t climb_count_ = 0;
    ClimbLiveState last_state_{};
};

extern ClimbProEngine g_climb_pro;

} // namespace esperdu
