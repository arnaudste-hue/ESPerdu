#include "ride_history.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <ArduinoJson.h>
#include "telemetry.h"
#include "../storage/sd_manager.h"
#endif

namespace esperdu {

RideHistory g_ride_history;

// Howard Hinnant's civil-to-days algorithm (days since 1970-01-01)
static int32_t daysFromCivil(int32_t y, uint32_t m, uint32_t d) {
    y -= (m <= 2) ? 1 : 0;
    const int32_t era = (y >= 0 ? y : y - 399) / 400;
    const uint32_t yoe = static_cast<uint32_t>(y - era * 400);
    const uint32_t mp = (m > 2U) ? (m - 3U) : (m + 9U);
    const uint32_t doy = (153U * mp + 2U) / 5U + d - 1U;
    const uint32_t doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    return era * 146097 + static_cast<int32_t>(doe) - 719468;
}

static bool isDigitChar(char c) {
    return c >= '0' && c <= '9';
}

static uint32_t parseDigits(const char* s, size_t n) {
    uint32_t val = 0;
    for (size_t i = 0; i < n; ++i) {
        if (!isDigitChar(s[i])) return 0;
        val = val * 10U + static_cast<uint32_t>(s[i] - '0');
    }
    return val;
}

bool RideHistory::parseDateFromFilename(const char* filename,
                                        uint16_t& year, uint8_t& month, uint8_t& day,
                                        char* date_out, size_t date_out_len) {
    if (!filename) return false;
    const size_t len = strlen(filename);

    // Search for YYYYMMDD pattern (optionally followed by _HHMM or _HHMMSS)
    for (size_t i = 0; i + 8 <= len; ++i) {
        bool eight_digits = true;
        for (size_t j = 0; j < 8; ++j) {
            if (!isDigitChar(filename[i + j])) {
                eight_digits = false;
                break;
            }
        }
        if (!eight_digits) continue;

        const uint32_t y = parseDigits(filename + i, 4);
        const uint32_t m = parseDigits(filename + i + 4, 2);
        const uint32_t d = parseDigits(filename + i + 6, 2);
        if (y >= 2020 && y <= 2099 && m >= 1 && m <= 12 && d >= 1 && d <= 31) {
            year = static_cast<uint16_t>(y);
            month = static_cast<uint8_t>(m);
            day = static_cast<uint8_t>(d);

            uint32_t hh = 0;
            uint32_t mm = 0;
            bool has_time = false;
            if (i + 13 <= len && (filename[i + 8] == '_' || filename[i + 8] == '-') &&
                isDigitChar(filename[i + 9]) && isDigitChar(filename[i + 10]) &&
                isDigitChar(filename[i + 11]) && isDigitChar(filename[i + 12])) {
                hh = parseDigits(filename + i + 9, 2);
                mm = parseDigits(filename + i + 11, 2);
                if (hh <= 23 && mm <= 59) has_time = true;
            }

            if (date_out && date_out_len > 0) {
                if (has_time) {
                    snprintf(date_out, date_out_len, "%04u-%02u-%02u %02u:%02u",
                             static_cast<unsigned>(year), static_cast<unsigned>(month),
                             static_cast<unsigned>(day), static_cast<unsigned>(hh),
                             static_cast<unsigned>(mm));
                } else {
                    snprintf(date_out, date_out_len, "%04u-%02u-%02u",
                             static_cast<unsigned>(year), static_cast<unsigned>(month),
                             static_cast<unsigned>(day));
                }
            }
            return true;
        }
    }
    return false;
}

void RideHistory::clear() {
    count_ = 0;
    week_totals_ = RideTotals{};
    month_totals_ = RideTotals{};
    all_totals_ = RideTotals{};
}

void RideHistory::sortNewestFirst() {
    // Simple insertion sort (max 32 elements -> zero heap allocation)
    for (size_t i = 1; i < count_; ++i) {
        RideHistoryEntry key = entries_[i];
        size_t j = i;
        while (j > 0) {
            int cmp = strcmp(entries_[j - 1].dateStr, key.dateStr);
            if (cmp == 0) {
                cmp = strcmp(entries_[j - 1].filename, key.filename);
            }
            if (cmp >= 0) break;
            entries_[j] = entries_[j - 1];
            --j;
        }
        entries_[j] = key;
    }
}

bool RideHistory::addEntry(const RideHistoryEntry& entry) {
    if (!entry.valid) return false;

    // Avoid duplicate gpxPath or filename
    for (size_t i = 0; i < count_; ++i) {
        if (entry.gpxPath[0] != '\0' && strcmp(entries_[i].gpxPath, entry.gpxPath) == 0) {
            entries_[i] = entry;
            sortNewestFirst();
            return true;
        }
        if (entry.filename[0] != '\0' && strcmp(entries_[i].filename, entry.filename) == 0) {
            entries_[i] = entry;
            sortNewestFirst();
            return true;
        }
    }

    if (count_ < MAX_RIDE_HISTORY) {
        entries_[count_++] = entry;
        sortNewestFirst();
        return true;
    }

    // Replace oldest entry if the new one is newer
    sortNewestFirst();
    const RideHistoryEntry& oldest = entries_[count_ - 1];
    int cmp = strcmp(entry.dateStr, oldest.dateStr);
    if (cmp == 0) cmp = strcmp(entry.filename, oldest.filename);
    if (cmp > 0) {
        entries_[count_ - 1] = entry;
        sortNewestFirst();
        return true;
    }
    return false;
}

void RideHistory::computeTotals(uint16_t current_year, uint8_t current_month, uint8_t current_day) {
    week_totals_ = RideTotals{};
    month_totals_ = RideTotals{};
    all_totals_ = RideTotals{};

    const bool has_ref_date = (current_year >= 2020 && current_month >= 1 && current_month <= 12 &&
                               current_day >= 1 && current_day <= 31);
    const int32_t today_days = has_ref_date
                                   ? daysFromCivil(current_year, current_month, current_day)
                                   : 0;

    auto accum = [](RideTotals& t, const RideHistoryEntry& e) {
        t.rideCount++;
        t.distanceKm += e.distanceKm;
        t.ascentM += e.ascentM;
        t.durationS += e.durationS;
        t.totalJumps += e.jumpCount;
    };

    for (size_t i = 0; i < count_; ++i) {
        const RideHistoryEntry& e = entries_[i];
        if (!e.valid) continue;

        accum(all_totals_, e);

        if (has_ref_date && e.year >= 2020 && e.month >= 1 && e.month <= 12 &&
            e.day >= 1 && e.day <= 31) {
            if (e.year == current_year && e.month == current_month) {
                accum(month_totals_, e);
            }
            const int32_t entry_days = daysFromCivil(e.year, e.month, e.day);
            const int32_t diff = today_days - entry_days;
            if (diff >= 0 && diff < 7) {
                accum(week_totals_, e);
            }
        }
    }
}

const RideHistoryEntry* RideHistory::get(size_t index) const {
    if (index >= count_) return nullptr;
    return &entries_[index];
}

size_t RideHistory::pendingSyncCount() const {
    size_t pending = 0;
    for (size_t i = 0; i < count_; ++i) {
        if (entries_[i].valid && !entries_[i].synced) {
            pending++;
        }
    }
    return pending;
}

#ifdef ARDUINO

static void makeStem(const char* filename, char* out, size_t out_len) {
    snprintf(out, out_len, "%s", filename ? filename : "");
    char* dot = strrchr(out, '.');
    if (dot) *dot = '\0';
}

bool RideHistory::loadJsonEntry(const char* dir_path, const char* filename, RideHistoryEntry& out) {
    out = RideHistoryEntry{};
    char full_path[96];
    snprintf(full_path, sizeof(full_path), "%s/%s", dir_path, filename);

    String raw = g_sd.readTextFile(full_path, 4096);
    if (raw.length() == 0) return false;

    JsonDocument doc;
    if (deserializeJson(doc, raw) != DeserializationError::Ok) {
        return false;
    }

    snprintf(out.filename, sizeof(out.filename), "%s", filename);
    snprintf(out.summaryPath, sizeof(out.summaryPath), "%.*s",
             static_cast<int>(sizeof(out.summaryPath) - 1), full_path);

    char stem[48];
    makeStem(filename, stem, sizeof(stem));
    if (doc["gpxPath"].is<const char*>() && doc["gpxPath"].as<const char*>()[0] != '\0') {
        snprintf(out.gpxPath, sizeof(out.gpxPath), "%s", doc["gpxPath"].as<const char*>());
    } else {
        snprintf(out.gpxPath, sizeof(out.gpxPath), "%s/%s.gpx", dir_path, stem);
    }

    if (doc["fitPath"].is<const char*>() && doc["fitPath"].as<const char*>()[0] != '\0') {
        snprintf(out.fitPath, sizeof(out.fitPath), "%s", doc["fitPath"].as<const char*>());
    } else {
        char candidate_fit[80];
        snprintf(candidate_fit, sizeof(candidate_fit), "%s/%s.fit", dir_path, stem);
        if (g_sd.exists(candidate_fit)) {
            snprintf(out.fitPath, sizeof(out.fitPath), "%s", candidate_fit);
        }
    }

    parseDateFromFilename(filename, out.year, out.month, out.day, out.dateStr, sizeof(out.dateStr));
    if (doc["date"].is<const char*>()) {
        snprintf(out.dateStr, sizeof(out.dateStr), "%s", doc["date"].as<const char*>());
        if (out.year == 0 && strlen(out.dateStr) >= 10) {
            out.year = static_cast<uint16_t>(parseDigits(out.dateStr, 4));
            out.month = static_cast<uint8_t>(parseDigits(out.dateStr + 5, 2));
            out.day = static_cast<uint8_t>(parseDigits(out.dateStr + 8, 2));
        }
    }

    const char* bike = doc["bikeName"] | (doc["bike"] | "Velo");
    snprintf(out.bikeName, sizeof(out.bikeName), "%s", bike);

    out.distanceKm = doc["distanceKm"] | (doc["distance_km"] | 0.0f);
    out.ascentM = doc["ascentM"] | (doc["elev_gain_m"] | (doc["ascent_m"] | 0.0f));
    out.durationS = doc["durationS"] | (doc["elapsed_s"] | (doc["duration_s"] | static_cast<uint32_t>(0)));
    out.avgSpeedKmh = doc["avgSpeedKmh"] | (doc["avg_speed_kmh"] | 0.0f);
    out.jumpCount = static_cast<uint16_t>(doc["jumpCount"] | (doc["jump_count"] | static_cast<uint32_t>(0)));
    out.synced = doc["synced"] | false;
    out.valid = true;
    return true;
}

bool RideHistory::loadGpxFallbackEntry(const char* dir_path, const char* filename, RideHistoryEntry& out) {
    out = RideHistoryEntry{};
    snprintf(out.filename, sizeof(out.filename), "%s", filename);
    snprintf(out.gpxPath, sizeof(out.gpxPath), "%s/%s", dir_path, filename);
    snprintf(out.bikeName, sizeof(out.bikeName), "Sortie GPX");

    if (!parseDateFromFilename(filename, out.year, out.month, out.day, out.dateStr, sizeof(out.dateStr))) {
        // Fallback: inspect GPX header for <time>YYYY-MM-DDTHH:MM
        String head = g_sd.readTextFile(out.gpxPath, 512);
        int idx = head.indexOf("<time>");
        if (idx >= 0 && idx + 22 <= static_cast<int>(head.length())) {
            const char* t = head.c_str() + idx + 6;
            out.year = static_cast<uint16_t>(parseDigits(t, 4));
            out.month = static_cast<uint8_t>(parseDigits(t + 5, 2));
            out.day = static_cast<uint8_t>(parseDigits(t + 8, 2));
            uint32_t hh = parseDigits(t + 11, 2);
            uint32_t mm = parseDigits(t + 14, 2);
            snprintf(out.dateStr, sizeof(out.dateStr), "%04u-%02u-%02u %02u:%02u",
                     static_cast<unsigned>(out.year), static_cast<unsigned>(out.month),
                     static_cast<unsigned>(out.day), static_cast<unsigned>(hh),
                     static_cast<unsigned>(mm));
        }
    }

    out.valid = true;
    return true;
}

void RideHistory::scanDirectory(const char* dir_path) {
    if (!dir_path || !g_sd.exists(dir_path)) return;

    // 1. Load JSON ride summaries first
    auto json_files = g_sd.listDir(dir_path, ".json");
    for (const auto& f : json_files) {
        RideHistoryEntry entry;
        if (loadJsonEntry(dir_path, f.name.c_str(), entry)) {
            addEntry(entry);
        }
    }

    // 2. Load standalone GPX files that do not have a matching JSON summary
    auto gpx_files = g_sd.listDir(dir_path, ".gpx");
    for (const auto& f : gpx_files) {
        char expected_gpx[80];
        snprintf(expected_gpx, sizeof(expected_gpx), "%s/%s", dir_path, f.name.c_str());

        bool already_present = false;
        for (size_t i = 0; i < count_; ++i) {
            if (strcmp(entries_[i].gpxPath, expected_gpx) == 0) {
                already_present = true;
                break;
            }
        }
        if (already_present) continue;

        RideHistoryEntry entry;
        if (loadGpxFallbackEntry(dir_path, f.name.c_str(), entry)) {
            addEntry(entry);
        }
    }
}

size_t RideHistory::scan(const char* dir_path) {
    clear();
    if (!g_sd.isReady()) return 0;

    const char* primary = (dir_path && dir_path[0] != '\0') ? dir_path : "/rides";
    scanDirectory(primary);

    // GpxRecorder writes into "/tracks" by default; scan it too when scanning "/rides"
    if (strcmp(primary, "/rides") == 0) {
        scanDirectory("/tracks");
    }

    const auto snap = g_telemetry.getSnapshot();
    computeTotals(snap.year, snap.month, snap.day);
    return count_;
}

#else

size_t RideHistory::scan(const char* dir_path) {
    (void)dir_path;
    return count_;
}

#endif // ARDUINO

} // namespace esperdu
