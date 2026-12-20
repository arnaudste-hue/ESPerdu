#include "fit_writer.h"

#include <stdio.h>
#include <string.h>
#include <math.h>

#ifdef ARDUINO
#include <Arduino.h>
#include "sd_manager.h"
#endif

namespace esperdu {

namespace {

// Official Garmin FIT CRC-16 nibble lookup table
constexpr uint16_t kFitCrcTable[16] = {
    0x0000, 0xCC01, 0xD801, 0x1400, 0xF001, 0x3C00, 0x2800, 0xE401,
    0xA001, 0x6C00, 0x7800, 0xB400, 0x5000, 0x9C01, 0x8801, 0x4400
};

// FIT Base Types
constexpr uint8_t FIT_BASE_ENUM    = 0x00;
constexpr uint8_t FIT_BASE_SINT8   = 0x01;
constexpr uint8_t FIT_BASE_UINT8   = 0x02;
constexpr uint8_t FIT_BASE_SINT16  = 0x83;
constexpr uint8_t FIT_BASE_UINT16  = 0x84;
constexpr uint8_t FIT_BASE_SINT32  = 0x85;
constexpr uint8_t FIT_BASE_UINT32  = 0x86;
constexpr uint8_t FIT_BASE_UINT32Z = 0x8C;

// FIT Global Message Numbers
constexpr uint16_t FIT_MESG_FILE_ID  = 0;
constexpr uint16_t FIT_MESG_SESSION  = 18;
constexpr uint16_t FIT_MESG_LAP      = 19;
constexpr uint16_t FIT_MESG_RECORD   = 20;
constexpr uint16_t FIT_MESG_EVENT    = 21;
constexpr uint16_t FIT_MESG_ACTIVITY = 34;

// Local message numbers (0..15)
constexpr uint8_t LOCAL_FILE_ID  = 0;
constexpr uint8_t LOCAL_EVENT    = 1;
constexpr uint8_t LOCAL_RECORD   = 2;
constexpr uint8_t LOCAL_LAP      = 3;
constexpr uint8_t LOCAL_SESSION  = 4;
constexpr uint8_t LOCAL_ACTIVITY = 5;

void putU16(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFF);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

void putS16(uint8_t* p, int16_t v) {
    putU16(p, static_cast<uint16_t>(v));
}

void putU32(uint8_t* p, uint32_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFF);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFF);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFF);
}

void putS32(uint8_t* p, int32_t v) {
    putU32(p, static_cast<uint32_t>(v));
}

uint16_t clampU16(double v) {
    if (v <= 0.0) return 0;
    if (v >= 65534.0) return 65534;
    return static_cast<uint16_t>(v + 0.5);
}

uint32_t clampU32(double v) {
    if (v <= 0.0) return 0;
    if (v >= 4294967294.0) return 4294967294UL;
    return static_cast<uint32_t>(v + 0.5);
}

int16_t clampS16(double v) {
    if (v < -32767.0) return -32767;
    if (v > 32766.0) return 32766;
    return static_cast<int16_t>(v >= 0.0 ? (v + 0.5) : (v - 0.5));
}

// Howard Hinnant's civil date to days since 1970-01-01 (UTC, timezone-independent)
int64_t daysFromCivil(int y, unsigned m, unsigned d) {
    y -= (m <= 2) ? 1 : 0;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return static_cast<int64_t>(era) * 146097LL + static_cast<int64_t>(doe) - 719468LL;
}

} // namespace

uint16_t fitCrc16Update(uint16_t crc, uint8_t byte) {
    uint16_t tmp = kFitCrcTable[crc & 0x0F];
    crc = static_cast<uint16_t>((crc >> 4) & 0x0FFF);
    crc = static_cast<uint16_t>(crc ^ tmp ^ kFitCrcTable[byte & 0x0F]);

    tmp = kFitCrcTable[crc & 0x0F];
    crc = static_cast<uint16_t>((crc >> 4) & 0x0FFF);
    crc = static_cast<uint16_t>(crc ^ tmp ^ kFitCrcTable[(byte >> 4) & 0x0F]);
    return crc;
}

uint16_t fitCrc16Buffer(const uint8_t* data, size_t len, uint16_t initCrc) {
    uint16_t crc = initCrc;
    if (!data) return crc;
    for (size_t i = 0; i < len; ++i) {
        crc = fitCrc16Update(crc, data[i]);
    }
    return crc;
}

