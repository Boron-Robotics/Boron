#include "studio/serializer.h"

#include "core/graph.h"
#include "core/project_files.h"
#include "core/scene_ops.h"
#include "core/math3d.h"
#include "studio/model_import.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

namespace boron::studio {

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
        case DuckLane::Bumps: return x < kFlatUntil || x > kUntil ? 0 : side * 0.03f * std::sin(kTurn * along / 1.5f) * std::cos(kTurn * y / 1.5f);
        case DuckLane::Slope: return side * 0.1f * along;
        case DuckLane::Steps: return side * 0.04f * std::floor(along / 1.0f);
    }
    return 0;
}

std::vector<float> GenerateInitialHeightfield(
    uint32_t width,
    uint32_t height,
    core::ProjectTemplateKind kind) {
    std::vector<float> grid(static_cast<size_t>(width) * height, 0.0f);
    if (kind == core::ProjectTemplateKind::WalkingDuck) {
        for (uint32_t y = 0; y < height; ++y) {
            for (uint32_t x = 0; x < width; ++x) {
                grid[static_cast<size_t>(y) * width + x] = DuckGround(kDuckCell * (static_cast<float>(x) - 0.5f * static_cast<float>(width - 1)),
                                                                      kDuckCell * (static_cast<float>(y) - 0.5f * static_cast<float>(height - 1)));
            }
        }
        return grid;
    }
    if (kind != core::ProjectTemplateKind::StarterRcPlane) {
        return grid;
    }

    // Gentle valley flight corridor along +X with raised ridge walls on +/-Y
    const float half_y = 0.5f * static_cast<float>(height);
    for (uint32_t y = 0; y < height; ++y) {
        const float ny = (static_cast<float>(y) - half_y) / std::max(1.0f, half_y);
        for (uint32_t x = 0; x < width; ++x) {
            const float nx = static_cast<float>(x) / std::max(1.0f, static_cast<float>(width));
            const float valley_wall = 12.0f * std::pow(std::abs(ny), 2.4f);
            const float rolling = 1.5f * std::sin(nx * 12.56637f) * std::abs(ny);
            grid[static_cast<size_t>(y) * width + x] = valley_wall + rolling;
        }
    }
    return grid;
}

core::TriggerVolume MakeTrigger(
    const char* id, const char* name, core::TriggerKind kind, core::Vec3 pos, core::Vec3 half) {
    core::TriggerVolume t;
    t.id = id;
    t.name = name;
    t.kind = kind;
    t.pos = pos;
    t.half_extents = half;
    return t;
}

core::RobotPart MakePart(
    const char* id, const char* name, const char* parent, core::Vec3 pos, core::Vec3 half, float mass) {
    core::RobotPart p;
    p.id = id;
    p.name = name;
    p.parent_id = parent;
    p.transform.pos = pos;
    p.half_extents = half;
    p.mass = mass;
    return p;
}

core::EngineMount MakeEngine(
    const char* id, const char* name, core::EngineKind kind, const char* part,
    core::Vec3 pos, core::Vec3 axis, float max_force, float lag, float range) {
    core::EngineMount e;
    e.id = id;
    e.name = name;
    e.kind = kind;
    e.part_id = part;
    e.pos = pos;
    e.axis = axis;
    e.max_force = max_force;
    if (kind != core::EngineKind::Thruster) e.friction = core::UsualFriction(max_force);
    core::SetUsualPowerLimits(e);
    e.lag_alpha = lag;
    e.range_min = -range;
    e.range_max = range;
    return e;
}

// The next four place things as seen from the middle of the robot (+X ahead, +Z up), wherever their part is and
// however it is turned. The parts above have to be there already.
core::RobotPart& AddPartAt(core::ProjectData& p, const char* id, const char* name, const char* parent, core::ProxyShape shape,
                           core::Vec3 at, core::Vec3 half, float mass, core::Vec3 rot_deg = {0, 0, 0}) {
    p.has_robot = true;
    p.parts.push_back(MakePart(id, name, parent, {0, 0, 0}, half, mass));
    p.parts.back().shape = shape;
    core::SetEntityFrame(p, id, {core::MatFromEulerDeg(rot_deg), at});
    return p.parts.back();
}

