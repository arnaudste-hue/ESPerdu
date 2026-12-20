#include "tbt_engine.h"
#include <math.h>

#ifdef ARDUINO
#include <Arduino.h>
#include "../core/buzzer.h"
#include "../core/power_manager.h"
#endif

namespace esperdu {

TbtEngine g_tbt;

static float normalizeSignedAngle(float deg) {
    while (deg > 180.0f) deg -= 360.0f;
    while (deg < -180.0f) deg += 360.0f;
    return deg;
}

TurnType classifyTurnAngle(float signed_angle_deg) {
    const float a = fabsf(signed_angle_deg);
    if (a < 32.0f) return TurnType::STRAIGHT;
    if (a >= 145.0f) return TurnType::UTURN;
    if (signed_angle_deg < 0.0f) {
        if (a < 60.0f) return TurnType::SLIGHT_LEFT;
        if (a < 115.0f) return TurnType::LEFT;
        return TurnType::SHARP_LEFT;
    } else {
        if (a < 60.0f) return TurnType::SLIGHT_RIGHT;
        if (a < 115.0f) return TurnType::RIGHT;
        return TurnType::SHARP_RIGHT;
    }
}

const char* turnTypeLabel(TurnType t) {
    switch (t) {
        case TurnType::SLIGHT_LEFT:  return "Serrer gauche";
        case TurnType::LEFT:         return "Gauche";
        case TurnType::SHARP_LEFT:   return "Epingle gauche";
        case TurnType::SLIGHT_RIGHT: return "Serrer droite";
        case TurnType::RIGHT:        return "Droite";
        case TurnType::SHARP_RIGHT:  return "Epingle droite";
        case TurnType::UTURN:        return "Demi-tour";
        case TurnType::FINISH:       return "Arrivee";
        default:                     return "Tout droit";
    }
}

const char* turnTypeArrow(TurnType t) {
    switch (t) {
        case TurnType::SLIGHT_LEFT:  return "\\";
        case TurnType::LEFT:         return "<-";
        case TurnType::SHARP_LEFT:   return "<<";
        case TurnType::SLIGHT_RIGHT: return "/";
        case TurnType::RIGHT:        return "->";
        case TurnType::SHARP_RIGHT:  return ">>";
        case TurnType::UTURN:        return "U";
        case TurnType::FINISH:       return "FIN";
        default:                     return "^";
    }
}

void TbtEngine::clear() {
    cues_.clear();
    last_beep_60_idx_ = -1;
    last_beep_15_idx_ = -1;
}

void TbtEngine::buildFromTrack(const GpxTrack& track) {
    clear();
    const auto& pts = track.points();
    if (pts.size() < 5) return;

    float last_cue_dist = -100.0f;

    for (size_t i = 2; i + 2 < pts.size(); ++i) {
        // Find point ~25m behind and ~25m ahead to smooth GPS zigzag noise
        size_t back = i;
        while (back > 0 && (pts[i].cum_dist_m - pts[back].cum_dist_m) < 25.0f) back--;
        size_t fwd = i;
        while (fwd + 1 < pts.size() && (pts[fwd].cum_dist_m - pts[i].cum_dist_m) < 25.0f) fwd++;

        if (back == i || fwd == i) continue;

        const float b_in  = initialBearingDeg(pts[back].lat, pts[back].lon, pts[i].lat, pts[i].lon);
        const float b_out = initialBearingDeg(pts[i].lat, pts[i].lon, pts[fwd].lat, pts[fwd].lon);
        const float delta = normalizeSignedAngle(b_out - b_in);
        const TurnType tt = classifyTurnAngle(delta);

        if (tt != TurnType::STRAIGHT && (pts[i].cum_dist_m - last_cue_dist) >= 55.0f) {
            cues_.push_back({i, pts[i].cum_dist_m, delta, tt});
            last_cue_dist = pts[i].cum_dist_m;
        }
    }

    // Add final finish cue
    cues_.push_back({pts.size() - 1, track.totalDistanceM(), 0.0f, TurnType::FINISH});
#ifdef ARDUINO
    Serial.printf("[TBT] Extracted %u turn cues from GPX\n", static_cast<unsigned>(cues_.size()));
#endif
}

void TbtEngine::update(float progress_m) {
    if (cues_.empty()) return;

    int next_idx = -1;
    for (size_t i = 0; i < cues_.size(); ++i) {
        if (cues_[i].dist_from_start_m >= progress_m + 5.0f) {
            next_idx = static_cast<int>(i);
            break;
        }
    }

    if (next_idx < 0) {
#ifdef ARDUINO
        g_telemetry.update([](TelemetrySnapshot& t) {
            t.tbt_turn = TurnType::NONE;
            t.tbt_dist_m = 0.0f;
            t.tbt_alert_active = false;
        });
#endif
        return;
    }

    const auto& cue = cues_[next_idx];
    const float dist_to_turn = cue.dist_from_start_m - progress_m;
    const bool show_alert = (dist_to_turn <= 150.0f);

#ifdef ARDUINO
    // Trigger temporary wake (12s) + piezo double-beep at 60m and 15m before turn
    if (dist_to_turn <= 60.0f && last_beep_60_idx_ != next_idx) {
        last_beep_60_idx_ = next_idx;
        g_power.wakeForAlert();
        g_buzzer.play(SoundPattern::TBT_TURN);
    } else if (dist_to_turn <= 18.0f && last_beep_15_idx_ != next_idx) {
        last_beep_15_idx_ = next_idx;
        g_power.wakeForAlert();
        g_buzzer.play(SoundPattern::TBT_TURN);
    }

    g_telemetry.update([&](TelemetrySnapshot& t) {
        t.tbt_turn = cue.type;
        t.tbt_dist_m = dist_to_turn;
        t.tbt_alert_active = show_alert;
    });
#endif
}

} // namespace esperdu