uint32_t dateTimeToFitTimestamp(uint16_t year, uint8_t month, uint8_t day,
                                uint8_t hour, uint8_t minute, uint8_t second) {
    if (year < 1990 || month < 1 || month > 12 || day < 1 || day > 31) {
        return 0;
    }
    const int64_t days = daysFromCivil(static_cast<int>(year), month, day);
    const int64_t unixTs = days * 86400LL +
                           static_cast<int64_t>(hour) * 3600LL +
                           static_cast<int64_t>(minute) * 60LL +
                           static_cast<int64_t>(second);
    if (unixTs <= static_cast<int64_t>(FIT_EPOCH_UNIX_OFFSET)) {
        return 0;
    }
    return static_cast<uint32_t>(unixTs - static_cast<int64_t>(FIT_EPOCH_UNIX_OFFSET));
}

int32_t degreesToSemicircles(double degrees) {
    if (!isfinite(degrees)) return 0x7FFFFFFF;
    constexpr double kScale = 2147483648.0 / 180.0; // 2^31 / 180
    return static_cast<int32_t>(degrees * kScale);
}

void buildFitHeader(uint8_t outHeader14[14], uint32_t dataSize) {
    outHeader14[0] = 14;         // Header size
    outHeader14[1] = 0x20;       // Protocol version 2.0
    putU16(&outHeader14[2], 2140); // Profile version 21.40
    putU32(&outHeader14[4], dataSize);
    outHeader14[8]  = '.';
    outHeader14[9]  = 'F';
    outHeader14[10] = 'I';
    outHeader14[11] = 'T';
    const uint16_t hdrCrc = fitCrc16Buffer(outHeader14, 12, 0);
    putU16(&outHeader14[12], hdrCrc);
}

FitWriter g_fit_writer;

bool FitWriter::writeDataBytes(const uint8_t* buf, size_t len) {
    if (!open_ || !buf || len == 0) return false;
#ifdef ARDUINO
    if (file_.write(buf, len) != len) {
        return false;
    }
#endif
    data_crc_ = fitCrc16Buffer(buf, len, data_crc_);
    data_size_ += static_cast<uint32_t>(len);
    return true;
}

bool FitWriter::writeDefinition(uint8_t localMsg, uint16_t globalMsg, const uint8_t* fieldDefs, uint8_t fieldCount) {
    uint8_t hdr[6];
    hdr[0] = static_cast<uint8_t>(0x40 | (localMsg & 0x0F)); // Definition header
    hdr[1] = 0x00;                                           // Reserved
    hdr[2] = 0x00;                                           // Architecture: Little Endian
    putU16(&hdr[3], globalMsg);
    hdr[5] = fieldCount;

    if (!writeDataBytes(hdr, sizeof(hdr))) return false;
    return writeDataBytes(fieldDefs, static_cast<size_t>(fieldCount) * 3);
}

bool FitWriter::writeFileIdMessage(uint32_t createTs) {
    static constexpr uint8_t kFields[] = {
        0, 1, FIT_BASE_ENUM,    // type = 4 (activity)
        1, 2, FIT_BASE_UINT16,  // manufacturer = 255 (development)
        2, 2, FIT_BASE_UINT16,  // product = 1 (ESPerdu)
        3, 4, FIT_BASE_UINT32Z, // serial_number
        4, 4, FIT_BASE_UINT32   // time_created
    };
    if (!writeDefinition(LOCAL_FILE_ID, FIT_MESG_FILE_ID, kFields, 5)) return false;

    uint8_t msg[1 + 13];
    msg[0] = LOCAL_FILE_ID;
    msg[1] = 4;                         // file = activity
    putU16(&msg[2], 255);               // manufacturer = development
    putU16(&msg[4], 1);                 // product = ESPerdu
    putU32(&msg[6], 0x45535031UL);      // serial_number ("ESP1")
    putU32(&msg[10], createTs);
    return writeDataBytes(msg, sizeof(msg));
}

