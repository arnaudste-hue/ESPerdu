#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <math.h>

#ifdef ARDUINO
    #include <freertos/FreeRTOS.h>
    #include <freertos/semphr.h>
#endif

namespace esperdu {

enum class RideState : uint8_t {
    IDLE = 0,
    RECORDING = 1,
    PAUSED = 2
};

enum class EBikeMode : uint8_t {
    OFF = 0,
    ECO = 1,
    TRAIL = 2,
    BOOST = 3,
    WALK = 4,
    UNKNOWN = 5
};

enum class PowerProfile : uint8_t {
    PERFORMANCE = 0,   // Full AMOLED, 5Hz GNSS, 240 MHz
    TRAIL_ECO = 1,     // Auto-dim after 30s, 1Hz GNSS, 80 MHz cruise
    RAID_SLEEP = 2     // Auto-sleep display after 20s, wake on TBT/motion/btn
};

enum class TurnType : uint8_t {
    NONE = 0,
    STRAIGHT,
    SLIGHT_LEFT,
    LEFT,
    SHARP_LEFT,
    SLIGHT_RIGHT,
    RIGHT,
    SHARP_RIGHT,
    UTURN,
    FINISH
};

enum class CrashState : uint8_t {
    IDLE = 0,
    IMPACT_CHECK = 1,  // 5s post-impact immobility verification (prevents jump false alarms)
    COUNTDOWN = 2,     // 30s loud buzzer + visual cancel countdown
    SOS_SENT = 3       // SOS transmitted over ESP-NOW/LoRa + ICE medical card + Morse beacon
};

struct LoRaPeer {
    char callsign[12];
    double lat;
    double lon;
    float alt_m;
    int16_t rssi;
    uint32_t last_seen_ms;
    bool sos;
    bool valid;
};

constexpr size_t MAX_LORA_PEERS = 8;

struct TelemetrySnapshot {
    // --- GNSS ---
    bool gnss_fix = false;
    uint8_t gnss_sats = 0;
    float gnss_hdop = 99.9f;
    double lat = 48.0793;       // Default: Vosges / Ballon d'Alsace trailhead
    double lon = 6.8453;
    float gnss_alt_m = 0.0f;
    float speed_kmh = 0.0f;
    float heading_deg = 0.0f;
    uint8_t gnss_signal_bars = 0; // 0..4
    uint8_t gnss_rate_hz = 1;     // Active u-blox rate (1 Hz default, 5 Hz manual Speciale D-)
    uint32_t gnss_fallback_ms = 0; // millis() timestamp of last auto 5Hz->1Hz switch

    // --- Barometer & Altitude Fusion ---
    bool baro_ok = false;
    float pressure_hpa = 1013.25f;
    float temperature_c = 20.0f;
    float altitude_m = 0.0f;      // Fused baro + GNSS altitude
    float grade_pct = 0.0f;       // Smoothed slope in %
    float elev_gain_m = 0.0f;     // Session D+
    float elev_loss_m = 0.0f;     // Session D-

    // --- Heart Rate (BLE 0x180D) ---
    bool hr_connected = false;
    uint16_t hr_bpm = 0;
    uint8_t hr_zone = 0;          // 0=none, 1..5
    char hr_device_name[24] = "Non connecté";

    // --- E-Bike (BLE / ANT+ LEV) ---
    bool ebike_connected = false;
    uint8_t ebike_battery_pct = 0;
    EBikeMode ebike_mode = EBikeMode::UNKNOWN;
    uint16_t ebike_range_km = 0;
    uint16_t cadence_rpm = 0;
    uint16_t rider_power_w = 0;
    char ebike_provider_name[24] = "Aucun VAE";

    // --- Ride & Navigation ---
    RideState ride_state = RideState::IDLE;
    uint32_t ride_elapsed_s = 0;
    uint32_t ride_moving_s = 0;
    float ride_distance_m = 0.0f;
    float ride_avg_speed_kmh = 0.0f;
    float ride_max_speed_kmh = 0.0f;
    uint16_t lap_count = 0;

    // Active GPX Track navigation metrics
    bool gpx_loaded = false;
    char gpx_name[40] = "";
    float gpx_progress_m = 0.0f;
    float gpx_total_dist_m = 0.0f;
    float gpx_remaining_dplus_m = 0.0f;
    float gpx_off_track_m = 0.0f;
    bool gpx_off_track_alert = false;

