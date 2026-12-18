#include "OFootBlockEventListener.h"

#include <charconv>
#include <string>
#include <string_view>

#include "Utils/BoneUtils.h"

namespace Events {
    OFootBlockEventListener* OFootBlockEventListener::GetSingleton() {
        static OFootBlockEventListener instance;
        return std::addressof(instance);
    }

    void OFootBlockEventListener::Register() {
        auto* modEventSource = SKSE::GetModCallbackEventSource();
        if (modEventSource) {
            modEventSource->AddEventSink(this);
            logger::info("[OFootBlock] ModEvent listener registered");
        }
    }

    void OFootBlockEventListener::Unregister() {
        auto* modEventSource = SKSE::GetModCallbackEventSource();
        if (modEventSource) {
            modEventSource->RemoveEventSink(this);
            logger::info("[OFootBlock] ModEvent listener unregistered");
        }
    }

    RE::BSEventNotifyControl OFootBlockEventListener::ProcessEvent(
        const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>* /*a_eventSource*/) {
        if (!a_event || a_event->eventName.empty()) {
            return RE::BSEventNotifyControl::kContinue;
        }

        const std::string_view eventName{a_event->eventName};
        const std::string& payload = a_event->strArg.c_str();

        if (eventName == "ofb_thread_start") {
            ParseScenePayload(payload, true);
            logger::info("[OFootBlock] ofb_thread_start received: {}", payload);
        } else if (eventName == "ofb_thread_end") {
            ParseScenePayload(payload, false);
            logger::info("[OFootBlock] ofb_thread_end received: {}", payload);
        }

        return RE::BSEventNotifyControl::kContinue;
    }

    void OFootBlockEventListener::ParseScenePayload(const std::string& a_payload, bool a_threadStart) {
        constexpr std::string_view key = "Actors=";
        auto pos = a_payload.find(key);
        if (pos == std::string::npos) {
            logger::warn("[OFootBlock] Actors field not found in payload: {}", a_payload);
            return;
        }

        pos += key.size();

        // The Actors field ends at the next '|' (or at the end of the payload).
        auto end = a_payload.find('|', pos);
        const std::string_view actorsView =
            (end == std::string::npos) ? std::string_view(a_payload).substr(pos)
                                       : std::string_view(a_payload).substr(pos, end - pos);

        if (actorsView.empty()) {
            logger::warn("[OFootBlock] Actors field is empty");
            return;
        }

        std::size_t start = 0;
        while (start < actorsView.size()) {
            const std::size_t comma = actorsView.find(',', start);
            std::string_view idView = (comma == std::string::npos) ? actorsView.substr(start)
                                                                    : actorsView.substr(start, comma - start);

            // Remove the optional "N:" / "P:" prefix added by the Papyrus addon.
            if (idView.size() > 2 && idView[1] == ':') {
                idView.remove_prefix(2);
            }

            if (!idView.empty()) {
                std::uint32_t formID = 0;
                const auto result = std::from_chars(idView.data(), idView.data() + idView.size(), formID, 10);
                if (result.ec == std::errc()) {
                    if (auto* actor = RE::TESForm::LookupByID<RE::Actor>(formID)) {
                        if (a_threadStart) {
                            Utils::BoneUtils::OnSceneStart(actor);
                        } else {
                            Utils::BoneUtils::OnSceneEnd(actor);
                        }
                    } else {
                        logger::warn("[OFootBlock] Actor not found for FormID {:08X}", formID);
                    }
                } else {
                    logger::error("[OFootBlock] Failed to parse actor id: {}", idView);
                }
            }

            if (comma == std::string_view::npos) {
                break;
            }
            start = comma + 1;
        }
    }
}  // namespace Events
