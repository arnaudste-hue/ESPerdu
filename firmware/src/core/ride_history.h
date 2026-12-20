#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

namespace esperdu {

constexpr size_t MAX_RIDE_HISTORY = 32;

struct RideHistoryEntry {
    char filename[48] = "";
    char gpxPath[80] = "";
    char summaryPath[80] = "";
    char fitPath[80] = "";
    char dateStr[20] = "";      // "YYYY-MM-DD HH:MM"
    char bikeName[24] = "";
    float distanceKm = 0.0f;
    float ascentM = 0.0f;
    uint32_t durationS = 0;
    float avgSpeedKmh = 0.0f;
    uint16_t jumpCount = 0;
    uint16_t year = 0;
    uint8_t month = 0;
    uint8_t day = 0;
    bool synced = false;
    bool valid = false;
};

struct RideTotals {
    uint16_t rideCount = 0;
    float distanceKm = 0.0f;
    float ascentM = 0.0f;
    uint32_t durationS = 0;
    uint32_t totalJumps = 0;
};

class RideHistory {
public:
    void clear();

    // Scans SD directory (default "/rides", also checks "/tracks" from GpxRecorder).
    // Loads up to 32 most recent rides and updates week/month/global totals.
    size_t scan(const char* dir_path = "/rides");

    // Adds an entry in-memory (keeps newest-first order, capped at MAX_RIDE_HISTORY).
    bool addEntry(const RideHistoryEntry& entry);

    // Recomputes week (last 7 days), month (same year/month), and global totals.
    void computeTotals(uint16_t current_year, uint8_t current_month, uint8_t current_day);

    size_t count() const { return count_; }
    size_t pendingSyncCount() const;
    const RideHistoryEntry* get(size_t index) const;

    const RideTotals& weekTotals() const { return week_totals_; }
    const RideTotals& monthTotals() const { return month_totals_; }
    const RideTotals& allTimeTotals() const { return all_totals_; }

    // Pure helper: extracts date/time from filenames like "ESPerdu_20261219_104200.json".
    static bool parseDateFromFilename(const char* filename,
                                      uint16_t& year, uint8_t& month, uint8_t& day,
                                      char* date_out, size_t date_out_len);

private:
    void sortNewestFirst();
#ifdef ARDUINO
    void scanDirectory(const char* dir_path);
    bool loadJsonEntry(const char* dir_path, const char* filename, RideHistoryEntry& out);
    bool loadGpxFallbackEntry(const char* dir_path, const char* filename, RideHistoryEntry& out);
#endif

    RideHistoryEntry entries_[MAX_RIDE_HISTORY] = {};
    size_t count_ = 0;

    RideTotals week_totals_{};
    RideTotals month_totals_{};
    RideTotals all_totals_{};
};

extern RideHistory g_ride_history;

} // namespace esperdu
