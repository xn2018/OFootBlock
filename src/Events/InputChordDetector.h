#pragma once

#include <chrono>
#include <cstdint>

namespace Events {
    struct InputKeyState {
        bool isDown{false};
        bool consumed{false};  // Prevent repeat triggering while both keys stay held
        std::chrono::steady_clock::time_point downTime{};
    };

    // Detects a two-key chord: both keys must be held at the same time, in either press order.
    // Key codes are normalized: keyboard DXScanCode 0-255, mouse 256 + button index.
    class InputChordDetector {
    public:
        std::uint32_t key1{0};
        std::uint32_t key2{0};

        InputKeyState state1;
        InputKeyState state2;

        void SetKeys(std::uint32_t a_key1, std::uint32_t a_key2);
        bool OnKeyEvent(std::uint32_t a_keyCode, bool a_isDown, bool a_isUp);
        void ResetOnKeyUp(std::uint32_t a_keyCode);

    private:
        void UpdateKeyState(std::uint32_t a_keyCode, bool a_isDown, bool a_isUp,
                            std::chrono::steady_clock::time_point a_now);
    };
}  // namespace Events