core::EngineMount& AddEngineAt(core::ProjectData& p, const char* id, const char* name, core::EngineKind kind, const char* part,
                               core::Vec3 at, core::Vec3 axis, float max_force, float lag) {
    const core::Rigid to_part = core::Inverse(core::EntityFrame(p, part).value_or(core::Rigid{}));
    p.engines.push_back(MakeEngine(id, name, kind, part, to_part.Apply(at), core::operator*(to_part.rot, axis), max_force, lag, 0));
    return p.engines.back();
}

// A motor that goes to the place the brain chooses, in degrees or metres from how it was built.
core::EngineMount& AddServoAt(core::ProjectData& p, const char* id, const char* name, core::EngineKind kind, const char* part,
                              core::Vec3 at, core::Vec3 axis, float max_force, float lag, float lowest, float highest) {
    auto& e = AddEngineAt(p, id, name, kind, part, at, axis, max_force, lag);
    e.to_position = true;
    e.range_min = lowest;
    e.range_max = highest;
    return e;
}

core::SensorMount& AddSensorAt(core::ProjectData& p, const char* id, const char* name, core::SensorKind kind, const char* part, core::Vec3 at, core::Vec3 rot_deg) {
    core::SensorMount s;
    s.id = id;
    s.name = name;
    s.kind = kind;
    s.part_id = part;
    core::SetUsualSensor(p, s);
    p.sensors.push_back(std::move(s));
    core::SetEntityFrame(p, id, {core::MatFromEulerDeg(rot_deg), at});
    return p.sensors.back();
}

// Something that stands still.
core::Obstacle& AddBlock(core::ProjectData& p, const std::string& group, const char* id, const char* name, core::Vec3 at, core::Vec3 half) {
    core::Obstacle o;
    o.id = id;
    o.name = name;
    o.parent_id = group;
    o.shape = core::ProxyShape::Box;
    o.transform.pos = at;
    o.half_extents = half;
    p.obstacles.push_back(std::move(o));
    return p.obstacles.back();
}

