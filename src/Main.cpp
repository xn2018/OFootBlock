#include <cstddef>

#include "Config.h"
#include "Hook.h"
#include "Localization.h"
#include "Papyrus.h"

#include "Events/OFootBlockEventListener.h"
#include "Events/InputEventSink.h"
#include "Events/CellWatcher.h"
#include "Utils/BoneUtils.h"

using namespace SKSE;
using namespace SKSE::log;
using namespace SKSE::stl;

namespace {
    void InitializeLogging() {
        auto path = log_directory();
        if (!path) {
            report_and_fail("Unable to lookup SKSE logs directory.");
        }
        *path /= PluginDeclaration::GetSingleton()->GetName();
        *path += L".log";

        std::shared_ptr<spdlog::logger> log;
        if (IsDebuggerPresent()) {
            log = std::make_shared<spdlog::logger>("Global", std::make_shared<spdlog::sinks::msvc_sink_mt>());
        } else {
            log = std::make_shared<spdlog::logger>(
                "Global", std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true));
        }

        spdlog::set_default_logger(std::move(log));
        spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%n] [%l] [%t] [%s:%#] %v");
    }

    void InitializeSerialization() {
        auto* serde = GetSerializationInterface();
        serde->SetUniqueID(_byteswap_ulong('OFB'));
    }

    void InitializeMessaging() {
        if (!GetMessagingInterface()->RegisterListener([](MessagingInterface::Message* message) {
                switch (message->type) {
                    case MessagingInterface::kInputLoaded: {
                        Events::InputEventSink::GetSingleton().Register();
                        break;
                    }
                    case MessagingInterface::kDataLoaded: {
                        Localization::Load();
                        Hook::CharacterHook::Install();

                        Events::OFootBlockEventListener::GetSingleton()->Register();
                        Events::MenuWatcher::GetSingleton()->Register();
                        Events::CellWatcher::GetSingleton()->Register();
                        break;
                    }
                    case MessagingInterface::kNewGame:
                    case MessagingInterface::kPreLoadGame: {
                        Utils::BoneUtils::ClearRuntimeState();
                        break;
                    }
                    default:
                        break;
                }
            })) {
            stl::report_and_fail("Unable to register message listener.");
        }
    }
}  // namespace

extern "C" DLLEXPORT constinit auto SKSEPlugin_Version = []() {
    SKSE::PluginVersionData v;
    v.PluginVersion(REL::Version("1.1.0.0"sv));
    v.PluginName("OFootBlock");
    v.AuthorName("Shyuecc");
    v.UsesAddressLibrary();
    v.UsesNoStructs();

    return v;
}();

extern "C" DLLEXPORT bool SKSEAPI SKSEPlugin_Query(const SKSE::QueryInterface* a_skse, SKSE::PluginInfo* a_info) {
    a_info->infoVersion = SKSE::PluginInfo::kVersion;
    a_info->name = "OFootBlock";
    a_info->version = 0x01010000;

    return true;
}

extern "C" DLLEXPORT bool SKSEAPI SKSEPlugin_Load(const LoadInterface* skse) {
    InitializeLogging();

    auto* plugin = PluginDeclaration::GetSingleton();
    auto version = plugin->GetVersion();
    log::info("{} {} is loading...", plugin->GetName(), version);

    Config::Load();

    Init(skse);
    InitializeMessaging();
    InitializeSerialization();

    if (auto* papyrus = GetPapyrusInterface()) {
        papyrus->Register(OFootBlock::RegisterPapyrusFunctions);
    } else {
        log::error("[OFootBlock] Papyrus interface unavailable; MCM settings will not work.");
    }

    log::info("{} has finished loading.", plugin->GetName());
    return true;
}