bool FitWriter::begin(const char* customPath, uint32_t startFitTs, uint8_t subSport) {
    if (open_) return false;

    data_size_ = 0;
    data_crc_ = 0;
    record_count_ = 0;
    lap_count_ = 0;
    sub_sport_ = subSport;
    start_ts_ = startFitTs;
    last_ts_ = startFitTs;
    paused_ = false;
    pause_start_ts_ = 0;
    records_since_flush_ = 0;
#ifdef ARDUINO
    last_flush_ms_ = millis();
#else
    last_flush_ms_ = 0;
#endif
    def_event_written_ = false;
    def_record_written_ = false;
    def_lap_written_ = false;
    session_stats_ = StatsAccum{};
    lap_stats_ = StatsAccum{};
    session_stats_.startTs = startFitTs;
    lap_stats_.startTs = startFitTs;

#ifdef ARDUINO
    if (!g_sd.isReady()) return false;
    if (!g_sd.fs().exists("/rides")) {
        g_sd.fs().mkdir("/rides");
    }

    if (customPath && customPath[0] != '\0') {
        snprintf(path_, sizeof(path_), "%s", customPath);
    } else {
        // Pick next available /rides/ride_XXXX.fit
        bool found = false;
        for (uint16_t idx = 1; idx <= 9999; ++idx) {
            snprintf(path_, sizeof(path_), "/rides/ride_%04u.fit", static_cast<unsigned>(idx));
            if (!g_sd.fs().exists(path_)) {
                found = true;
                break;
            }
        }
        if (!found) {
            snprintf(path_, sizeof(path_), "/rides/ride_9999.fit");
        }
    }

    file_ = g_sd.fs().open(path_, FILE_WRITE);
    if (!file_) {
        path_[0] = '\0';
        return false;
    }

    // Write 14-byte placeholder header (updated with exact data_size + CRC on finish())
    uint8_t header[14];
    buildFitHeader(header, 0);
    if (file_.write(header, sizeof(header)) != sizeof(header)) {
        file_.close();
        return false;
    }
#else
    snprintf(path_, sizeof(path_), "%s", (customPath && customPath[0]) ? customPath : "/rides/ride_0001.fit");
#endif

    open_ = true;
    if (!writeFileIdMessage(startFitTs)) {
#ifdef ARDUINO
        file_.close();
#endif
        open_ = false;
        return false;
    }

    if (!writeEvent(startFitTs, FIT_EVENT_TYPE_START)) {
#ifdef ARDUINO
        file_.close();
#endif
        open_ = false;
        return false;
    }

#ifdef ARDUINO
    Serial.printf("[FIT] Started FIT v2.0 recording: %s\n", path_);
#endif
    return true;
}

bool FitWriter::pause(uint32_t fitTs) {
    if (!open_ || paused_) return false;
    const uint32_t ts = (fitTs > 0) ? fitTs : last_ts_;
    if (!writeEvent(ts, FIT_EVENT_TYPE_STOP)) return false;
    paused_ = true;
    pause_start_ts_ = ts;
#ifdef ARDUINO
    if (file_) {
        file_.flush();
        records_since_flush_ = 0;
        last_flush_ms_ = millis();
    }
#endif
    return true;
}

bool FitWriter::resume(uint32_t fitTs) {
    if (!open_ || !paused_) return false;
    const uint32_t ts = (fitTs > 0) ? fitTs : last_ts_;
    if (ts > pause_start_ts_ && pause_start_ts_ > 0) {
        const uint32_t delta = ts - pause_start_ts_;
        session_stats_.pausedS += delta;
        lap_stats_.pausedS += delta;
    }
    paused_ = false;
    pause_start_ts_ = 0;
    return writeEvent(ts, FIT_EVENT_TYPE_START);
}

bool FitWriter::discardAndDelete() {
#ifdef ARDUINO
    if (open_ && file_) {
        file_.close();
    }
    if (path_[0] != '\0' && g_sd.isReady() && g_sd.exists(path_)) {
        g_sd.removeFile(path_);
        Serial.printf("[FIT] Discarded and deleted: %s\n", path_);
    }
#endif
    open_ = false;
    paused_ = false;
    pause_start_ts_ = 0;
    data_size_ = 0;
    data_crc_ = 0;
    record_count_ = 0;
    lap_count_ = 0;
    records_since_flush_ = 0;
    path_[0] = '\0';
    return true;
}