// A group that keeps the Hierarchy short. It stands at 0, 0, 0, so what is in it keeps its place.
std::string AddGroup(core::ProjectData& p, const char* id, const char* name) {
    core::Container c;
    c.id = id;
    c.name = name;
    p.containers.push_back(std::move(c));
    return id;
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

// A network that is ready to train: what it reads, two layers of 64, and one value for every engine it controls.
void WireBrain(core::ProjectData& p, const std::vector<std::pair<const char*, const char*>>& signals) {
    for (const auto& [source, key] : signals) core::AddSignal(p, source, key);
    auto& g = p.blueprint;
    const auto pin_of = [&](int node, core::PinKind kind) {
        for (const auto& pin : g.pins) if (pin.node_id == node && pin.kind == kind) return pin.id;
        return 0;
    };
    int from = core::AllSignalsPin(g);
    const auto add = [&](core::NodeType type, float size = 0) {
        const int id = core::AddNode(g, type, {0, 0});
        if (size > 0) core::FindNode(g, id)->params["out_features"] = size;
        core::Connect(g, from, pin_of(id, core::PinKind::Input));
        from = pin_of(id, core::PinKind::Output);
    };
    add(core::NodeType::RunningNorm);
    for (int layer = 0; layer < 2; ++layer) {
        add(core::NodeType::Linear, 64);
        add(core::NodeType::Activation);
    }
    add(core::NodeType::Linear, static_cast<float>(core::NetworkEngines(p).size()));
    std::map<int, std::array<float, 2>> sizes;
    for (const auto& node : g.nodes) {
        if (node.type == core::NodeType::EngineOutput) core::Connect(g, from, pin_of(node.id, core::PinKind::Input));
        const auto rows = std::count_if(g.pins.begin(), g.pins.end(), [&](const auto& pin) { return pin.node_id == node.id; });
        sizes[node.id] = {node.type == core::NodeType::RobotInput ? 260.0f : 150.0f, 40 + 19 * static_cast<float>(rows)};
    }
    core::ArrangeNodes(g, sizes);
}

void SetAero(core::RobotPart& p, float area, core::Vec3 normal) {
    p.aero.enabled = true;
    p.aero.area = area;
    p.aero.normal_dir = normal;
}

// The usual ones learn slowly on a computer without a big graphics card.
void SetQuickTrainer(core::ProjectData& p) {
    p.trainer.batch_size = 4096;
    p.trainer.mini_batch = 256;
    p.trainer.epochs = 5;
    p.trainer.learning_rate = 1e-3f;
}

// Falls from high up, beside the pad, and has to stand on it, upright and still.
void MakeRocketLanding(core::ProjectData& p) {
    using core::EngineKind;
    using core::ProxyShape;
    p.template_id = "rocket_landing";
    p.robot_name = "Rocket_v1";
    p.sim.max_episode_sec = 20;
    p.sim.base_wind = {1.5f, 0.5f, 0};
    p.sim.wind_gust_amplitude = 0.8f;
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
    AddPartAt(p, "part_nose", "Nose", "part_body", ProxyShape::Sphere, {0, 0, 1.5f}, {0.35f, 0.35f, 0.35f}, 3);
    AddPartAt(p, "part_tip", "Nose_Tip", "part_nose", ProxyShape::Sphere, {0, 0, 1.78f}, {0.2f, 0.2f, 0.2f}, 1);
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
        // Near the top, where the air holds it upright as it falls.
        const bool ahead = s.way[0] != 0;
        AddPartAt(p, s.fin, s.fin_name, "part_body", ProxyShape::Box, out(s, 0.53f, 1.05f), {ahead ? 0.2f : 0.02f, ahead ? 0.02f : 0.2f, 0.15f}, 0.6f);
    }
    AddEngineAt(p, "eng_main", "Main_Engine", EngineKind::Thruster, "part_nozzle", {0, 0, -1.84f}, {0, 0, 1}, 2100, 0.08f);
    AddServoAt(p, "eng_tilt_side", "Tilt_Sideways", EngineKind::Hinge, "part_ring", {0, 0, -1.55f}, {1, 0, 0}, 80, 0.05f, -10, 10);
    AddServoAt(p, "eng_tilt_ahead", "Tilt_Ahead", EngineKind::Hinge, "part_nozzle", {0, 0, -1.55f}, {0, 1, 0}, 80, 0.05f, -10, 10);
    for (const Side& s : kSides) {
        AddEngineAt(p, s.engine, s.engine_name, EngineKind::Thruster, "part_body", out(s, 0.36f, 1.25f), {-s.way[0], -s.way[1], 0}, 80, 0.03f);
    }

    auto& alt = AddSensorAt(p, "sens_altimeter", "Altimeter", core::SensorKind::Altimeter, "part_body", {0.3f, 0.2f, -1.52f}, {0, 90, 0});
    alt.num_rays = 1;
    alt.max_range = 60;
}

