#include "internet/request.h"

#include <algorithm>

namespace boron::internet {

namespace {

char Lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

bool Same(std::string_view a, std::string_view b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return Lower(x) == Lower(y); });
}

// A line break would start another header.
bool OneLine(std::string_view text) {
    return std::none_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7f; });
}

bool ThisComputer(std::string_view url) {
    constexpr std::string_view kStart = "http://";
    if (!url.starts_with(kStart)) return false;
    url.remove_prefix(kStart.size());
    const std::string_view host = url.substr(0, url.find_first_of("/?#"));
    if (host.find_first_of("@\\") != std::string_view::npos) return false;  // "127.0.0.1@elsewhere" is elsewhere
    const std::string_view name = host.substr(0, host.find(':'));
    return name == "127.0.0.1" || name == "localhost";
}

}  // namespace

std::string_view Reply::HeaderValue(std::string_view name) const {
    const auto it = std::find_if(headers.begin(), headers.end(), [&](const Header& h) { return Same(h.name, name); });
    return it == headers.end() ? std::string_view() : it->value;
}

bool IsAllowed(const Request& request) {
    if (!OneLine(request.url) || request.url.find(' ') != std::string::npos) return false;
    for (const auto& h : request.headers) {
        if (h.name.empty() || h.name.find_first_of(": ") != std::string::npos || !OneLine(h.name) || !OneLine(h.value)) return false;
    }
    return request.url.starts_with("https://") || ThisComputer(request.url);
}

}  // namespace boron::internet
