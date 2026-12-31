#include "core/scene_json.h"

#include "core/components/engine_kinds.h"
#include "core/components/sensor_kinds.h"
#include "core/components/shapes.h"
#include "core/components/trigger_kinds.h"
#include "core/file_names.h"
#include "core/graph.h"
#include "core/project_layout.h"
#include "core/scene_ops.h"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace boron::core {

using nlohmann::json;
namespace layout = project_layout;

// The kinds of components have their saved names in their own descriptions. An unknown name becomes the first kind.
#define BORON_SAVED_KIND(Kind, all, field)                                                      \
    void to_json(json& j, const Kind& kind) { j = SpecOf(kind).saved; }                         \
    void from_json(const json& j, Kind& kind) {                                                 \
        kind = all().front()->field;                                                            \
        for (const auto* spec : all()) if (j == spec->saved) kind = spec->field;                \
    }
BORON_SAVED_KIND(ProxyShape, AllShapeSpecs, shape)
BORON_SAVED_KIND(TriggerKind, AllTriggerSpecs, kind)
BORON_SAVED_KIND(EngineKind, AllEngineSpecs, kind)
BORON_SAVED_KIND(SensorKind, AllSensorSpecs, kind)
#undef BORON_SAVED_KIND

// Those that are only a name, see core/saved_names.h. An unknown one becomes the first, too.
#define BORON_SAVED_NAME(Kind)                                                                  \
    void to_json(json& j, const Kind& kind) { j = NameOf(kind); }                               \
    void from_json(const json& j, Kind& kind) {                                                 \
        kind = (j.is_string() ? KindNamed<Kind>(j.get_ref<const std::string&>()) : std::nullopt).value_or(NamesOf(kind).front().kind); \
    }
BORON_SAVED_NAME(Algorithm)
BORON_SAVED_NAME(Optimizer)
BORON_SAVED_NAME(LandscapeKind)
BORON_SAVED_NAME(Finish)
BORON_SAVED_NAME(RollKind)
BORON_SAVED_NAME(TouchRule)
BORON_SAVED_NAME(NodeType)
BORON_SAVED_NAME(NodeOp)
BORON_SAVED_NAME(PinKind)
#undef BORON_SAVED_NAME

void to_json(json& j, const ProjectOrigin& origin) { j = origin.Saved(); }
void from_json(const json& j, ProjectOrigin& origin) { origin = ProjectOrigin::FromSaved(j.get<std::string>()); }

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Transform, pos, rot_deg, scale)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    Container, id, name, parent_id, transform, order, hidden)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    TriggerVolume, id, name, kind, pos, rot_deg, half_extents, yaw_jitter_deg, initial_speed, fall_speed, tilt_jitter_deg, for_objects, max_speed,
    max_tilt_deg, hold_sec, parent_id, order, hidden)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    Obstacle, id, name, glb_relpath, glb_node, mesh_centered, shape, transform, half_extents, proxy_center,
    mass, start_jitter, grip, finish, geomgroup, parent_id, order, hidden)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    AeroSurface, enabled, area, center, chord_dir, normal_dir, cl0, cl_alpha, cd0, stall_deg)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    RobotPart, id, name, parent_id, glb_relpath, glb_node, transform, shape, half_extents,
    proxy_center, mass, grip, roll, roll_friction, touch_ground, touch_objects, air_drag, aero, symmetry_partner_id, order, hidden)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    EngineMount, id, name, kind, part_id, pos, axis, max_force, lag_alpha, range_min, range_max, power_min, power_max, max_speed,
    damping, friction, in_network, hold, to_position, follows_id, follow_share, safe_power, symmetry_partner_id, order, hidden)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    SensorErrors, beam_deg, noise_growth, fixed_error, step, delay_ms, sun_limit, spins, needs_echo, speed_limit, speed_noise, ghosts,
    lost_edges, can_be_blocked, direction_noise)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    SensorMount, id, name, kind, part_id, pos, rot_deg, num_rays, rows, fov_deg, fov_up_deg, straight_ahead, target_id, min_range, max_range,
    noise_std, dropout, errors, update_hz, geomgroup_mask, symmetry_partner_id, order, hidden)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    GraphNode, id, type, title, params, op, editor_pos,
    code_body, is_custom_override)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    GraphPin, id, node_id, name, kind, source_id, feature, split_parent_id)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(GraphLink, id, start_pin_id, end_pin_id)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(GraphGroup, id, label, bounds, color, frozen)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(BlueprintGraph, nodes, pins, links, groups, next_id)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    RewardSettings, progress, progress_around, goal_bonus, alive, time_penalty, attitude_penalty, effort_penalty,
    smoothness_penalty, clearance, crash_penalty, touch_penalty, hard_landing, pace, pace_speed, reach, lift, object_bonus,
    custom_enabled, custom_python)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(
    TrainerSettings, algo, optimizer, batch_size, mini_batch, epochs, learning_rate, gamma,
    gae_lambda, clip_eps, value_coef, entropy_coef, checkpoint_every)