// Two legs of three servos each. Every try starts on one of four kinds of ground.
void MakeWalkingDuck(core::ProjectData& p) {
    using core::EngineKind;
    using core::ProxyShape;
    p.template_id = "walking_duck";
    p.robot_name = "Duck_v1";
    p.sim.max_episode_sec = 25;
    p.rewards.progress = 2;
    p.rewards.goal_bonus = 100;
    p.rewards.crash_penalty = 20;
    p.rewards.alive = 0.02f;
    p.rewards.pace = 0.1f;
    p.rewards.pace_speed = 0.5f;
    p.rewards.clearance = 0;
    p.rewards.attitude_penalty = 0.05f;
    p.rewards.time_penalty = 0;
    SetQuickTrainer(p);

    // Hips, knees and ankles. The knees point back, as a duck's seem to.
    constexpr float kHip = -0.1f, kKneeX = -0.1f, kKnee = kHip - 0.173f, kAnkle = kKnee - 0.173f, kSole = kAnkle - 0.05f;
    static constexpr std::array<std::array<const char*, 4>, 4> kLanes = {{{"spawn_flat", "Start_Flat", "goal_flat", "Goal_Flat"}, {"spawn_bumps", "Start_Bumps", "goal_bumps", "Goal_Bumps"},
                                                                       {"spawn_slope", "Start_Slope", "goal_slope", "Goal_Slope"}, {"spawn_steps", "Start_Steps", "goal_steps", "Goal_Steps"}}};
    for (int lane = 0; lane < 4; ++lane) {
        const auto& names = kLanes[static_cast<size_t>(lane)];
        const float y = LaneMiddle(lane);
        p.triggers.push_back(MakeTrigger(names[0], names[1], core::TriggerKind::SpawnPoint, {kDuckStart, y, 0.01f - kSole}, {0.3f, 0.5f, 0}));
        p.triggers.back().yaw_jitter_deg = 10;
        p.triggers.push_back(MakeTrigger(names[2], names[3], core::TriggerKind::GoalZone, {kDuckGoal, y, core::TerrainHeightAt(p, kDuckGoal, y) + 0.6f}, {0.5f, 1.5f, 0.6f}));
    }

    AddPartAt(p, "part_body", "Body", core::kRobotId, ProxyShape::Sphere, {0, 0, 0}, {0.19f, 0.19f, 0.19f}, 5);
    AddPartAt(p, "part_rear", "Rear", "part_body", ProxyShape::Sphere, {-0.14f, 0, 0.03f}, {0.15f, 0.15f, 0.15f}, 0.8f);
    AddPartAt(p, "part_tail", "Tail", "part_rear", ProxyShape::Box, {-0.31f, 0, 0.12f}, {0.08f, 0.06f, 0.015f}, 0.1f, {0, 35, 0});
    AddPartAt(p, "part_neck", "Neck", "part_body", ProxyShape::Capsule, {0.14f, 0, 0.22f}, {0.06f, 0.06f, 0.08f}, 0.3f, {0, 20, 0});
    AddPartAt(p, "part_head", "Head", "part_neck", ProxyShape::Sphere, {0.19f, 0, 0.36f}, {0.1f, 0.1f, 0.1f}, 0.5f);
    AddPartAt(p, "part_beak", "Beak", "part_head", ProxyShape::Box, {0.32f, 0, 0.34f}, {0.06f, 0.045f, 0.015f}, 0.05f);
    AddPartAt(p, "part_eye_l", "Eye_L", "part_head", ProxyShape::Sphere, {0.255f, 0.06f, 0.4f}, {0.02f, 0.02f, 0.02f}, 0.01f);
    AddPartAt(p, "part_eye_r", "Eye_R", "part_head", ProxyShape::Sphere, {0.255f, -0.06f, 0.4f}, {0.02f, 0.02f, 0.02f}, 0.01f);
    struct Leg { const char *thigh, *thigh_name, *shin, *shin_name, *foot, *foot_name, *hip, *hip_name, *knee, *knee_name, *ankle, *ankle_name; float y; };
    static constexpr std::array<Leg, 2> kLegs = {{
        {"part_thigh_l", "Thigh_L", "part_shin_l", "Shin_L", "part_foot_l", "Foot_L", "eng_hip_l", "Hip_L", "eng_knee_l", "Knee_L", "eng_ankle_l", "Ankle_L", 0.085f},
        {"part_thigh_r", "Thigh_R", "part_shin_r", "Shin_R", "part_foot_r", "Foot_R", "eng_hip_r", "Hip_R", "eng_knee_r", "Knee_R", "eng_ankle_r", "Ankle_R", -0.085f},
    }};
    for (const Leg& leg : kLegs) {
        AddPartAt(p, leg.thigh, leg.thigh_name, "part_body", ProxyShape::Capsule, {0.5f * kKneeX, leg.y, 0.5f * (kHip + kKnee)}, {0.045f, 0.045f, 0.08f}, 0.5f, {0, 30, 0});
        AddPartAt(p, leg.shin, leg.shin_name, leg.thigh, ProxyShape::Capsule, {0.5f * kKneeX, leg.y, 0.5f * (kKnee + kAnkle)}, {0.03f, 0.03f, 0.09f}, 0.4f, {0, -30, 0});
        AddPartAt(p, leg.foot, leg.foot_name, leg.shin, ProxyShape::Box, {0.02f, leg.y, kSole + 0.015f}, {0.12f, 0.075f, 0.015f}, 0.4f);
        const core::Vec3 across = {0, 1, 0};
        AddServoAt(p, leg.hip, leg.hip_name, EngineKind::Hinge, leg.thigh, {0, leg.y, kHip}, across, 40, 0.04f, -45, 45);
        AddServoAt(p, leg.knee, leg.knee_name, EngineKind::Hinge, leg.shin, {kKneeX, leg.y, kKnee}, across, 40, 0.04f, -45, 45);
        AddServoAt(p, leg.ankle, leg.ankle_name, EngineKind::Hinge, leg.foot, {0, leg.y, kAnkle}, across, 30, 0.04f, -35, 35);
    }
    for (size_t i = 0; i < 3; ++i) {
        p.engines[i].symmetry_partner_id = p.engines[i + 3].id;
        p.engines[i + 3].symmetry_partner_id = p.engines[i].id;
    }

    auto& eyes = AddSensorAt(p, "sens_ground", "Ground_Camera", core::SensorKind::DepthGrid, "part_neck", {0.21f, 0, 0.22f}, {0, 50, 0});
    eyes.num_rays = 6;
    eyes.rows = 5;
    eyes.fov_deg = 50;
    eyes.fov_up_deg = 50;
    eyes.max_range = 2;
    eyes.geomgroup_mask = 1u << core::kGeomGroupTerrain | 1u << core::kGeomGroupObstacle;
}

