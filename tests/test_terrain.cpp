#include "core/simulation.h"
#include "core/terrain/brush.h"
#include "core/terrain/landscape.h"
#include "core/terrain/stamps.h"
#include "core/text.h"
#include "studio/panels/terrain_panel.h"
#include "studio/serializer.h"
#include "studio/terrain/brush_looks.h"
#include "studio/terrain/landscape_looks.h"
#include "studio/view/viewport.h"
#include "tests/ui_test_harness.h"

#include <doctest/doctest.h>

#include <algorithm>

using namespace boron;
using core::BrushKind;

namespace {

core::ProjectData Flat(uint32_t points = 65, float cell = 1) {
    core::ProjectData p;
    p.terrain_width = p.terrain_height = points;
    p.terrain_cell_size = cell;
    p.terrain_heights.assign(static_cast<size_t>(points) * points, 0.0f);
    return p;
}

core::Brush BrushOf(BrushKind kind, float size = 12) {
    core::Brush b;
    b.kind = kind;
    b.size = size;
    core::SetUsualSizes(Flat(), b);
    return b;
}

// Holds the brush at one place.
void Hold(core::ProjectData& p, const core::Brush& b, core::Vec2 at, float seconds, bool opposite = false) {
    core::BrushStroke stroke(p, b, at);
    for (float t = 0; t < seconds; t += 0.02f) stroke.Move(p, at, 0.02f, opposite);
}

float H(const core::ProjectData& p, float x, float y) { return core::TerrainHeightAt(p, x, y); }

}  // namespace

TEST_CASE("Every brush and stamp has a description and a look, and changes only what it covers") {
    REQUIRE(core::AllBrushSpecs().size() == studio::AllBrushLooks().size());
    for (size_t i = 0; i < core::AllBrushSpecs().size(); ++i) {
        const auto kind = static_cast<BrushKind>(i);
        CAPTURE(i);
        CHECK(core::SpecOf(kind).kind == kind);
        CHECK(studio::LookOf(kind).kind == kind);
        CHECK(std::string(core::Word(studio::LookOf(kind).name)) != "");
        CHECK(std::string(core::Word(studio::LookOf(kind).hint)) != "");

        // On bumpy ground each of them does something, but nothing beyond its rim.
        auto p = Flat();
        for (int y = 0; y < 65; ++y) for (int x = 0; x < 65; ++x) p.terrain_heights[static_cast<size_t>(y * 65 + x)] = (x + y) % 3 ? 0.0f : 0.5f;
        const auto before = p.terrain_heights;
        core::BrushStroke stroke(p, BrushOf(kind), {-4, 0});
        for (int n = 0; n <= 20; ++n) stroke.Move(p, {-4 + 0.4f * static_cast<float>(n), 0}, 0.02f);
        CHECK(p.terrain_heights != before);
        const core::GroundView ground(p);
        for (int y = 0; y < 65; ++y) for (int x = 0; x < 65; ++x) {
            if (std::abs(ground.YOf(y)) > 6.01f || std::abs(ground.XOf(x)) > 10.01f) REQUIRE(ground.At(x, y) == before[ground.Index(x, y)]);
            REQUIRE(std::isfinite(ground.At(x, y)));
        }
    }
    for (size_t i = 0; i < core::AllStampSpecs().size(); ++i) {
        const auto& stamp = core::SpecOf(static_cast<core::StampKind>(i));
        CHECK(static_cast<size_t>(stamp.kind) == i);
        float most = 0;
        for (float y = -1.4f; y <= 1.4f; y += 0.05f) for (float x = -1.4f; x <= 1.4f; x += 0.05f) {
            const float h = stamp.shape(x, y);
            most = std::max(most, std::abs(h));
            if (stamp.square ? std::max(std::abs(x), std::abs(y)) > 1.01f : std::hypot(x, y) > 1.01f) CHECK(h == 0);
        }
        CHECK(most == doctest::Approx(1).epsilon(0.12));
    }
}

