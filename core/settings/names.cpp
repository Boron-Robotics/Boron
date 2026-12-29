#include "core/settings/names.h"

#include <string>

namespace boron::core {

namespace {

std::string Bare(std::string_view name) {
    if (const size_t note = name.find(" ("); note != std::string_view::npos && note > 0) name = name.substr(0, note);
    std::string out;
    for (const char c : name) {
        if (c == ' ' || c == '_' || c == '-' || c == '(' || c == ')') continue;
        out += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    return out;
}

}  // namespace

bool SameName(std::string_view a, std::string_view b) { return Bare(a) == Bare(b); }

}  // namespace boron::core
