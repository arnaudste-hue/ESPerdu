#include "ui_screen_climb.h"

#include <stdio.h>
#include <cmath>
#include <algorithm>
#include "ui_theme.h"
#include "boards/board_config.h"

namespace esperdu::ui {

lv_color_t climbGradeToColor(float gradePct) {
    if (gradePct >= 10.0f) return col(kColRed);
    if (gradePct >= 7.0f)  return col(kColOrange);
    if (gradePct >= 4.0f)  return col(kColYellow);
    return col(kColGreenOk);
}

lv_obj_t* ClimbProBanner::create(lv_obj_t* parent, int x, int y, int w, int h) {
    if (!parent) return nullptr;

    root_ = lv_obj_create(parent);
    lv_obj_set_size(root_, w, h);
    lv_obj_set_pos(root_, x, y);
    lv_obj_set_style_bg_color(root_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_90, 0);
    lv_obj_set_style_border_color(root_, col(kColOrange), 0);
    lv_obj_set_style_border_width(root_, 2, 0);
    lv_obj_set_style_radius(root_, 12, 0);
    lv_obj_set_style_pad_all(root_, 6, 0);
    lv_obj_clear_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);

    // Header row: "Côte X/Y" | "X.X%" | "XX%"
    lbl_title_ = lv_label_create(root_);
    lv_label_set_text(lbl_title_, "Cote 1/1");
    lv_obj_set_style_text_font(lbl_title_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_title_, col(kColTextMain), 0);
    lv_obj_align(lbl_title_, LV_ALIGN_TOP_LEFT, 2, 0);

    lbl_grade_ = lv_label_create(root_);
    lv_label_set_text(lbl_grade_, "0.0%");
    lv_obj_set_style_text_font(lbl_grade_, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_grade_, col(kColOrange), 0);
    lv_obj_align(lbl_grade_, LV_ALIGN_TOP_MID, 0, -1);

    lbl_progress_ = lv_label_create(root_);
    lv_label_set_text(lbl_progress_, "0%");
    lv_obj_set_style_text_font(lbl_progress_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_progress_, col(kColCyan), 0);
    lv_obj_align(lbl_progress_, LV_ALIGN_TOP_RIGHT, -2, 0);

    // 24-bin slope-colored elevation profile bars
    const int inner_w = std::max(48, w - 16);
    bars_area_h_ = std::max(24, h - 48);

    bars_container_ = lv_obj_create(root_);
    lv_obj_set_size(bars_container_, inner_w, bars_area_h_);
    lv_obj_align(bars_container_, LV_ALIGN_TOP_MID, 0, 20);
    lv_obj_set_style_bg_color(bars_container_, col(0x090B0E), 0);
    lv_obj_set_style_bg_opa(bars_container_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bars_container_, 0, 0);
    lv_obj_set_style_radius(bars_container_, 4, 0);
    lv_obj_set_style_pad_all(bars_container_, 0, 0);
    lv_obj_clear_flag(bars_container_, LV_OBJ_FLAG_SCROLLABLE);

    const int gap = 1;
    const int slot_w = std::max(2, inner_w / static_cast<int>(CLIMB_PRO_PROFILE_BINS));
    const int bar_w = std::max(1, slot_w - gap);
    const int total_w = slot_w * static_cast<int>(CLIMB_PRO_PROFILE_BINS);
    const int x_off = std::max(0, (inner_w - total_w) / 2);

