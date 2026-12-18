#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "RE/A/Actor.h"
#include "RE/N/NiNode.h"

namespace Utils::BoneUtils {
    inline constexpr std::size_t kFootBoneCount = 4;

    // Order matches the reference layout used internally.
    enum class FootBoneSlot : std::size_t {
        kLeftFoot = 0,
        kRightFoot = 1,
        kLeftToe = 2,
        kRightToe = 3,
    };

    // -------------------------------------------------------------------------
    // Scene lifecycle (called from OStim thread start/end mod events).
    // -------------------------------------------------------------------------
    void OnSceneStart(RE::Actor* a_actor);
    void OnSceneEnd(RE::Actor* a_actor);

    // Drops all runtime state (active scene actors, cached clean poses, frozen node table).
    // Bind poses loaded from skeleton NIFs are static and kept.
    void ClearRuntimeState();

    // -------------------------------------------------------------------------
    // Per-frame hooks.
    // -------------------------------------------------------------------------

    // Actor::Update (NPC path). Handles reference binding + freeze restore for scene actors,
    // and keeps the clean standing pose cache updated for everyone else.
    void OnActorUpdate(RE::Actor* a_actor, float a_delta);

    // PlayerCharacter::UpdateAnimation (player path), called after the original function.
    void OnPlayerAnimationUpdate(RE::Actor* a_actor, float a_delta);

    // Called BEFORE NiNode::UpdateDownwardPass so the world transform is computed from the frozen rotation.
    // Returns true if the node's local rotation was overwritten.
    bool ApplyReferenceRotationBeforeUpdate(RE::NiNode* a_node);

    // -------------------------------------------------------------------------
    // Global enable switch (hotkey).
    // -------------------------------------------------------------------------
    bool ToggleEnabled();
    bool IsEnabled();
    void SetEnabled(bool a_enabled);
}  // namespace Utils::BoneUtils
