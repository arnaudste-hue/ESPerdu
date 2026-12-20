#pragma once

#include <stdint.h>

namespace esperdu {

enum class SoundPattern : uint8_t {
    CLICK = 0,
    LOCK_TOGGLE,
    GPS_FIX,
    TBT_TURN,
    HR_ALERT,
    REC_START,
    REC_STOP,
    CRASH_ALARM
};

class Buzzer {
public:
    void init();
    void play(SoundPattern pattern);
    void update();

private:
    struct Note {
        uint16_t freq_hz;
        uint16_t duration_ms;
    };

    static constexpr int kMaxNotes = 6;
    Note queue_[kMaxNotes] = {};
    int queue_len_ = 0;
    int queue_idx_ = 0;
    uint32_t note_end_ms_ = 0;
    bool playing_ = false;

    void startNote(uint16_t freq_hz, uint16_t duration_ms);
    void stopTone();
};

extern Buzzer g_buzzer;

} // namespace esperdu
