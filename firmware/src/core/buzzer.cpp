#include "buzzer.h"
#include <Arduino.h>
#include "boards/board_config.h"
#include "config_manager.h"

namespace esperdu {

Buzzer g_buzzer;
static constexpr uint8_t kLedcChannel = 0;

void Buzzer::init() {
    if (PIN_PIEZO_PWM < 0) return;
    ledcSetup(kLedcChannel, 2000, 8);
    ledcAttachPin(PIN_PIEZO_PWM, kLedcChannel);
    stopTone();
}

void Buzzer::play(SoundPattern pattern) {
    if (PIN_PIEZO_PWM < 0) return;
    if (!g_config.get().buzzer_enabled && pattern != SoundPattern::CRASH_ALARM) return;

    queue_len_ = 0;
    queue_idx_ = 0;

    auto push = [&](uint16_t f, uint16_t ms) {
        if (queue_len_ < kMaxNotes) {
            queue_[queue_len_++] = {f, ms};
        }
    };

    switch (pattern) {
        case SoundPattern::CLICK:
            push(2600, 22);
            break;
        case SoundPattern::LOCK_TOGGLE:
            push(1800, 45);
            push(0, 30);
            push(2400, 55);
            break;
        case SoundPattern::GPS_FIX:
            push(1568, 70);
            push(2093, 90);
            push(2637, 120);
            break;
        case SoundPattern::TBT_TURN:
            push(2200, 80);
            push(0, 60);
            push(2800, 100);
            break;
        case SoundPattern::HR_ALERT:
            push(3100, 120);
            push(0, 80);
            push(3100, 120);
            break;
        case SoundPattern::REC_START:
            push(1760, 70);
            push(2637, 110);
            break;
        case SoundPattern::REC_STOP:
            push(2637, 70);
            push(1760, 120);
            break;
        case SoundPattern::CRASH_ALARM:
            push(3400, 250);
            push(0, 100);
            push(2400, 250);
            break;
    }

    if (queue_len_ > 0) {
        playing_ = true;
        startNote(queue_[0].freq_hz, queue_[0].duration_ms);
    }
}

void Buzzer::update() {
    if (!playing_) return;
    if (millis() >= note_end_ms_) {
        queue_idx_++;
        if (queue_idx_ < queue_len_) {
            startNote(queue_[queue_idx_].freq_hz, queue_[queue_idx_].duration_ms);
        } else {
            stopTone();
            playing_ = false;
        }
    }
}

void Buzzer::startNote(uint16_t freq_hz, uint16_t duration_ms) {
    if (freq_hz > 0) {
        ledcWriteTone(kLedcChannel, freq_hz);
        ledcWrite(kLedcChannel, 128);
    } else {
        stopTone();
    }
    note_end_ms_ = millis() + duration_ms;
}

void Buzzer::stopTone() {
    if (PIN_PIEZO_PWM >= 0) {
        ledcWrite(kLedcChannel, 0);
    }
}

} // namespace esperdu
