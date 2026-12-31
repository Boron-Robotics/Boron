#pragma once

#include <imgui.h>

#include <functional>

namespace boron::studio::ui {

// What is behind a glass panel: a blurred picture, and where on the screen it would be shown.
// Without a picture, the panel is dark and hardly see-through.
struct Backdrop {
    ImTextureID blurred = 0;
    ImVec2 at{}, size{};
};

// A floating panel of frosted glass, as large as its content, at the cursor.
void GlassPanel(const char* id, const Backdrop& behind, const std::function<void()>& content);
// One of a few choices side by side in it, as wide as its text. Returns whether it was clicked.
bool GlassChoice(const char* label, bool chosen);
// A thin line between two groups of buttons in it.
void GlassLine();

}  // namespace boron::studio::ui
