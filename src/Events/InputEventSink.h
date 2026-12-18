#pragma once

#include <mutex>

#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"
#include "Events/InputChordDetector.h"

namespace Events {
    class InputEventSink : public RE::BSTEventSink<RE::InputEvent*> {
    public:
        static InputEventSink& GetSingleton() noexcept;
        void Register();

        RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events,
                                              RE::BSTEventSource<RE::InputEvent*>* a_source) override;

    private:
        InputEventSink() = default;

        std::mutex _lock;
        InputChordDetector _chord;
        std::uint32_t _key1{0};
        std::uint32_t _key2{0};
        bool _registered{false};
    };
}  // namespace Events