bool FitWriter::writeEvent(uint32_t fitTs, uint8_t eventType) {
    if (!open_) return false;
    if (!def_event_written_) {
        static constexpr uint8_t kFields[] = {
            253, 4, FIT_BASE_UINT32, // timestamp
            0,   1, FIT_BASE_ENUM,   // event (0 = timer)
            1,   1, FIT_BASE_ENUM,   // event_type (0=start, 1=stop, 4=stop_all)
            4,   1, FIT_BASE_UINT8   // event_group
        };
        if (!writeDefinition(LOCAL_EVENT, FIT_MESG_EVENT, kFields, 4)) return false;
        def_event_written_ = true;
    }

    uint8_t msg[1 + 7];
    msg[0] = LOCAL_EVENT;
    putU32(&msg[1], fitTs);
    msg[5] = 0; // timer event
    msg[6] = eventType;
    msg[7] = 0; // event_group
    if (fitTs > last_ts_) last_ts_ = fitTs;
    return writeDataBytes(msg, sizeof(msg));
}

void FitWriter::updateStats(StatsAccum& acc, const FitRecordData& rec) {
    if (acc.startTs == 0 && rec.fitTimestamp > 0) {
        acc.startTs = rec.fitTimestamp;
        acc.startDistM = rec.distanceM;
    }
    if (rec.distanceM > acc.lastDistM) {
        acc.lastDistM = rec.distanceM;
    }
    if (rec.speedMps > acc.maxSpeedMps) {
        acc.maxSpeedMps = rec.speedMps;
    }
    acc.speedSumMps += rec.speedMps;
    acc.speedSamples++;

    if (rec.heartRateBpm > 0) {
        acc.hrSum += rec.heartRateBpm;
        acc.hrSamples++;
        if (rec.heartRateBpm > acc.maxHr) acc.maxHr = rec.heartRateBpm;
    }
    if (rec.cadenceRpm > 0) {
        acc.cadSum += rec.cadenceRpm;
        acc.cadSamples++;
    }
    if (rec.powerW > 0) {
        acc.powerSum += rec.powerW;
        acc.powerSamples++;
    }
    if (acc.hasAlt) {
        const float dAlt = rec.altitudeM - acc.lastAltM;
        if (dAlt > 0.5f) {
            acc.ascentM += dAlt;
            acc.lastAltM = rec.altitudeM;
        } else if (dAlt < -0.5f) {
            acc.descentM += -dAlt;
            acc.lastAltM = rec.altitudeM;
        }
    } else {
        acc.lastAltM = rec.altitudeM;
        acc.hasAlt = true;
    }
}

bool FitWriter::writeRecord(const TelemetrySnapshot& snap) {
    FitRecordData rec{};
    rec.fitTimestamp = dateTimeToFitTimestamp(snap.year, snap.month, snap.day,
                                              snap.hour, snap.minute, snap.second);
    if (rec.fitTimestamp == 0) {
        rec.fitTimestamp = (last_ts_ > 0) ? (last_ts_ + 1) : 1;
    }
    rec.hasPosition = snap.gnss_fix;
    rec.lat = snap.lat;
    rec.lon = snap.lon;
    rec.altitudeM = snap.altitude_m;
    rec.distanceM = snap.ride_distance_m;
    rec.speedMps = snap.speed_kmh / 3.6f;
    rec.heartRateBpm = (snap.hr_connected && snap.hr_bpm > 0 && snap.hr_bpm <= 250)
                           ? static_cast<uint8_t>(snap.hr_bpm)
                           : 0;
    rec.cadenceRpm = (snap.cadence_rpm > 0 && snap.cadence_rpm <= 250)
                         ? static_cast<uint8_t>(snap.cadence_rpm)
                         : 0;
    rec.powerW = snap.rider_power_w;
    rec.gradePct = snap.grade_pct;
    if (snap.baro_ok && snap.temperature_c >= -60.0f && snap.temperature_c <= 80.0f) {
        rec.temperatureC = static_cast<int8_t>(snap.temperature_c);
    }
    rec.hasEBikeBattery = snap.ebike_connected;
    rec.ebikeBatteryPct = snap.ebike_battery_pct;
    return writeRecordRaw(rec);
}

