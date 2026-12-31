#pragma once

#include "studio/editor.h"
#include "studio/ui/glass.h"
#include "studio/view/toolbox_state.h"

#include <imgui.h>

namespace boron::studio {

// The buttons on the left of the 3D view: every tool of tools.h, whether its handles snap, and what the view shows.
// Folded, only the picked tool is left. `at` is its top left corner on the screen.
void RenderToolbox(Editor& ed, ToolboxState& state, bool& show_icons, const ui::Backdrop& behind, ImVec2 at);

}  // namespace boron::studio
