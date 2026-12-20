#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../core/telemetry.h"

#ifdef ARDUINO
#include <FS.h>
#endif

namespace esperdu {

enum class RecorderState : uint8_t {
    IDLE = 0,
    RECORDING = 1,
    PAUSED = 2,
    FINALIZING = 3
};

// Pure GPX 1.1 trackpoint formatter (host-testable)
size_t formatGpxTrackpoint(char* out, size_t out_len, const TelemetrySnapshot& snap);

class GpxRecorder {
public:
    static constexpr uint32_t kFlushIntervalMs = 30000;

    bool startNewRide();
    void pause();
    void resume();
    void togglePause();
    bool stopAndClose();
    bool discardAndDelete();
    void update();

    void setFitPath(const char* fit_path);
    static bool markSummarySynced(const char* json_path);

    RecorderState state() const { return state_; }
    bool isRecording() const { return state_ == RecorderState::RECORDING; }
    bool isPaused() const { return state_ == RecorderState::PAUSED; }
    bool isActive() const {
        return state_ == RecorderState::RECORDING || state_ == RecorderState::PAUSED;
    }

    const char* currentPath() const { return path_; }
    const char* currentSummaryPath() const { return summary_path_; }
    const char* currentFitPath() const { return fit_path_; }
    uint32_t pointsWritten() const { return points_written_; }

    uint16_t sessionAvgHr() const {
        return (hr_samples_ > 0) ? static_cast<uint16_t>(hr_sum_ / hr_samples_) : 0;
    }
    uint16_t sessionMaxHr() const { return max_hr_; }

private:
    void buildSummaryPath();
    void writeRideSummaryJson(const TelemetrySnapshot& snap);
    void flushIfDue(uint32_t now_ms);
    void closeGpxFile();

    RecorderState state_ = RecorderState::IDLE;
    bool auto_paused_ = false;
    uint8_t low_speed_secs_ = 0;

    char path_[80] = "";
    char summary_path_[80] = "";
    char fit_path_[80] = "";

    uint32_t last_point_ms_ = 0;
    uint32_t last_sec_ms_ = 0;
    uint32_t last_flush_ms_ = 0;
    uint32_t points_written_ = 0;

    // Session HR accumulators for accurate summary
    uint32_t hr_sum_ = 0;
    uint32_t hr_samples_ = 0;
    uint16_t max_hr_ = 0;

#ifdef ARDUINO
    File gpx_file_{};
#endif
};

extern GpxRecorder g_recorder;

} // namespace esperdu
