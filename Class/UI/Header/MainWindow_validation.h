#pragma once

#include <algorithm>
#include <string_view>
#include <QString>

namespace main_window_validation {
inline bool is_valid_password_text(const QString& password) {
    if (password.size() < 8 || password.size() > 50) return false;
    return std::all_of(password.cbegin(), password.cend(), [](QChar character) {
        constexpr std::string_view allowed_symbols = "!@#$%^&*()_+=.,:;?-";
        const ushort code = character.unicode();
        const bool latin_letter = (code >= 'A' && code <= 'Z') ||
                                  (code >= 'a' && code <= 'z');
        const bool digit = code >= '0' && code <= '9';
        const bool punctuation = code <= 0x7f &&
            std::string_view(allowed_symbols).find(static_cast<char>(code)) != std::string_view::npos;
        return latin_letter || digit || punctuation;
    });
}
} // namespace main_window_validation
