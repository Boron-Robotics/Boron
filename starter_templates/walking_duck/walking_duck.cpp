#include "core/components/sensor_kinds.h"
#include "core/scene_ops.h"
#include "core/terrain/landscape.h"
#include "core/terrain/noise.h"
#include "starter_templates/build_helpers.h"
#include "starter_templates/starters.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace boron::starter_templates {

namespace {

// The ground of the walking duck: four lanes side by side, all of them flat where it starts.
constexpr float kDuckCell = 0.25f, kDuckLane = 7, kDuckStart = -4, kDuckGoal = 4;
enum class DuckLane { Flat, Bumps, Slope, Steps };
constexpr float LaneMiddle(int lane) { return kDuckLane * (static_cast<float>(lane) - 1.5f); }

float DuckGround(float x, float y) {
    constexpr float kFlatUntil = kDuckStart + 1, kUntil = kDuckGoal, kTurn = 6.2831853f;
    const int lane = std::clamp(static_cast<int>(std::floor(y / kDuckLane + 2)), 0, 3);
    const float along = std::clamp(x - kFlatUntil, 0.0f, kUntil - kFlatUntil);
    // Goes down to the flat ground at the side of a lane.
    const float side = std::clamp((0.5f * kDuckLane - std::abs(y - LaneMiddle(lane))) / 0.75f, 0.0f, 1.0f);
    switch (static_cast<DuckLane>(lane)) {
        case DuckLane::Flat: break;
        case DuckLane::Bumps: return x < kFlatUntil || x > kUntil ? 0 : side * 0.015f * std::sin(kTurn * along / 1.5f) * std::cos(kTurn * y / 1.5f);
        case DuckLane::Slope: return side * 0.1f * along;
        case DuckLane::Steps: return side * 0.02f * std::floor(along / 1.0f);
    }
    return 0;
}

// The lanes lie in a meadow.
void MakeGround(core::ProjectData& p) {
    p.terrain_cell_size = kDuckCell;
    const core::Ground coarse(p);
    for (int iy = 0; iy < coarse.height; ++iy) for (int ix = 0; ix < coarse.width; ++ix) coarse.At(ix, iy) = DuckGround(coarse.XOf(ix), coarse.YOf(iy));
    // The meadow has more points. Between its own ones a lane stays as it is, or its steps would get steeper.
    const core::ProjectData lanes = p;
    constexpr float kSide = 2 * kDuckLane, kEnd = kDuckGoal + 1.5f, kFade = 3;
    constexpr core::LevelArea kLanes = {{kDuckStart - 1.5f, -kSide}, {kEnd + kFade, kSide}};
    core::ApplyLandscape(p, core::LandscapeKind::Meadow, {&kLanes, 1});
    const core::GroundView lane(lanes);
    const core::Ground ground(p);
    for (int iy = 0; iy < ground.height; ++iy) {
        for (int ix = 0; ix < ground.width; ++ix) {
            // Behind the goals they go down to the meadow.
            const float x = ground.XOf(ix), y = ground.YOf(iy);
            if (std::abs(y) < kSide) ground.At(ix, iy) += lane.HeightAt(x, y) * core::Ease((kEnd + kFade - x) / kFade);
        }
    }
}

// Two legs of five servos each, and a head on a neck that stays still. Every try starts on one of four kinds of ground.
void Make(core::ProjectData& p) {
    using core::EngineKind;
    using core::ProxyShape;
    p.robot_name = "Duck_v1";
    p.sim.max_episode_sec = 45;
    p.rewards.progress = 2;
    p.rewards.goal_bonus = 100;
    p.rewards.crash_penalty = 20;
    p.rewards.alive = 0.02f;
    p.rewards.pace = 0.1f;
    p.rewards.pace_speed = 0.3f;
    p.rewards.clearance = 0;
    p.rewards.attitude_penalty = 0.05f;
    p.rewards.time_penalty = 0;
    SetQuickTrainer(p);
    MakeGround(p);

    constexpr float kSole = -0.2314f;  // the bottom of the feet, seen from the middle of the body
    static constexpr std::array<std::array<const char*, 4>, 4> kLanes = {{{"spawn_flat", "Start_Flat", "goal_flat", "Goal_Flat"}, {"spawn_bumps", "Start_Bumps", "goal_bumps", "Goal_Bumps"},
                                                                       {"spawn_slope", "Start_Slope", "goal_slope", "Goal_Slope"}, {"spawn_steps", "Start_Steps", "goal_steps", "Goal_Steps"}}};
    for (int lane = 0; lane < 4; ++lane) {
        const auto& names = kLanes[static_cast<size_t>(lane)];
        const float y = LaneMiddle(lane);
        p.triggers.push_back(MakeTrigger(names[0], names[1], core::TriggerKind::SpawnPoint, {kDuckStart, y, 0.01f - kSole}, {0.3f, 0.5f, 0}));
        p.triggers.back().yaw_jitter_deg = 10;
        p.triggers.push_back(MakeTrigger(names[2], names[3], core::TriggerKind::GoalZone, {kDuckGoal, y, core::TerrainHeightAt(p, kDuckGoal, y) + 0.6f}, {0.5f, 1.5f, 0.6f}));
    }

    // The parts turn where their motors sit. The knees point back, as a duck's seem to.
    constexpr float kLegLean = -26, kNeckLean = -20;  // degrees
    const auto add = [&](const char* id, const char* name, const char* parent, ProxyShape shape, core::Vec3 at, core::Vec3 middle, core::Vec3 half, float mass, float lean = 0) -> core::RobotPart& {
        auto& part = AddPartAt(p, id, name, parent, shape, at, half, mass, {0, lean, 0});
        part.proxy_center = middle;
        return part;
    };
    struct Leg { const char *turn, *turn_name, *side, *side_name, *thigh, *thigh_name, *shin, *shin_name, *foot, *foot_name, *yaw, *yaw_name, *roll, *roll_name, *hip, *hip_name, *knee, *knee_name, *ankle, *ankle_name; float way; };
    static constexpr std::array<Leg, 2> kLegs = {{
        {"part_hip_turn_l", "Hip_Turn_L", "part_hip_side_l", "Hip_Side_L", "part_thigh_l", "Thigh_L", "part_shin_l", "Shin_L", "part_foot_l", "Foot_L",
         "eng_hip_turn_l", "Hip_Turns_L", "eng_hip_side_l", "Hip_Leans_L", "eng_hip_l", "Hip_L", "eng_knee_l", "Knee_L", "eng_ankle_l", "Ankle_L", 1},
        {"part_hip_turn_r", "Hip_Turn_R", "part_hip_side_r", "Hip_Side_R", "part_thigh_r", "Thigh_R", "part_shin_r", "Shin_R", "part_foot_r", "Foot_R",
         "eng_hip_turn_r", "Hip_Turns_R", "eng_hip_side_r", "Hip_Leans_R", "eng_hip_r", "Hip_R", "eng_knee_r", "Knee_R", "eng_ankle_r", "Ankle_R", -1},
    }};
    const auto add_leg = [&](const Leg& leg) {
        const float w = leg.way;
        const core::Vec3 turn = {0.0143f, w * 0.035f, -0.01f}, side = {0.0475f, w * 0.035f, -0.035f}, hip = {0.0105f, w * 0.077f, -0.035f};
        const core::Vec3 knee = {-0.0345f, w * 0.077f, -0.1059f}, ankle = {0.0023f, w * 0.13f, -0.1814f};
        add(leg.turn, leg.turn_name, "part_body", ProxyShape::Box, turn, {0, 0, -0.035f}, {0.028f, 0.022f, 0.035f}, 0.22f);
        add(leg.side, leg.side_name, leg.turn, ProxyShape::Box, side, {-0.021f, w * 0.014f, 0}, {0.03f, 0.028f, 0.018f}, 0.05f);
        add(leg.thigh, leg.thigh_name, leg.side, ProxyShape::Box, hip, {-0.036f, w * 0.032f, -0.02f}, {0.05f, 0.03f, 0.035f}, 0.52f, kLegLean);
        add(leg.shin, leg.shin_name, leg.thigh, ProxyShape::Box, knee, {0, w * 0.02f, -0.041f}, {0.018f, 0.03f, 0.04f}, 0.2f, kLegLean);
        add(leg.foot, leg.foot_name, leg.shin, ProxyShape::Box, ankle, {0.014f, w * -0.029f, -0.035f}, {0.054f, 0.041f, 0.015f}, 0.24f);
        // The left and the right one do the same, mirrored, when they are told the same.
        const core::Vec3 across = {0, 1, 0};
        AddServoAt(p, leg.yaw, leg.yaw_name, EngineKind::Hinge, leg.turn, turn, {0, 0, w}, 12, 0.04f, -25, 25);
        AddServoAt(p, leg.roll, leg.roll_name, EngineKind::Hinge, leg.side, side, {w, 0, 0}, 20, 0.04f, -20, 20);
        AddServoAt(p, leg.hip, leg.hip_name, EngineKind::Hinge, leg.thigh, hip, across, 20, 0.04f, -45, 45);
        AddServoAt(p, leg.knee, leg.knee_name, EngineKind::Hinge, leg.shin, knee, across, 20, 0.04f, -60, 60);
        AddServoAt(p, leg.ankle, leg.ankle_name, EngineKind::Hinge, leg.foot, ankle, across, 20, 0.04f, -45, 45);
    };
    // The parts stand in the order of the nodes in duck.glb.
    add("part_body", "Body", core::kRobotId, ProxyShape::Box, {0, 0, 0}, {-0.02f, 0, 0}, {0.07f, 0.06f, 0.075f}, 1.76f);
    add_leg(kLegs[0]);
    constexpr core::Vec3 kNeckLow = {0.0543f, 0.029f, 0.065f}, kNeckHigh = {0.0201f, 0.029f, 0.159f}, kHeadTurn = {0.0201f, 0, 0.1926f}, kHead = {-0.0119f, 0, 0.2256f}, kBeak = {0.0201f, 0.08f, 0.232f};
    add("part_neck_base", "Neck_Base", "part_body", ProxyShape::Box, kNeckLow, {0, -0.029f, 0.05f}, {0.022f, 0.025f, 0.05f}, 0.39f, kNeckLean);
    add("part_neck", "Neck", "part_neck_base", ProxyShape::Box, kNeckHigh, {0, -0.029f, 0.011f}, {0.018f, 0.03f, 0.025f}, 0.05f);
    add("part_head_turn", "Head_Turn", "part_neck", ProxyShape::Box, kHeadTurn, {0, -0.014f, 0.031f}, {0.03f, 0.03f, 0.028f}, 0.26f);
    add("part_head", "Head", "part_head_turn", ProxyShape::Box, kHead, {0.042f, 0, 0.03f}, {0.115f, 0.08f, 0.045f}, 1.55f);
    add("part_beak", "Beak", "part_head", ProxyShape::Box, kBeak, {0.051f, -0.08f, -0.018f}, {0.065f, 0.085f, 0.015f}, 0.13f);
    add_leg(kLegs[1]);
    // The head hangs on motors too, but it may not touch the ground.
    for (const char* id : {"part_neck_base", "part_neck", "part_head_turn", "part_head", "part_beak"}) core::FindPart(p, id)->touch_ground = core::TouchRule::Crash;

    for (size_t i = 0; i < 5; ++i) {  // the first five are on the left
        p.engines[i].symmetry_partner_id = p.engines[i + 5].id;
        p.engines[i + 5].symmetry_partner_id = p.engines[i].id;
    }
    // These hold the head still, which makes walking easier to learn. Turn on "Controlled by the Network" to let it move them.
    const core::Vec3 ahead = {1, 0, 0}, across = {0, 1, 0}, up = {0, 0, 1};
    AddServoAt(p, "eng_neck", "Neck_Leans", EngineKind::Hinge, "part_neck_base", kNeckLow, across, 12, 0.04f, -40, 40);
    AddServoAt(p, "eng_head_nod", "Head_Nods", EngineKind::Hinge, "part_neck", kNeckHigh, across, 12, 0.04f, -40, 40);
    AddServoAt(p, "eng_head_turn", "Head_Turns", EngineKind::Hinge, "part_head_turn", kHeadTurn, up, 8, 0.04f, -90, 90);
    AddServoAt(p, "eng_head_tilt", "Head_Tilts", EngineKind::Hinge, "part_head", kHead, ahead, 8, 0.04f, -25, 25);
    AddServoAt(p, "eng_beak", "Beak_Opens", EngineKind::Hinge, "part_beak", kBeak, across, 3, 0.04f, -30, 30);
    for (size_t i = 10; i < p.engines.size(); ++i) p.engines[i].in_network = false;

    auto& eyes = AddSensorAt(p, "sens_ground", "Ground_Camera", core::SensorKind::DepthGrid, "part_head", {0.15f, 0, 0.26f}, {0, 50, 0});
    core::ApplyPreset(eyes, "sensor_preset.depth_chip");
    eyes.num_rays = 6;
    eyes.rows = 5;
    eyes.fov_deg = 50;
    eyes.fov_up_deg = 50;
    eyes.max_range = 2;
    eyes.geomgroup_mask = 1u << core::kGeomGroupTerrain | 1u << core::kGeomGroupObstacle;

    using S = core::SignalKind;
    WireBrain(p, {
        {core::kRobotId, S::GoalDirection}, {core::kRobotId, S::GoalDistance}, {"part_body", S::Velocity}, {"part_body", S::TurnRate},
        {"part_body", S::Gravity}, {"part_foot_l", S::Contact}, {"part_foot_r", S::Contact},
        {"eng_hip_turn_l", S::EnginePosition}, {"eng_hip_side_l", S::EnginePosition}, {"eng_hip_l", S::EnginePosition}, {"eng_knee_l", S::EnginePosition}, {"eng_ankle_l", S::EnginePosition},
        {"eng_hip_turn_r", S::EnginePosition}, {"eng_hip_side_r", S::EnginePosition}, {"eng_hip_r", S::EnginePosition}, {"eng_knee_r", S::EnginePosition}, {"eng_ankle_r", S::EnginePosition},
        {"eng_hip_turn_l", S::EngineSpeed}, {"eng_hip_side_l", S::EngineSpeed}, {"eng_hip_l", S::EngineSpeed}, {"eng_knee_l", S::EngineSpeed}, {"eng_ankle_l", S::EngineSpeed},
        {"eng_hip_turn_r", S::EngineSpeed}, {"eng_hip_side_r", S::EngineSpeed}, {"eng_hip_r", S::EngineSpeed}, {"eng_knee_r", S::EngineSpeed}, {"eng_ankle_r", S::EngineSpeed},
    });
}

}  // namespace

const Starter kWalkingDuck = {
    .kind = core::ProjectTemplateKind::WalkingDuck,
    .title = "hub.template.duck",
    .about = "hub.template.duck_about",
    .chips = {"hub.template.ten_servos", "hub.template.camera"},
    .project_name = "Walking_Duck",
    .make = Make,
    .model = "duck.glb",
};

}  // namespace boron::starter_templates