TEST_CASE("Raise lifts, Shift lowers, and the frame rate does not matter") {
    auto p = Flat();
    Hold(p, BrushOf(BrushKind::Raise), {0, 0}, 1);
    CHECK(H(p, 0, 0) == doctest::Approx(3).epsilon(0.03));  // half of a radius of 6 m each second
    CHECK(H(p, 5, 0) > 0);
    CHECK(H(p, 5, 0) < 0.5f);
    CHECK(H(p, 6, 0) == 0);
    auto slow = Flat();
    core::BrushStroke stroke(slow, BrushOf(BrushKind::Raise), {0, 0});
    for (int i = 0; i < 20; ++i) stroke.Move(slow, {0, 0}, 0.05f);
    CHECK(H(slow, 0, 0) == doctest::Approx(3).epsilon(0.03));
    Hold(p, BrushOf(BrushKind::Raise), {0, 0}, 2, true);
    CHECK(H(p, 0, 0) < -2.5f);

    // A fast mouse leaves no gaps.
    auto line = Flat();
    core::BrushStroke fast(line, BrushOf(BrushKind::Raise, 4), {-20, 0});
    fast.Move(line, {-20, 0}, 0.02f);
    fast.Move(line, {20, 0}, 0.02f);
    for (float x = -19; x < 19; x += 1) CHECK(H(line, x, 0) > 0);
}

TEST_CASE("Flatten, Smooth and Roughen") {
    auto p = Flat();
    for (int y = 0; y < 65; ++y) for (int x = 0; x < 65; ++x) p.terrain_heights[static_cast<size_t>(y * 65 + x)] = 0.1f * static_cast<float>(x);  // 3.2 in the middle
    auto rough = p;
    Hold(p, BrushOf(BrushKind::Flatten), {0, 0}, 3);
    for (const float x : {-1.0f, 0.0f, 1.0f}) CHECK(H(p, x, 0) == doctest::Approx(3.2));
    CHECK(H(p, 10, 0) == doctest::Approx(4.2));
    auto exact = BrushOf(BrushKind::Flatten);
    exact.to_height = true;
    exact.height = -1;
    Hold(p, exact, {0, 0}, 3);
    CHECK(H(p, 0, 0) == -1);

    // The bumps are the same every time, and Smooth takes them away.
    auto again = rough;
    Hold(rough, BrushOf(BrushKind::Roughen), {0, 0}, 1);
    Hold(again, BrushOf(BrushKind::Roughen), {0, 0}, 1);
    CHECK(rough.terrain_heights == again.terrain_heights);
    const auto bumps = [](const core::ProjectData& q) {
        float most = 0;
        for (int i = -3; i <= 3; ++i) most = std::max(most, std::abs(H(q, static_cast<float>(i), 0) - 0.1f * static_cast<float>(i) - 3.2f));
        return most;
    };
    const float before = bumps(rough);
    CHECK(before > 0.05f);
    Hold(rough, BrushOf(BrushKind::Smooth), {0, 0}, 4);
    CHECK(bumps(rough) < 0.5f * before);
}

TEST_CASE("A ramp joins two heights evenly, a stamp has its exact size, and both follow the mouse without piling up") {
    auto p = Flat();
    for (int y = 0; y < 65; ++y) for (int x = 33; x < 65; ++x) p.terrain_heights[static_cast<size_t>(y * 65 + x)] = 4;
    core::BrushStroke ramp(p, BrushOf(BrushKind::Ramp), {-10, 0});
    ramp.Move(p, {-5, 9}, 0.02f);
    CHECK(ramp.Move(p, {10, 0}, 0.02f));
    CHECK_FALSE(ramp.Move(p, {10, 0}, 0.02f));
    CHECK(H(p, -5, 0) == doctest::Approx(1));
    CHECK(H(p, 0, 0) == doctest::Approx(2));
    CHECK(H(p, 5, 0) == doctest::Approx(3));
    CHECK(H(p, -5, 15) == 0);

    auto q = Flat();
    auto step = BrushOf(BrushKind::Stamp, 8);
    step.stamp = core::StampKind::Step;
    step.stamp_height = 0.15f;
    core::BrushStroke stamp(q, step, {0, 0});
    for (int i = 0; i <= 10; ++i) stamp.Move(q, {static_cast<float>(i), 0}, 0.02f);
    CHECK(*std::max_element(q.terrain_heights.begin(), q.terrain_heights.end()) == doctest::Approx(0.15));
    CHECK(H(q, 0, 0) == 0);
    CHECK(H(q, 14, 4) == doctest::Approx(0.15));
    CHECK(H(q, 15, 0) == 0);
    stamp.Move(q, {10, 0}, 0.02f, true);  // Shift alone changes it too
    CHECK(H(q, 10, 0) == doctest::Approx(-0.15));
}

