#include "ui_test_harness.h"

#include "core/scene_ops.h"
#include "studio/app_config.h"
#include "studio/ui/icons.h"
#include "studio/ui/tokens.h"
#include "studio/view/toolbox.h"
#include "studio/view/tools.h"
#include "studio/view/viewport.h"
#include "tests/config_folder.h"

#include <ImGuizmo.h>
#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>

using namespace boron;
using namespace boron::studio;
namespace tokens = boron::studio::ui::tokens;

TEST_CASE("Every tool has an icon, and only those with handles snap") {
    for (const ToolSpec* spec : AllTools()) {
        CHECK(ui::HasIcon(spec->icon));
        CHECK(spec->steps.empty() == (spec->make != nullptr));
        CHECK(&SpecOf(spec->tool) == spec);
    }
    // What the handles did before there was a choice.
    CHECK(StepOf(EditTool::Move, {}) == 0.25f);
    CHECK(StepOf(EditTool::Rotate, {}) == 15.0f);
    CHECK(StepOf(EditTool::Scale, {}) == 0.1f);
    CHECK(StepOf(EditTool::Terrain, {}) == 0);
    CHECK(StepOf(EditTool::Move, {.on = true, .chosen = {9, 0, 0}}) == 1.0f);
}

TEST_CASE("The toolbox picks tools, snaps and folds") {
    tests::HeadlessUiHarness ui(ImVec2(900, 600));
    core::ProjectData p;
    p.terrain_width = p.terrain_height = 65;
    p.terrain_heights.assign(65 * 65, 0.0f);
    Editor ed(p);
    ToolboxState state;
    bool icons = true;
    const auto draw = [&] { RenderToolbox(ed, state, icons, {}, ImVec2(20, 20)); };
    // The middle of a row: 0 is the first tool.
    const float x = 20 + tokens::SpaceXs + tokens::ToolBtnWidth / 2, first = 20 + tokens::SpaceXs + tokens::ToolFoldHeight + 2;
    const auto tool = [&](int row) { return ImVec2(x, first + (tokens::ToolBtnHeight + 2) * static_cast<float>(row) + tokens::ToolBtnHeight / 2); };
    const ImVec2 fold(x, 20 + tokens::SpaceXs + tokens::ToolFoldHeight / 2);
    const float line = 9;  // between the tools and the switches
    const ImVec2 snap(x, tool(4).y + line), eye(x, tool(5).y + line);
    ui.RunFrame(draw);
    ui.RunFrame(draw);

    ui.ClickAt(tool(1), draw);
    CHECK(ed.tool == EditTool::Rotate);
    ui.ClickAt(tool(0), draw);
    CHECK(ed.tool == EditTool::Move);

    ui.ClickAt(snap, draw);
    CHECK(state.snap.on);
    ui.RunFrame(draw);
    ui.RunFrame(draw);
    ui.ClickAt(ImVec2(20 + 2 * tokens::SpaceXs + tokens::ToolBtnWidth + tokens::SpaceSm + 14, snap.y - 4), draw);  // the first step
    CHECK(state.snap.chosen[0] == 0);
    CHECK(state.snap.chosen[1] == 1);  // each tool has its own
    ui.ClickAt(eye, draw);
    CHECK_FALSE(icons);
    CHECK(state.snap.on);

    // Terrain does not snap, so the eye moves up.
    ui.ClickAt(tool(3), draw);
    CHECK(ed.tool == EditTool::Terrain);
    ui.RunFrame(draw);
    ui.ClickAt(snap, draw);
    CHECK(icons);
    CHECK(state.snap.on);

    // Folded, only the picked tool is left. A click on it opens the toolbox and picks nothing else.
    ui.ClickAt(fold, draw);
    CHECK_FALSE(state.open);
    ui.RunFrame(draw);
    ui.ClickAt(tool(2), draw);
    CHECK(ed.tool == EditTool::Terrain);
    CHECK_FALSE(state.open);
    ui.ClickAt(tool(0), draw);
    CHECK(state.open);
    CHECK(ed.tool == EditTool::Terrain);
    ui.ClickAt(fold, draw);
    ui.ClickAt(fold, draw);
    CHECK(state.open);
}

TEST_CASE("The toolbox stays as the user left it") {
    const auto dir = std::filesystem::temp_directory_path() / "boron_test_toolbox";
    std::filesystem::remove_all(dir);
    const tests::ConfigFolder folder(dir);
    AppConfigManager config;
    CHECK(config.Toolbox() == ToolboxState{});
    const ToolboxState left{.open = false, .snap = {.on = true, .chosen = {2, 0, 1}}};
    config.SetToolbox(left);
    AppConfigManager later;
    REQUIRE(later.Load());
    CHECK(later.Toolbox() == left);
    std::filesystem::remove_all(dir);
}

TEST_CASE("The handles move in the chosen steps, and Ctrl turns snapping around") {
    tests::HeadlessUiHarness ui(ImVec2(900, 600));
    core::ProjectData p;
    p.terrain_width = p.terrain_height = 65;
    p.terrain_heights.assign(65 * 65, 0.0f);
    Editor ed(p);
    ed.Select(core::AddObstacle(ed.project, core::ProxyShape::Box, {0, 0, 1}));
    Viewport view(nullptr);
    const auto draw = [&] {
        ImGuizmo::BeginFrame();
        view.EditFrame(ed);
    };
    ImGuiIO& io = ImGui::GetIO();
    // How far a drag of the blue arrow lifts the box.
    const auto lifted = [&] {
        auto& pos = ed.project.obstacles[0].transform.pos;
        pos = {0, 0, 1};
        ui.RunFrame(draw);
        view.camera.target = {0, 0, 1};
        view.camera.distance = 15;
        ImVec2 at(450, 300);
        bool found = false;
        for (int d = 24; d < 200 && !found; d += 3) {
            at.y = 300.0f - static_cast<float>(d);
            io.AddMousePosEvent(at.x, at.y);
            ui.RunFrame(draw);
            found = ImGuizmo::IsOver();
        }
        REQUIRE(found);
        io.AddMouseButtonEvent(0, true);
        ui.RunFrame(draw);
        for (int i = 1; i <= 7; ++i) {
            io.AddMousePosEvent(at.x, at.y - 11.0f * static_cast<float>(i));
            ui.RunFrame(draw);
        }
        io.AddMouseButtonEvent(0, false);
        ui.RunFrame(draw);
        ui.RunFrame(draw);
        return pos[2] - 1.0f;
    };
    const ImGuiKey ctrl = io.ConfigMacOSXBehaviors ? ImGuiMod_Super : ImGuiMod_Ctrl;  // Cmd on a Mac
    const auto whole = [](float value) { return std::abs(value - std::round(value)) < 1e-3f; };
    const float free = lifted();
    CHECK(free > 0.5f);
    CHECK_FALSE(whole(free));
    view.snap = {.on = true, .chosen = {2, 1, 0}};
    const float stepped = lifted();
    CHECK(stepped > 0.5f);
    CHECK(whole(stepped));
    io.AddKeyEvent(ctrl, true);
    CHECK(lifted() == doctest::Approx(free));
    view.snap.on = false;
    CHECK(lifted() == doctest::Approx(stepped));
    io.AddKeyEvent(ctrl, false);
}
