#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

namespace esperdu {

constexpr size_t kMaxBikes = 6;

struct BikeProfile {
    char name[24] = "VTT Enduro";
    bool is_ebike = false;
    uint16_t wheel_circ_mm = 2288;     // 29"=2300, 27.5"=2180, Mullet=2240 (legacy alias)
    uint16_t wheelCircumferenceMm = 2288; // CSC wheel sensor calibration circumference (mm)
    uint16_t battery_wh = 0;           // 0 for acoustic bike, e.g. 630/720 Wh for e-MTB
    char ebike_proto[16] = "auto";     // "auto", "shimano", "specialized", "giant", "ant_lev", "none"
    uint16_t fork_psi = 95;            // Suspension memo (PSI)
    uint16_t shock_psi = 185;          // Rear shock memo (PSI)
    float tire_front_bar = 1.5f;       // Tire pressure memo (bar)
    float tire_rear_bar = 1.7f;
    float odo_km = 0.0f;               // Total odometer (km)
    float chain_km = 0.0f;             // Chain wear tracker (warn > 1500 km)
    float fork_hours = 0.0f;           // Lower-leg service tracker (warn > 50 h)
};

class BikeGarage {
public:
    bool load();
    bool save();

    size_t count() const { return count_; }
    size_t activeIndex() const { return active_idx_; }
    const BikeProfile& activeBike() const;
    BikeProfile& activeBikeMut();

    void selectNext();
    void selectIndex(size_t idx);
    void recordRideUsage(float delta_km, float delta_hours);
    bool needsMaintenance() const;

    bool fromJson(const char* json_str);
    void toJson(char* out_buf, size_t out_len) const;

private:
    void loadDefaults();

    BikeProfile bikes_[kMaxBikes] = {};
    size_t count_ = 0;
    size_t active_idx_ = 0;
};

extern BikeGarage g_garage;

} // namespace esperdu
