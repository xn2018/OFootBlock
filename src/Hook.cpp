#include "Hook.h"

#include "REL/REL.h"
#include "RE/A/Actor.h"
#include "RE/N/NiNode.h"
#include "Utils/BoneUtils.h"

namespace Hook {
    // PlayerCharacter::UpdateAnimation - override; called after the animation pose has been written to the player bones.
    void CharacterHook::UpdateAnimation(RE::Actor* a_this, float a_delta) {
        _UpdateAnimation(a_this, a_delta);
        Utils::BoneUtils::OnPlayerAnimationUpdate(a_this, a_delta);
    }

    // Actor::Update (Character vtable) - NPC animation update path.
    void CharacterHook::CharacterUpdate(RE::Actor* a_this, float a_delta) {
        _CharacterUpdate(a_this, a_delta);
        Utils::BoneUtils::OnActorUpdate(a_this, a_delta);
    }

    // NiNode::UpdateDownwardPass - runs right before world transforms are propagated to children.
    // Restoring the local rotation BEFORE the original call makes the frozen pose take effect in the same frame.
    void CharacterHook::UpdateDownwardPass(RE::NiNode* a_this, RE::NiUpdateData& a_data, std::uint32_t a_arg2) {
        Utils::BoneUtils::ApplyReferenceRotationBeforeUpdate(a_this);
        _UpdateDownwardPass(a_this, a_data, a_arg2);
    }

    void CharacterHook::Install() {
        REL::Relocation<std::uintptr_t> PlayerCharacterVtbl{RE::VTABLE_PlayerCharacter[0]};
        REL::Relocation<std::uintptr_t> CharacterVtbl{RE::VTABLE_Character[0]};
        REL::Relocation<std::uintptr_t> NiNodeVtbl{RE::VTABLE_NiNode[0]};

        // PlayerCharacter::UpdateAnimation is at vtable offset 0x7D
        _UpdateAnimation = PlayerCharacterVtbl.write_vfunc(0x7D, UpdateAnimation);
        // Actor::Update is at vtable offset 0xAD
        _CharacterUpdate = CharacterVtbl.write_vfunc(0xAD, CharacterUpdate);
        // NiNode::UpdateDownwardPass is at vtable offset 0x2C
        _UpdateDownwardPass = NiNodeVtbl.write_vfunc(0x2C, UpdateDownwardPass);
    }
}  // namespace Hook