TEST_CASE("What stands on the ground goes along with it, what floats stays") {
    auto p = Flat();
    const auto box = core::AddObstacle(p, core::ProxyShape::Box, {0, 0, 0});
    const auto on_box = core::AddObstacle(p, core::ProxyShape::Box, {0, 0, 0});
    REQUIRE(core::MoveEntity(p, on_box, box));
    const auto bird = core::AddObstacle(p, core::ProxyShape::Sphere, {1, 0, 8});
    const auto far = core::AddObstacle(p, core::ProxyShape::Box, {25, 0, 0});
    const auto goal = core::AddTrigger(p, core::TriggerKind::GoalZone, {-1, 0, 0});
    const auto group = core::AddContainer(p, "");
    REQUIRE(core::MoveEntity(p, far, group));
    p.triggers[0].pos[2] = p.triggers[0].half_extents[2];
    const auto z = [&](const std::string& id) { return core::EntityFrame(p, id)->pos[2]; };
    const float box_z = z(box), child_z = z(on_box), bird_z = z(bird), far_z = z(far), goal_z = z(goal);
    Hold(p, BrushOf(BrushKind::Raise), {0, 0}, 1);
    CHECK(z(box) == doctest::Approx(box_z + H(p, 0, 0)));
    CHECK(z(on_box) - z(box) == doctest::Approx(child_z - box_z));
    CHECK(z(goal) == doctest::Approx(goal_z + H(p, -1, 0)));
    CHECK(z(bird) == bird_z);
    CHECK(z(far) == far_z);
    Hold(p, BrushOf(BrushKind::Raise), {25, 0}, 1);
    CHECK(z(far) == doctest::Approx(far_z + H(p, 25, 0)));

    // Something loose rests on the highest ground below it, so it is never stuck in a slope beside it.
    auto q = Flat();
    core::AddObstacle(q, core::ProxyShape::Box, {0, 0, 0});
    q.obstacles[0].mass = 1;
    const float start = core::EntityFrame(q, q.obstacles[0].id)->pos[2], edge = core::BoundsOf(q, q.obstacles[0].id)->hi[0];
    Hold(q, BrushOf(BrushKind::Raise), {edge + 3, 0}, 1);
    CHECK(H(q, edge, 0) > H(q, 0, 0));
    CHECK(core::EntityFrame(q, q.obstacles[0].id)->pos[2] == doctest::Approx(start + H(q, edge, 0)).epsilon(0.01));
}

TEST_CASE("The ground gets another size and detail and keeps its shape") {
    auto p = Flat();
    Hold(p, BrushOf(BrushKind::Raise), {5, 0}, 1);
    const float top = H(p, 5, 0);
    CHECK(core::SizeOfGround(p) == core::GroundSize{64, 64, 1});
    core::ResizeGround(p, {100, 40, 0.5f});
    CHECK(p.terrain_width == 201);
    CHECK(p.terrain_height == 81);
    CHECK(p.terrain_heights.size() == 201u * 81u);
    CHECK(H(p, 5, 0) == doctest::Approx(top));
    core::ResizeGround(p, {100000, 10, 0.01f});  // too much for any computer
    CHECK(p.terrain_width <= core::kMostGroundPoints);
    CHECK(p.terrain_width > core::kMostGroundPoints * 9 / 10);
    CHECK(p.terrain_height >= 2);
    CHECK(core::GroundView(p));
    CHECK_FALSE(core::CellForRobot(p));
}

