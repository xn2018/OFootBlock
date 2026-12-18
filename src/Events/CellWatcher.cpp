#include "Events/CellWatcher.h"

#include "Utils/BoneUtils.h"

namespace Events {
    RE::BSEventNotifyControl MenuWatcher::ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                                                       RE::BSTEventSource<RE::MenuOpenCloseEvent>*) {
        if (a_event) {
            static RE::BSFixedString loadingMenu("Loading Menu");
            if (a_event->menuName == loadingMenu && a_event->opening) {
                Utils::BoneUtils::ClearRuntimeState();
            }
        }
        return RE::BSEventNotifyControl::kContinue;
    }

    void MenuWatcher::Register() {
        if (_registered) {
            return;
        }
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->GetEventSource<RE::MenuOpenCloseEvent>()->AddEventSink(this);
            _registered = true;
        }
    }

    RE::BSEventNotifyControl CellWatcher::ProcessEvent(const RE::TESCellFullyLoadedEvent* a_event,
                                                       RE::BSTEventSource<RE::TESCellFullyLoadedEvent>*) {
        if (a_event && a_event->cell) {
            Utils::BoneUtils::ClearRuntimeState();
        }
        return RE::BSEventNotifyControl::kContinue;
    }

    void CellWatcher::Register() {
        if (_registered) {
            return;
        }
        if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
            holder->AddEventSink<RE::TESCellFullyLoadedEvent>(this);
            _registered = true;
        }
    }
}  // namespace Events