bool FitWriter::writeRecordRaw(const FitRecordData& rec) {
    if (!open_ || paused_) return false;
    if (!def_record_written_) {
        static constexpr uint8_t kFields[] = {
            253, 4, FIT_BASE_UINT32, // timestamp
            0,   4, FIT_BASE_SINT32, // position_lat (semicircles)
            1,   4, FIT_BASE_SINT32, // position_long (semicircles)
            2,   2, FIT_BASE_UINT16, // altitude (scale 5, offset 500)
            3,   1, FIT_BASE_UINT8,  // heart_rate (bpm)
            4,   1, FIT_BASE_UINT8,  // cadence (rpm)
            5,   4, FIT_BASE_UINT32, // distance (scale 100 -> cm)
            6,   2, FIT_BASE_UINT16, // speed (scale 1000 -> mm/s)
            7,   2, FIT_BASE_UINT16, // power (W)
            9,   2, FIT_BASE_SINT16, // grade (scale 100 -> 0.01%)
            13,  1, FIT_BASE_SINT8,  // temperature (C)
            73,  4, FIT_BASE_UINT32, // enhanced_speed (scale 1000)
            78,  4, FIT_BASE_UINT32, // enhanced_altitude (scale 5, offset 500)
            81,  1, FIT_BASE_UINT8   // battery_soc (scale 2 -> 0.5%, e-bike battery)
        };
        if (!writeDefinition(LOCAL_RECORD, FIT_MESG_RECORD, kFields, 14)) return false;
        def_record_written_ = true;
    }

    if (start_ts_ == 0 && rec.fitTimestamp > 0) {
        start_ts_ = rec.fitTimestamp;
        session_stats_.startTs = rec.fitTimestamp;
        lap_stats_.startTs = rec.fitTimestamp;
    }
    if (rec.fitTimestamp >= last_ts_) {
        last_ts_ = rec.fitTimestamp;
    }

    const int32_t latSemi = rec.hasPosition ? degreesToSemicircles(rec.lat) : 0x7FFFFFFF;
    const int32_t lonSemi = rec.hasPosition ? degreesToSemicircles(rec.lon) : 0x7FFFFFFF;
    const double altScaled = (static_cast<double>(rec.altitudeM) + 500.0) * 5.0;
    const uint16_t alt16 = clampU16(altScaled);
    const uint32_t alt32 = clampU32(altScaled);
    const uint32_t distCm = clampU32(static_cast<double>(rec.distanceM) * 100.0);
    const double spdScaled = static_cast<double>(rec.speedMps) * 1000.0;
    const uint16_t spd16 = clampU16(spdScaled);
    const uint32_t spd32 = clampU32(spdScaled);
    const int16_t gradeScaled = clampS16(static_cast<double>(rec.gradePct) * 100.0);
    const uint8_t battSoc = (rec.hasEBikeBattery && rec.ebikeBatteryPct <= 100)
                                ? static_cast<uint8_t>(rec.ebikeBatteryPct * 2)
                                : 0xFF;

    uint8_t msg[1 + 36];
    size_t idx = 0;
    msg[idx++] = LOCAL_RECORD;
    putU32(&msg[idx], rec.fitTimestamp); idx += 4;
    putS32(&msg[idx], latSemi);          idx += 4;
    putS32(&msg[idx], lonSemi);          idx += 4;
    putU16(&msg[idx], alt16);            idx += 2;
    msg[idx++] = rec.heartRateBpm > 0 ? rec.heartRateBpm : 0xFF;
    msg[idx++] = rec.cadenceRpm > 0 ? rec.cadenceRpm : 0xFF;
    putU32(&msg[idx], distCm);           idx += 4;
    putU16(&msg[idx], spd16);            idx += 2;
    putU16(&msg[idx], rec.powerW > 0 ? rec.powerW : 0xFFFF); idx += 2;
    putS16(&msg[idx], gradeScaled);      idx += 2;
    msg[idx++] = static_cast<uint8_t>(rec.temperatureC);
    putU32(&msg[idx], spd32);            idx += 4;
    putU32(&msg[idx], alt32);            idx += 4;
    msg[idx++] = battSoc;

    if (!writeDataBytes(msg, idx)) return false;
    record_count_++;
    records_since_flush_++;
    updateStats(session_stats_, rec);
    updateStats(lap_stats_, rec);

#ifdef ARDUINO
    // Periodic safe flush (every 30 records or 30 seconds) to minimize data loss on power cut
    const uint32_t nowMs = millis();
    if (file_ && (records_since_flush_ >= 30 || (nowMs - last_flush_ms_) >= 30000UL)) {
        file_.flush();
        records_since_flush_ = 0;
        last_flush_ms_ = nowMs;
    }
#endif
    return true;
}

