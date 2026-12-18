#include "Events/InputChordDetector.h"

namespace Events {
    void InputChordDetector::SetKeys(std::uint32_t a_key1, std::uint32_t a_key2) {
        if (key1 == a_key1 && key2 == a_key2) {
            return;
        }
        key1 = a_key1;
        key2 = a_key2;
        state1 = {};
        state2 = {};
    }

    bool InputChordDetector::OnKeyEvent(std::uint32_t a_keyCode, bool a_isDown, bool a_isUp) {
        if (key1 == 0 || key2 == 0 || key1 == key2) {
            return false;
        }

        const auto now = std::chrono::steady_clock::now();
        UpdateKeyState(a_keyCode, a_isDown, a_isUp, now);

        if (!a_isDown) {
            return false;
        }

        // Order A: key1 already held, key2 is pressed now.
        if (a_keyCode == key2 && state1.isDown && !state2.consumed) {
            state2.consumed = true;
            return true;
        }

        // Order B: key2 already held, key1 is pressed now.
        if (a_keyCode == key1 && state2.isDown && !state1.consumed) {
            state1.consumed = true;
            return true;
        }

        return false;
    }

    void InputChordDetector::ResetOnKeyUp(std::uint32_t a_keyCode) {
        if (a_keyCode == key1) {
            state1 = {};
        }
        if (a_keyCode == key2) {
            state2 = {};
        }
    }

    void InputChordDetector::UpdateKeyState(std::uint32_t a_keyCode, bool a_isDown, bool a_isUp,
                                            std::chrono::steady_clock::time_point a_now) {
        InputKeyState* state = nullptr;
        if (a_keyCode == key1) {
            state = &state1;
        } else if (a_keyCode == key2) {
            state = &state2;
        } else {
            return;
        }

        if (a_isDown) {
            if (!state->isDown) {
                state->isDown = true;
                state->downTime = a_now;
                state->consumed = false;
            }
        } else if (a_isUp) {
            ResetOnKeyUp(a_keyCode);
        }
    }
}  // namespace Events
