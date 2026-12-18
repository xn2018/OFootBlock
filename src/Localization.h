#pragma once

#include <string>
#include <string_view>

namespace Localization {
    // Loads Data/Interface/Localization/OFootBlock_<game language>.txt and falls back to OFootBlock_en.txt.
    // Lazy: the first call performs the file read once (thread-safe).
    void Load();

    // Returns the localized text for a_key, or a_fallback when the file/key is missing.
    std::string Get(std::string_view a_key, std::string_view a_fallback);
}  // namespace Localization