bool FitWriter::writeLapInternal(uint32_t endTs, uint8_t lapTrigger) {
    if (!def_lap_written_) {
        static constexpr uint8_t kFields[] = {
            253, 4, FIT_BASE_UINT32, // timestamp
            2,   4, FIT_BASE_UINT32, // start_time
            7,   4, FIT_BASE_UINT32, // total_elapsed_time (ms)
            8,   4, FIT_BASE_UINT32, // total_timer_time (ms)
            9,   4, FIT_BASE_UINT32, // total_distance (cm)
            13,  2, FIT_BASE_UINT16, // avg_speed (mm/s)
            14,  2, FIT_BASE_UINT16, // max_speed (mm/s)
            15,  1, FIT_BASE_UINT8,  // avg_heart_rate
            16,  1, FIT_BASE_UINT8,  // max_heart_rate
            17,  1, FIT_BASE_UINT8,  // avg_cadence
            19,  2, FIT_BASE_UINT16, // avg_power
            21,  2, FIT_BASE_UINT16, // total_ascent (m)
            22,  2, FIT_BASE_UINT16, // total_descent (m)
            24,  1, FIT_BASE_ENUM,   // lap_trigger
            25,  1, FIT_BASE_ENUM    // sport
        };
        if (!writeDefinition(LOCAL_LAP, FIT_MESG_LAP, kFields, 15)) return false;
        def_lap_written_ = true;
    }

    const uint32_t lapStart = lap_stats_.startTs > 0 ? lap_stats_.startTs : start_ts_;
    const uint32_t elapsedS = (endTs >= lapStart) ? (endTs - lapStart) : 0;
    const uint32_t activePauseS = (paused_ && pause_start_ts_ > 0 && endTs > pause_start_ts_)
                                      ? (endTs - pause_start_ts_)
                                      : 0;
    const uint32_t totalPauseS = lap_stats_.pausedS + activePauseS;
    const uint32_t timerS = (elapsedS > totalPauseS) ? (elapsedS - totalPauseS) : 0;
    const uint32_t elapsedMs = elapsedS * 1000UL;
    const uint32_t timerMs = timerS * 1000UL;
    const float lapDistM = (lap_stats_.lastDistM >= lap_stats_.startDistM)
                               ? (lap_stats_.lastDistM - lap_stats_.startDistM)
                               : 0.0f;
    const double avgSpdMps = lap_stats_.speedSamples > 0
                                 ? (lap_stats_.speedSumMps / lap_stats_.speedSamples)
                                 : 0.0;

    uint8_t msg[1 + 35];
    size_t idx = 0;
    msg[idx++] = LOCAL_LAP;
    putU32(&msg[idx], endTs);                                             idx += 4;
    putU32(&msg[idx], lapStart);                                          idx += 4;
    putU32(&msg[idx], elapsedMs);                                         idx += 4;
    putU32(&msg[idx], timerMs);                                           idx += 4;
    putU32(&msg[idx], clampU32(static_cast<double>(lapDistM) * 100.0));   idx += 4;
    putU16(&msg[idx], clampU16(avgSpdMps * 1000.0));                      idx += 2;
    putU16(&msg[idx], clampU16(lap_stats_.maxSpeedMps * 1000.0));         idx += 2;
    msg[idx++] = lap_stats_.hrSamples > 0 ? static_cast<uint8_t>(lap_stats_.hrSum / lap_stats_.hrSamples) : 0xFF;
    msg[idx++] = lap_stats_.maxHr > 0 ? lap_stats_.maxHr : 0xFF;
    msg[idx++] = lap_stats_.cadSamples > 0 ? static_cast<uint8_t>(lap_stats_.cadSum / lap_stats_.cadSamples) : 0xFF;
    putU16(&msg[idx], lap_stats_.powerSamples > 0
                          ? static_cast<uint16_t>(lap_stats_.powerSum / lap_stats_.powerSamples)
                          : 0xFFFF);                                      idx += 2;
    putU16(&msg[idx], clampU16(lap_stats_.ascentM));                      idx += 2;
    putU16(&msg[idx], clampU16(lap_stats_.descentM));                     idx += 2;
    msg[idx++] = lapTrigger;
    msg[idx++] = FIT_SPORT_CYCLING;

    if (!writeDataBytes(msg, idx)) return false;
    lap_count_++;

    // Reset lap accumulator for next lap
    const float prevDist = lap_stats_.lastDistM;
    const float prevAlt = lap_stats_.lastAltM;
    const bool hadAlt = lap_stats_.hasAlt;
    lap_stats_ = StatsAccum{};
    lap_stats_.startTs = endTs;
    lap_stats_.startDistM = prevDist;
    lap_stats_.lastDistM = prevDist;
    lap_stats_.lastAltM = prevAlt;
    lap_stats_.hasAlt = hadAlt;
    return true;
}