TEST_CASE("The Terrain tool shapes the ground with the mouse, as one step to undo") {
    tests::HeadlessUiHarness ui(ImVec2(900, 600));
    studio::Editor ed(Flat());
    studio::Viewport view(nullptr);
    const auto draw = [&] {
        view.EditFrame(ed);
        ed.TickHistory(ImGui::IsMouseDown(ImGuiMouseButton_Left));
    };
    ui.RunFrame(draw);
    view.camera.target = {0, 0, 0};
    view.camera.distance = 30;
    ui.RunFrame(draw);
    studio::PickTool(ed, studio::EditTool::Terrain);
    CHECK(ed.selected == studio::kSelectTerrain);
    ImGuiIO& io = ImGui::GetIO();
    io.AddMousePosEvent(450, 300);
    ui.RunFrame(draw);
    CHECK(ed.brush.size > 0);
    CHECK_FALSE(ed.CanUndo());
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    for (int i = 0; i < 40; ++i) ui.RunFrame(draw);
    const float high = H(ed.project, 0, 0);
    CHECK(high > 0.5f);
    CHECK_FALSE(ed.CanUndo());
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    for (int i = 0; i < 5; ++i) ui.RunFrame(draw);
    CHECK(H(ed.project, 0, 0) == doctest::Approx(high).epsilon(0.05));
    CHECK(view.ShowsTerrainOf(ed.project));
    ed.Undo();
    CHECK(H(ed.project, 0, 0) == 0);
    CHECK_FALSE(ed.CanUndo());
    ui.RunFrame(draw);
    CHECK(view.ShowsTerrainOf(ed.project));

    // The panel works with every brush, and selecting something else puts the brush away.
    for (const auto* look : studio::AllBrushLooks()) {
        ed.brush.kind = look->kind;
        ui.RunFrame([&] { studio::RenderTerrainPanel(ed); });
        ui.RunFrame(draw);
        CHECK(ed.tool == studio::EditTool::Terrain);
    }
    ed.Select(studio::kSelectEnvironment);
    ui.RunFrame(draw);
    CHECK(ed.tool == studio::EditTool::Move);
    for (const auto* tool : studio::AllTools()) CHECK(studio::SpecOf(tool->tool).tool == tool->tool);
}

TEST_CASE("Physics feels the shaped ground") {
    auto p = Flat();
    auto step = BrushOf(BrushKind::Stamp, 8);
    step.stamp = core::StampKind::Step;
    step.stamp_height = 1;
    Hold(p, step, {0, 0}, 0.02f);
    for (const float x : {0.0f, 12.0f}) {  // on the step and beside it
        core::AddObstacle(p, core::ProxyShape::Box, {x, 0, 0});
        auto& box = p.obstacles.back();
        box.half_extents = {0.25f, 0.25f, 0.25f};
        box.proxy_center = {0, 0, 0};
        box.mass = 1;
        box.transform.pos = {x, 0, 2};
    }
    std::string err;
    const auto sim = core::Simulation::Create(p, core::Driver::Hand, err);
    REQUIRE_MESSAGE(sim, err);
    while (sim->Time() < 3) REQUIRE(sim->Step());
    CHECK(sim->ObstaclePose(0).pos[2] == doctest::Approx(1.25).epsilon(0.02));
    CHECK(sim->ObstaclePose(1).pos[2] == doctest::Approx(0.25).epsilon(0.05));
}

