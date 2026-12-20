#include "input_driver.h"
#include <Arduino.h>
#include "boards/board_config.h"
#include "../core/power_manager.h"
#include "../core/buzzer.h"

namespace esperdu {

InputDriver g_input;

static constexpr uint32_t kDebounceMs = 30;
static constexpr uint32_t kLongPressMs = 750;

void InputDriver::init() {
    const int8_t pins[4] = {PIN_BTN_1, PIN_BTN_2, PIN_BTN_3, PIN_BTN_4};
    count_ = 0;
    for (int i = 0; i < 4; ++i) {
        if (pins[i] >= 0) {
            pinMode(pins[i], INPUT_PULLUP);
            btns_[count_] = {pins[i], false, false, false, 0, 0};
            count_++;
        }
    }
    Serial.printf("[INPUT] %d hardware buttons initialized\n", count_);
}

ButtonEvent InputDriver::poll() {
    const uint32_t now = millis();

    for (int i = 0; i < count_; ++i) {
        auto& b = btns_[i];
        const bool raw_pressed = (digitalRead(b.pin) == LOW);

        if (raw_pressed != b.last_raw) {
            b.last_raw = raw_pressed;
            b.last_change_ms = now;
        }

        if ((now - b.last_change_ms) >= kDebounceMs) {
            if (raw_pressed && !b.stable_pressed) {
                b.stable_pressed = true;
                b.long_fired = false;
                b.press_start_ms = now;
                g_power.notifyUserActivity();
            } else if (raw_pressed && b.stable_pressed && !b.long_fired) {
                if ((now - b.press_start_ms) >= kLongPressMs) {
                    b.long_fired = true;
                    g_buzzer.play(SoundPattern::LOCK_TOGGLE);
                    switch (i) {
                        case 0: return ButtonEvent::BTN1_LONG;
                        case 1: return ButtonEvent::BTN2_LONG;
                        case 2: return ButtonEvent::BTN3_LONG;
                        case 3: return ButtonEvent::BTN4_LONG;
                        default: break;
                    }
                }
            } else if (!raw_pressed && b.stable_pressed) {
                b.stable_pressed = false;
                if (!b.long_fired) {
                    g_buzzer.play(SoundPattern::CLICK);
                    switch (i) {
                        case 0: return ButtonEvent::BTN1_SHORT;
                        case 1: return ButtonEvent::BTN2_SHORT;
                        case 2: return ButtonEvent::BTN3_SHORT;
                        case 3: return ButtonEvent::BTN4_SHORT;
                        default: break;
                    }
                }
            }
        }
    }
    return ButtonEvent::NONE;
}

} // namespace esperdu
