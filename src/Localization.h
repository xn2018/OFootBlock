#pragma once

#include <string>
#include <string_view>

namespace Localization {
    // Loads Data/Interface/Translations/OFootBlock_<LANGUAGE>.txt (UTF-16LE/BE with BOM or UTF-8)
    // and falls back to OFootBlock_ENGLISH.txt. Lazy: the first call performs the file read once (thread-safe).
    void Load();

    // Returns the localized text for a_key, or a_fallback when the file/key is missing.
    std::string Get(std::string_view a_key, std::string_view a_fallback);
}  // namespace Localization
