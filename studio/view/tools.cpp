#include "studio/view/tools.h"

#include "studio/terrain/terrain_tool.h"

#include <algorithm>

namespace boron::studio {

namespace {

constexpr float kMoveSteps[] = {0.1f, 0.25f, 1.0f}, kRotateSteps[] = {5, 15, 45}, kScaleSteps[] = {0.1f, 0.25f, 0.5f};

constexpr ToolSpec kMove = {.tool = EditTool::Move, .icon = "arrows-move", .name = "tool.move", .key = ImGuiKey_W, .steps = kMoveSteps, .unit = " m"};
constexpr ToolSpec kRotate = {.tool = EditTool::Rotate, .icon = "rotate", .name = "tool.rotate", .key = ImGuiKey_E, .steps = kRotateSteps, .unit = "\xC2\xB0"};
constexpr ToolSpec kScale = {.tool = EditTool::Scale, .icon = "resize", .name = "field.scale", .key = ImGuiKey_R, .steps = kScaleSteps};
constexpr ToolSpec kTerrain = {.tool = EditTool::Terrain, .icon = "mountain", .name = "tool.terrain", .key = ImGuiKey_B, .mouse = "tool.terrain_mouse",
                               .picked = [](Editor& ed) { ed.Select(kSelectTerrain); }, .make = MakeTerrainTool};
constexpr const ToolSpec* kAll[] = {&kMove, &kRotate, &kScale, &kTerrain};

}  // namespace

const ToolSpec& SpecOf(EditTool tool) { return *kAll[static_cast<size_t>(tool)]; }
std::span<const ToolSpec* const> AllTools() { return kAll; }

float StepOf(EditTool tool, const Snap& snap) {
    const auto steps = SpecOf(tool).steps;
    if (steps.empty()) return 0;
    return steps[static_cast<size_t>(std::clamp(snap.chosen[static_cast<size_t>(tool)], 0, static_cast<int>(steps.size()) - 1))];
}

void PickTool(Editor& ed, EditTool tool) {
    ed.tool = tool;
    if (const auto picked = SpecOf(tool).picked) picked(ed);
}

}  // namespace boron::studio
