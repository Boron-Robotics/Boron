#pragma once

#include <cstdint>

namespace boron::studio {

// Where a panel stands in the project window. Kept in the settings by number, so only add new ones at the end.
enum class DockPlace : uint8_t {
    Bottom,  // below the middle of the screen, between the panels at the sides
    Side,    // a column of its own at the right edge
    Full,    // instead of the screen
};

struct PanelPlace {
    DockPlace place = DockPlace::Bottom;
    bool open = true;

    bool operator==(const PanelPlace&) const = default;
};

}  // namespace boron::studio