json ProjectToJson(const ProjectData& p) {
    std::vector<Container> env_containers, robot_containers;
    for (const auto& c : p.containers) (InRobot(p, c.id) ? robot_containers : env_containers).push_back(c);
    json j;
    const auto save = [&p](json& section, const auto& fields) { fields(p, [&](const char* name, const auto& value) { section[name] = value; }); };
    j[layout::kVersion] = kProjectSchemaVersion;
    save(j[layout::kMetadata], layout::kMetadataFields);
    save(j[layout::kSimulation], layout::kTimeFields);
    save(j[layout::kSimulation], layout::kSpeedFields);
    // Environment and robot stay separate so either can be imported into another project.
    json& env = j[layout::kEnvironment];
    env[layout::kTerrain]["file"] = file_names::kTerrain;
    save(env[layout::kTerrain], layout::kTerrainFields);
    save(env, layout::kWeatherFields);
    env[layout::kContainers] = env_containers;
    env[layout::kTriggers] = p.triggers;
    env[layout::kObstacles] = p.obstacles;
    json& robot = j[layout::kRobot];
    save(robot, layout::kRobotFields);
    robot[layout::kContainers] = robot_containers;
    robot[layout::kParts] = p.parts;
    robot[layout::kEngines] = p.engines;
    robot[layout::kSensors] = p.sensors;
    j[layout::kBlueprint] = p.blueprint;
    j[layout::kRewards] = p.rewards;
    j[layout::kTrainer] = p.trainer;
    return j;
}

namespace {

const json& Section(const json& doc, const char* key) {
    static const json kEmpty = json::object();
    const auto it = doc.find(key);
    return it == doc.end() || it->is_null() ? kEmpty : *it;
}

template <typename T>
void Read(const json& obj, const char* key, T& out) {
    if (const auto it = obj.find(key); it != obj.end()) {
        it->get_to(out);
    }
}

// v1 stored summaries only: trigger radius, reward keys with a tier prefix, mounts without a part.
void MigrateV1(const json& doc, ProjectData& p) {
    const json& env = Section(doc, layout::kEnvironment);
    if (const auto it = env.find(layout::kTriggers); it != env.end()) {
        for (size_t i = 0; i < p.triggers.size(); ++i) {
            if (const auto r = (*it)[i].find("radius"); r != (*it)[i].end()) {
                p.triggers[i].half_extents.fill(r->get<float>());
            }
            if (p.triggers[i].name.empty()) {
                p.triggers[i].name = p.triggers[i].id;
            }
        }
    }
    const json& r = Section(doc, layout::kRewards);
    Read(r, "tier1_goal_progress_weight", p.rewards.progress);
    Read(r, "tier1_goal_reached_bonus", p.rewards.goal_bonus);
    Read(r, "tier1_alive_weight", p.rewards.alive);
    Read(r, "tier1_effort_penalty", p.rewards.effort_penalty);
    Read(r, "tier1_crash_penalty", p.rewards.crash_penalty);
    Read(r, "tier2_custom_enabled", p.rewards.custom_enabled);
    Read(r, "tier2_custom_python", p.rewards.custom_python);
}

}  // namespace

