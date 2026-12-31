#pragma once

#include "core/saved_names.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace boron::core {

struct BuildInfo {
    std::string_view version;
    std::string_view platform;
    uint32_t logical_cpu_cores;
    uint32_t recommended_instances;
};

BuildInfo GetBuildInfo() noexcept;

enum class ProjectTemplateKind : uint8_t {
    EmptyArena = 0,       // No starter: flat ground with a start and a goal
    BlankImportGlb = 1,   // Custom .glb Import Arena
    StarterRcPlane = 2,   // Aerial RC Flight
    GroundRoverMaze = 3,  // Ground Rover Maze (Frame 1 Starter Template)
    RocketLanding = 4,
    WalkingDuck = 5,
    RobotArm = 6,
};
inline constexpr SavedName<ProjectTemplateKind> kProjectTemplateNames[] = {
    {ProjectTemplateKind::EmptyArena, "empty_arena"},
    {ProjectTemplateKind::BlankImportGlb, "blank_import_glb"},
    {ProjectTemplateKind::StarterRcPlane, "starter_rc_plane"},
    {ProjectTemplateKind::GroundRoverMaze, "ground_rover_maze"},
    {ProjectTemplateKind::RocketLanding, "rocket_landing"},
    {ProjectTemplateKind::WalkingDuck, "walking_duck"},
    {ProjectTemplateKind::RobotArm, "robot_arm"}};
constexpr std::span<const SavedName<ProjectTemplateKind>> NamesOf(ProjectTemplateKind) { return kProjectTemplateNames; }

// What a project was made from. The name of a template that this version does not know is kept, so saving never loses it.
struct ProjectOrigin {
    ProjectTemplateKind kind = ProjectTemplateKind::EmptyArena;
    std::string unknown = {};

    bool Is(ProjectTemplateKind k) const { return unknown.empty() && kind == k; }
    std::string Saved() const { return unknown.empty() ? NameOf(kind) : unknown; }
    static ProjectOrigin FromSaved(const std::string& name) {
        const auto known = KindNamed<ProjectTemplateKind>(name);
        return known ? ProjectOrigin{*known} : ProjectOrigin{.unknown = name};
    }
    bool operator==(const ProjectOrigin&) const = default;
};

struct SimulationSettings {
    uint32_t parallel_instances = 4;
    bool ui_friendly_priority = true;
    uint32_t physics_hz = 500;
    uint32_t brain_hz = 50;
    float max_episode_sec = 30.0f;
    std::array<float, 3> gravity = {0.0f, 0.0f, -9.81f};
    std::array<float, 3> base_wind = {0.0f, 0.0f, 0.0f};
    float wind_gust_amplitude = 0.0f;      // m/s; the wind never changes by more
    float wind_change = 0.0f;              // m/s; how far the steady wind of an episode can be from base_wind
    bool calm_near_ground = false;         // the ground slows the wind, see WindShare()
    float ambient_temp_celsius = 20.0f;
    float sunlight = 0.0f;                 // klux: 0 = indoors, about 100 = a bright summer day. See core/finish.h
};

using Vec3 = std::array<float, 3>;

// World frame: +X forward, +Y left, +Z up (MuJoCo convention). Terrain is centred on the origin.
// Rotations are XYZ Euler angles in degrees applied as R = Rz * Ry * Rx.
struct Transform {
    Vec3 pos = {0.0f, 0.0f, 0.0f};
    Vec3 rot_deg = {0.0f, 0.0f, 0.0f};
    Vec3 scale = {1.0f, 1.0f, 1.0f};
};

enum class ProxyShape : uint8_t { Box, Sphere, Capsule, Cylinder };
// The ready-made terrain the ground was made from. It gives the ground its colors. See core/terrain/landscape.h.
enum class LandscapeKind : uint8_t { Flat, Meadow, Desert, Rocky, Mountains, Moon };
inline constexpr SavedName<LandscapeKind> kLandscapeKindNames[] = {
    {LandscapeKind::Flat, "Flat"}, {LandscapeKind::Meadow, "Meadow"}, {LandscapeKind::Desert, "Desert"}, {LandscapeKind::Rocky, "Rocky"},
    {LandscapeKind::Mountains, "Mountains"}, {LandscapeKind::Moon, "Moon"}};
