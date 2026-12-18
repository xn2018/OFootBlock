#include "Config.h"

#include <array>
#include <cctype>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>

namespace {
    std::atomic<std::uint32_t> g_key1{Config::kDefaultKey1};
    std::atomic<std::uint32_t> g_key2{Config::kDefaultKey2};
    std::atomic<std::int32_t> g_freezeTarget{Config::kDefaultFreezeTarget};
    std::atomic<std::int32_t> g_freezeBones{Config::kDefaultFreezeBones};
    std::mutex g_ioMutex;

    std::filesystem::path GetIniPath() {
        std::array<wchar_t, 32768> buffer{};
        const DWORD length = ::GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        std::filesystem::path baseDir;
        if (length > 0 && length < buffer.size()) {
            baseDir = std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
        } else {
            baseDir = std::filesystem::current_path();
        }
        return baseDir / L"Data" / L"SKSE" / L"Plugins" / L"OFootBlock.ini";
    }

    std::string_view Trim(std::string_view a_text) {
        while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.front()))) {
            a_text.remove_prefix(1);
        }
        while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.back()))) {
            a_text.remove_suffix(1);
        }
        return a_text;
    }

    bool EqualsIgnoreCase(std::string_view a_lhs, std::string_view a_rhs) {
        if (a_lhs.size() != a_rhs.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a_lhs.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(a_lhs[i])) !=
                std::tolower(static_cast<unsigned char>(a_rhs[i]))) {
                return false;
            }
        }
        return true;
    }

    bool ParseInt(std::string_view a_text, std::int32_t& a_out) {
        const auto* begin = a_text.data();
        const auto* end = a_text.data() + a_text.size();
        const auto result = std::from_chars(begin, end, a_out);
        return result.ec == std::errc() && result.ptr == end;
    }

    bool IsValidBonesMask(std::int32_t a_mask) {
        return a_mask >= Config::kFeet && a_mask <= Config::kBoth;
    }

    bool IsValidTarget(std::int32_t a_target) {
        return a_target >= static_cast<std::int32_t>(Config::FreezeTarget::kPlayerOnly) &&
               a_target <= static_cast<std::int32_t>(Config::FreezeTarget::kAllSceneActors);
    }
}  // namespace

namespace Config {
    bool IsValidKeyCode(std::uint32_t a_key) {
        return a_key >= kMinKeyCode && a_key <= kMaxKeyCode;
    }

    void Load() {
        std::lock_guard lock(g_ioMutex);
        std::uint32_t key1 = kDefaultKey1;
        std::uint32_t key2 = kDefaultKey2;
        std::int32_t freezeTarget = kDefaultFreezeTarget;
        std::int32_t freezeBones = kDefaultFreezeBones;

        const auto path = GetIniPath();
        std::ifstream input(path);
        if (!input.is_open()) {
            logger::info("[OFootBlock] Config file not found ({}), using defaults.", path.string());
        } else {
            std::string line;
            while (std::getline(input, line)) {
                const auto trimmed = Trim(line);
                if (trimmed.empty() || trimmed.front() == '#' || trimmed.front() == ';' || trimmed.front() == '[') {
                    continue;
                }

                const auto separator = trimmed.find('=');
                if (separator == std::string_view::npos) {
                    continue;
                }

                const auto key = Trim(trimmed.substr(0, separator));
                const auto value = Trim(trimmed.substr(separator + 1));
                if (value.empty()) {
                    continue;
                }

                std::int32_t number = 0;
                if (!ParseInt(value, number)) {
                    logger::warn("[OFootBlock] Invalid value for '{}' in config: {}", std::string(key), std::string(value));
                    continue;
                }

                if (EqualsIgnoreCase(key, "Key1")) {
                    if (IsValidKeyCode(static_cast<std::uint32_t>(number))) {
                        key1 = static_cast<std::uint32_t>(number);
                    }
                } else if (EqualsIgnoreCase(key, "Key2")) {
                    if (IsValidKeyCode(static_cast<std::uint32_t>(number))) {
                        key2 = static_cast<std::uint32_t>(number);
                    }
                } else if (EqualsIgnoreCase(key, "FreezeTarget")) {
                    if (IsValidTarget(number)) {
                        freezeTarget = number;
                    }
                } else if (EqualsIgnoreCase(key, "FreezeBones")) {
                    if (IsValidBonesMask(number)) {
                        freezeBones = number;
                    }
                }
            }

            if (key1 == key2) {
                logger::warn("[OFootBlock] Key1 and Key2 are identical in config ({}); falling back to defaults.", key1);
                key1 = kDefaultKey1;
                key2 = kDefaultKey2;
            }
        }

        g_key1.store(key1, std::memory_order_release);
        g_key2.store(key2, std::memory_order_release);
        g_freezeTarget.store(freezeTarget, std::memory_order_release);
        g_freezeBones.store(freezeBones, std::memory_order_release);

        logger::info("[OFootBlock] Settings: Key1={} Key2={} FreezeTarget={} FreezeBones={}", key1, key2, freezeTarget,
                     freezeBones);
    }