// Six joints and a gripper, bolted to the floor in front of a table.
void MakeRobotArm(core::ProjectData& p) {
    using core::EngineKind;
    using core::ProxyShape;
    p.template_id = "robot_arm";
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

    constexpr float kShoulder = 0.42f, kElbow = 0.82f, kWrist = 0.42f;  // two heights, and how far the wrist is ahead
    AddPartAt(p, "part_base", "Base", core::kRobotId, ProxyShape::Cylinder, {0, 0, 0.04f}, {0.15f, 0.15f, 0.04f}, 10);
    AddPartAt(p, "part_column", "Column", "part_base", ProxyShape::Cylinder, {0, 0, 0.24f}, {0.09f, 0.09f, 0.16f}, 5);
    AddPartAt(p, "part_upper_arm", "Upper_Arm", "part_column", ProxyShape::Capsule, {0, 0, 0.5f * (kShoulder + kElbow)}, {0.06f, 0.06f, 0.2f}, 3);
    AddPartAt(p, "part_elbow", "Elbow", "part_upper_arm", ProxyShape::Sphere, {0, 0, kElbow}, {0.07f, 0.07f, 0.07f}, 1.2f);
    // Thin near the wrist, so that the hand can fold back below the forearm.
    AddPartAt(p, "part_forearm", "Forearm", "part_elbow", ProxyShape::Cylinder, {0.195f, 0, kElbow}, {0.042f, 0.042f, 0.145f}, 1.6f, {0, 90, 0});
    AddPartAt(p, "part_neck", "Forearm_Neck", "part_forearm", ProxyShape::Cylinder, {0.36f, 0, kElbow}, {0.02f, 0.02f, 0.03f}, 0.2f, {0, 90, 0});
    AddPartAt(p, "part_wrist", "Wrist", "part_forearm", ProxyShape::Sphere, {kWrist, 0, kElbow}, {0.05f, 0.05f, 0.05f}, 0.6f);
    AddPartAt(p, "part_flange", "Flange", "part_wrist", ProxyShape::Cylinder, {kWrist, 0, 0.75f}, {0.025f, 0.025f, 0.035f}, 0.4f);
    AddPartAt(p, "part_palm", "Palm", "part_flange", ProxyShape::Box, {kWrist, 0, 0.7f}, {0.022f, 0.07f, 0.015f}, 0.25f);
    constexpr float kFingerY = 0.052f, kFingerZ = 0.635f;
    for (const auto& [id, name, y] : {std::tuple{"part_finger_l", "Finger_L", kFingerY}, {"part_finger_r", "Finger_R", -kFingerY}}) {
        AddPartAt(p, id, name, "part_palm", ProxyShape::Box, {kWrist, y, kFingerZ}, {0.014f, 0.008f, 0.05f}, 0.08f).touch_objects = core::TouchRule::Allowed;
    }
    const core::Vec3 ahead = {1, 0, 0}, across = {0, 1, 0}, up = {0, 0, 1};
    AddServoAt(p, "eng_joint_1", "Joint_1_Turn", EngineKind::Hinge, "part_column", {0, 0, 0.24f}, up, 100, 0.15f, -70, 70);
    AddServoAt(p, "eng_joint_2", "Joint_2_Shoulder", EngineKind::Hinge, "part_upper_arm", {0, 0, kShoulder}, across, 200, 0.15f, -60, 60);
    AddServoAt(p, "eng_joint_3", "Joint_3_Elbow", EngineKind::Hinge, "part_elbow", {0, 0, kElbow}, across, 120, 0.15f, -60, 90);
    AddServoAt(p, "eng_joint_4", "Joint_4_Roll", EngineKind::Hinge, "part_forearm", {0.1f, 0, kElbow}, ahead, 30, 0.15f, -45, 45);
    AddServoAt(p, "eng_joint_5", "Joint_5_Wrist", EngineKind::Hinge, "part_wrist", {kWrist, 0, kElbow}, across, 30, 0.15f, -90, 90);
    AddServoAt(p, "eng_joint_6", "Joint_6_Hand", EngineKind::Hinge, "part_flange", {kWrist, 0, 0.75f}, up, 15, 0.15f, -90, 90);
    AddServoAt(p, "eng_finger_l", "Finger_L_Close", EngineKind::Piston, "part_finger_l", {kWrist, kFingerY, kFingerZ}, {0, -1, 0}, 25, 0.05f, 0, 0.035f);
    AddServoAt(p, "eng_finger_r", "Finger_R_Close", EngineKind::Piston, "part_finger_r", {kWrist, -kFingerY, kFingerZ}, across, 25, 0.05f, 0, 0.035f).follows_id = "eng_finger_l";
    p.engines[6].symmetry_partner_id = "eng_finger_r";
    p.engines[7].symmetry_partner_id = "eng_finger_l";

    // Between the finger tips, where a ball has to be.
    const core::Vec3 grasp = {kWrist, 0, 0.605f};
    auto& next = AddSensorAt(p, "sens_ball", "Ball_Tracker", core::SensorKind::ObjectTracker, "part_palm", grasp, {0, 0, 0});
    next.target_id = core::kNextObject;
    next.max_range = 1.5f;
    auto& goal = AddSensorAt(p, "sens_basket", "Basket_Tracker", core::SensorKind::ObjectTracker, "part_palm", grasp, {0, 0, 0});
    goal.target_id = "goal_basket";
    goal.max_range = 1.5f;
}

