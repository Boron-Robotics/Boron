#pragma once

#include <optional>
#include <span>
#include <string_view>

// Choices that are nothing more than a name: each is an enum in the program, and a name in files and for Python.
// The names are written down once, in a list called NamesOf, next to their enum. A name in a file never changes.
//
// Kinds that also have settings or do something have a description instead, see core/components/.
namespace boron::core {

template <typename Kind>
struct SavedName {
    Kind kind;
    const char* name;
};

template <typename Kind>
constexpr const char* NameOf(Kind kind) {
    for (const auto& n : NamesOf(kind)) if (n.kind == kind) return n.name;
    return "";
}

// Nothing for a name that this version does not know.
template <typename Kind>
constexpr std::optional<Kind> KindNamed(std::string_view name) {
    for (const auto& n : NamesOf(Kind{})) if (name == n.name) return n.kind;
    return std::nullopt;
}

}  // namespace boron::core