bool FitWriter::writeLap(uint32_t fitTs, uint8_t lapTrigger) {
    if (!open_) return false;
    const uint32_t ts = fitTs > 0 ? fitTs : last_ts_;
    return writeLapInternal(ts, lapTrigger);
}

bool FitWriter::writeSessionMessage(uint32_t endTs) {
    static constexpr uint8_t kFields[] = {
        253, 4, FIT_BASE_UINT32, // timestamp
        2,   4, FIT_BASE_UINT32, // start_time
        5,   1, FIT_BASE_ENUM,   // sport
        6,   1, FIT_BASE_ENUM,   // sub_sport
        7,   4, FIT_BASE_UINT32, // total_elapsed_time (ms)
        8,   4, FIT_BASE_UINT32, // total_timer_time (ms)
        9,   4, FIT_BASE_UINT32, // total_distance (cm)
        14,  2, FIT_BASE_UINT16, // avg_speed (mm/s)
        15,  2, FIT_BASE_UINT16, // max_speed (mm/s)
        16,  1, FIT_BASE_UINT8,  // avg_heart_rate
        17,  1, FIT_BASE_UINT8,  // max_heart_rate
        18,  1, FIT_BASE_UINT8,  // avg_cadence
        20,  2, FIT_BASE_UINT16, // avg_power
        22,  2, FIT_BASE_UINT16, // total_ascent (m)
        23,  2, FIT_BASE_UINT16, // total_descent (m)
        25,  2, FIT_BASE_UINT16, // first_lap_index
        26,  2, FIT_BASE_UINT16, // num_laps
        0,   1, FIT_BASE_ENUM,   // event (9 = lap/session)
        1,   1, FIT_BASE_ENUM    // event_type (1 = stop)
    };
    if (!writeDefinition(LOCAL_SESSION, FIT_MESG_SESSION, kFields, 19)) return false;

    const uint32_t sessStart = session_stats_.startTs > 0 ? session_stats_.startTs : start_ts_;
    const uint32_t elapsedS = (endTs >= sessStart) ? (endTs - sessStart) : 0;
    const uint32_t activePauseS = (paused_ && pause_start_ts_ > 0 && endTs > pause_start_ts_)
                                      ? (endTs - pause_start_ts_)
                                      : 0;
    const uint32_t totalPauseS = session_stats_.pausedS + activePauseS;
    const uint32_t timerS = (elapsedS > totalPauseS) ? (elapsedS - totalPauseS) : 0;
    const uint32_t elapsedMs = elapsedS * 1000UL;
    const uint32_t timerMs = timerS * 1000UL;
    const double avgSpdMps = session_stats_.speedSamples > 0
                                 ? (session_stats_.speedSumMps / session_stats_.speedSamples)
                                 : 0.0;

    uint8_t msg[1 + 41];
    size_t idx = 0;
    msg[idx++] = LOCAL_SESSION;
    putU32(&msg[idx], endTs);                                                       idx += 4;
    putU32(&msg[idx], sessStart);                                                   idx += 4;
    msg[idx++] = FIT_SPORT_CYCLING;
    msg[idx++] = sub_sport_;
    putU32(&msg[idx], elapsedMs);                                                   idx += 4;
    putU32(&msg[idx], timerMs);                                                     idx += 4;
    putU32(&msg[idx], clampU32(static_cast<double>(session_stats_.lastDistM) * 100.0)); idx += 4;
    putU16(&msg[idx], clampU16(avgSpdMps * 1000.0));                                idx += 2;
    putU16(&msg[idx], clampU16(session_stats_.maxSpeedMps * 1000.0));               idx += 2;
    msg[idx++] = session_stats_.hrSamples > 0
                     ? static_cast<uint8_t>(session_stats_.hrSum / session_stats_.hrSamples)
                     : 0xFF;
    msg[idx++] = session_stats_.maxHr > 0 ? session_stats_.maxHr : 0xFF;
    msg[idx++] = session_stats_.cadSamples > 0
                     ? static_cast<uint8_t>(session_stats_.cadSum / session_stats_.cadSamples)
                     : 0xFF;
    putU16(&msg[idx], session_stats_.powerSamples > 0
                          ? static_cast<uint16_t>(session_stats_.powerSum / session_stats_.powerSamples)
                          : 0xFFFF);                                                idx += 2;
    putU16(&msg[idx], clampU16(session_stats_.ascentM));                            idx += 2;
    putU16(&msg[idx], clampU16(session_stats_.descentM));                           idx += 2;
    putU16(&msg[idx], 0);                                                           idx += 2;
    putU16(&msg[idx], lap_count_);                                                  idx += 2;
    msg[idx++] = 9; // session event
    msg[idx++] = 1; // stop

    return writeDataBytes(msg, idx);
}