bool ProjectFromJson(const json& doc, ProjectData& out_project, std::string& out_error) {
    if (!doc.is_object()) {
        out_error = std::string("Invalid ") + file_names::kProject + ": expected an object";
        return false;
    }
    try {
        const int version = doc.value(layout::kVersion, 1);
        if (version > kProjectSchemaVersion) {
            out_error = std::string(file_names::kProject) + " uses schema v" + std::to_string(version) +
                        "; this build supports up to v" + std::to_string(kProjectSchemaVersion);
            return false;
        }

        ProjectData p;
        const auto load = [&p](const json& section, const auto& fields) { fields(p, [&](const char* name, auto& value) { Read(section, name, value); }); };
        load(Section(doc, layout::kMetadata), layout::kMetadataFields);

        const json& sim = Section(doc, layout::kSimulation);
        load(sim, layout::kTimeFields);
        load(sim, layout::kSpeedFields);
        p.sim.parallel_instances = std::clamp(p.sim.parallel_instances, 1u, 256u);
        p.sim.physics_hz = std::clamp(p.sim.physics_hz, 10u, 10000u);
        p.sim.brain_hz = std::clamp(p.sim.brain_hz, 1u, p.sim.physics_hz);
        p.sim.max_episode_sec = std::max(1.0f, p.sim.max_episode_sec);

        const json& env = Section(doc, layout::kEnvironment);
        load(Section(env, layout::kTerrain), layout::kTerrainFields);
        p.terrain_width = std::clamp(p.terrain_width, 2u, 4096u);
        p.terrain_height = std::clamp(p.terrain_height, 2u, 4096u);
        p.terrain_cell_size = std::max(0.05f, p.terrain_cell_size);
        load(env, layout::kWeatherFields);
        Read(env, layout::kContainers, p.containers);
        Read(env, layout::kTriggers, p.triggers);
        Read(env, layout::kObstacles, p.obstacles);

        const json& rig = Section(doc, layout::kRobot);
        load(rig, layout::kRobotFields);
        std::vector<Container> robot_containers;
        Read(rig, layout::kContainers, robot_containers);
        p.containers.insert(p.containers.end(), robot_containers.begin(), robot_containers.end());
        Read(rig, layout::kParts, p.parts);
        Read(rig, layout::kEngines, p.engines);
        Read(rig, layout::kSensors, p.sensors);

        if (version >= 2) {
            Read(doc, layout::kBlueprint, p.blueprint);
            Read(doc, layout::kRewards, p.rewards);
            Read(doc, layout::kTrainer, p.trainer);
        } else {
            MigrateV1(doc, p);
        }
        if (version < 6) {
            // One switch for the whole robot used to decide.
            const json& r = Section(doc, layout::kRewards);
            bool ground = true, objects = true;
            Read(r, "crash_on_terrain", ground);
            Read(r, "crash_on_objects", objects);
            for (auto& part : p.parts) {
                if (!ground) part.touch_ground = TouchRule::Allowed;
                if (!objects) part.touch_objects = TouchRule::Allowed;
            }
        }
        RepairHierarchy(p);
        if (const auto saved = env.find(layout::kTriggers); saved != env.end()) {
            // They could not turn once, not even with their container, and stay as they were.
            for (size_t i = 0; i < p.triggers.size(); ++i) {
                auto& zone = p.triggers[i];
                if ((*saved)[i].contains("rot_deg") || zone.parent_id.empty()) continue;
                zone.rot_deg = EulerDegFromMat(Transposed(EntityFrame(p, zone.parent_id)->rot));
            }
        }
        if (version < 5) {
            p.blueprint = {};  // nothing could edit it yet
            SetUpRobotNodes(p);
        }
        RepairGraph(p);
        if (version < 4) {
            // The robot used to stand at the spawn point, and meshes of objects were centred.
            if (p.has_robot) p.robot_pose.pos = SpawnPose(p).pos;
            for (auto& o : p.obstacles) o.mesh_centered = !o.glb_relpath.empty();
        }
        out_project = std::move(p);
        return true;
    } catch (const json::exception& ex) {
        out_error = std::string("Invalid ") + file_names::kProject + ": " + ex.what();
        return false;
    }
}

}  // namespace boron::core