// What the brain of a starter reads.
std::vector<std::pair<const char*, const char*>> StarterSignals(core::ProjectTemplateKind kind) {
    switch (kind) {
        case core::ProjectTemplateKind::StarterRcPlane:
            return {{core::kRobotId, "goal_dir"}, {core::kRobotId, "goal_dist"}, {"part_fuselage", "velocity"}, {"part_fuselage", "gyro"}, {"part_fuselage", "gravity_dir"}};
        case core::ProjectTemplateKind::GroundRoverMaze:
            return {{core::kRobotId, "goal_dir"}, {core::kRobotId, "goal_dist"}, {"part_chassis", "velocity"}, {"part_chassis", "gyro"}};
        case core::ProjectTemplateKind::RocketLanding:
            return {{core::kRobotId, "goal_dir"}, {core::kRobotId, "goal_dist"}, {"part_body", "velocity"}, {"part_body", "gyro"}, {"part_body", "gravity_dir"}};
        case core::ProjectTemplateKind::WalkingDuck:
            return {{core::kRobotId, "goal_dir"}, {core::kRobotId, "goal_dist"}, {"part_body", "velocity"}, {"part_body", "gyro"}, {"part_body", "gravity_dir"},
                    {"part_foot_l", "contact"}, {"part_foot_r", "contact"},
                    {"eng_hip_l", "position"}, {"eng_knee_l", "position"}, {"eng_ankle_l", "position"}, {"eng_hip_r", "position"}, {"eng_knee_r", "position"}, {"eng_ankle_r", "position"},
                    {"eng_hip_l", "speed"}, {"eng_knee_l", "speed"}, {"eng_ankle_l", "speed"}, {"eng_hip_r", "speed"}, {"eng_knee_r", "speed"}, {"eng_ankle_r", "speed"}};
        case core::ProjectTemplateKind::RobotArm:
            return {{"part_palm", "gravity_dir"}, {"part_palm", "altitude"}, {"part_finger_l", "contact"}, {"part_finger_r", "contact"}, {"eng_joint_1", "position"}, {"eng_joint_2", "position"},
                    {"eng_joint_3", "position"}, {"eng_joint_4", "position"}, {"eng_joint_5", "position"}, {"eng_joint_6", "position"}, {"eng_finger_l", "position"}};
        case core::ProjectTemplateKind::EmptyArena:
        case core::ProjectTemplateKind::BlankImportGlb: break;
    }
    return {};
}

