#include "core/components/sensor_kinds.h"
#include "core/terrain/landscape.h"
#include "starter_templates/build_helpers.h"
#include "starter_templates/starters.h"

#include <string>

namespace boron::starter_templates {

namespace {

// A wall that stands on flat ground.
void AddWall(core::ProjectData& p, const std::string& group, float x, float y, float half_x, float half_y) {
    core::Obstacle o;
    const std::string n = std::to_string(p.obstacles.size() + 1);
    o.id = "obs_" + n;
    o.name = "Wall_" + n;
    o.parent_id = group;
    o.shape = core::ProxyShape::Box;
    o.half_extents = {half_x, half_y, 0.5f};
    o.transform.pos = {x, y, 0.5f};
    p.obstacles.push_back(std::move(o));
}

// Drives around four walls to the other end of a closed yard, among rocks.
void Make(core::ProjectData& p) {
    using core::EngineKind;
    using core::TriggerKind;
    p.robot_name = "Rover_v1";
    p.triggers = {
        MakeTrigger("spawn_a", "Spawn Point A", TriggerKind::SpawnPoint, {-11.5f, 0, 0.3f}, {0.8f, 3, 0.1f}),
        MakeTrigger("goal_b", "Goal Zone B", TriggerKind::GoalZone, {11.5f, 0, 0.5f}, {1, 1, 0.5f}),
    };
    p.triggers[0].yaw_jitter_deg = 45;
    p.sim.brain_hz = 20;
    p.sim.max_episode_sec = 40;
    // Getting closer has to be worth more than the risk of a crash, or it learns to stand still. Walls are always
    // near here, so staying away from them costs nothing.
    p.rewards.progress = 5;
    p.rewards.progress_around = true;
    p.rewards.crash_penalty = 10;
    p.rewards.time_penalty = 0.05f;
    p.rewards.clearance = 0;
    SetQuickTrainer(p);
    p.parts = {
        MakePart("part_chassis", "Chassis", core::kRobotId, {0, 0, 0}, {0.3f, 0.2f, 0.07f}, 3.4f),
        MakePart("part_wheel_l", "Wheel_L", "part_chassis", {0.12f, 0.25f, -0.05f}, {0.12f, 0.12f, 0.03f}, 0.4f),
        MakePart("part_wheel_r", "Wheel_R", "part_chassis", {0.12f, -0.25f, -0.05f}, {0.12f, 0.12f, 0.03f}, 0.4f),
        MakePart("part_caster", "Caster", "part_chassis", {-0.22f, 0, -0.11f}, {0.06f, 0.06f, 0.06f}, 0.2f),
        MakePart("part_bumper", "Bumper", "part_chassis", {0.32f, 0, -0.03f}, {0.02f, 0.19f, 0.03f}, 0.1f),
        MakePart("part_deck", "Top_Deck", "part_chassis", {-0.04f, 0, 0.09f}, {0.2f, 0.15f, 0.02f}, 0.4f),
        MakePart("part_lidar", "LiDAR_Tower", "part_deck", {0.13f, 0, 0.05f}, {0.05f, 0.05f, 0.03f}, 0.1f),
    };
    p.parts[6].shape = core::ProxyShape::Cylinder;
    for (int i : {1, 2}) {
        p.parts[i].shape = core::ProxyShape::Cylinder;
        p.parts[i].transform.rot_deg = {90, 0, 0};
    }
    p.parts[3].shape = core::ProxyShape::Sphere;
    p.parts[3].roll = core::RollKind::Free;
    p.parts[1].symmetry_partner_id = "part_wheel_r";
    p.parts[2].symmetry_partner_id = "part_wheel_l";
    // More torque than this tips it over when it goes from full power forward to full power back.
    // Wheels are rolled 90 degrees about X, so local -Z is the chassis +Y axle direction.
    p.engines = {
        MakeEngine("eng_wheel_l", "DriveWheel_L", EngineKind::Hinge, "part_wheel_l",
                   {0, 0, 0}, {0, 0, -1}, 1.5f, 0.04f, 0),
        MakeEngine("eng_wheel_r", "DriveWheel_R", EngineKind::Hinge, "part_wheel_r",
                   {0, 0, 0}, {0, 0, -1}, 1.5f, 0.04f, 0),
    };
    p.engines[0].symmetry_partner_id = "eng_wheel_r";
    p.engines[1].symmetry_partner_id = "eng_wheel_l";

    core::SensorMount fan;
    fan.id = "sens_front_rayfan";
    fan.name = "RayFan_LiDAR";
    fan.part_id = "part_lidar";
    fan.pos = {0.05f, 0, 0.01f};
    core::ApplyPreset(fan, "sensor_preset.small_lidar");
    p.sensors = {fan};

    // Between the start and the goal stand four walls. Each has its gap at the other side than the one before.
    const std::string walls = AddGroup(p, "con_walls", "Walls");
    constexpr float kLong = 14, kWide = 5, kThin = 0.15f, kGap = 3;
    AddWall(p, walls, 0, kWide, kLong, kThin);
    AddWall(p, walls, 0, -kWide, kLong, kThin);
    AddWall(p, walls, -kLong, 0, kThin, kWide);
    AddWall(p, walls, kLong, 0, kThin, kWide);
    for (int i = 0; i < 4; ++i) {
        const float side = i % 2 ? 1.0f : -1.0f;
        AddWall(p, walls, -7.5f + 5 * static_cast<float>(i), side * 0.5f * kGap, kThin, kWide - 0.5f * kGap);
    }

    // The walls keep the yard level. The rocks are around it.
    core::ApplyLandscape(p, core::LandscapeKind::Rocky);

    using S = core::SignalKind;
    WireBrain(p, {
        {core::kRobotId, S::GoalDirection}, {core::kRobotId, S::GoalDistance}, {"part_chassis", S::Velocity},
        {"part_chassis", S::TurnRate},
    });
}

}  // namespace

const Starter kRoverMaze = {
    .kind = core::ProjectTemplateKind::GroundRoverMaze,
    .title = "hub.template.rover",
    .about = "hub.template.rover_about",
    .chips = {"hub.template.two_wheels", "hub.template.lidar"},
    .project_name = "Ground_Rover_Maze",
    .make = Make,
    .status = "hub.status.lidar",
};

}  // namespace boron::starter_templates