constexpr std::span<const SavedName<LandscapeKind>> NamesOf(LandscapeKind) { return kLandscapeKindNames; }
enum class TriggerKind : uint8_t { SpawnPoint, GoalZone, KillZone };
enum class EngineKind : uint8_t { Thruster, Hinge, Piston };
// New kinds only go to the end. DepthGrid: like a small depth camera, a distance for every cell of a grid. ObjectTracker: where one chosen thing is.
// Accelerometer: how its own movement changes, and gravity.
enum class SensorKind : uint8_t { RayFan, ConeSonar, DopplerRadar, Altimeter, DepthGrid, ObjectTracker, Accelerometer };

// Geom groups. Sensors choose which groups they see through SensorMount::geomgroup_mask.
inline constexpr int kGeomGroupTerrain = 0;
inline constexpr int kGeomGroupObstacle = 1;
inline constexpr int kGeomGroupRobot = 2;
inline constexpr int kGeomGroupTrigger = 4;

// The hierarchy: every entity names its parent and has a position (`order`) among its siblings.
//   Environment: triggers, 3D objects (obstacles) and containers. Triggers have no children.
//   Robot: at most one. What is directly below it has the parent kRobotId. Objects inside it are
//   parts, held together by the robot; engines and sensors hang off one through `part_id`.
// Positions are relative to the parent. An empty parent is the environment.
inline constexpr const char* kRobotId = "@robot";
// Not entities, but they can be selected or have settings.
inline constexpr const char* kEnvironmentId = "@environment";
inline constexpr const char* kTerrainId = "@terrain";
inline constexpr const char* kProjectId = "@project";

// What a new robot is called.
inline constexpr const char* kNewRobotName = "Robot";

// Groups other entities and moves them together. It has no geometry, mass or collision.
struct Container {
    std::string id;
    std::string name;
    std::string parent_id;         // empty, kRobotId, or anything that can have children
    Transform transform;           // scale is unused
    int order = 0;
    bool hidden = false;            // see WithoutHidden() in core/scene_ops.h
};

struct TriggerVolume {
    std::string id;
    std::string name;
    TriggerKind kind = TriggerKind::SpawnPoint;
    Vec3 pos = {0.0f, 0.0f, 1.0f};
    Vec3 rot_deg = {0.0f, 0.0f, 0.0f};  // as in Transform; a SpawnPoint turns the robot that starts there along
    Vec3 half_extents = {1.0f, 1.0f, 1.0f};
    float yaw_jitter_deg = 0.0f;   // SpawnPoint only
    float initial_speed = 0.0f;    // SpawnPoint only: forward speed at reset (m/s)
    float fall_speed = 0.0f;       // SpawnPoint only: speed downward at reset (m/s)
    float tilt_jitter_deg = 0.0f;  // SpawnPoint only: leans over by up to this, to any side
    // GoalZone only: what it takes to count as reached. 0 = anything will do.
    bool for_objects = false;      // reached once every object that can move has its middle in one of these zones
    float max_speed = 0.0f;        // m/s
    float max_tilt_deg = 0.0f;     // of the robot, away from how it was built
    float hold_sec = 0.0f;         // for how long all of it has to be true
    std::string parent_id = {};    // a container, or empty
    int order = 0;
    bool hidden = false;            // see WithoutHidden() in core/scene_ops.h
};

// How well a surface holds another without sliding: the sideways force it can take, as a share of the force
// pressing them together. On the terrain an object's own grip counts; between two objects, the lower one.
inline constexpr float kMaxGrip = 3.0f;
inline constexpr float kRubberGrip = 1.0f, kIceGrip = 0.05f;

// How sensors see a surface. Not how it looks in the 3D view. See core/finish.h.
enum class Finish : uint8_t { Normal, Dark, Shiny, Glass, Soft };
inline constexpr SavedName<Finish> kFinishNames[] = {
    {Finish::Normal, "Normal"}, {Finish::Dark, "Dark"}, {Finish::Shiny, "Shiny"}, {Finish::Glass, "Glass"}, {Finish::Soft, "Soft"}};
constexpr std::span<const SavedName<Finish>> NamesOf(Finish) { return kFinishNames; }

