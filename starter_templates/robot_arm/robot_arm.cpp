#include "core/components/sensor_kinds.h"
#include "core/math3d.h"
#include "starter_templates/build_helpers.h"
#include "starter_templates/starters.h"

#include <array>
#include <string>

namespace boron::starter_templates {

namespace {

// Seven joints and a gripper, bolted to the floor in front of a table.
void Make(core::ProjectData& p) {
    using core::EngineKind;
    using core::ProxyShape;
    p.robot_name = "Arm_v1";
    p.robot_fixed = true;
    p.sim.max_episode_sec = 40;
    p.sim.brain_hz = 25;
    p.rewards.progress = 20;
    p.rewards.reach = 10;
    p.rewards.lift = 20;
    p.rewards.object_bonus = 50;
    p.rewards.goal_bonus = 100;
    p.rewards.crash_penalty = 20;
    p.rewards.time_penalty = 0.01f;
    p.rewards.clearance = 0;  // it has to come close to the table
    p.rewards.attitude_penalty = 0;
    SetQuickTrainer(p);

    constexpr float kTable = 0.3f, kX = 0.5f;  // the height of its top, and the middle of what is on it
    const std::string table = AddGroup(p, "con_table", "Table");
    AddBlock(p, table, "obs_table", "Table_Top", {kX, 0.05f, kTable - 0.015f}, {0.21f, 0.36f, 0.015f});
    static constexpr std::array<std::array<const char*, 2>, 4> kTableLegs = {{{"obs_table_leg_1", "Table_Leg_1"}, {"obs_table_leg_2", "Table_Leg_2"}, {"obs_table_leg_3", "Table_Leg_3"}, {"obs_table_leg_4", "Table_Leg_4"}}};
    for (size_t i = 0; i < 4; ++i) {
        AddBlock(p, table, kTableLegs[i][0], kTableLegs[i][1], {kX + (i & 1 ? 0.18f : -0.18f), 0.05f + (i & 2 ? 0.33f : -0.33f), 0.5f * kTable - 0.015f}, {0.02f, 0.02f, 0.5f * kTable - 0.015f});
    }
    // Low edges, so that a ball that is touched does not roll off right away.
    const auto frame = [&](const std::string& group, const std::array<std::array<const char*, 2>, 4>& names, float y, core::Vec3 half) {
        const float z = kTable + half[2];
        constexpr float kThin = 0.006f;
        AddBlock(p, group, names[0][0], names[0][1], {kX + half[0], y, z}, {kThin, half[1] + kThin, half[2]});
        AddBlock(p, group, names[1][0], names[1][1], {kX - half[0], y, z}, {kThin, half[1] + kThin, half[2]});
        AddBlock(p, group, names[2][0], names[2][1], {kX, y + half[1], z}, {half[0] - kThin, kThin, half[2]});
        AddBlock(p, group, names[3][0], names[3][1], {kX, y - half[1], z}, {half[0] - kThin, kThin, half[2]});
    };
    constexpr float kBalls = -0.12f, kBasket = 0.24f;  // where they are, along Y
    frame(table, {{{"obs_edge_1", "Edge_1"}, {"obs_edge_2", "Edge_2"}, {"obs_edge_3", "Edge_3"}, {"obs_edge_4", "Edge_4"}}}, kBalls, {0.15f, 0.15f, 0.007f});
    const std::string basket = AddGroup(p, "con_basket", "Basket");
    frame(basket, {{{"obs_basket_1", "Basket_Side_1"}, {"obs_basket_2", "Basket_Side_2"}, {"obs_basket_3", "Basket_Side_3"}, {"obs_basket_4", "Basket_Side_4"}}}, kBasket, {0.1f, 0.1f, 0.035f});

    const std::string balls = AddGroup(p, "con_balls", "Balls");
    static constexpr std::array<std::array<const char*, 2>, 4> kBallNames = {{{"obs_ball_1", "Ball_1"}, {"obs_ball_2", "Ball_2"}, {"obs_ball_3", "Ball_3"}, {"obs_ball_4", "Ball_4"}}};
    constexpr float kRadius = 0.03f;
    for (size_t i = 0; i < 4; ++i) {
        auto& ball = AddBlock(p, balls, kBallNames[i][0], kBallNames[i][1], {kX + (i & 1 ? 0.07f : -0.07f), kBalls + (i & 2 ? 0.07f : -0.07f), kTable + kRadius}, {kRadius, kRadius, kRadius});
        ball.shape = ProxyShape::Sphere;
        ball.mass = 0.1f;
        ball.start_jitter = {0.035f, 0.035f, 0};
    }
    p.triggers = {
        MakeTrigger("spawn_a", "Robot Place", core::TriggerKind::SpawnPoint, {0, 0, 0}, {0, 0, 0}),
        MakeTrigger("goal_basket", "In the Basket", core::TriggerKind::GoalZone, {kX, kBasket, kTable + 0.05f}, {0.094f, 0.094f, 0.05f}),
    };
    p.triggers[1].for_objects = true;
    p.triggers[1].hold_sec = 0.5f;

    // Seven joints. It starts bent over the table, with the hand pointing down.
    constexpr float kLean = 7, kBend = 80;  // degrees, of the upper arm and of the elbow
    constexpr core::Vec3 kShoulder = {0, 0, 0.36f}, kElbow = {0.0512f, 0, 0.7769f}, kWrist = {0.4506f, 0, 0.7978f};
    const auto add = [&](const char* id, const char* name, const char* parent, ProxyShape shape, core::Vec3 at, core::Vec3 middle, core::Vec3 half, float mass, core::Vec3 turned = {0, 0, 0}) -> core::RobotPart& {
        auto& part = AddPartAt(p, id, name, parent, shape, at, half, mass, turned);
        part.proxy_center = middle;
        return part;
    };
    add("part_base", "Base", core::kRobotId, ProxyShape::Cylinder, {0, 0, 0}, {0, 0, 0.0787f}, {0.12f, 0.12f, 0.0787f}, 5);
    add("part_shoulder", "Shoulder", "part_base", ProxyShape::Cylinder, {0, 0, 0.1575f}, {0, -0.015f, 0.139f}, {0.085f, 0.085f, 0.14f}, 5.8f);
    add("part_upper_arm", "Upper_Arm", "part_shoulder", ProxyShape::Capsule, kShoulder, {0, 0.03f, 0.06f}, {0.075f, 0.075f, 0.07f}, 6.4f, {0, kLean, 0});
    add("part_upper_turn", "Upper_Turn", "part_upper_arm", ProxyShape::Capsule, {0.0249f, 0, 0.563f}, {0, 0.02f, 0.137f}, {0.065f, 0.065f, 0.08f}, 3.5f, {0, kLean, 0});
    add("part_forearm", "Forearm", "part_upper_turn", ProxyShape::Capsule, kElbow, {0, -0.02f, 0.058f}, {0.065f, 0.065f, 0.06f}, 3.5f, {0, kLean + kBend, 0});
    add("part_forearm_turn", "Forearm_Turn", "part_forearm", ProxyShape::Capsule, {0.2354f, 0, 0.7865f}, {0, -0.015f, 0.128f}, {0.055f, 0.055f, 0.08f}, 3.5f, {0, kLean + kBend, 0});
    add("part_wrist", "Wrist", "part_forearm_turn", ProxyShape::Sphere, kWrist, {0, 0, 0}, {0.068f, 0.068f, 0.068f}, 1.8f);
    add("part_flange", "Flange", "part_wrist", ProxyShape::Cylinder, {kWrist[0], 0, 0.7168f}, {0, 0, -0.0175f}, {0.05f, 0.05f, 0.0275f}, 1.2f);
    add("part_palm", "Gripper", "part_flange", ProxyShape::Box, {kWrist[0], 0, 0.6648f}, {0, 0, -0.0434f}, {0.037f, 0.042f, 0.05f}, 0.8f).touch_objects = core::TouchRule::LosePoints;  // else it does not dare to go near a ball
    // Every finger hangs on two links that turn together, so that it stays upright while it closes. The hand is built
    // half closed. An engine starts as it was built, so if it were built open, half of what the network can say would
    // do nothing, and it would hardly ever find out that closing helps.
    constexpr float kHalf = 15, kOpen = -kHalf, kClosed = 6;  // degrees
    struct Side { const char *outer, *outer_name, *inner, *inner_name, *finger, *finger_name, *outer_engine, *outer_engine_name, *inner_engine, *inner_engine_name, *finger_engine, *finger_engine_name; float way; };
    static constexpr std::array<Side, 2> kSides = {{
        {"part_outer_l", "Outer_Link_L", "part_inner_l", "Inner_Link_L", "part_finger_l", "Finger_L", "eng_outer_l", "Outer_Link_L_Follows", "eng_grip", "Grip", "eng_upright_l", "Finger_L_Upright", 1},
        {"part_outer_r", "Outer_Link_R", "part_inner_r", "Inner_Link_R", "part_finger_r", "Finger_R", "eng_outer_r", "Outer_Link_R_Follows", "eng_grip_r", "Grip_R_Follows", "eng_upright_r", "Finger_R_Upright", -1},
    }};
    const auto places = [&](const Side& s) {  // where its outer link, inner link and finger turn
        return std::array<core::Vec3, 3>{{{kWrist[0], s.way * 0.0306f, 0.6061f}, {kWrist[0], s.way * 0.0132f, 0.6001f}, {kWrist[0], s.way * 0.0376f, 0.5480f}}};
    };
    for (const Side& s : kSides) {
        const auto at = places(s);
        add(s.outer, s.outer_name, "part_palm", ProxyShape::Box, at[0], {0, s.way * 0.018f, -0.0195f}, {0.0135f, 0.025f, 0.029f}, 0.05f, {s.way * -kHalf, 0, 0}).touch_objects = core::TouchRule::LosePoints;
        add(s.inner, s.inner_name, "part_palm", ProxyShape::Capsule, at[1], {0, 0, -0.029f}, {0.006f, 0.006f, 0.024f}, 0.05f, {s.way * (40 - kHalf), 0, 0}).touch_objects = core::TouchRule::LosePoints;
        add(s.finger, s.finger_name, s.inner, ProxyShape::Box, at[2], {0, s.way * -0.0035f, -0.0258f}, {0.011f, 0.004f, 0.0188f}, 0.05f).touch_objects = core::TouchRule::Allowed;
    }
    const core::Vec3 across = {0, 1, 0}, up = {0, 0, 1};
    const auto along = [&](float lean) { return core::operator*(core::MatFromEulerDeg({0, lean, 0}), up); };
    AddServoAt(p, "eng_joint_1", "Joint_1_Turn", EngineKind::Hinge, "part_shoulder", {0, 0, 0.1575f}, up, 200, 0.15f, -70, 70);
    AddServoAt(p, "eng_joint_2", "Joint_2_Shoulder", EngineKind::Hinge, "part_upper_arm", kShoulder, across, 320, 0.15f, -45, 60);
    // Six joints reach every place from every side. This one stays as it is, which makes the arm easier to learn.
    auto& spare = AddServoAt(p, "eng_joint_3", "Joint_3_Upper_Turn", EngineKind::Hinge, "part_upper_turn", {0.0249f, 0, 0.563f}, along(kLean), 176, 0.15f, -90, 90);
    spare.in_network = false;
    AddServoAt(p, "eng_joint_4", "Joint_4_Elbow", EngineKind::Hinge, "part_forearm", kElbow, across, 176, 0.15f, -70, 35);
    AddServoAt(p, "eng_joint_5", "Joint_5_Roll", EngineKind::Hinge, "part_forearm_turn", {0.2354f, 0, 0.7865f}, along(kLean + kBend), 110, 0.15f, -45, 45);
    AddServoAt(p, "eng_joint_6", "Joint_6_Wrist", EngineKind::Hinge, "part_wrist", kWrist, across, 40, 0.15f, -90, 25);
    AddServoAt(p, "eng_joint_7", "Joint_7_Hand", EngineKind::Hinge, "part_flange", {kWrist[0], 0, 0.7168f}, up, 40, 0.15f, -90, 90);
    // It closes far enough to press a ball. The fingers copy what the grip is told and not how far it gets, so when it
    // is told to go much further than the ball lets it, they no longer stand upright.
    for (const Side& s : kSides) {
        const auto at = places(s);
        const core::Vec3 inward = {-s.way, 0, 0};
        auto& inner = AddServoAt(p, s.inner_engine, s.inner_engine_name, EngineKind::Hinge, s.inner, at[1], inward, 1.5f, 0.05f, kOpen, kClosed);
        if (s.way < 0) inner.follows_id = kSides[0].inner_engine;
        AddServoAt(p, s.outer_engine, s.outer_engine_name, EngineKind::Hinge, s.outer, at[0], inward, 1, 0.05f, kOpen, kClosed).follows_id = kSides[0].inner_engine;
        auto& upright = AddServoAt(p, s.finger_engine, s.finger_engine_name, EngineKind::Hinge, s.finger, at[2], inward, 1.5f, 0.05f, -kClosed, -kOpen);
        upright.follows_id = kSides[0].inner_engine;
        upright.follow_share = -100;
    }

    // Between the finger tips, where a ball has to be.
    const core::Vec3 grasp = {kWrist[0], 0, 0.5218f};
    auto& next = AddSensorAt(p, "sens_ball", "Ball_Tracker", core::SensorKind::ObjectTracker, "part_palm", grasp, {0, 0, 0});
    next.target_id = core::kNextObject;
    core::ApplyPreset(next, "sensor_preset.motion_capture");
    next.max_range = 1.5f;
    auto& goal = AddSensorAt(p, "sens_basket", "Basket_Tracker", core::SensorKind::ObjectTracker, "part_palm", grasp, {0, 0, 0});
    goal.target_id = "goal_basket";
    core::ApplyPreset(goal, "sensor_preset.motion_capture");
    goal.max_range = 1.5f;

    using S = core::SignalKind;
    WireBrain(p, {
        {"part_palm", S::Gravity}, {"part_palm", S::Altitude}, {"part_finger_l", S::Contact}, {"part_finger_r", S::Contact},
        {"eng_joint_1", S::EnginePosition}, {"eng_joint_2", S::EnginePosition}, {"eng_joint_4", S::EnginePosition}, {"eng_joint_5", S::EnginePosition},
        {"eng_joint_6", S::EnginePosition}, {"eng_joint_7", S::EnginePosition}, {"eng_grip", S::EnginePosition},
    });
}

}  // namespace

const Starter kRobotArm = {
    .kind = core::ProjectTemplateKind::RobotArm,
    .title = "hub.template.arm",
    .about = "hub.template.arm_about",
    .chips = {"hub.template.seven_joints", "hub.template.gripper"},
    .project_name = "Robot_Arm",
    .make = Make,
    .model = "arm.glb",
};

}  // namespace boron::starter_templates
