#include "Localization.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "RE/I/INIPrefSettingCollection.h"
#include "RE/I/INISettingCollection.h"
#include "RE/S/Setting.h"

using namespace SKSE::log;

namespace {
    std::once_flag g_loadOnce;
    std::unordered_map<std::string, std::string> g_entries;

    std::string_view TrimView(std::string_view a_text) {
        while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.front()))) {
            a_text.remove_prefix(1);
        }
        while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.back()))) {
            a_text.remove_suffix(1);
        }
        return a_text;
    }

    std::string ToUpperAscii(std::string_view a_text) {
        std::string result(a_text);
        for (char& c : result) {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        return result;
    }

    // Community standard location: Data/Interface/Translations (Skyrim / SkyUI translation files live here).
    std::filesystem::path GetTranslationsDir() {
        std::vector<wchar_t> buffer(32768, L'\0');
        const DWORD length = ::GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        std::filesystem::path baseDir;
        if (length > 0 && length < buffer.size()) {
            baseDir = std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
        } else {
            baseDir = std::filesystem::current_path();
        }
        return baseDir / L"Data" / L"Interface" / L"Translations";
    }

    // Maps the game's sLanguage value (or a two-letter code) to the community-standard file suffix.
    // The 12 shipped templates match the languages used by OCum Ascended:
    // CHINESE, CZECH, ENGLISH, FRENCH, GERMAN, ITALIAN, JAPANESE, POLISH, PORTUGUESE, RUSSIAN, SPANISH, TURKISH.
    std::string DetectLanguageName() {
        auto* prefs = RE::INIPrefSettingCollection::GetSingleton();
        if (!prefs) {
            return "ENGLISH";
        }
        auto* setting = prefs->GetSetting(std::string_view("sLanguage:General"));
        if (!setting || setting->GetType() != RE::Setting::Type::kString) {
            return "ENGLISH";
        }
        const char* language = setting->GetString();
        if (!language) {
            return "ENGLISH";
        }

        const std::string upper = ToUpperAscii(language);
        static constexpr std::pair<std::string_view, std::string_view> kLanguages[] = {
            {"ENGLISH", "ENGLISH"},   {"EN", "ENGLISH"},       {"GERMAN", "GERMAN"},     {"DE", "GERMAN"},
            {"FRENCH", "FRENCH"},     {"FR", "FRENCH"},        {"SPANISH", "SPANISH"},   {"ES", "SPANISH"},
            {"ITALIAN", "ITALIAN"},   {"IT", "ITALIAN"},       {"JAPANESE", "JAPANESE"}, {"JA", "JAPANESE"},
            {"POLISH", "POLISH"},     {"PL", "POLISH"},        {"RUSSIAN", "RUSSIAN"},   {"RU", "RUSSIAN"},
            {"CHINESE", "CHINESE"},   {"ZH", "CHINESE"},       {"PORTUGUESE", "PORTUGUESE"}, {"PT", "PORTUGUESE"},
            {"CZECH", "CZECH"},       {"CS", "CZECH"},         {"TURKISH", "TURKISH"},   {"TR", "TURKISH"},
        };
        for (const auto& [name, standard] : kLanguages) {
            if (upper == name) {
                return std::string(standard);
            }
        }
        return "ENGLISH";
    }

    // Converts UTF-16LE / UTF-16BE (with BOM, Skyrim translation file style) or UTF-8 to UTF-8 text.
    std::string DecodeText(const std::string& a_bytes) {
        if (a_bytes.size() >= 2) {
            const auto b0 = static_cast<unsigned char>(a_bytes[0]);
            const auto b1 = static_cast<unsigned char>(a_bytes[1]);
            const bool utf16 = (b0 == 0xFF && b1 == 0xFE) || (b0 == 0xFE && b1 == 0xFF);
            if (utf16) {
                const bool bigEndian = (b0 == 0xFE);
                const std::size_t unitCount = (a_bytes.size() - 2) / 2;
                std::wstring wide(unitCount, L'\0');
                const auto* src = reinterpret_cast<const unsigned char*>(a_bytes.data() + 2);
                for (std::size_t i = 0; i < unitCount; ++i) {
                    const std::uint16_t unit =
                        bigEndian ? static_cast<std::uint16_t>((src[i * 2] << 8) | src[i * 2 + 1])
                                  : static_cast<std::uint16_t>((src[i * 2 + 1] << 8) | src[i * 2]);
                    wide[i] = static_cast<wchar_t>(unit);
                }
                if (wide.empty()) {
                    return {};
                }
                const int needed = ::WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                                                         nullptr, 0, nullptr, nullptr);
                if (needed <= 0) {
                    return {};
                }
                std::string utf8(static_cast<std::size_t>(needed), '\0');
                ::WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), utf8.data(), needed,
                                      nullptr, nullptr);
                return utf8;
            }
        }

        if (a_bytes.size() >= 3 && static_cast<unsigned char>(a_bytes[0]) == 0xEF &&
            static_cast<unsigned char>(a_bytes[1]) == 0xBB && static_cast<unsigned char>(a_bytes[2]) == 0xBF) {
            return a_bytes.substr(3);
        }
        return a_bytes;
    }

    // Accepts Skyrim translation style "$Key<TAB>Text" and simple "Key=Text" lines.
    bool ParseTranslationFile(const std::filesystem::path& a_path, std::unordered_map<std::string, std::string>& a_out) {
        std::ifstream input(a_path, std::ios::binary);
        if (!input.is_open()) {
            return false;
        }

        const std::string raw((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        if (raw.empty()) {
            return false;
        }

        const std::string text = DecodeText(raw);
        std::istringstream stream(text);
        std::string line;
        while (std::getline(stream, line)) {
            std::string_view view = TrimView(line);
            if (view.empty() || view.front() == '#' || view.front() == ';' || view.front() == '[' ||
                (view.size() >= 2 && view[0] == '/' && view[1] == '/')) {
                continue;
            }
            if (view.front() == '$') {
                view.remove_prefix(1);
            }

            const std::size_t eq = view.find('=');
            const std::size_t tab = view.find('\t');
            std::size_t sep = std::string_view::npos;
            if (eq != std::string_view::npos && (tab == std::string_view::npos || eq < tab)) {
                sep = eq;
            } else if (tab != std::string_view::npos) {
                sep = tab;
            }
            if (sep == std::string_view::npos) {
                continue;
            }

            const std::string_view key = TrimView(view.substr(0, sep));
            const std::string_view value = TrimView(view.substr(sep + 1));
            if (!key.empty()) {
                a_out[std::string(key)] = std::string(value);
            }
        }

        return !a_out.empty();
    }

    void LoadInternal() {
        const auto dir = GetTranslationsDir();
        const std::string language = DetectLanguageName();

        std::vector<std::filesystem::path> candidates;
        if (language != "ENGLISH") {
            candidates.push_back(dir / ("OFootBlock_" + language + ".txt"));
        }
        candidates.push_back(dir / "OFootBlock_ENGLISH.txt");

        for (const auto& path : candidates) {
            std::unordered_map<std::string, std::string> parsed;
            if (ParseTranslationFile(path, parsed)) {
                g_entries = std::move(parsed);
                logger::info("[OFootBlock] Loaded translation file '{}' ({} entries).", path.string(), g_entries.size());
                return;
            }
        }

        logger::warn("[OFootBlock] Translation file '{}' not found; using built-in English defaults.",
                     (dir / "OFootBlock_ENGLISH.txt").string());
    }
}  // namespace

namespace Localization {
    void Load() { std::call_once(g_loadOnce, LoadInternal); }

    std::string Get(std::string_view a_key, std::string_view a_fallback) {
        std::call_once(g_loadOnce, LoadInternal);
        const auto it = g_entries.find(std::string(a_key));
        if (it != g_entries.end()) {
            return it->second;
        }
        return std::string(a_fallback);
    }
}  // namespace Localization
