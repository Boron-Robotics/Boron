#include "core/components/sensor_kinds.h"
#include "core/terrain/landscape.h"
#include "starter_templates/build_helpers.h"
#include "starter_templates/starters.h"

#include <string>
#include <utility>

namespace boron::starter_templates {

namespace {

constexpr const char* kPoleGroup = "con_poles";

struct Pole {
    float x, y, radius, height;
};
// Rows across the way, each one shifted against the one before, so no wide lane leads straight through.
constexpr Pole kPoles[] = {
    {-24, 11.5f, 0.85f, 18},   {-25, 4, 0.8f, 16.4f},    {-25, -4, 0.8f, 16.4f},     {-24, -11.5f, 0.75f, 15},
    {-13, 8, 0.8f, 16.4f},     {-12, 0, 0.85f, 18},      {-13, -8, 0.8f, 16.4f},
    {-1, 12.5f, 0.75f, 15},    {0, 4.2f, 0.85f, 18},     {0, -4.2f, 0.85f, 18},      {-1, -12.5f, 0.75f, 15},
    {11, 8.2f, 0.8f, 16.4f},   {12, 0, 0.85f, 18},       {11, -8.2f, 0.8f, 16.4f},
    {22, 12, 0.75f, 15},       {23, 4.2f, 0.85f, 18},    {23, -4.2f, 0.8f, 16.4f},   {22, -12, 0.75f, 15},
};

void AddPole(core::ProjectData& p, const std::string& group, int number, const Pole& pole) {
    core::Obstacle o;
    o.id = "obs_" + std::to_string(number);
    o.name = "Pole_" + std::to_string(number);
    o.parent_id = group;
    o.half_extents = {pole.radius, pole.radius, 0.5f * pole.height};
    // A little below the ground, which is not level.
    o.transform.pos = {pole.x, pole.y, core::TerrainHeightAt(p, pole.x, pole.y) + 0.5f * pole.height - 0.1f};
    p.obstacles.push_back(std::move(o));
}

// Flies low through a field of tall poles in a mountain valley, from one side to the other.
void Make(core::ProjectData& p) {
    using core::EngineKind;
    using core::TriggerKind;
    p.robot_name = "RC_Plane_v1";
    p.sim.base_wind = {-2.5f, 0.4f, 0.0f};
    p.sim.wind_gust_amplitude = 1.2f;
    p.sim.sunlight = 20;

    p.triggers = {
        MakeTrigger("spawn_a", "Spawn Point A", TriggerKind::SpawnPoint, {-40, 0, 5}, {2, 3, 1}),
        MakeTrigger("goal_b", "Goal Zone B", TriggerKind::GoalZone, {38, 0, 5}, {2, 5, 3}),
    };
    p.triggers[0].initial_speed = 14.0f;
    p.triggers[0].yaw_jitter_deg = 5.0f;

    // Points for the way around the poles, not straight at them, and more to lose close to one.
    p.rewards.progress_around = true;
    p.rewards.goal_bonus = 120;
    p.rewards.clearance = 0.8f;
    p.rewards.crash_penalty = 85;
    p.rewards.touch_penalty = 15;
    p.trainer.entropy_coef = 0.005f;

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
    core::ApplyPreset(fan, "sensor_preset.long_lidar");
    core::SensorMount alt;
    alt.id = "sens_belly_alt";
    alt.name = "Belly_Altimeter";
    alt.kind = core::SensorKind::Altimeter;
    alt.part_id = "part_fuselage";
    alt.pos = {0, 0, -0.08f};
    alt.rot_deg = {0, 90, 0};
    alt.num_rays = 1;
    core::ApplyPreset(alt, "sensor_preset.long_laser");
    p.sensors = {fan, alt};

    core::ApplyLandscape(p, core::LandscapeKind::Mountains);
    const std::string poles = AddGroup(p, kPoleGroup, "Poles");
    int number = 0;
    for (const Pole& pole : kPoles) AddPole(p, poles, ++number, pole);

    using S = core::SignalKind;
    WireBrain(p, {
        {core::kRobotId, S::GoalDirection}, {core::kRobotId, S::GoalDistance}, {"part_fuselage", S::Velocity},
        {"part_fuselage", S::TurnRate}, {"part_fuselage", S::Gravity},
    });
}

}  // namespace

const Starter kRcPlane = {
    .kind = core::ProjectTemplateKind::StarterRcPlane,
    .title = "hub.template.plane",
    .about = "hub.template.plane_about",
    .chips = {"hub.template.one_thruster", "hub.template.three_hinges"},
    .project_name = "RC_Plane_Forest_A_to_B",
    .make = Make,
    // The plane is small, what it has to fly through is not.
    .shown_first = kPoleGroup,
};

}  // namespace boron::starter_templates