// A 3D object outside the robot. Moving it into the robot turns it into a RobotPart and back.
struct Obstacle {
    std::string id;
    std::string name;
    std::string glb_relpath;       // optional visual mesh; the proxy shape is what collides
    int glb_node = -1;             // -1 = whole file, otherwise a node index
    bool mesh_centered = false;    // from before schema 4: the mesh is centred on `transform`
    ProxyShape shape = ProxyShape::Cylinder;
    Transform transform;
    Vec3 half_extents = {0.4f, 0.4f, 3.0f};  // Sphere: x = radius. Capsule/Cylinder: x = radius, z = half length
    Vec3 proxy_center = {0.0f, 0.0f, 0.0f};
    float mass = 0.0f;             // 0 = static scenery, > 0 = free rigid body
    Vec3 start_jitter = {0.0f, 0.0f, 0.0f};  // m to both sides; only for objects that can move
    float grip = kRubberGrip;
    Finish finish = Finish::Normal;
    int geomgroup = kGeomGroupObstacle;
    std::string parent_id;         // a container, another object, or empty
    int order = 0;
    bool hidden = false;            // see WithoutHidden() in core/scene_ops.h
};

struct AeroSurface {
    bool enabled = false;
    float area = 0.1f;                         // m^2
    Vec3 center = {0.0f, 0.0f, 0.0f};          // aerodynamic centre in part space
    Vec3 chord_dir = {1.0f, 0.0f, 0.0f};       // towards the leading edge
    Vec3 normal_dir = {0.0f, 0.0f, 1.0f};
    float cl0 = 0.0f;
    float cl_alpha = 5.0f;                     // per radian
    float cd0 = 0.02f;
    float stall_deg = 15.0f;

    bool operator==(const AeroSurface&) const = default;
};

// How a part turns freely, without an engine: not at all, around one of its own axes through the middle of
// its shape like a wheel, or in every direction like a ball caster.
enum class RollKind : uint8_t { None, X, Y, Z, Free };
inline constexpr SavedName<RollKind> kRollKindNames[] = {
    {RollKind::None, "None"}, {RollKind::X, "X"}, {RollKind::Y, "Y"}, {RollKind::Z, "Z"}, {RollKind::Free, "Free"}};
constexpr std::span<const SavedName<RollKind>> NamesOf(RollKind) { return kRollKindNames; }

// What happens when a part touches something. Lose Points: the touch penalty for as long as it touches.
enum class TouchRule : uint8_t { Automatic, Allowed, LosePoints, Crash };
inline constexpr SavedName<TouchRule> kTouchRuleNames[] = {
    {TouchRule::Automatic, "Automatic"}, {TouchRule::Allowed, "Allowed"}, {TouchRule::LosePoints, "LosePoints"}, {TouchRule::Crash, "Crash"}};
constexpr std::span<const SavedName<TouchRule>> NamesOf(TouchRule) { return kTouchRuleNames; }

struct RobotPart {
    std::string id;
    std::string name;
    std::string parent_id;         // kRobotId, or a part or container in the robot
    std::string glb_relpath;       // e.g. "assets/robot.glb"; empty = draw the proxy shape
    int glb_node = -1;             // -1 = whole file, otherwise a node index
    Transform transform;           // relative to the parent part
    ProxyShape shape = ProxyShape::Box;
    Vec3 half_extents = {0.25f, 0.25f, 0.25f};
    Vec3 proxy_center = {0.0f, 0.0f, 0.0f};
    float mass = 1.0f;
    float grip = kRubberGrip;
    RollKind roll = RollKind::None;  // ignored while a hinge turns the part
    float roll_friction = 0.002f;    // N*m, of its bearing
    TouchRule touch_ground = TouchRule::Automatic;   // see core/touch_rules.h
    TouchRule touch_objects = TouchRule::Automatic;  // anything outside the robot
    float air_drag = 1.0f;           // how much the air slows its shape: 1 = as it is, less = streamlined.
                                     // Unused by a wing, which has its own drag
    AeroSurface aero;
    std::string symmetry_partner_id;
    int order = 0;
    bool hidden = false;            // see WithoutHidden() in core/scene_ops.h
};