    bool Save() {
        std::lock_guard lock(g_ioMutex);
        const auto path = GetIniPath();
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);

        std::ofstream output(path, std::ios::trunc);
        if (!output.is_open()) {
            logger::warn("[OFootBlock] Unable to write config file: {}", path.string());
            return false;
        }

        output << "; OFootBlock configuration\n";
        output << "; Key1/Key2: DXScanCode (keyboard 0-255, mouse 256+button), both must be held together\n";
        output << "; FreezeTarget: 0 = Player only, 1 = All OStim scene actors\n";
        output << "; FreezeBones: 1 = Feet, 2 = Toes, 3 = Feet and toes\n";
        output << "[Settings]\n";
        output << "Key1=" << g_key1.load(std::memory_order_acquire) << '\n';
        output << "Key2=" << g_key2.load(std::memory_order_acquire) << '\n';
        output << "FreezeTarget=" << g_freezeTarget.load(std::memory_order_acquire) << '\n';
        output << "FreezeBones=" << g_freezeBones.load(std::memory_order_acquire) << '\n';
        output.flush();
        return output.good();
    }

    std::uint32_t GetKey1() { return g_key1.load(std::memory_order_acquire); }

    std::uint32_t GetKey2() { return g_key2.load(std::memory_order_acquire); }

    FreezeTarget GetFreezeTarget() {
        return static_cast<FreezeTarget>(g_freezeTarget.load(std::memory_order_acquire));
    }

    std::int32_t GetFreezeBonesMask() { return g_freezeBones.load(std::memory_order_acquire); }

    bool SetKey1(std::uint32_t a_key) {
        if (!IsValidKeyCode(a_key) || a_key == g_key2.load(std::memory_order_acquire)) {
            return false;
        }
        g_key1.store(a_key, std::memory_order_release);
        Save();
        logger::info("[OFootBlock] Key1 changed to {}", a_key);
        return true;
    }

    bool SetKey2(std::uint32_t a_key) {
        if (!IsValidKeyCode(a_key) || a_key == g_key1.load(std::memory_order_acquire)) {
            return false;
        }
        g_key2.store(a_key, std::memory_order_release);
        Save();
        logger::info("[OFootBlock] Key2 changed to {}", a_key);
        return true;
    }

    bool SetFreezeTarget(std::int32_t a_target) {
        if (!IsValidTarget(a_target)) {
            return false;
        }
        g_freezeTarget.store(a_target, std::memory_order_release);
        Save();
        logger::info("[OFootBlock] FreezeTarget changed to {}", a_target);
        return true;
    }

    bool SetFreezeBonesMask(std::int32_t a_mask) {
        if (!IsValidBonesMask(a_mask)) {
            return false;
        }
        g_freezeBones.store(a_mask, std::memory_order_release);
        Save();
        logger::info("[OFootBlock] FreezeBones changed to {}", a_mask);
        return true;
    }
}  // namespace Config
