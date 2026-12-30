#pragma once

#include <string_view>

// Where the name and the control of a property row go. Every Property... component uses it, so that they all treat
// long names the same way: the control moves below a name that does not fit beside it.
namespace boron::studio::ui {

struct RowNeeds {
    float width = 0;        // of the control
    float column = 0;       // the name gets this much and the control the rest, so that rows line up; 0 = the control is at the right edge
    float height = 0;       // of the row, to center the name on; 0 = it stays at the top
    bool below = true;      // may the control move below the name? Otherwise a long name is shortened
};

// Draws the name, with its question mark inside WithRowHelp(), and leaves the cursor where the control starts.
// A name longer than the whole row is shortened, with the full one as a tooltip. Returns the room for the control.
float PropertyRow(std::string_view label, const RowNeeds& needs);

// The usual `column` for rows with a slider.
float SliderColumn();

}  // namespace boron::studio::ui
