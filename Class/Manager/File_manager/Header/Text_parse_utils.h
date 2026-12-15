#pragma once

#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>

namespace file_text {
inline double parse_finite_double(std::string_view value) {
    std::size_t consumed = 0;
    const double parsed = std::stod(std::string(value), &consumed);
    if (consumed != value.size() || !std::isfinite(parsed)) {
        throw std::invalid_argument("Некорректное числовое значение.");
    }
    return parsed;
}

inline int parse_integer(std::string_view value) {
    std::size_t consumed = 0;
    const int parsed = std::stoi(std::string(value), &consumed);
    if (consumed != value.size()) {
        throw std::invalid_argument("Некорректное целое число.");
    }
    return parsed;
}

inline unsigned long parse_unsigned(std::string_view value) {
    if (value.empty() || value.front() == '-') {
        throw std::invalid_argument("Некорректный год.");
    }
    std::size_t consumed = 0;
    const auto parsed = std::stoul(std::string(value), &consumed);
    if (consumed != value.size()) {
        throw std::invalid_argument("Некорректный год.");
    }
    return parsed;
}

inline void trim(std::string& value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        value.clear();
        return;
    }
    const auto last = value.find_last_not_of(" \t\r\n");
    value = value.substr(first, last - first + 1);
}
} // namespace file_text
