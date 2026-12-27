#include "core/scene_ops.h"
#include "starter_templates/build_helpers.h"
#include "starter_templates/starter_templates.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace boron::starter_templates {

namespace {

void MakeGround(core::ProjectData& p) {
    const uint32_t width = p.terrain_width, height = p.terrain_height;
    // Gentle valley flight corridor along +X with raised ridge walls on +/-Y
    const float half_y = 0.5f * static_cast<float>(height);
    for (uint32_t y = 0; y < height; ++y) {
        const float ny = (static_cast<float>(y) - half_y) / std::max(1.0f, half_y);
        for (uint32_t x = 0; x < width; ++x) {
            const float nx = static_cast<float>(x) / std::max(1.0f, static_cast<float>(width));
            const float valley_wall = 12.0f * std::pow(std::abs(ny), 2.4f);
            const float rolling = 1.5f * std::sin(nx * 12.56637f) * std::abs(ny);
            p.terrain_heights[static_cast<size_t>(y) * width + x] = valley_wall + rolling;
        }
    }
}

// A trunk of 6 m on the ground, with a crown that belongs to it.
void AddTree(core::ProjectData& p, const std::string& group, int number, float x, float y) {
    const std::string n = std::to_string(number);
    core::Obstacle trunk;
    trunk.id = "obs_" + n;
    trunk.name = "Tree_" + n;
    trunk.parent_id = group;
    trunk.half_extents = {0.25f, 0.25f, 3.0f};
    trunk.transform.pos = {x, y, core::TerrainHeightAt(p, x, y) + 2.9f};
    core::Obstacle crown;
    crown.id = "obs_crown_" + n;
    crown.name = "Crown_" + n;
    crown.parent_id = trunk.id;
    crown.shape = core::ProxyShape::Sphere;
    const float radius = number % 2 ? 1.6f : 1.3f;
    crown.half_extents = {radius, radius, radius};
    crown.transform.pos = {0, 0, 3.0f};
    p.obstacles.push_back(std::move(trunk));
    p.obstacles.push_back(std::move(crown));
}

}  // namespace

