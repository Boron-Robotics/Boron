#include "core/numbers.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace boron::core {

std::optional<double> ParseNumber(std::string_view text, std::string_view unit) {
    const auto trim = [](std::string_view s) {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
        return s;
    };
    text = trim(text);
    if (!unit.empty() && text.size() > unit.size()) {
        const std::string_view tail = text.substr(text.size() - unit.size());
        if (std::equal(tail.begin(), tail.end(), unit.begin(), [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); })) {
            text = trim(text.substr(0, text.size() - unit.size()));
        }
    }
    if (text.empty() || text.size() > 40 || text.find_first_not_of("0123456789+-.,eE") != std::string_view::npos) return std::nullopt;
    std::string number(text);
    if (const size_t comma = number.find(','); comma != std::string::npos) {
        // A decimal comma. "1,500" could also be one thousand five hundred, so it is not accepted.
        const std::string_view whole = std::string_view(number).substr(0, comma);
        const bool zero = whole.find_first_of("123456789") == std::string_view::npos;
        if (number.find_first_of(".,", comma + 1) != std::string::npos || whole.find('.') != std::string_view::npos) return std::nullopt;
        if (!zero && number.size() - comma - 1 == 3) return std::nullopt;
        number[comma] = '.';
    }
    char* end = nullptr;
    const double value = std::strtod(number.c_str(), &end);
    if (end != number.c_str() + number.size() || !std::isfinite(value)) return std::nullopt;
    return value;
}

std::string FormatNumber(double value) {
    if (value == 0 || !std::isfinite(value)) return "0";
    // Six digits that matter, which is what a float can hold.
    const int decimals = std::clamp(5 - static_cast<int>(std::floor(std::log10(std::abs(value)))), 0, 12);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", decimals, value);
    std::string out = buf;
    if (out.find('.') != std::string::npos) {
        out.erase(out.find_last_not_of('0') + 1);
        if (out.back() == '.') out.pop_back();
    }
    return out == "-0" ? "0" : out;
}

std::string ShortNumber(float v) {
    char text[32];
    std::snprintf(text, sizeof(text), std::abs(v) < 10 ? "%.2f" : "%.1f", static_cast<double>(v));
    std::string out = text;
    if (const auto comma = out.find(','); comma != std::string::npos) out[comma] = '.';  // some languages print one
    while (out.back() == '0') out.pop_back();
    if (out.back() == '.') out.pop_back();
    return out == "-0" ? "0" : out;
}

bool NotTheSame(float a, float b) { return std::abs(a - b) > std::max(1e-4f, 0.01f * std::max(std::abs(a), std::abs(b))); }

}  // namespace boron::core