struct EngineMount {
    std::string id;
    std::string name;
    EngineKind kind = EngineKind::Thruster;
    std::string part_id;           // Thruster: part it pushes. Hinge/Piston: child part it moves.
                                   // May be a container; the physics then uses its OwningPart()
    Vec3 pos = {0.0f, 0.0f, 0.0f}; // in part space
    Vec3 axis = {1.0f, 0.0f, 0.0f};
    float max_force = 20.0f;       // N, or N*m for hinges
    float lag_alpha = 0.05f;       // first-order time constant (s)
    float range_min = -30.0f;      // Hinge: degrees. Piston: metres. min == max means unlimited
    float range_max = 30.0f;
    float power_min = -100.0f;     // % of max_force that it may be told to give. Read both with PowerLimits().
    float power_max = 100.0f;      // New thrusters start at 0, because most cannot push backward
    float max_speed = 0.0f;        // rpm, 0 = no limit. Only for wheels; read it with TopSpeed()
    float damping = 0.05f;         // resistance that grows with speed
    float friction = 0.0f;         // N or N*m that resists any movement, also when the engine is off.
                                   // Unused by thrusters. New engines get UsualFriction()
    bool in_network = true;        // whether the network controls it
    float hold = 0.0f;             // what it does otherwise. Thruster: % of max_force. Hinge: degrees.
                                   // Piston: metres. Read it with HoldValue()
    bool to_position = false;      // the network's -1 to 1 is a place between its limits instead of power, like a servo.
                                   // Read it with GoesToPosition()
    std::string follows_id;        // another engine whose command it copies, see LeaderOf()
    float follow_share = 100.0f;   // % of that command, below 0 = the other way
    float safe_power = 0.0f;       // % of max_force that an exported brain gives when a sensor fails
    std::string symmetry_partner_id;
    int order = 0;
    bool hidden = false;            // see WithoutHidden() in core/scene_ops.h
};

// Instead of an id: the nearest object that can move and is not in a goal zone for objects yet.
inline constexpr std::string_view kNextObject = "next_object";

// What a real sensor gets wrong. All 0 and off = a perfect one, as in projects from before there were any.
// `noise_std` and `dropout` of SensorMount belong to it too.
struct SensorErrors {
    float beam_deg = 0.0f;         // how wide each of its rays is; it reports the nearest thing in there
    float noise_growth = 0.0f;     // % of the distance, on top of noise_std
    float fixed_error = 0.0f;      // m or m/s2, up to this to both sides, the same for a whole episode
    float step = 0.0f;             // m or m/s2, between two values that it can report
    float delay_ms = 0.0f;         // until a reading arrives; differs by up to 30 % between episodes
    float sun_limit = 0.0f;        // klux. More than that takes away range. 0 = sunlight does nothing
    bool spins = false;            // RayFan: its rays are measured one after another, once around per reading
    bool needs_echo = false;       // ConeSonar: small, soft and slanted things may not be loud enough
    float speed_limit = 0.0f;      // DopplerRadar: m/s; faster ones start over at the other end. 0 = none
    float speed_noise = 0.0f;      // DopplerRadar: m/s
    float ghosts = 0.0f;           // DopplerRadar: how often a ray reports something that is not there, 0 to 1
    float lost_edges = 0.0f;       // DepthGrid: how often a cell with something near and something far is empty, 0 to 1
    bool can_be_blocked = false;   // ObjectTracker: something in between hides its target
    float direction_noise = 0.0f;  // ObjectTracker: degrees

    bool operator==(const SensorErrors&) const = default;
};

struct SensorMount {
    std::string id;
    std::string name;
    SensorKind kind = SensorKind::RayFan;
    std::string part_id;
    Vec3 pos = {0.0f, 0.0f, 0.0f};
    Vec3 rot_deg = {0.0f, 0.0f, 0.0f};  // looks along local +X
    uint32_t num_rays = 16;        // DepthGrid: its columns, see GridOf()
    uint32_t rows = 8;             // DepthGrid only
    float fov_deg = 120.0f;
    float fov_up_deg = 45.0f;      // DepthGrid only: how far it sees from its lowest to its highest row
    bool straight_ahead = false;   // DepthGrid only: how far away things are straight ahead, like a depth camera, not along each ray
    std::string target_id;         // ObjectTracker only: an object or trigger, see TargetOf(), or kNextObject
    float min_range = 0.0f;
    float max_range = 40.0f;       // m. Accelerometer: g
    float noise_std = 0.0f;        // m. Accelerometer: m/s2
    float dropout = 0.0f;
    SensorErrors errors;
    uint32_t update_hz = 50;
    uint32_t geomgroup_mask = (1u << kGeomGroupTerrain) | (1u << kGeomGroupObstacle);
    std::string symmetry_partner_id;
    int order = 0;
    bool hidden = false;            // see WithoutHidden() in core/scene_ops.h
};

