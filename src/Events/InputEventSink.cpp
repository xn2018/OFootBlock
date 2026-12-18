#include "Events/InputEventSink.h"

#include "Config.h"
#include "Localization.h"
#include "Utils/BoneUtils.h"

namespace Events {
    namespace {
        // Normalize an input event to the key-code space used by SkyUI keymap options:
        // keyboard = DXScanCode (0-255), mouse = 256 + button index.
        std::uint32_t NormalizeKeyCode(const RE::ButtonEvent* a_btn) {
            switch (a_btn->GetDevice()) {
                case RE::INPUT_DEVICE::kKeyboard:
                    return a_btn->GetIDCode();
                case RE::INPUT_DEVICE::kMouse:
                    return 256u + a_btn->GetIDCode();
                default:
                    return 0;
            }
        }
    }  // namespace

    InputEventSink& InputEventSink::GetSingleton() noexcept {
        static InputEventSink instance;
        return instance;
    }

    void InputEventSink::Register() {
        std::lock_guard lock(_lock);
        if (_registered) {
            return;
        }
        auto* inputManager = RE::BSInputDeviceManager::GetSingleton();
        if (inputManager) {
            inputManager->AddEventSink(this);
            _registered = true;
            logger::info("[OFootBlock] InputEventSink installed.");
        }
    }

    RE::BSEventNotifyControl InputEventSink::ProcessEvent(RE::InputEvent* const* a_events,
                                                          RE::BSTEventSource<RE::InputEvent*>*) {
        if (!a_events || !*a_events) {
            return RE::BSEventNotifyControl::kContinue;
        }

        auto* ui = RE::UI::GetSingleton();
        if (!ui || ui->GameIsPaused()) {
            return RE::BSEventNotifyControl::kContinue;
        }

        for (RE::InputEvent* event = *a_events; event; event = event->next) {
            if (event->GetEventType() != RE::INPUT_EVENT_TYPE::kButton) {
                continue;
            }
            auto* button = event->AsButtonEvent();
            if (!button) {
                continue;
            }

            const std::uint32_t keyCode = NormalizeKeyCode(button);
            if (keyCode == 0) {
                continue;
            }

            bool triggered = false;
            {
                std::lock_guard lock(_lock);
                const std::uint32_t key1 = Config::GetKey1();
                const std::uint32_t key2 = Config::GetKey2();
                if (key1 != _key1 || key2 != _key2) {
                    _key1 = key1;
                    _key2 = key2;
                    _chord.SetKeys(key1, key2);
                }

                if (keyCode == key1 || keyCode == key2) {
                    triggered = _chord.OnKeyEvent(keyCode, button->IsDown(), button->IsUp());
                }
            }

            if (triggered) {
                const bool enabled = Utils::BoneUtils::ToggleEnabled();
                logger::info("[OFootBlock] Hotkey pressed: freeze {}", enabled ? "ON" : "OFF");
                const std::string message = Localization::Get(enabled ? "NotifyFreezeOn" : "NotifyFreezeOff",
                                                               enabled ? "OFootBlock: Foot freeze ON"
                                                                       : "OFootBlock: Foot freeze OFF");
                RE::DebugNotification(message.c_str());
            }
        }

        return RE::BSEventNotifyControl::kContinue;
    }
}  // namespace Events