// Starter rigs use primitive shapes; the repository ships no .glb models.
void ApplyTemplate(core::ProjectTemplateKind kind, core::ProjectData& p) {
    using core::EngineKind;
    using core::TriggerKind;

    if (kind == core::ProjectTemplateKind::RocketLanding) return MakeRocketLanding(p);
    if (kind == core::ProjectTemplateKind::WalkingDuck) return MakeWalkingDuck(p);
    if (kind == core::ProjectTemplateKind::RobotArm) return MakeRobotArm(p);
    if (kind == core::ProjectTemplateKind::StarterRcPlane) {
        p.template_id = "starter_rc_plane";
        p.robot_name = "RC_Plane_v1";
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
        return;
    }

    p.triggers = {
        MakeTrigger("spawn_a", "Spawn Point A", TriggerKind::SpawnPoint, {-20, 0, 1}, {1, 1, 0.1f}),
        MakeTrigger("goal_b", "Goal Zone B", TriggerKind::GoalZone, {20, 0, 1}, {2, 2, 2}),
    };

    if (kind == core::ProjectTemplateKind::GroundRoverMaze) {
        p.template_id = "ground_rover_maze";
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
        fan.max_range = 35.0f;
        fan.update_hz = 40;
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
        return;
    }

    if (kind == core::ProjectTemplateKind::BlankImportGlb) {
        p.template_id = "blank_import_glb";
        p.pending_glb_import = true;
    } else {
        p.template_id = "empty_arena";
    }
}

}  // namespace

std::string SanitizeProjectFolderSlug(std::string_view raw_name) {
    std::string slug;
    slug.reserve(raw_name.size());

    bool prev_sep = false;
    for (unsigned char ch : raw_name) {
        if (std::isalnum(ch) || ch == '-' || ch == '_') {
            slug.push_back(static_cast<char>(ch));
            prev_sep = false;
        } else if (std::isspace(ch) || ch == '.') {
            if (!slug.empty() && !prev_sep) {
                slug.push_back('_');
                prev_sep = true;
            }
        }
    }

    while (!slug.empty() && slug.back() == '_') {
        slug.pop_back();
    }
    return slug;
}