// ---- Blueprint graph (independent of any editor library; see core/graph.h) ----
// While there is a robot the graph has exactly one RobotInput and one EngineOutput node.
enum class NodeType : uint8_t {
    RobotInput, RunningNorm, HistoryStack, Linear, LayerNorm, Dropout, GRU, LSTM,
    Activation, MathOp, Concat, Split, CustomCode, EngineOutput,
};
inline constexpr SavedName<NodeType> kNodeTypeNames[] = {
    {NodeType::RobotInput, "RobotInput"}, {NodeType::RunningNorm, "RunningNorm"}, {NodeType::HistoryStack, "HistoryStack"},
    {NodeType::Linear, "Linear"}, {NodeType::LayerNorm, "LayerNorm"}, {NodeType::Dropout, "Dropout"}, {NodeType::GRU, "GRU"},
    {NodeType::LSTM, "LSTM"}, {NodeType::Activation, "Activation"}, {NodeType::MathOp, "MathOp"}, {NodeType::Concat, "Concat"},
    {NodeType::Split, "Split"}, {NodeType::CustomCode, "CustomCode"}, {NodeType::EngineOutput, "EngineOutput"}};
constexpr std::span<const SavedName<NodeType>> NamesOf(NodeType) { return kNodeTypeNames; }
enum class PinKind : uint8_t { Input, Output };
inline constexpr SavedName<PinKind> kPinKindNames[] = {
    {PinKind::Input, "Input"}, {PinKind::Output, "Output"}};
constexpr std::span<const SavedName<PinKind>> NamesOf(PinKind) { return kPinKindNames; }

// What a node does, for those with a choice: the function of an activation, the operation, or how a layer's weights start.
enum class NodeOp : uint8_t { None, XavierUniform, KaimingNormal, Tanh, SiLU, ReLU, GELU, Sigmoid, Add, Multiply };
inline constexpr SavedName<NodeOp> kNodeOpNames[] = {
    {NodeOp::None, ""}, {NodeOp::XavierUniform, "xavier_uniform"}, {NodeOp::KaimingNormal, "kaiming_normal"},
    {NodeOp::Tanh, "Tanh"}, {NodeOp::SiLU, "SiLU"}, {NodeOp::ReLU, "ReLU"}, {NodeOp::GELU, "GELU"}, {NodeOp::Sigmoid, "Sigmoid"},
    {NodeOp::Add, "Add"}, {NodeOp::Multiply, "Multiply"}};
constexpr std::span<const SavedName<NodeOp>> NamesOf(NodeOp) { return kNodeOpNames; }

// The names of a node's values in GraphNode::params, and of the pins that every node of a type has.
namespace node_value {
inline constexpr const char* kOutputs = "out_features";
inline constexpr const char* kBias = "bias";
inline constexpr const char* kSteps = "k";
inline constexpr const char* kProbability = "p";
inline constexpr const char* kMemory = "hidden";
inline constexpr const char* kFirstPart = "first";
}  // namespace node_value
namespace pin_name {
inline constexpr const char* kIn = "in";
inline constexpr const char* kOut = "out";
inline constexpr const char* kFirst = "first";  // of a split
inline constexpr const char* kRest = "rest";
inline constexpr const char* kAll = "all";      // every signal of the robot
}  // namespace pin_name

struct GraphNode {
    int id = 0;
    NodeType type = NodeType::Linear;
    std::string title;                           // empty = the name of its type
    std::map<std::string, float> params;         // see node_value
    NodeOp op = NodeOp::None;                    // one of NodeSpec::ops
    std::array<float, 2> editor_pos = {0.0f, 0.0f};
    std::string code_body;
    bool is_custom_override = false;
};

struct GraphPin {
    int id = 0;
    int node_id = 0;
    std::string name;
    PinKind kind = PinKind::Input;
    std::string source_id;                       // RobotInput only: the entity this pin reads from,
    std::string feature;                         // and which of its signals: SignalSpec::saved. Sizes are never stored
    int split_parent_id = 0;
};

struct GraphLink {
    int id = 0;
    int start_pin_id = 0;
    int end_pin_id = 0;
};

