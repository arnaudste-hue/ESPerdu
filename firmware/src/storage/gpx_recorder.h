#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../core/telemetry.h"

namespace esperdu {

// Pure GPX 1.1 trackpoint formatter (host-testable)
size_t formatGpxTrackpoint(char* out, size_t out_len, const TelemetrySnapshot& snap);

class GpxRecorder {
public:
    bool startNewRide();
    void togglePause();
    bool stopAndClose();
    void update();

    bool isRecording() const { return active_ && !paused_; }
    bool isActive() const { return active_; }
    const char* currentPath() const { return path_; }

private:
    void writeRideSummaryJson(const TelemetrySnapshot& snap);

    bool active_ = false;
    bool paused_ = false;
    bool auto_paused_ = false;
    uint8_t low_speed_secs_ = 0;
    char path_[64] = "";
    uint32_t last_point_ms_ = 0;
    uint32_t last_sec_ms_ = 0;
    uint32_t points_written_ = 0;
};

extern GpxRecorder g_recorder;

} // namespace esperdu
