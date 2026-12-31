#include "core/components/sensor_kinds.h"
#include "core/terrain/landscape.h"
#include "starter_templates/build_helpers.h"
#include "starter_templates/starters.h"

#include <array>

namespace boron::starter_templates {

namespace {

// Falls from high up, beside the pad, and has to stand on it, upright and still.
void Make(core::ProjectData& p) {
    using core::EngineKind;
    using core::ProxyShape;
    p.robot_name = "Rocket_v1";
    p.sim.max_episode_sec = 20;
    p.sim.base_wind = {1.5f, 0.5f, 0};
    p.sim.wind_gust_amplitude = 0.8f;
    p.sim.sunlight = 20;
    p.rewards.progress = 2;
    p.rewards.goal_bonus = 200;
    p.rewards.crash_penalty = 100;  // more than it gets for falling towards the pad
    p.rewards.time_penalty = 0.02f;
    p.rewards.attitude_penalty = 0.1f;
    p.rewards.clearance = 0;  // it has to come close to the pad
    p.rewards.hard_landing = 2.5f;
    SetQuickTrainer(p);

    core::Obstacle& pad = AddBlock(p, "", "obs_pad", "Landing_Pad", {0, 0, 0.1f}, {4, 4, 0.1f});
    pad.shape = ProxyShape::Cylinder;
    p.triggers = {
        MakeTrigger("spawn_a", "Spawn Point A", core::TriggerKind::SpawnPoint, {-9, 5, 38}, {3, 3, 3}),
        MakeTrigger("goal_pad", "On the Pad", core::TriggerKind::GoalZone, {0, 0, 0.3f}, {2.8f, 2.8f, 0.1f}),
    };
    p.triggers[0].fall_speed = 8;
    p.triggers[0].initial_speed = 2;
    p.triggers[0].tilt_jitter_deg = 12;
    p.triggers[1].max_speed = 0.3f;
    p.triggers[1].max_tilt_deg = 10;
    p.triggers[1].hold_sec = 1;

    AddPartAt(p, "part_body", "Body", core::kRobotId, ProxyShape::Cylinder, {0, 0, 0}, {0.35f, 0.35f, 1.5f}, 60);
    AddPartAt(p, "part_nose", "Nose", "part_body", ProxyShape::Sphere, {0, 0, 1.5f}, {0.35f, 0.35f, 0.35f}, 4);
    AddPartAt(p, "part_ring", "Engine_Ring", "part_body", ProxyShape::Sphere, {0, 0, -1.55f}, {0.17f, 0.17f, 0.17f}, 8);
    AddPartAt(p, "part_nozzle", "Nozzle", "part_ring", ProxyShape::Cylinder, {0, 0, -1.72f}, {0.22f, 0.22f, 0.12f}, 6).touch_ground = core::TouchRule::Crash;
    struct Side { const char *leg, *leg_name, *foot, *foot_name, *fin, *fin_name, *engine, *engine_name; core::Vec3 way; };
    static constexpr std::array<Side, 4> kSides = {{
        {"part_leg_f", "Leg_Front", "part_foot_f", "Foot_Front", "part_fin_f", "Fin_Front", "eng_side_f", "Side_Front", {1, 0, 0}},
        {"part_leg_l", "Leg_Left", "part_foot_l", "Foot_Left", "part_fin_l", "Fin_Left", "eng_side_l", "Side_Left", {0, 1, 0}},
        {"part_leg_b", "Leg_Back", "part_foot_b", "Foot_Back", "part_fin_b", "Fin_Back", "eng_side_b", "Side_Back", {-1, 0, 0}},
        {"part_leg_r", "Leg_Right", "part_foot_r", "Foot_Right", "part_fin_r", "Fin_Right", "eng_side_r", "Side_Right", {0, -1, 0}},
    }};
    const auto out = [](const Side& s, float away, float z) { return core::Vec3{s.way[0] * away, s.way[1] * away, z}; };
    for (const Side& s : kSides) {
        // Leaning outward: its lower end is further away than its upper one.
        constexpr float kLean = 40;
        auto& leg = AddPartAt(p, s.leg, s.leg_name, "part_body", ProxyShape::Capsule, out(s, 0.7f, -1.55f), {0.05f, 0.05f, 0.55f}, 1.5f,
                              {s.way[1] * kLean, -s.way[0] * kLean, 0});
        leg.touch_ground = leg.touch_objects = core::TouchRule::Allowed;
        auto& foot = AddPartAt(p, s.foot, s.foot_name, s.leg, ProxyShape::Cylinder, out(s, 1.07f, -2.03f), {0.18f, 0.18f, 0.03f}, 0.5f);
        foot.touch_ground = foot.touch_objects = core::TouchRule::Allowed;
        // A flat grid near the top, where the air holds it upright as it falls.
        AddPartAt(p, s.fin, s.fin_name, "part_body", ProxyShape::Box, out(s, 0.58f, 1.05f), {0.17f, 0.17f, 0.05f}, 0.6f);
    }
    AddEngineAt(p, "eng_main", "Main_Engine", EngineKind::Thruster, "part_nozzle", {0, 0, -1.84f}, {0, 0, 1}, 2100, 0.08f);
    AddServoAt(p, "eng_tilt_side", "Tilt_Sideways", EngineKind::Hinge, "part_ring", {0, 0, -1.55f}, {1, 0, 0}, 80, 0.05f, -10, 10);
    AddServoAt(p, "eng_tilt_ahead", "Tilt_Ahead", EngineKind::Hinge, "part_nozzle", {0, 0, -1.55f}, {0, 1, 0}, 80, 0.05f, -10, 10);
    for (const Side& s : kSides) {
        AddEngineAt(p, s.engine, s.engine_name, EngineKind::Thruster, "part_body", out(s, 0.36f, 1.25f), {-s.way[0], -s.way[1], 0}, 80, 0.03f);
    }

    auto& alt = AddSensorAt(p, "sens_altimeter", "Altimeter", core::SensorKind::Altimeter, "part_body", {0.3f, 0.2f, -1.52f}, {0, 90, 0});
    alt.num_rays = 1;
    core::ApplyPreset(alt, "sensor_preset.long_laser");

    // A pad between dunes. Below every start the ground is level, so that they are all equally high.
    constexpr core::LevelArea kPan = {{-16, -16}, {16, 16}};
    core::ApplyLandscape(p, core::LandscapeKind::Desert, {&kPan, 1});

    using S = core::SignalKind;
    WireBrain(p, {
        {core::kRobotId, S::GoalDirection}, {core::kRobotId, S::GoalDistance}, {"part_body", S::Velocity}, {"part_body", S::TurnRate},
        {"part_body", S::Gravity},
    });
}

}  // namespace

const Starter kRocketLanding = {
    .kind = core::ProjectTemplateKind::RocketLanding,
    .title = "hub.template.rocket",
    .about = "hub.template.rocket_about",
    .chips = {"hub.template.five_thrusters", "hub.template.two_hinges"},
    .project_name = "Rocket_Landing",
    .make = Make,
    .model = "rocket.glb",
};

}  // namespace boron::starter_templates