// Flies through a valley with trees, from one end to the other.
void MakeRcPlane(core::ProjectData& p) {
    using core::EngineKind;
    using core::TriggerKind;
    p.template_id = "starter_rc_plane";
    p.robot_name = "RC_Plane_v1";
    MakeGround(p);
    p.sim.base_wind = {-2.5f, 0.4f, 0.0f};
    p.sim.wind_gust_amplitude = 1.2f;

    p.triggers = {
        MakeTrigger("spawn_a", "Spawn Point A", TriggerKind::SpawnPoint, {-40, 0, 12}, {2, 2, 1}),
        MakeTrigger("goal_b", "Goal Zone B", TriggerKind::GoalZone, {45, 0, 12}, {6, 6, 6}),
    };
    p.triggers[0].initial_speed = 14.0f;
    p.triggers[0].yaw_jitter_deg = 5.0f;

    const core::Vec3 up = {0, 0, 1};
    p.parts = {
        MakePart("part_fuselage", "Fuselage", core::kRobotId, {0, 0, 0}, {0.42f, 0.06f, 0.07f}, 0.64f),
        MakePart("part_wing_l", "Wing_L", "part_fuselage", {0.06f, 0.42f, 0.05f}, {0.12f, 0.36f, 0.01f}, 0.15f),
        MakePart("part_wing_r", "Wing_R", "part_fuselage", {0.06f, -0.42f, 0.05f}, {0.12f, 0.36f, 0.01f}, 0.15f),
        MakePart("part_aileron_l", "Aileron_L_Flap", "part_wing_l", {-0.15f, 0.12f, 0}, {0.03f, 0.2f, 0.006f}, 0.02f),
        MakePart("part_aileron_r", "Aileron_R_Flap", "part_wing_r", {-0.15f, -0.12f, 0}, {0.03f, 0.2f, 0.006f}, 0.02f),
        MakePart("part_elevator", "Elevator_Flap", "part_fuselage", {-0.6f, 0, 0.02f}, {0.04f, 0.24f, 0.006f}, 0.03f),
        MakePart("part_fin", "Fin", "part_fuselage", {-0.5f, 0, 0.16f}, {0.07f, 0.006f, 0.1f}, 0.03f),
        MakePart("part_rudder", "Rudder_Flap", "part_fin", {-0.1f, 0, 0.02f}, {0.03f, 0.005f, 0.08f}, 0.015f),
        MakePart("part_nose", "Nose", "part_fuselage", {0.46f, 0, 0}, {0.068f, 0.068f, 0.068f}, 0.1f),
        MakePart("part_propeller", "Propeller", "part_nose", {0.072f, 0, 0}, {0.005f, 0.14f, 0.012f}, 0.01f),
        MakePart("part_canopy", "Canopy", "part_fuselage", {0.23f, 0, 0.065f}, {0.04f, 0.04f, 0.07f}, 0.02f),
        MakePart("part_tail_boom", "Tail_Boom", "part_fuselage", {-0.45f, 0, 0.02f}, {0.12f, 0.03f, 0.035f}, 0.1f),
        MakePart("part_stabilizer", "Stabilizer", "part_tail_boom", {-0.07f, 0, 0}, {0.038f, 0.24f, 0.006f}, 0.03f),
    };
    p.parts[0].proxy_center = {0.04f, 0, 0};
    p.parts[8].shape = core::ProxyShape::Sphere;
    p.parts[10].shape = core::ProxyShape::Capsule;
    p.parts[10].transform.rot_deg = {0, 90, 0};
    SetAero(p.parts[1], 0.17f, up);
    SetAero(p.parts[2], 0.17f, up);
    p.parts[1].aero.cl0 = p.parts[2].aero.cl0 = 0.25f;
    SetAero(p.parts[3], 0.024f, up);
    SetAero(p.parts[4], 0.024f, up);
    SetAero(p.parts[5], 0.038f, up);
    SetAero(p.parts[12], 0.036f, up);
    SetAero(p.parts[6], 0.028f, {0, 1, 0});
    SetAero(p.parts[7], 0.012f, {0, 1, 0});
    p.parts[1].symmetry_partner_id = "part_wing_r";
    p.parts[2].symmetry_partner_id = "part_wing_l";
    p.parts[3].symmetry_partner_id = "part_aileron_r";
    p.parts[4].symmetry_partner_id = "part_aileron_l";

    p.engines = {
        MakeEngine("eng_nose_thruster", "Nose_Thruster", EngineKind::Thruster, "part_fuselage",
                   {0.55f, 0, 0}, {1, 0, 0}, 28.0f, 0.06f, 0),
        MakeEngine("eng_aileron_l", "Aileron_L", EngineKind::Hinge, "part_aileron_l",
                   {0.03f, 0, 0}, {0, 1, 0}, 4.5f, 0.03f, 25),
        MakeEngine("eng_aileron_r", "Aileron_R", EngineKind::Hinge, "part_aileron_r",
                   {0.03f, 0, 0}, {0, 1, 0}, 4.5f, 0.03f, 25),
        MakeEngine("eng_elevator", "Elevator", EngineKind::Hinge, "part_elevator",
                   {0.04f, 0, 0}, {0, 1, 0}, 5.0f, 0.03f, 25),
        MakeEngine("eng_rudder", "Rudder", EngineKind::Hinge, "part_rudder",
                   {0.03f, 0, 0}, {0, 0, 1}, 3.0f, 0.03f, 25),
    };
    // Servos, as in a real one. The right aileron goes up when the left one goes down.
    for (size_t i = 1; i < p.engines.size(); ++i) p.engines[i].to_position = true;
    p.engines[2].follows_id = "eng_aileron_l";
    p.engines[2].follow_share = -100;
    p.engines[1].symmetry_partner_id = "eng_aileron_r";
    p.engines[2].symmetry_partner_id = "eng_aileron_l";

    core::SensorMount fan;
    fan.id = "sens_nose_rayfan";
    fan.name = "Nose_RayFan";
    fan.part_id = "part_fuselage";
    fan.pos = {0.57f, 0, 0};
    fan.num_rays = 21;
    fan.max_range = 50.0f;
    core::SensorMount alt;
    alt.id = "sens_belly_alt";
    alt.name = "Belly_Altimeter";
    alt.kind = core::SensorKind::Altimeter;
    alt.part_id = "part_fuselage";
    alt.pos = {0, 0, -0.08f};
    alt.rot_deg = {0, 90, 0};
    alt.num_rays = 1;
    alt.max_range = 30.0f;
    p.sensors = {fan, alt};

    const std::string trees = AddGroup(p, "con_trees", "Trees");
    int number = 0;
    for (const auto& [x, y] : {std::pair{-15.f, 6.f}, {-4.f, -7.f}, {8.f, 4.f}, {18.f, -5.f}, {28.f, 8.f}}) {
        AddTree(p, trees, ++number, x, y);
    }

    WireBrain(p, {
        {core::kRobotId, "goal_dir"}, {core::kRobotId, "goal_dist"}, {"part_fuselage", "velocity"},
        {"part_fuselage", "gyro"}, {"part_fuselage", "gravity_dir"},
    });
}

}  // namespace boron::starter_templates
