#include "Papyrus.h"

#include <cstdint>

#include "Config.h"
#include "Localization.h"

using namespace SKSE;
using namespace SKSE::log;

namespace OFootBlock {
    namespace {
        constexpr auto kScriptName = "OFootBlockAPI"sv;

        std::int32_t GetHotkeyKey1(RE::StaticFunctionTag*) { return static_cast<std::int32_t>(Config::GetKey1()); }

        std::int32_t GetHotkeyKey2(RE::StaticFunctionTag*) { return static_cast<std::int32_t>(Config::GetKey2()); }

        bool SetHotkeyKey1(RE::StaticFunctionTag*, std::int32_t a_keyCode) {
            if (a_keyCode < 0) {
                return false;
            }
            return Config::SetKey1(static_cast<std::uint32_t>(a_keyCode));
        }

        bool SetHotkeyKey2(RE::StaticFunctionTag*, std::int32_t a_keyCode) {
            if (a_keyCode < 0) {
                return false;
            }
            return Config::SetKey2(static_cast<std::uint32_t>(a_keyCode));
        }

        std::int32_t GetFreezeTarget(RE::StaticFunctionTag*) {
            return static_cast<std::int32_t>(Config::GetFreezeTarget());
        }

        bool SetFreezeTarget(RE::StaticFunctionTag*, std::int32_t a_target) { return Config::SetFreezeTarget(a_target); }

        std::int32_t GetFreezeBones(RE::StaticFunctionTag*) { return Config::GetFreezeBonesMask(); }

        bool SetFreezeBones(RE::StaticFunctionTag*, std::int32_t a_mask) { return Config::SetFreezeBonesMask(a_mask); }

        std::string GetLocalizedText(RE::StaticFunctionTag*, std::string a_key, std::string a_fallback) {
            return Localization::Get(a_key, a_fallback);
        }
    }  // namespace

    bool RegisterPapyrusFunctions(RE::BSScript::IVirtualMachine* a_vm) {
        if (!a_vm) {
            return false;
        }

        a_vm->RegisterFunction("GetHotkeyKey1"sv, kScriptName, GetHotkeyKey1);
        a_vm->RegisterFunction("GetHotkeyKey2"sv, kScriptName, GetHotkeyKey2);
        a_vm->RegisterFunction("SetHotkeyKey1"sv, kScriptName, SetHotkeyKey1);
        a_vm->RegisterFunction("SetHotkeyKey2"sv, kScriptName, SetHotkeyKey2);
        a_vm->RegisterFunction("GetFreezeTarget"sv, kScriptName, GetFreezeTarget);
        a_vm->RegisterFunction("SetFreezeTarget"sv, kScriptName, SetFreezeTarget);
        a_vm->RegisterFunction("GetFreezeBones"sv, kScriptName, GetFreezeBones);
        a_vm->RegisterFunction("SetFreezeBones"sv, kScriptName, SetFreezeBones);
        a_vm->RegisterFunction("GetLocalizedText"sv, kScriptName, GetLocalizedText);

        logger::info("[OFootBlock] Papyrus API registered under script '{}'.", kScriptName);
        return true;
    }
}  // namespace OFootBlock
