#pragma once

#include <stdint.h>
#include <stdbool.h>

namespace esperdu {

enum class ButtonEvent : uint8_t {
    NONE = 0,
    BTN1_SHORT,   // Next screen
    BTN1_LONG,    // Open Settings / Wi-Fi Sync
    BTN2_SHORT,   // Action / Rec-Pause / Zoom
    BTN2_LONG,    // Toggle Rain-Lock (Touch Lock)
    BTN3_SHORT,   // Enduro: Zoom+ / Prev screen
    BTN3_LONG,    // Enduro: Toggle Map Heading-Up
    BTN4_SHORT,   // Enduro: Zoom- / Lap
    BTN4_LONG     // Enduro: Toggle Rec/Pause
};

class InputDriver {
public:
    void init();
    ButtonEvent poll();

private:
    struct BtnState {
        int8_t pin;
        bool last_raw;
        bool stable_pressed;
        bool long_fired;
        uint32_t last_change_ms;
        uint32_t press_start_ms;
    };

    static constexpr int kMaxBtns = 4;
    BtnState btns_[kMaxBtns] = {};
    int count_ = 0;
};

extern InputDriver g_input;

} // namespace esperdu
