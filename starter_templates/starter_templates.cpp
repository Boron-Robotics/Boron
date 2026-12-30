#include "starter_templates/starters.h"

#include "core/graph.h"
#include "core/scene_ops.h"
#include "starter_templates/build_helpers.h"

#include <algorithm>

namespace boron::starter_templates {

namespace {

constexpr const Starter* kAll[] = {&kRcPlane, &kRoverMaze, &kRocketLanding, &kWalkingDuck, &kRobotArm};

const Starter* FindIf(auto&& matches) {
    const auto it = std::find_if(std::begin(kAll), std::end(kAll), [&](const Starter* s) { return matches(*s); });
    return it == std::end(kAll) ? nullptr : *it;
}

// No robot: flat ground with a start and a goal.
void MakeEmpty(core::ProjectData& p, const char* template_id) {
    p.template_id = template_id;
    p.triggers = {
        MakeTrigger("spawn_a", "Spawn Point A", core::TriggerKind::SpawnPoint, {-20, 0, 1}, {1, 1, 0.1f}),
        MakeTrigger("goal_b", "Goal Zone B", core::TriggerKind::GoalZone, {20, 0, 1}, {2, 2, 2}),
    };
    core::SetUpRobotNodes(p);
}

}  // namespace

std::span<const Starter* const> AllStarters() { return kAll; }
const Starter* Find(core::ProjectTemplateKind kind) { return FindIf([&](const Starter& s) { return s.kind == kind; }); }
const Starter* Find(std::string_view saved) { return FindIf([&](const Starter& s) { return s.saved == saved; }); }

void Fill(core::ProjectTemplateKind kind, core::ProjectData& p) {
    p.terrain_width = 128;
    p.terrain_height = 128;
    p.terrain_cell_size = 1.0f;
    p.terrain_heights.assign(static_cast<size_t>(p.terrain_width) * p.terrain_height, 0.0f);

    if (const Starter* starter = Find(kind)) {
        p.template_id = starter->saved;
        starter->make(p);
    } else if (kind == core::ProjectTemplateKind::BlankImportGlb) {
        MakeEmpty(p, "blank_import_glb");
        p.pending_glb_import = true;
    } else {
        MakeEmpty(p, "empty_arena");
    }
    if (p.has_robot) p.robot_pose.pos = core::SpawnPose(p).pos;
}

void ShowModel(core::ProjectData& p, const std::string& relpath) {
    for (size_t i = 0; i < p.parts.size(); ++i) {
        p.parts[i].glb_relpath = relpath;
        p.parts[i].glb_node = static_cast<int>(i);
    }
}

std::vector<std::string> ShownFirst(const core::ProjectData& p) {
    const Starter* starter = Find(p.template_id);
    if (!starter || !starter->shown_first || !core::FindEntity(p, starter->shown_first)) return {};
    return {starter->shown_first};
}

}  // namespace boron::starter_templates
