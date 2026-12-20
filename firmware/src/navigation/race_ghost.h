#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "../storage/gpx_parser.h"

namespace esperdu {

// Pure ghost delta computation (host-testable):
// Negative delta = rider is AHEAD of ghost; Positive = BEHIND ghost.
float computeGhostDeltaSeconds(float rider_dist_m, float ghost_dist_m, float ref_speed_ms);

/**
 * @brief Mode Race Ghost & Enduro Spéciale Chrono.
 *        Races a virtual PR ghost along the loaded GPX track.
 */
class RaceGhostEngine {
public:
    void setReferenceSpeedKmh(float kmh);
    void startSegment();
    void stopSegment();
    void toggleSegment();
    void update(const GpxTrack& track, float rider_progress_m);

    bool isActive() const { return active_; }
    float referenceSpeedKmh() const { return ref_speed_ms_ * 3.6f; }

private:
    bool active_ = false;
    uint32_t start_ms_ = 0;
    float start_progress_m_ = 0.0f;
    float ref_speed_ms_ = 6.11f; // ~22.0 km/h default PR trail pace
};

extern RaceGhostEngine g_race_ghost;

} // namespace esperdu
