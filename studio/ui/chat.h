#pragma once

#include "studio/ui/theme.h"

#include <string_view>

namespace boron::studio::ui {

// What the user wrote: a bubble at the right, as wide as its text needs.
void UserBubble(const char* id, std::string_view text);

// One thing that an AI changed or suggests, with how it stands and a button. Returns true when that is clicked.
// Without `action` there is no button.
struct ChangeRowProps {
    std::string_view text;
    std::string_view status;
    ChipTone tone = ChipTone::Neutral;
    const char* action = nullptr;
    const char* disabled = nullptr;  // why the button does nothing now
};
bool ChangeRow(const char* id, const ChangeRowProps& props);

// Looks like a field to type in, but is a button: for a field that opens somewhere else.
bool PromptButton(const char* id, std::string_view icon, std::string_view hint, float width);

}  // namespace boron::studio::ui