struct GraphGroup {
    int id = 0;
    std::string label;
    std::array<float, 4> bounds = {0.0f, 0.0f, 300.0f, 200.0f};  // x, y, w, h
    std::array<float, 3> color = {0.231f, 0.557f, 0.918f};
    bool frozen = false;
};

struct BlueprintGraph {
    std::vector<GraphNode> nodes;
    std::vector<GraphPin> pins;
    std::vector<GraphLink> links;
    std::vector<GraphGroup> groups;
    int next_id = 1;
};

struct RewardSettings {
    float progress = 1.5f;
    bool progress_around = false;    // measured along the way around fixed objects instead of straight, see WayMap
    float goal_bonus = 100.0f;
    float alive = 0.0f;
    float time_penalty = 0.01f;
    float attitude_penalty = 0.0f;
    float effort_penalty = 0.0f;
    float smoothness_penalty = 0.02f;
    float clearance = 0.25f;
    float crash_penalty = 35.0f;
    float touch_penalty = 5.0f;      // per second, for every part that touches what costs it points
    float hard_landing = 0.0f;       // m/s into what it touches, from which on any touch is a crash. 0 = never
    float pace = 0.0f;               // per decision, for moving to the goal at pace_speed
    float pace_speed = 0.5f;         // m/s
    // For goals that objects have to reach.
    float reach = 0.0f;              // per metre that a tracker of the next object comes closer to it
    float lift = 0.0f;               // per metre that objects are lifted
    float object_bonus = 0.0f;       // for each object in its goal, taken back when it leaves
    bool custom_enabled = false;
    std::string custom_python;
};

enum class Algorithm : uint8_t { Ppo, Sac };
inline constexpr SavedName<Algorithm> kAlgorithmNames[] = {{Algorithm::Ppo, "PPO"}, {Algorithm::Sac, "SAC"}};
constexpr std::span<const SavedName<Algorithm>> NamesOf(Algorithm) { return kAlgorithmNames; }

// trainer/learner.py knows them by the same names.
enum class Optimizer : uint8_t { Adam, AdamW };
inline constexpr SavedName<Optimizer> kOptimizerNames[] = {{Optimizer::Adam, "Adam"}, {Optimizer::AdamW, "AdamW"}};
constexpr std::span<const SavedName<Optimizer>> NamesOf(Optimizer) { return kOptimizerNames; }

struct TrainerSettings {
    Algorithm algo = Algorithm::Ppo;
    Optimizer optimizer = Optimizer::Adam;
    uint32_t batch_size = 2048;
    uint32_t mini_batch = 64;
    uint32_t epochs = 4;
    float learning_rate = 3e-4f;
    float gamma = 0.99f;
    float gae_lambda = 0.95f;
    float clip_eps = 0.2f;
    float value_coef = 0.5f;
    float entropy_coef = 0.0f;
    uint32_t checkpoint_every = 20;  // updates
};

struct ProjectData {
    std::string name = "Untitled_Bot";
    std::string project_dir;
    ProjectOrigin made_from;
    bool pending_glb_import = false;

    uint32_t terrain_width = 128;
    uint32_t terrain_height = 128;
    float terrain_cell_size = 1.0f;
    std::vector<float> terrain_heights;  // row-major, rows along +Y
    LandscapeKind landscape = LandscapeKind::Flat;  // only for its colors

    SimulationSettings sim;
    std::vector<Container> containers;   // of the environment and of the robot
    std::vector<TriggerVolume> triggers;
    std::vector<Obstacle> obstacles;
    bool has_robot = false;
    std::string robot_name = kNewRobotName;
    bool robot_fixed = false;            // stands still at the middle of its spawn point, like an arm bolted to the floor
    Transform robot_pose;                // where it is built; episodes start at the spawn point. Scale is unused
    std::vector<RobotPart> parts;
    std::vector<EngineMount> engines;
    std::vector<SensorMount> sensors;
    BlueprintGraph blueprint;
    RewardSettings rewards;
    TrainerSettings trainer;

    std::string RigSummaryLabel() const {
        const auto count = [](size_t n, const char* noun) {
            return std::to_string(n) + " " + noun + (n == 1 ? "" : "s");
        };
        return (has_robot ? count(parts.size(), "Part") : std::string("No Robot")) + " • " +
               count(engines.size(), "Engine") + " • " + count(sensors.size(), "Sensor");
    }
};

}  // namespace boron::core
