#include "climb_pro.h"

#include <cmath>
#include <algorithm>

namespace esperdu {

ClimbProEngine g_climb_pro;

namespace {

static constexpr size_t kMaxRawRuns = 64;
static constexpr float kWindowHalfM = 40.0f;
static constexpr float kClimbEnterGradePct = 1.5f;
static constexpr float kMaxGapDropM = 20.0f;
static constexpr float kEleHysteresisM = 1.5f;

struct RawRun {
    size_t startIdx;
    size_t endIdx;
};

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float interpolateEleAtDist(const TrackPoint* pts, size_t count,
                                  size_t& hintIdx, float targetDistM) {
    if (count == 0) return 0.0f;
    if (targetDistM <= pts[0].cum_dist_m) return pts[0].ele;
    if (targetDistM >= pts[count - 1].cum_dist_m) return pts[count - 1].ele;

    while (hintIdx + 1 < count && pts[hintIdx + 1].cum_dist_m < targetDistM) {
        ++hintIdx;
    }
    while (hintIdx > 0 && pts[hintIdx].cum_dist_m > targetDistM) {
        --hintIdx;
    }

    if (hintIdx + 1 >= count) return pts[count - 1].ele;
    const float d0 = pts[hintIdx].cum_dist_m;
    const float d1 = pts[hintIdx + 1].cum_dist_m;
    const float span = d1 - d0;
    if (span <= 1e-4f) return pts[hintIdx].ele;

    const float t = clampf((targetDistM - d0) / span, 0.0f, 1.0f);
    return pts[hintIdx].ele + t * (pts[hintIdx + 1].ele - pts[hintIdx].ele);
}

static float computeSegmentGainM(const TrackPoint* pts, size_t startIdx, size_t endIdx) {
    if (endIdx <= startIdx) return 0.0f;
    float gain = 0.0f;
    float refEle = pts[startIdx].ele;
    for (size_t i = startIdx + 1; i <= endIdx; ++i) {
        const float de = pts[i].ele - refEle;
        if (de >= kEleHysteresisM) {
            gain += de;
            refEle = pts[i].ele;
        } else if (de <= -kEleHysteresisM) {
            refEle = pts[i].ele;
        }
    }
    // Include final step up to summit if smaller than hysteresis
    const float tail = pts[endIdx].ele - refEle;
    if (tail > 0.0f) {
        gain += tail;
    }
    return gain;
}

static bool buildClimbSegment(const TrackPoint* pts, size_t count,
                              size_t startIdx, size_t endIdx,
                              const ClimbDetectorConfig& cfg,
                              ClimbSegment& out) {
    if (startIdx >= endIdx || endIdx >= count) return false;

    // Trim to actual local foot (min ele near start) and summit (max ele near end)
    size_t bestStart = startIdx;
    float minEle = pts[startIdx].ele;
    const float startWindowEnd = pts[startIdx].cum_dist_m + 60.0f;
    for (size_t i = startIdx; i < endIdx && pts[i].cum_dist_m <= startWindowEnd; ++i) {
        if (pts[i].ele < minEle) {
            minEle = pts[i].ele;
            bestStart = i;
        }
    }

    size_t bestEnd = endIdx;
    float maxEle = pts[endIdx].ele;
    const float endWindowStart = pts[endIdx].cum_dist_m - 60.0f;
    for (size_t i = endIdx; i > bestStart && pts[i].cum_dist_m >= endWindowStart; --i) {
        if (pts[i].ele > maxEle) {
            maxEle = pts[i].ele;
            bestEnd = i;
        }
    }

    if (bestStart >= bestEnd) return false;

    const float startDist = pts[bestStart].cum_dist_m;
    const float endDist = pts[bestEnd].cum_dist_m;
    const float lengthM = endDist - startDist;
    if (lengthM < cfg.minLengthM) return false;

    const float netGain = pts[bestEnd].ele - pts[bestStart].ele;
    const float gainM = computeSegmentGainM(pts, bestStart, bestEnd);
    if (gainM < cfg.minGainM) return false;
    // Reject oscillating flat sections with negligible net rise
    if (netGain < cfg.minGainM * 0.5f) return false;

    const float avgGradePct = (gainM / lengthM) * 100.0f;
    if (avgGradePct < cfg.minAvgGradePct) return false;

    out = ClimbSegment{};
    out.startIdx = bestStart;
    out.endIdx = bestEnd;
    out.startDistM = startDist;
    out.endDistM = endDist;
    out.lengthM = lengthM;
    out.gainM = gainM;
    out.avgGradePct = avgGradePct;
    out.startAltM = pts[bestStart].ele;
    out.summitAltM = pts[bestEnd].ele;

    const float binWidthM = lengthM / static_cast<float>(CLIMB_PRO_PROFILE_BINS);
    size_t hint = bestStart;
    float maxGrade = avgGradePct;

    for (size_t b = 0; b < CLIMB_PRO_PROFILE_BINS; ++b) {
        const float d0 = startDist + static_cast<float>(b) * binWidthM;
        const float d1 = startDist + static_cast<float>(b + 1) * binWidthM;
        const float e0 = interpolateEleAtDist(pts, count, hint, d0);
        const float e1 = interpolateEleAtDist(pts, count, hint, d1);
        const float grade = clampf(((e1 - e0) / binWidthM) * 100.0f, -25.0f, 35.0f);
        out.profileGrades[b] = grade;
        if (grade > maxGrade) {
            maxGrade = grade;
        }
    }
    out.maxGradePct = maxGrade;
    return true;
}

} // namespace

void ClimbProEngine::clear() {
    climb_count_ = 0;
    last_state_ = ClimbLiveState{};
}

size_t ClimbProEngine::analyze(const std::vector<TrackPoint>& pts,
                               const ClimbDetectorConfig& cfg) {
    return analyze(pts.empty() ? nullptr : pts.data(), pts.size(), cfg);
}

size_t ClimbProEngine::analyze(const GpxTrack& track,
                               const ClimbDetectorConfig& cfg) {
    return analyze(track.points(), cfg);
}

size_t ClimbProEngine::analyze(const TrackPoint* pts, size_t count,
                               const ClimbDetectorConfig& cfg) {
    clear();
    if (!pts || count < 3) return 0;

    // Step 1: Identify raw climbing runs using a two-pointer centered window
    RawRun rawRuns[kMaxRawRuns] = {};
    size_t rawCount = 0;

    size_t lo = 0;
    size_t hi = 0;
    bool inClimb = false;
    size_t runStart = 0;

    for (size_t i = 0; i < count; ++i) {
        const float d = pts[i].cum_dist_m;
        while (lo + 1 < i && (d - pts[lo].cum_dist_m) > kWindowHalfM) {
            ++lo;
        }
        while (hi + 1 < count && (pts[hi].cum_dist_m - d) < kWindowHalfM) {
            ++hi;
        }

        const float span = pts[hi].cum_dist_m - pts[lo].cum_dist_m;
        const float localGrade = (span > 5.0f)
            ? ((pts[hi].ele - pts[lo].ele) / span) * 100.0f
            : 0.0f;

        if (localGrade >= kClimbEnterGradePct) {
            if (!inClimb) {
                inClimb = true;
                runStart = i;
            }
        } else {
            if (inClimb) {
                inClimb = false;
                if (i > runStart && rawCount < kMaxRawRuns) {
                    rawRuns[rawCount++] = {runStart, i - 1};
                }
            }
        }
    }
    if (inClimb && count - 1 > runStart && rawCount < kMaxRawRuns) {
        rawRuns[rawCount++] = {runStart, count - 1};
    }

    if (rawCount == 0) return 0;

    // Step 2: Merge adjacent climbing runs separated by flats shorter than maxFlatMergeM
    RawRun merged[kMaxRawRuns] = {};
    size_t mergedCount = 0;
    merged[mergedCount++] = rawRuns[0];

    for (size_t i = 1; i < rawCount; ++i) {
        RawRun& prev = merged[mergedCount - 1];
        const RawRun& curr = rawRuns[i];
        const float gapDistM = pts[curr.startIdx].cum_dist_m - pts[prev.endIdx].cum_dist_m;
        const float gapDropM = pts[prev.endIdx].ele - pts[curr.startIdx].ele;

        if (gapDistM < cfg.maxFlatMergeM && gapDropM <= kMaxGapDropM) {
            prev.endIdx = curr.endIdx;
        } else {
            merged[mergedCount++] = curr;
        }
    }

    // Step 3: Validate each merged run and store up to CLIMB_PRO_MAX_CLIMBS
    ClimbSegment candidates[kMaxRawRuns] = {};
    size_t candCount = 0;

    for (size_t i = 0; i < mergedCount; ++i) {
        ClimbSegment seg{};
        if (buildClimbSegment(pts, count, merged[i].startIdx, merged[i].endIdx, cfg, seg)) {
            candidates[candCount++] = seg;
        }
    }

    if (candCount <= CLIMB_PRO_MAX_CLIMBS) {
        for (size_t i = 0; i < candCount; ++i) {
            climbs_[i] = candidates[i];
        }
        climb_count_ = candCount;
    } else {
        // Keep the 16 most significant climbs (by gainM), then sort back in track order
        std::sort(candidates, candidates + candCount,
                  [](const ClimbSegment& a, const ClimbSegment& b) {
                      return a.gainM > b.gainM;
                  });
        climb_count_ = CLIMB_PRO_MAX_CLIMBS;
        for (size_t i = 0; i < climb_count_; ++i) {
            climbs_[i] = candidates[i];
        }
        std::sort(climbs_, climbs_ + climb_count_,
                  [](const ClimbSegment& a, const ClimbSegment& b) {
                      return a.startDistM < b.startDistM;
                  });
    }

    last_state_ = ClimbLiveState{};
    last_state_.totalClimbs = static_cast<uint8_t>(climb_count_);
    return climb_count_;
}

ClimbLiveState ClimbProEngine::update(float currentDistOnTrackM, float currentAltM) {
    ClimbLiveState st{};
    st.totalClimbs = static_cast<uint8_t>(climb_count_);

    for (size_t i = 0; i < climb_count_; ++i) {
        const ClimbSegment& c = climbs_[i];
        if (currentDistOnTrackM >= c.startDistM && currentDistOnTrackM <= c.endDistM) {
            st.active = true;
            st.climbIndex = static_cast<uint8_t>(i);
            st.currentSegment = c;

            const float coveredM = clampf(currentDistOnTrackM - c.startDistM, 0.0f, c.lengthM);
            st.distRemainingM = clampf(c.endDistM - currentDistOnTrackM, 0.0f, c.lengthM);
            st.progressPct = (c.lengthM > 1e-3f)
                ? clampf((coveredM / c.lengthM) * 100.0f, 0.0f, 100.0f)
                : 100.0f;

            // Estimate remaining elevation gain: prefer live altitude when consistent with track
            const float fracRemaining = 1.0f - (st.progressPct * 0.01f);
            const float expectedAltM = c.startAltM + (c.summitAltM - c.startAltM) * (st.progressPct * 0.01f);
            if (std::isfinite(currentAltM) && std::fabs(currentAltM - expectedAltM) < 80.0f) {
                st.gainRemainingM = clampf(c.summitAltM - currentAltM, 0.0f, c.gainM);
            } else {
                st.gainRemainingM = clampf(c.gainM * fracRemaining, 0.0f, c.gainM);
            }

            st.avgGradeRemainingPct = (st.distRemainingM > 5.0f)
                ? clampf((st.gainRemainingM / st.distRemainingM) * 100.0f, 0.0f, 35.0f)
                : 0.0f;

            last_state_ = st;
            return st;
        }
    }

    last_state_ = st;
    return st;
}

int ClimbProEngine::nextClimbIndex(float currentDistOnTrackM) const {
    for (size_t i = 0; i < climb_count_; ++i) {
        if (climbs_[i].startDistM > currentDistOnTrackM) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

float ClimbProEngine::distanceToNextClimbM(float currentDistOnTrackM) const {
    const int idx = nextClimbIndex(currentDistOnTrackM);
    if (idx < 0) return -1.0f;
    return climbs_[idx].startDistM - currentDistOnTrackM;
}

} // namespace esperdu
