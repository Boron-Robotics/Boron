#pragma once

#include <string_view>

namespace boron::core {

// Whether two names mean the same to a person: "Max Force", "max_force" and "maxforce" do, and "Position" is
// "Position (m)". Other letters than those of English have to be the same.
bool SameName(std::string_view a, std::string_view b);

}  // namespace boron::core