bool FitWriter::writeActivityMessage(uint32_t endTs) {
    static constexpr uint8_t kFields[] = {
        253, 4, FIT_BASE_UINT32, // timestamp
        0,   4, FIT_BASE_UINT32, // total_timer_time (ms)
        1,   2, FIT_BASE_UINT16, // num_sessions
        2,   1, FIT_BASE_ENUM,   // type (0 = manual)
        3,   1, FIT_BASE_ENUM,   // event (26 = activity)
        4,   1, FIT_BASE_ENUM,   // event_type (1 = stop)
        5,   4, FIT_BASE_UINT32  // local_timestamp
    };
    if (!writeDefinition(LOCAL_ACTIVITY, FIT_MESG_ACTIVITY, kFields, 7)) return false;

    const uint32_t sessStart = session_stats_.startTs > 0 ? session_stats_.startTs : start_ts_;
    const uint32_t elapsedS = (endTs >= sessStart) ? (endTs - sessStart) : 0;
    const uint32_t activePauseS = (paused_ && pause_start_ts_ > 0 && endTs > pause_start_ts_)
                                      ? (endTs - pause_start_ts_)
                                      : 0;
    const uint32_t totalPauseS = session_stats_.pausedS + activePauseS;
    const uint32_t timerMs = ((elapsedS > totalPauseS) ? (elapsedS - totalPauseS) : 0) * 1000UL;

    uint8_t msg[1 + 17];
    size_t idx = 0;
    msg[idx++] = LOCAL_ACTIVITY;
    putU32(&msg[idx], endTs);   idx += 4;
    putU32(&msg[idx], timerMs); idx += 4;
    putU16(&msg[idx], 1);         idx += 2; // 1 session
    msg[idx++] = 0;               // manual
    msg[idx++] = 26;              // activity
    msg[idx++] = 1;               // stop
    putU32(&msg[idx], endTs);     idx += 4;

    return writeDataBytes(msg, idx);
}

bool FitWriter::finish(uint32_t endFitTs) {
    if (!open_) return false;
    const uint32_t ts = endFitTs > 0 ? endFitTs : last_ts_;

    bool ok = true;
    ok = ok && writeEvent(ts, FIT_EVENT_TYPE_STOP_ALL);
    if (lap_count_ == 0 || lap_stats_.speedSamples > 0) {
        ok = ok && writeLapInternal(ts, 7); // 7 = session_end
    }
    ok = ok && writeSessionMessage(ts);
    ok = ok && writeActivityMessage(ts);

#ifdef ARDUINO
    // Append 2-byte FIT CRC-16 over the data section (note: CRC of valid 14-byte header is 0)
    uint8_t crcBytes[2];
    putU16(crcBytes, data_crc_);
    ok = ok && (file_.write(crcBytes, 2) == 2);
    file_.flush();
    file_.close();

    // Reopen in read/write mode to patch the 14-byte FIT header with exact data_size and header CRC
    if (ok) {
        File patch = g_sd.fs().open(path_, "r+");
        if (patch) {
            uint8_t hdr[14];
            buildFitHeader(hdr, data_size_);
            patch.seek(0);
            ok = (patch.write(hdr, sizeof(hdr)) == sizeof(hdr));
            patch.flush();
            patch.close();
        } else {
            ok = false;
        }
    }

    Serial.printf("[FIT] Closed %s (%lu records, %lu bytes, ok=%d)\n",
                  path_,
                  static_cast<unsigned long>(record_count_),
                  static_cast<unsigned long>(data_size_ + 16),
                  ok ? 1 : 0);
#endif

    open_ = false;
    paused_ = false;
    pause_start_ts_ = 0;
    return ok;
}

} // namespace esperdu
