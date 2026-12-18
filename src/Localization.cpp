#include "Localization.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <mutex>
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

    std::filesystem::path GetLocalizationDir() {
        std::vector<wchar_t> buffer(32768, L'\0');
        const DWORD length = ::GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        std::filesystem::path baseDir;
        if (length > 0 && length < buffer.size()) {
            baseDir = std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
        } else {
            baseDir = std::filesystem::current_path();
        }
        return baseDir / L"Data" / L"Interface" / L"Localization";
    }

    // Maps Skyrim's sLanguage value (e.g. ENGLISH, CHINESE) to the two-letter file suffix.
    std::string DetectLanguageCode() {
        auto* prefs = RE::INIPrefSettingCollection::GetSingleton();
        if (!prefs) {
            return "en";
        }
        auto* setting = prefs->GetSetting(std::string_view("sLanguage:General"));
        if (!setting || setting->GetType() != RE::Setting::Type::kString) {
            return "en";
        }
        const char* language = setting->GetString();
        if (!language) {
            return "en";
        }

        const std::string upper = ToUpperAscii(language);
        static constexpr std::pair<std::string_view, std::string_view> kLanguageCodes[] = {
            {"ENGLISH", "en"}, {"EN", "en"},     {"GERMAN", "de"},   {"DE", "de"},     {"FRENCH", "fr"},
            {"FR", "fr"},      {"SPANISH", "es"}, {"ES", "es"},       {"ITALIAN", "it"}, {"IT", "it"},
            {"JAPANESE", "ja"}, {"JA", "ja"},    {"POLISH", "pl"},   {"PL", "pl"},     {"RUSSIAN", "ru"},
            {"RU", "ru"},      {"CHINESE", "zh"}, {"ZH", "zh"},      {"PORTUGUESE", "pt"}, {"PT", "pt"},
            {"CZECH", "cs"},   {"CS", "cs"},     {"KOREAN", "ko"},   {"KO", "ko"},
        };
        for (const auto& [name, code] : kLanguageCodes) {
            if (upper == name) {
                return std::string(code);
            }
        }
        return "en";
    }

    // Accepts both "Key=Text" and Skyrim translation style "$Key<TAB>Text". Returns false if nothing usable was found.
    bool ParseLocalizationFile(const std::filesystem::path& a_path, std::unordered_map<std::string, std::string>& a_out) {
        std::ifstream input(a_path, std::ios::binary);
        if (!input.is_open()) {
            return false;
        }

        bool firstLine = true;
        std::string line;
        while (std::getline(input, line)) {
            if (firstLine) {
                firstLine = false;
                if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
                    static_cast<unsigned char>(line[1]) == 0xBB && static_cast<unsigned char>(line[2]) == 0xBF) {
                    line.erase(0, 3);
                }
            }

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
        const auto dir = GetLocalizationDir();
        const std::string languageCode = DetectLanguageCode();

        std::vector<std::filesystem::path> candidates;
        if (languageCode != "en") {
            candidates.push_back(dir / ("OFootBlock_" + languageCode + ".txt"));
        }
        candidates.push_back(dir / "OFootBlock_en.txt");

        for (const auto& path : candidates) {
            std::unordered_map<std::string, std::string> parsed;
            if (ParseLocalizationFile(path, parsed)) {
                g_entries = std::move(parsed);
                logger::info("[OFootBlock] Loaded localization file '{}' ({} entries).", path.string(), g_entries.size());
                return;
            }
        }

        logger::warn("[OFootBlock] Localization file '{}' not found; using built-in English defaults.",
                     (dir / "OFootBlock_en.txt").string());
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
