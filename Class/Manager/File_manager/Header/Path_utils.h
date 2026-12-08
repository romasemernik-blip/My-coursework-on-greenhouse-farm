#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

// Converts UTF-8 paths explicitly so file access behaves consistently on
// Windows and POSIX systems without relying on deprecated u8path overloads.
inline std::filesystem::path path_from_utf8(std::string_view value) {
#ifdef _WIN32
    if (value.empty()) {
        return {};
    }
    const int input_size = static_cast<int>(value.size());
    const int required_size = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), input_size, nullptr, 0);
    if (required_size <= 0) {
        throw std::filesystem::filesystem_error(
            "Invalid UTF-8 path", std::error_code(GetLastError(), std::system_category()));
    }
    std::wstring wide_path(static_cast<std::size_t>(required_size), L'\0');
    const int converted_size = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), input_size,
        wide_path.data(), required_size);
    if (converted_size != required_size) {
        throw std::filesystem::filesystem_error(
            "Unable to convert UTF-8 path", std::error_code(GetLastError(), std::system_category()));
    }
    return std::filesystem::path(std::move(wide_path));
#else
    return std::filesystem::path(std::string(value));
#endif
}