bool CreateNewProjectOnDisk(
    const std::filesystem::path& project_dir,
    const std::string& display_name,
    core::ProjectTemplateKind template_kind,
    uint32_t recommended_instances,
    core::ProjectData& out_project,
    std::string& out_error) {
    std::error_code ec;
    if (std::filesystem::exists(project_dir / "project.json", ec)) {
        out_error = "A project already exists at: " + project_dir.string();
        return false;
    }

    std::filesystem::create_directories(project_dir / "assets", ec);
    if (ec) {
        out_error = "Could not create project directory: " + ec.message();
        return false;
    }
    std::filesystem::create_directories(project_dir / "checkpoints", ec);

    core::ProjectData proj;
    proj.name = display_name.empty() ? project_dir.filename().string() : display_name;
    proj.project_dir = std::filesystem::weakly_canonical(project_dir, ec).string();
    if (proj.project_dir.empty()) {
        proj.project_dir = project_dir.string();
    }

    proj.sim.parallel_instances = std::max(1u, recommended_instances);
    proj.sim.ui_friendly_priority = true;
    proj.sim.physics_hz = 500;
    proj.sim.brain_hz = 50;
    proj.sim.max_episode_sec = 30.0f;

    proj.terrain_width = 128;
    proj.terrain_height = 128;
    proj.terrain_cell_size = template_kind == core::ProjectTemplateKind::WalkingDuck ? kDuckCell : 1.0f;
    proj.terrain_heights = GenerateInitialHeightfield(
        proj.terrain_width, proj.terrain_height, template_kind);

    ApplyTemplate(template_kind, proj);
    proj.has_robot = !proj.parts.empty();
    core::SetUpRobotNodes(proj);
    if (const auto signals = StarterSignals(template_kind); !signals.empty()) WireBrain(proj, signals);
    if (proj.has_robot) proj.robot_pose.pos = core::SpawnPose(proj).pos;

    if (!SaveProjectToDisk(proj, out_error)) {
        return false;
    }

    out_project = std::move(proj);
    return true;
}

bool SaveProjectToDisk(
    const core::ProjectData& project,
    std::string& out_error) {
    if (project.project_dir.empty()) {
        out_error = "Project directory is empty.";
        return false;
    }

    const std::filesystem::path dir(project.project_dir);
    std::error_code ec;
    std::filesystem::create_directories(dir / "assets", ec);
    std::filesystem::create_directories(dir / "checkpoints", ec);

    return core::WriteProjectFiles(project, dir, out_error);
}

bool LoadProjectFromDisk(
    const std::filesystem::path& dir_or_file,
    core::ProjectData& out_project,
    std::string& out_error) {
    std::error_code ec;
    std::filesystem::path project_dir = dir_or_file;
    std::filesystem::path json_path = dir_or_file;

    if (std::filesystem::is_directory(dir_or_file, ec) && !ec) {
        json_path = dir_or_file / "project.json";
    } else {
        project_dir = dir_or_file.parent_path();
    }

    if (!std::filesystem::exists(json_path, ec) || ec) {
        out_error = "No project.json found in: " + project_dir.string();
        return false;
    }

    core::ProjectData proj;
    if (!core::ReadProjectFiles(json_path, proj, out_error)) {
        return false;
    }
    const auto canon = std::filesystem::weakly_canonical(project_dir, ec);
    proj.project_dir = (!ec && !canon.empty()) ? canon.string() : project_dir.string();

    UncenterMeshes(proj);
    out_project = std::move(proj);
    return true;
}

bool RenameProjectOnDisk(
    const std::filesystem::path& project_dir,
    std::string_view new_name,
    std::string& out_error) {
    const std::string name = core::TrimName(new_name);
    if (name.empty()) {
        out_error = "Please enter a project name.";
        return false;
    }
    core::ProjectData project;
    if (!LoadProjectFromDisk(project_dir, project, out_error)) {
        return false;
    }
    project.name = name;
    return SaveProjectToDisk(project, out_error);
}

}  // namespace boron::studio
