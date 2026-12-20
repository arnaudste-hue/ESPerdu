#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <vector>
#include "../core/telemetry.h"
#include "../storage/gpx_parser.h"

namespace esperdu {

struct TurnCue {
    size_t track_idx;
    float dist_from_start_m;
    float angle_deg;      // Signed: negative=left, positive=right
    TurnType type;
};

// Pure angle-to-TurnType classifier (host-testable)
TurnType classifyTurnAngle(float signed_angle_deg);
const char* turnTypeLabel(TurnType t);
const char* turnTypeArrow(TurnType t);

class TbtEngine {
public:
    void buildFromTrack(const GpxTrack& track);
    void clear();
    void update(float progress_m);

    const std::vector<TurnCue>& cues() const { return cues_; }
    size_t cueCount() const { return cues_.size(); }

private:
    std::vector<TurnCue> cues_{};
    int last_beep_60_idx_ = -1;
    int last_beep_15_idx_ = -1;
};

extern TbtEngine g_tbt;

} // namespace esperdu