TEST_CASE("Every ready-made terrain has a look, and level ground for the start, the goal and wide objects") {
    REQUIRE(core::AllLandscapeSpecs().size() == studio::AllLandscapeLooks().size());
    for (size_t i = 0; i < core::AllLandscapeSpecs().size(); ++i) {
        const auto kind = static_cast<core::LandscapeKind>(i);
        const auto& look = studio::LookOf(kind);
        CAPTURE(look.asset);
        CHECK(core::SpecOf(kind).kind == kind);
        CHECK(look.kind == kind);
        CHECK(std::string(core::Word(look.name)) != "");
        CHECK(std::string(core::Word(look.hint)) != "");

        auto p = Flat(129);
        p.sim.max_episode_sec = 60;
        const auto start = core::AddTrigger(p, core::TriggerKind::SpawnPoint, {-20, 5, 1}), goal = core::AddTrigger(p, core::TriggerKind::GoalZone, {25, -10, 1});
        const auto wall = core::AddObstacle(p, core::ProxyShape::Box, {10, 30, 0}), bird = core::AddObstacle(p, core::ProxyShape::Sphere, {30, 45, 20});
        for (auto& o : p.obstacles) if (o.id == wall) o.half_extents = {8, 0.2f, 1};
        const auto above = [&](const std::string& id) { const auto at = core::EntityFrame(p, id)->pos; return at[2] - H(p, at[0], at[1]); };
        std::vector<float> before;
        const std::vector<std::string> all = {start, goal, wall, bird};
        for (const auto& id : all) before.push_back(above(id));
        core::ApplyLandscape(p, kind);
        CHECK(p.landscape == kind);
        const core::GroundView ground(p);
        REQUIRE(ground);
        CHECK(ground.LengthX() == doctest::Approx(128));
        for (const float z : p.terrain_heights) REQUIRE((std::isfinite(z) && std::abs(z) < 64));
        const auto [low, high] = std::minmax_element(p.terrain_heights.begin(), p.terrain_heights.end());
        CHECK((*high - *low > 1) == (kind != core::LandscapeKind::Flat));
        // All keep their height above the ground.
        for (size_t k = 0; k < all.size(); ++k) CHECK(above(all[k]) == doctest::Approx(before[k]).epsilon(0.001));
        CHECK(H(p, -20, 5) == doctest::Approx(0));
        const auto level = [&](float x, float y, float dx, float dy) {
            for (const float sx : {-1.0f, 0.0f, 1.0f}) for (const float sy : {-1.0f, 0.0f, 1.0f}) CHECK(H(p, x + sx * dx, y + sy * dy) == doctest::Approx(H(p, x, y)).epsilon(0.001));
        };
        level(-20, 5, 1, 1);
        level(25, -10, 1, 1);
        level(10, 30, 8, 0.2f);
        // Its colors are colors.
        const float half = 0.5f * ground.LengthX();
        for (int y = 0; y < ground.height; y += 7) for (int x = 0; x < ground.width; x += 7) for (const float up : {0.3f, 0.8f, 1.0f}) {
            const glm::vec3 c = look.ground({{ground.XOf(x), ground.YOf(y), ground.At(x, y)}, up, half, ground.cell});
            for (int k = 0; k < 3; ++k) REQUIRE((c[k] >= 0 && c[k] <= 1));
        }
        // Once more changes nothing, and Flat takes it away.
        const auto once = p.terrain_heights;
        core::ApplyLandscape(p, kind);
        float most = 0;
        REQUIRE(once.size() == p.terrain_heights.size());
        for (size_t k = 0; k < once.size(); ++k) most = std::max(most, std::abs(once[k] - p.terrain_heights[k]));
        CHECK(most < 0.001f);
        core::ApplyLandscape(p, core::LandscapeKind::Flat);
        CHECK(*std::max_element(p.terrain_heights.begin(), p.terrain_heights.end()) == 0);
        for (size_t k = 0; k < all.size(); ++k) CHECK(above(all[k]) == doctest::Approx(before[k]).epsilon(0.001));
    }
}

TEST_CASE("A ready-made terrain is one step to undo, and shows in the 3D view") {
    tests::HeadlessUiHarness ui(ImVec2(900, 600));
    studio::Editor ed(Flat());
    studio::Viewport view(nullptr);
    const auto draw = [&] {
        view.EditFrame(ed);
        ed.TickHistory(false);
    };
    for (int i = 0; i < 3; ++i) ui.RunFrame(draw);
    studio::UseLandscape(ed, core::LandscapeKind::Desert);
    for (int i = 0; i < 5; ++i) ui.RunFrame(draw);
    CHECK(ed.project.landscape == core::LandscapeKind::Desert);
    CHECK(view.ShowsTerrainOf(ed.project));
    REQUIRE(ed.CanUndo());
    ed.Undo();
    CHECK(ed.project.landscape == core::LandscapeKind::Flat);
    CHECK(ed.project.terrain_heights == Flat().terrain_heights);
    CHECK_FALSE(ed.CanUndo());
}
