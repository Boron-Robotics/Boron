#pragma once

#include "studio/ui/theme.h"

#include <string>
#include <string_view>

namespace boron::studio::ui {

// A small button that copies `text`, and shows for a moment that it did.
inline constexpr float kCopyButtonSize = 22.0f;
void CopyButton(const char* id, const std::string& text);

// What the user wrote: a bubble at the right, as wide as its text needs, with a button beside it that copies it.
void UserBubble(const char* id, const std::string& text);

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