    // --- Jalon 02: Turn-By-Turn (TBT) Navigation ---
    TurnType tbt_turn = TurnType::NONE;
    float tbt_dist_m = 0.0f;
    bool tbt_alert_active = false;

    // --- Jalon 03: Race Ghost / Enduro Spéciale ---
    bool ghost_active = false;
    float ghost_delta_s = 0.0f;       // Negative = ahead of ghost (green), Positive = behind (red)
    float ghost_dist_m = 0.0f;
    double ghost_lat = 0.0;
    double ghost_lon = 0.0;
    bool ghost_has_pos = false;
    uint32_t segment_elapsed_ms = 0;

    // --- Jalon 03: ESP-NOW Kiroule & Parking Join ---
    bool espnow_ok = false;
    bool kiroule_join_active = false;
    uint8_t kiroule_join_rem_s = 0;
    uint16_t kiroule_group_id = 0x4846; // Default "HF" (HFR) group

    // --- System & Power ---
    uint8_t battery_pct = 100;
    uint16_t battery_mv = 4150;
    bool usb_charging = false;
    bool touch_locked = false;
    uint8_t brightness = 210;     // 0..255
    PowerProfile power_profile = PowerProfile::TRAIL_ECO;
    bool screen_eco_off = false;  // True when AMOLED is in SLPIN while Core 0/sensors stay active
    bool sd_ready = false;
    bool wifi_ap_active = false;
    char wifi_ip[20] = "192.168.4.1";
    bool demo_mode = false;
    bool crash_alert_active = false;
    uint8_t crash_countdown_s = 0;
    CrashState crash_state = CrashState::IDLE;

    // --- Active Bike & Maintenance ---
    char active_bike_name[24] = "SC Tallboy 29";
    bool active_bike_is_ebike = false;
    bool bike_maint_alert = false;

    // --- MTB Jumps & Trail Roughness (QMI8658) ---
    uint16_t jump_count = 0;
    float last_jump_air_s = 0.0f;
    float last_jump_dist_m = 0.0f;
    float best_jump_dist_m = 0.0f;
    uint32_t last_jump_ms = 0;
    float trail_grit_rms = 0.0f;

    // --- RTC Clock ---
    uint8_t hour = 10;
    uint8_t minute = 42;
    uint8_t second = 0;
    uint16_t year = 2026;
    uint8_t month = 12;
    uint8_t day = 19;

    // --- LoRa / Kiroule (Version C) ---
    bool lora_ok = false;
    int16_t lora_last_rssi = 0;
    uint8_t lora_peer_count = 0;
    bool lora_sos_active = false;
    LoRaPeer lora_peers[MAX_LORA_PEERS] = {};

    // --- Laps ---
    uint16_t lap_number = 0;
    float lap_dist_m = 0.0f;
    uint32_t lap_duration_s = 0;

    // --- BLE Radar & Electronic Drivetrain ---
    bool radar_connected = false;
    uint8_t radar_vehicles = 0;
    uint8_t radar_threat = 0;
    bool drivetrain_connected = false;
    char gear_ratio[12] = "--";
    uint8_t drivetrain_batt_pct = 0;

    // --- ClimbPro & Activity Profile ---
    bool climb_active = false;
    float climb_rem_dist_m = 0.0f;
    float climb_rem_gain_m = 0.0f;
    uint8_t activity_profile = 0;
};

// Pure math helpers (unit-testable on host & target)
uint8_t computeHrZone(uint16_t bpm, uint16_t max_hr);
const char* ebikeModeToString(EBikeMode mode);
double haversineDistanceM(double lat1, double lon1, double lat2, double lon2);
float initialBearingDeg(double lat1, double lon1, double lat2, double lon2);
uint8_t lipoVoltageToPercent(uint16_t mv);

class TelemetryStore {
public:
    void init();
    TelemetrySnapshot getSnapshot() const;

    // Functional atomic updater
    template <typename Fn>
    void update(Fn&& fn) {
        lock();
        fn(data_);
        unlock();
    }

private:
    void lock() const;
    void unlock() const;

    TelemetrySnapshot data_{};
#ifdef ARDUINO
    mutable SemaphoreHandle_t mutex_ = nullptr;
#endif
};

extern TelemetryStore g_telemetry;

} // namespace esperdu
