#pragma once

#include <atomic>
#include <cstdint>
#include <string>

namespace Config {
    enum class FreezeTarget : std::int32_t {
        kPlayerOnly = 0,
        kAllSceneActors = 1,
    };

    // Bit mask of the bone groups that should be kept at their reference rotation.
    enum FreezeBonesMask : std::int32_t {
        kNone = 0,
        kFeet = 1 << 0,  // NPC L Foot [Lft ] + NPC R Foot [Rft ]
        kToes = 1 << 1,  // NPC L Toe0 [LToe] + NPC R Toe0 [RToe]
        kBoth = kFeet | kToes,
    };

    inline constexpr std::uint32_t kDefaultKey1 = 42;  // Left Shift (DXScanCode)
    inline constexpr std::uint32_t kDefaultKey2 = 64;  // F6 (DXScanCode)

    inline constexpr std::int32_t kDefaultFreezeTarget = static_cast<std::int32_t>(FreezeTarget::kAllSceneActors);
    inline constexpr std::int32_t kDefaultFreezeBones = kBoth;

    // Keyboard keys use their DXScanCode (0-255); mouse buttons use 256 + button index.
    inline constexpr std::uint32_t kMinKeyCode = 1;
    inline constexpr std::uint32_t kMaxKeyCode = 511;

    // Load persisted settings from Data/SKSE/Plugins/OFootBlock.ini. Missing/invalid values keep defaults.
    void Load();
    bool Save();

    bool IsValidKeyCode(std::uint32_t a_key);

    std::uint32_t GetKey1();
    std::uint32_t GetKey2();
    FreezeTarget GetFreezeTarget();
    std::int32_t GetFreezeBonesMask();

    // Returns false (and leaves the old value untouched) if the value is invalid or identical to the other key.
    bool SetKey1(std::uint32_t a_key);
    bool SetKey2(std::uint32_t a_key);
    bool SetFreezeTarget(std::int32_t a_target);
    bool SetFreezeBonesMask(std::int32_t a_mask);
}  // namespace Config
