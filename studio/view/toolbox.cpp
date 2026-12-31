#include "studio/view/toolbox.h"

#include "core/text.h"
#include "studio/ui/components.h"
#include "studio/view/tools.h"

#include <cstdio>
#include <string>

namespace boron::studio {

using namespace ui;
using core::Say;
using core::Word;

namespace {

constexpr float kGap = 2.0f;

std::string TipOf(const ToolSpec& tool) {
    if (tool.key == ImGuiKey_None) return Word(tool.name);
    return Say("tool.with_key", {{"tool", Word(tool.name)}, {"key", ImGui::GetKeyName(tool.key)}});
}

// The steps of the picked tool, beside the snap button.
void StepButtons(const ToolSpec& tool, int& chosen) {
    for (int i = 0; i < static_cast<int>(tool.steps.size()); ++i) {
        if (i) ImGui::SameLine();
        char label[24];
        std::snprintf(label, sizeof(label), "%g%s", static_cast<double>(tool.steps[static_cast<size_t>(i)]), tool.unit);
        if (GlassChoice(label, i == chosen)) chosen = i;
    }
}

}  // namespace

void RenderToolbox(Editor& ed, ToolboxState& state, bool& show_icons, const Backdrop& behind, ImVec2 at) {
    const ToolSpec& now = SpecOf(ed.tool);
    const bool snaps = !now.steps.empty();
    const bool open = state.open;  // a click counts from the next frame on, so that nothing jumps in this one
    ImVec2 steps_at{};
    ImGui::SetCursorScreenPos(at);
    GlassPanel("##toolbox", behind, [&] {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(kGap, kGap));
        if (ToolButton("fold", {.icon = open ? "chevron-up" : "chevron-down", .tooltip = Word(open ? "tool.fold" : "tool.unfold"), .height = tokens::ToolFoldHeight})) state.open = !open;
        for (const ToolSpec* spec : AllTools()) {
            const bool picked = spec == &now;
            if (!open && !picked) continue;
            const std::string tip = open ? TipOf(*spec) : Word(spec->name);
            if (!ToolButton(spec->name, {.icon = spec->icon, .picked = picked, .tooltip = tip.c_str()})) continue;
            if (open) PickTool(ed, spec->tool);
            else state.open = true;
        }
        if (open) {
            GlassLine();
            if (snaps) {
                if (ToolButton("snap", {.icon = "magnet", .on = state.snap.on, .tooltip = state.snap.on ? nullptr : Word("tool.snap_tip")})) state.snap.on = !state.snap.on;
                steps_at = ImVec2(ImGui::GetItemRectMax().x + tokens::SpaceXs + tokens::SpaceSm, ImGui::GetItemRectMin().y);
            }
            if (ToolButton("icons", {.icon = show_icons ? "eye" : "eye-off", .on = show_icons, .tooltip = Word("tool.icons_tip")})) show_icons = !show_icons;
        }
        ImGui::PopStyleVar();
    });
    if (!open || !snaps || !state.snap.on) return;
    ImGui::SetCursorScreenPos(steps_at);
    GlassPanel("##snap_steps", behind, [&] {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(kGap, kGap));
        StepButtons(now, state.snap.chosen[static_cast<size_t>(now.tool)]);
        ImGui::PopStyleVar();
    });
}

}  // namespace boron::studio