    for (size_t i = 0; i < CLIMB_PRO_PROFILE_BINS; ++i) {
        lv_obj_t* b = lv_obj_create(bars_container_);
        lv_obj_set_size(b, bar_w, 6);
        lv_obj_set_pos(b, x_off + static_cast<int>(i) * slot_w, bars_area_h_ - 6);
        lv_obj_set_style_bg_color(b, col(kColGreenOk), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(b, 0, 0);
        lv_obj_set_style_radius(b, 2, 0);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
        bars_[i] = b;
    }

    // Bottom metrics row: remaining distance + remaining D+
    lbl_metrics_ = lv_label_create(root_);
    lv_label_set_text(lbl_metrics_, "Rest: -- m  |  D+: -- m");
    lv_obj_set_style_text_font(lbl_metrics_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_metrics_, col(kColTextMuted), 0);
    lv_obj_align(lbl_metrics_, LV_ALIGN_BOTTOM_MID, 0, 0);

    return root_;
}

void ClimbProBanner::setVisible(bool visible) {
    if (!root_) return;
    if (visible) {
        lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
    }
}

bool ClimbProBanner::isVisible() const {
    if (!root_) return false;
    return !lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void ClimbProBanner::update(const ClimbLiveState& state) {
    if (!root_) return;
    if (!state.active) {
        setVisible(false);
        return;
    }

    setVisible(true);

    char buf[64];
    snprintf(buf, sizeof(buf), "Cote %u/%u",
             static_cast<unsigned>(state.climbIndex + 1),
             static_cast<unsigned>(state.totalClimbs));
    lv_label_set_text(lbl_title_, buf);

    const lv_color_t gradeCol = climbGradeToColor(state.avgGradeRemainingPct);
    snprintf(buf, sizeof(buf), "%.1f%%", state.avgGradeRemainingPct);
    lv_label_set_text(lbl_grade_, buf);
    lv_obj_set_style_text_color(lbl_grade_, gradeCol, 0);
    lv_obj_set_style_border_color(root_, gradeCol, 0);

    snprintf(buf, sizeof(buf), "%.0f%%", state.progressPct);
    lv_label_set_text(lbl_progress_, buf);

    if (state.distRemainingM >= 1000.0f) {
        snprintf(buf, sizeof(buf), "Rest %.2f km  ·  D+ %.0f m",
                 state.distRemainingM / 1000.0f, state.gainRemainingM);
    } else {
        snprintf(buf, sizeof(buf), "Rest %.0f m  ·  D+ %.0f m",
                 state.distRemainingM, state.gainRemainingM);
    }
    lv_label_set_text(lbl_metrics_, buf);

    // Build cumulative elevation heights across the 24 profile bins
    float cumH[CLIMB_PRO_PROFILE_BINS] = {};
    float acc = 0.0f;
    float minH = 0.0f;
    float maxH = 1.0f;
    const float binLenM = std::max(1.0f, state.currentSegment.lengthM /
                                             static_cast<float>(CLIMB_PRO_PROFILE_BINS));

    for (size_t i = 0; i < CLIMB_PRO_PROFILE_BINS; ++i) {
        acc += (state.currentSegment.profileGrades[i] * 0.01f) * binLenM;
        cumH[i] = acc;
        if (acc < minH) minH = acc;
        if (acc > maxH) maxH = acc;
    }
    const float spanH = std::max(1.0f, maxH - minH);

    const size_t progressBin = std::min<size_t>(
        CLIMB_PRO_PROFILE_BINS - 1,
        static_cast<size_t>((state.progressPct * 0.01f) * static_cast<float>(CLIMB_PRO_PROFILE_BINS)));

    for (size_t i = 0; i < CLIMB_PRO_PROFILE_BINS; ++i) {
        if (!bars_[i]) continue;
        const float norm = (cumH[i] - minH) / spanH;
        const int bh = std::max(4, static_cast<int>(norm * static_cast<float>(bars_area_h_ - 2)));
        lv_obj_set_height(bars_[i], bh);
        lv_obj_set_y(bars_[i], bars_area_h_ - bh);

        const lv_color_t c = climbGradeToColor(state.currentSegment.profileGrades[i]);
        lv_obj_set_style_bg_color(bars_[i], c, 0);

        if (i < progressBin) {
            lv_obj_set_style_bg_opa(bars_[i], LV_OPA_40, 0);
            lv_obj_set_style_border_width(bars_[i], 0, 0);
        } else if (i == progressBin) {
            lv_obj_set_style_bg_opa(bars_[i], LV_OPA_COVER, 0);
            lv_obj_set_style_border_color(bars_[i], col(kColTextMain), 0);
            lv_obj_set_style_border_width(bars_[i], 1, 0);
        } else {
            lv_obj_set_style_bg_opa(bars_[i], LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(bars_[i], 0, 0);
        }
    }
}

lv_obj_t* ScreenClimb::create() {
    scr_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr_, col(kColBlack), 0);
    lv_obj_set_style_bg_opa(scr_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr_, LV_OBJ_FLAG_SCROLLABLE);

    status_bar_.create(scr_);

    lbl_header_ = lv_label_create(scr_);
    lv_label_set_text(lbl_header_, "CLIMBPRO");
    lv_obj_set_style_text_font(lbl_header_, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(lbl_header_, col(kColOrange), 0);
    lv_obj_set_pos(lbl_header_, 16, 54);

    // Tall profile banner in the upper half
    banner_.create(scr_, 12, 92, DISPLAY_WIDTH - 24, 176);

    // Progress bar
    bar_progress_ = lv_bar_create(scr_);
    lv_obj_set_size(bar_progress_, DISPLAY_WIDTH - 32, 12);
    lv_obj_set_pos(bar_progress_, 16, 282);
    lv_bar_set_range(bar_progress_, 0, 100);
    lv_obj_set_style_bg_color(bar_progress_, col(0x1E232A), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar_progress_, col(kColOrange), LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar_progress_, 6, LV_PART_MAIN);
    lv_obj_set_style_radius(bar_progress_, 6, LV_PART_INDICATOR);

    // 2x2 metric cards
    const int cw = (DISPLAY_WIDTH - 36) / 2;
    const int ch = 104;
    auto makeCard = [&](int x, int y, const char* title, lv_obj_t*& outVal) {
        lv_obj_t* card = lv_obj_create(scr_);
        styleDarkCard(card, 14);
        lv_obj_set_size(card, cw, ch);
        lv_obj_set_pos(card, x, y);

        lv_obj_t* t = lv_label_create(card);
        lv_label_set_text(t, title);
        lv_obj_set_style_text_font(t, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(t, col(kColTextMuted), 0);
        lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 0);

        outVal = lv_label_create(card);
        lv_label_set_text(outVal, "--");
        lv_obj_set_style_text_font(outVal, &lv_font_montserrat_32, 0);
        lv_obj_set_style_text_color(outVal, col(kColTextMain), 0);
        lv_obj_align(outVal, LV_ALIGN_CENTER, 0, 10);
    };

    makeCard(12, 310, "DIST RESTANTE", lbl_dist_val_);
    makeCard(24 + cw, 310, "D+ RESTANT", lbl_gain_val_);
    makeCard(12, 426, "PENTE MOY REST", lbl_grade_val_);
    makeCard(24 + cw, 426, "PENTE MAX", lbl_max_val_);

    lbl_next_info_ = lv_label_create(scr_);
    lv_label_set_text(lbl_next_info_, "Aucune cote detectee");
    lv_obj_set_style_text_font(lbl_next_info_, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_next_info_, col(kColTextMuted), 0);
    lv_obj_align(lbl_next_info_, LV_ALIGN_BOTTOM_MID, 0, -18);

    return scr_;
}

void ScreenClimb::update(const TelemetrySnapshot& snap) {
    if (!scr_) return;
    status_bar_.update(snap);

    const ClimbLiveState& st = g_climb_pro.lastState();
    banner_.update(st);

    char buf[64];
    if (st.active) {
        snprintf(buf, sizeof(buf), "CLIMBPRO · Cote %u/%u",
                 static_cast<unsigned>(st.climbIndex + 1),
                 static_cast<unsigned>(st.totalClimbs));
        lv_label_set_text(lbl_header_, buf);

        if (st.distRemainingM >= 1000.0f) {
            snprintf(buf, sizeof(buf), "%.2f km", st.distRemainingM / 1000.0f);
        } else {
            snprintf(buf, sizeof(buf), "%.0f m", st.distRemainingM);
        }
        lv_label_set_text(lbl_dist_val_, buf);

        snprintf(buf, sizeof(buf), "%.0f m", st.gainRemainingM);
        lv_label_set_text(lbl_gain_val_, buf);

        snprintf(buf, sizeof(buf), "%.1f%%", st.avgGradeRemainingPct);
        lv_label_set_text(lbl_grade_val_, buf);
        lv_obj_set_style_text_color(lbl_grade_val_, climbGradeToColor(st.avgGradeRemainingPct), 0);

        snprintf(buf, sizeof(buf), "%.1f%%", st.currentSegment.maxGradePct);
        lv_label_set_text(lbl_max_val_, buf);
        lv_obj_set_style_text_color(lbl_max_val_, climbGradeToColor(st.currentSegment.maxGradePct), 0);

        lv_bar_set_value(bar_progress_, static_cast<int32_t>(st.progressPct), LV_ANIM_OFF);
        lv_obj_set_style_bg_color(bar_progress_, climbGradeToColor(st.avgGradeRemainingPct), LV_PART_INDICATOR);

        snprintf(buf, sizeof(buf), "Sommet %.0f m  ·  Progression %.0f%%",
                 st.currentSegment.summitAltM, st.progressPct);
        lv_label_set_text(lbl_next_info_, buf);
    } else {
        lv_label_set_text(lbl_header_, "CLIMBPRO");
        lv_label_set_text(lbl_dist_val_, "--");
        lv_label_set_text(lbl_gain_val_, "--");
        lv_label_set_text(lbl_grade_val_, "--");
        lv_label_set_text(lbl_max_val_, "--");
        lv_bar_set_value(bar_progress_, 0, LV_ANIM_OFF);

        const int nextIdx = g_climb_pro.nextClimbIndex(snap.gpx_progress_m);
        if (nextIdx >= 0) {
            const ClimbSegment* nextSeg = g_climb_pro.climbAt(static_cast<size_t>(nextIdx));
            const float distToNext = g_climb_pro.distanceToNextClimbM(snap.gpx_progress_m);
            if (nextSeg) {
                snprintf(buf, sizeof(buf), "Prochaine cote (%d/%u) dans %.1f km · D+ %.0fm (%.1f%%)",
                         nextIdx + 1, static_cast<unsigned>(g_climb_pro.climbCount()),
                         distToNext / 1000.0f, nextSeg->gainM, nextSeg->avgGradePct);
                lv_label_set_text(lbl_next_info_, buf);
            }
        } else if (g_climb_pro.climbCount() > 0) {
            lv_label_set_text(lbl_next_info_, "Toutes les cotes terminees");
        } else {
            lv_label_set_text(lbl_next_info_, "Aucune cote detectee sur la trace");
        }
    }
}

} // namespace esperdu::ui
