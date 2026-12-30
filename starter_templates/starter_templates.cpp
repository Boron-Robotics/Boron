#include "starter_templates/starter_templates.h"

#include "core/graph.h"
#include "core/scene_ops.h"
#include "starter_templates/build_helpers.h"

namespace boron::starter_templates {

namespace {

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

void Fill(core::ProjectTemplateKind kind, core::ProjectData& p) {
    p.terrain_width = 128;
    p.terrain_height = 128;
    p.terrain_cell_size = 1.0f;
    p.terrain_heights.assign(static_cast<size_t>(p.terrain_width) * p.terrain_height, 0.0f);

    switch (kind) {
        case core::ProjectTemplateKind::EmptyArena: MakeEmpty(p, "empty_arena"); break;
        case core::ProjectTemplateKind::BlankImportGlb:
            MakeEmpty(p, "blank_import_glb");
            p.pending_glb_import = true;
            break;
        case core::ProjectTemplateKind::StarterRcPlane: MakeRcPlane(p); break;
        case core::ProjectTemplateKind::GroundRoverMaze: MakeRoverMaze(p); break;
        case core::ProjectTemplateKind::RocketLanding: MakeRocketLanding(p); break;
        case core::ProjectTemplateKind::WalkingDuck: MakeWalkingDuck(p); break;
        case core::ProjectTemplateKind::RobotArm: MakeRobotArm(p); break;
    }
    if (p.has_robot) p.robot_pose.pos = core::SpawnPose(p).pos;
}

std::vector<std::string> ShownFirst(const core::ProjectData& p) {
    // The plane is small, what it has to fly through is not.
    if (p.template_id == "starter_rc_plane" && core::FindEntity(p, "con_poles")) return {"con_poles"};
    return {};
}

std::string_view ModelOf(core::ProjectTemplateKind kind) {
    switch (kind) {
        case core::ProjectTemplateKind::RocketLanding: return "rocket.glb";
        case core::ProjectTemplateKind::WalkingDuck: return "duck.glb";
        case core::ProjectTemplateKind::RobotArm: return "arm.glb";
        default: return {};
    }
}

void ShowModel(core::ProjectData& p, const std::string& relpath) {
    for (size_t i = 0; i < p.parts.size(); ++i) {
        p.parts[i].glb_relpath = relpath;
        p.parts[i].glb_node = static_cast<int>(i);
    }
}

}  // namespace boron::starter_templates
