#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "telemetry.h"

namespace esperdu {

constexpr size_t kMaxCustomPages = 3;
constexpr size_t kMaxFieldsPerPage = 6;

enum class CustomLayout : uint8_t {
    GRID_2X2 = 0,       // 4 large cards
    GRID_2X3 = 1,       // 6 balanced cards
    HERO_1_PLUS_4 = 2   // 1 huge top card + 4 bottom cards (2x2)
};

enum class DataFieldId : uint8_t {
    SPEED = 0,
    AVG_SPEED,
    MAX_SPEED,
    HEART_RATE,
    HR_ZONE,
    EBIKE_BATT,
    EBIKE_MODE,
    EBIKE_RANGE,
    CADENCE,
    POWER_W,
    ALTITUDE,
    GRADE_PCT,
    ELEV_GAIN,
    ELEV_LOSS,
    REM_DPLUS,
    DISTANCE,
    TIMER,
    CLOCK,
    TEMP_C,
    GPS_BATTERY,
    JUMPS_COUNT,
    BEST_JUMP,
    TRAIL_GRIT,
    GHOST_DELTA,
    LAP_TIME,
    LAP_DIST,
    GEAR_RATIO,
    CLIMB_REM,
    COUNT
};

struct CustomPageConfig {
    bool enabled = false;
    char title[24] = "Ecran Perso";
    CustomLayout layout = CustomLayout::HERO_1_PLUS_4;
    DataFieldId fields[kMaxFieldsPerPage] = {
        DataFieldId::SPEED, DataFieldId::HEART_RATE, DataFieldId::EBIKE_BATT,
        DataFieldId::ELEV_GAIN, DataFieldId::GRADE_PCT, DataFieldId::DISTANCE
    };
};

struct FormattedMetric {
    const char* label;
    char value[24];
    const char* unit;
    uint32_t accent_hex;
};

FormattedMetric formatDataField(DataFieldId id, const TelemetrySnapshot& snap);

class CustomScreensManager {
public:
    bool load();
    bool save();

    const CustomPageConfig& page(size_t idx) const;
    size_t enabledCount() const;
    int nthEnabledPageIndex(size_t n) const;
    uint32_t revision() const { return revision_; }

    bool fromJson(const char* json_str);
    void toJson(char* out_buf, size_t out_len) const;

private:
    void loadDefaults();
    CustomPageConfig pages_[kMaxCustomPages] = {};
    uint32_t revision_ = 1;
};

extern CustomScreensManager g_custom_screens;

} // namespace esperdu
