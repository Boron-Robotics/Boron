#pragma once

#include <array>

namespace boron::studio {

// Whether the handles move in steps, and which step of each tool is chosen: an index into ToolSpec::steps.
struct Snap {
    bool on = false;
    std::array<int, 3> chosen = {1, 1, 0};  // Move, Rotate, Scale

    bool operator==(const Snap&) const = default;
};

// How the user left the toolbox of the 3D view. The same for every project.
struct ToolboxState {
    bool open = true;
    Snap snap;

    bool operator==(const ToolboxState&) const = default;
};

}  // namespace boron::studio
