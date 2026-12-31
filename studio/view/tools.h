#pragma once

#include "studio/editor.h"
#include "studio/view/pen.h"
#include "studio/view/toolbox_state.h"

#include <imgui.h>

#include <memory>
#include <optional>
#include <span>

// The tools of the 3D view in Edit Mode: their buttons (toolbox.h), keys, and what they do with the mouse.
//
// To add one: a kind in EditTool, a ViewTool with what it does, and a line in the list in tools.cpp. Its settings go
// into a panel of their own, see studio/panels/terrain_panel.h.
namespace boron::studio {

struct ToolInput {
    std::optional<Ray> ray;  // under the mouse, while that is over the view
    bool clicked = false;    // the left button went down on the view in this frame
    Pen pen;
};

// One is made when the user picks the tool, and gone when they pick another.
class ViewTool {
public:
    virtual ~ViewTool() = default;
    // Every frame while it is picked.
    virtual void Frame(Editor& ed, const ToolInput& in) = 0;
};

struct ToolSpec {
    EditTool tool;
    const char* icon;  // a name from assets/icons
    const char* name;  // the key of its text
    ImGuiKey key = ImGuiKey_None;
    const char* mouse = "tool.mouse";          // the key of the line above the view: what the mouse does
    void (*picked)(Editor& ed) = nullptr;
    // Without it, it moves, turns or scales what is selected with the handles of the viewport.
    std::unique_ptr<ViewTool> (*make)() = nullptr;
    // What the user can choose from for snapping. None: it does not snap. Only the first three tools can, see Snap.
    std::span<const float> steps = {};
    const char* unit = "";
};
const ToolSpec& SpecOf(EditTool tool);
// In the order of EditTool.
std::span<const ToolSpec* const> AllTools();

// The step that is chosen for a tool, 0 for one that does not snap.
float StepOf(EditTool tool, const Snap& snap);

// Always use this to change the tool.
void PickTool(Editor& ed, EditTool tool);

}  // namespace boron::studio
