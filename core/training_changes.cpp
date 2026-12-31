#include "core/training_changes.h"

#include "core/graph.h"
#include "core/project_layout.h"
#include "core/scene_json.h"
#include "core/scene_ops.h"
#include "core/settings/setting_names.h"
#include "core/text.h"
#include "core/torch_code.h"
#include "core/touch_rules.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <string_view>

namespace boron::core {
namespace {

using nlohmann::json;
namespace layout = project_layout;

// Nothing in here changes how a robot moves or learns.
const std::set<std::string_view> kUnnoticed = {
    "id", "name", "order", "symmetry_partner_id", "glb_relpath", "glb_node", "mesh_centered", "ui_friendly_priority", "file",
    "touch_ground", "touch_objects", "safe_power"};

// As the panels call them. Every other key reads well once its underscores are gone.
const std::map<std::string_view, std::string_view> kLabels = {
    {"pos", "field.position"}, {"rot_deg", "field.rotation"}, {"parent_id", "field.place"}, {"part_id", "field.place"},
    {"proxy_center", "field.shape_center"}, {"roll", setting::kRolls}, {"roll_friction", setting::kBearingFriction}, {"aero", "card.aero"},
    {"air_drag", setting::kAirDrag}, {"yaw_jitter_deg", setting::kYawJitter}, {"initial_speed", setting::kStartSpeed}, {"fall_speed", setting::kFallSpeed},
    {"tilt_jitter_deg", setting::kTiltJitter}, {"for_objects", setting::kGoalFor}, {"max_tilt_deg", setting::kMaxTilt}, {"hold_sec", setting::kHold}, {"start_jitter", "field.start_jitter"},
    {"lag_alpha", setting::kResponseLag}, {"range_min", setting::kLowestAngle}, {"range_max", setting::kHighestAngle}, {"power_min", setting::kMinPower}, {"power_max", setting::kMaxPower}, {"max_speed", setting::kMaxSpeed}, {"in_network", setting::kInNetwork}, {"to_position", setting::kBrainSets}, {"follows_id", setting::kFollows}, {"follow_share", setting::kFollowShare},
    {"num_rays", setting::kRays}, {"rows", setting::kRows}, {"fov_up_deg", setting::kFieldOfViewUp}, {"straight_ahead", setting::kStraightAhead}, {"target_id", setting::kFollows}, {"fov_deg", setting::kFieldOfView}, {"min_range", setting::kBlindZone}, {"noise_std", setting::kNoiseStd},
    {"update_hz", setting::kUpdateRate}, {"geomgroup", "field.group"}, {"geomgroup_mask", "field.sees"},
    {"parallel_instances", setting::kInstances}, {"physics_hz", setting::kPhysicsRate}, {"brain_hz", setting::kBrainRate},
    {"max_episode_sec", setting::kMaxEpisode}, {"base_wind", "field.wind"}, {"wind_gust_amplitude", setting::kGusts}, {"wind_change", setting::kWindChange}, {"calm_near_ground", setting::kCalmNearGround},
    {"ambient_temp_celsius", setting::kTemperature}, {"sunlight", setting::kSunlight}, {"finish", setting::kFinish},
    {"beam_deg", setting::kBeam}, {"noise_growth", setting::kNoiseGrowth}, {"fixed_error", setting::kFixedError}, {"step", setting::kStep}, {"delay_ms", setting::kDelay},
    {"sun_limit", setting::kSunLimit}, {"spins", setting::kSpins}, {"needs_echo", setting::kNeedsEcho}, {"speed_limit", setting::kSpeedLimit}, {"speed_noise", setting::kSpeedNoise},
    {"ghosts", setting::kGhosts}, {"lost_edges", setting::kLostEdges}, {"can_be_blocked", setting::kCanBeBlocked}, {"direction_noise", setting::kDirectionNoise},
    {"width", "field.terrain_width"}, {"height", "field.terrain_height"},
    {"cell_size", "field.terrain_cell"}, {"crash_penalty", setting::kCrash}, {"attitude_penalty", setting::kAttitude},
    {"effort_penalty", setting::kEffort}, {"smoothness_penalty", setting::kSmoothness}, {"time_penalty", setting::kTime},
    {"touch_penalty", setting::kTouch}, {"hard_landing", setting::kHardLanding}, {"pace", setting::kPace}, {"pace_speed", setting::kPaceSpeed},
    {"reach", setting::kReach}, {"lift", setting::kLift}, {"object_bonus", setting::kObjectBonus}, {"custom_enabled", "field.custom_reward"}, {"custom_python", "field.custom_script"},
    {"algo", setting::kAlgorithm}, {"mini_batch", setting::kMiniBatch}, {"learning_rate", setting::kLearnRate},
    {"entropy_coef", setting::kEntropy}, {"gae_lambda", "setting.gae_lambda"}, {"clip_eps", "setting.clip"},
    {"value_coef", "setting.value_weight"}, {"checkpoint_every", "setting.checkpoint_every"}, {"mass", setting::kMass},
    {"grip", setting::kGrip}, {"shape", setting::kShape}, {"kind", setting::kKind}, {"scale", setting::kScale}, {"axis", "field.axis"},
    {"damping", setting::kDamping}, {"friction", setting::kFriction}, {"max_force", setting::kMaxForce}, {"max_range", setting::kMaxRange},
    {"dropout", setting::kDropout}, {"area", setting::kArea}, {"gravity", setting::kGravity}, {"progress", setting::kProgress}, {"progress_around", setting::kProgressAround},
    {"goal_bonus", setting::kGoalBonus}, {"alive", setting::kAlive}, {"clearance", setting::kClearance},
    {"optimizer", setting::kOptimizer}, {"batch_size", setting::kBatchSize}, {"epochs", setting::kEpochs}, {"gamma", setting::kGamma}};

std::string LabelOf(std::string_view key) {
    if (const auto it = kLabels.find(key); it != kLabels.end()) return Word(it->second);
    std::string out(key);
    bool first = true;
    for (char& c : out) {
        if (c == '_') c = ' ';
        else if (first) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        first = c == ' ';
    }
    return out;
}

// Empty for values that are too long to read in a list.
std::string ValueText(const json& v) {
    if (v.is_boolean()) return Say(v.get<bool>() ? "change.on" : "change.off");
    if (v.is_string()) return v.get_ref<const std::string&>().size() <= 20 ? v.get<std::string>() : "";
    if (!v.is_number()) return {};
    char text[32];
    std::snprintf(text, sizeof(text), "%.5g", v.get<double>());
    return text;
}

// The fields that differ, "Mass from 1 to 2" or only "Position".
void Fields(const json& a, const json& b, std::vector<std::string>& out) {
    for (const auto& [key, now] : b.items()) {
        const auto before = a.find(key);
        if (kUnnoticed.contains(key) || before == a.end() || *before == now) continue;
        if (key == "transform" || key == "errors") {
            Fields(*before, now, out);
            continue;
        }
        std::string text = LabelOf(key);
        if (b.value("kind", json()) == SpecOf(EngineKind::Piston).saved && (key == "range_min" || key == "range_max")) text = Word(key == "range_min" ? setting::kShortest : setting::kLongest);
        const std::string from = ValueText(*before), to = ValueText(now);
        if (!key.ends_with("_id") && !from.empty() && !to.empty() && from != to) text = Say("change.from_to", {{"setting", text}, {"from", from}, {"to", to}});
        out.push_back(std::move(text));
    }
}

class Differences {
public:
    Differences(const ProjectData& a, const ProjectData& b) : a_(ProjectToJson(a)), b_(ProjectToJson(b)) {}

    void Settings(ChangeKind kind, const char* section, const std::vector<const char*>& keys = {}) {
        json a = a_.at(section), b = b_.at(section);
        if (!keys.empty()) {
            const auto only = [&](const json& all) {
                json some = json::object();
                for (const char* key : keys) some[key] = all.at(key);
                return some;
            };
            a = only(a);
            b = only(b);
        }
        std::vector<std::string> fields;
        Fields(a, b, fields);
        for (auto& f : fields) out.push_back({kind, std::move(f)});
    }

    void Entities(ChangeKind kind, const char* section, const char* list) {
        const json &a = a_.at(section).at(list), &b = b_.at(section).at(list);
        std::map<std::string, const json*> before;
        for (const auto& e : a) before[e.at("id").get<std::string>()] = &e;
        for (const auto& e : b) {
            const auto name = e.at("name").get<std::string>();
            const auto old = before.find(e.at("id").get<std::string>());
            if (old == before.end()) {
                out.push_back({kind, Say(hidden_before(e.at("id").get<std::string>()) ? "change.shown_again" : "change.added", {{"name", name}})});
                continue;
            }
            std::vector<std::string> fields;
            Fields(*old->second, e, fields);
            before.erase(old);
            if (!fields.empty()) out.push_back({kind, Say("change.of", {{"name", name}, {"changes", ListText(fields, 3)}})});
        }
        for (const auto& e : a) {
            const auto id = e.at("id").get<std::string>();
            if (before.contains(id)) out.push_back({kind, Say(hidden_now(id) ? "change.hidden" : "change.removed", {{"name", e.at("name").get<std::string>()}})});
        }
    }

    std::vector<ProjectChange> out;
    std::function<bool(const std::string&)> hidden_before, hidden_now;  // both sides are without hidden things

private:
    json a_, b_;
};

// By what counts in the end, so Automatic and the same choice by hand are equal.
void TouchChanges(const ProjectData& a, const ProjectData& b, std::vector<ProjectChange>& out) {
    const auto before = TouchRulesOf(a), now = TouchRulesOf(b);
    const auto text = [](TouchRule r) { return Say(r == TouchRule::Allowed ? "touch_rule.allowed" : r == TouchRule::LosePoints ? "touch_rule.lose_points" : "touch_rule.crash"); };
    for (size_t i = 0; i < b.parts.size(); ++i) {
        const auto* old = FindPart(a, b.parts[i].id);
        if (!old) continue;
        const TouchRules& was = before[static_cast<size_t>(old - a.parts.data())];
        const std::string& name = b.parts[i].name;
        if (was.ground != now[i].ground) {
            out.push_back({ChangeKind::Rewards, Say("change.touch_ground", {{"name", name}, {"from", text(was.ground)}, {"to", text(now[i].ground)}})});
        }
        if (was.objects != now[i].objects) {
            out.push_back({ChangeKind::Rewards, Say("change.touch_objects", {{"name", name}, {"from", text(was.objects)}, {"to", text(now[i].objects)}})});
        }
    }
}

// Reading a file repairs and limits values, so both sides have to go through it.
ProjectData AsRead(const ProjectData& p) {
    ProjectData out;
    std::string error;
    if (!ProjectFromJson(ProjectToJson(p), out, error)) return p;
    return out;
}

// The network without the names in it, which the user may change.
std::string NamelessCode(ProjectData p, std::string& out_error) {
    p.name.clear();
    for (auto& part : p.parts) part.name = part.id;
    for (auto& e : p.engines) e.name = e.id;
    for (auto& s : p.sensors) s.name = s.id;
    for (auto& n : p.blueprint.nodes) n.title.clear();
    const auto net = WriteTorchCode(p, out_error);
    return net ? net->code : std::string();
}

std::string SignalName(const ProjectData& p, const Signal& s) {
    const auto ref = FindEntity(p, s.source_id);
    if (!ref || ref->kind == EntityKind::Robot) return s.label;
    return ref->kind == EntityKind::Sensor ? EntityName(p, *ref) : EntityName(p, *ref) + " " + s.label;
}

size_t ValuesOf(const Signal& s) {
    size_t n = 1;
    for (const int d : s.shape) n *= static_cast<size_t>(std::max(0, d));
    return n;
}

}  // namespace

std::vector<std::string_view> NamedValues() {
    std::vector<std::string_view> out(kUnnoticed.begin(), kUnnoticed.end());
    for (const auto& [name, label] : kLabels) out.push_back(name);
    return out;
}

std::string ListText(std::span<const std::string> items, size_t most) {
    // "and 1 more" would take the place of the one it hides.
    const size_t shown = items.size() <= most + 1 ? items.size() : most;
    std::string out;
    for (size_t i = 0; i < shown; ++i) out += (i ? Say("list.between") : std::string()) + items[i];
    if (shown < items.size()) out = Say("list.more", {{"items", out}, {"count", items.size() - shown}});
    return out;
}

std::vector<ProjectChange> ChangesSince(const ProjectData& all_trained, const ProjectData& all_now) {
    const ActiveScene active_trained(all_trained), active_now(all_now);
    const ProjectData &trained = *active_trained, &now = *active_now;
    Differences d(AsRead(trained), AsRead(now));
    d.hidden_before = [&](const std::string& id) { return IsHidden(all_trained, id); };
    d.hidden_now = [&](const std::string& id) { return IsHidden(all_now, id); };
    for (const char* list : {layout::kParts, layout::kEngines, layout::kSensors, layout::kContainers}) d.Entities(ChangeKind::Robot, layout::kRobot, list);
    // Where it stands does not matter, episodes start at the spawn point.
    if (trained.robot_pose.rot_deg != now.robot_pose.rot_deg) d.out.push_back({ChangeKind::Robot, Say("change.robot_rotation")});
    if (trained.robot_fixed != now.robot_fixed) d.out.push_back({ChangeKind::Robot, Say(now.robot_fixed ? "change.robot_fixed" : "change.robot_free")});
    d.Settings(ChangeKind::Rewards, layout::kRewards);
    TouchChanges(trained, now, d.out);
    for (const char* list : {layout::kTriggers, layout::kObstacles, layout::kContainers}) d.Entities(ChangeKind::Scene, layout::kEnvironment, list);
    if (trained.terrain_width != now.terrain_width || trained.terrain_height != now.terrain_height ||
        trained.terrain_cell_size != now.terrain_cell_size || trained.terrain_heights != now.terrain_heights) d.out.push_back({ChangeKind::Scene, Say("entity.terrain")});
    d.Settings(ChangeKind::Scene, layout::kEnvironment, layout::NamesIn(layout::kWeatherFields));
    d.Settings(ChangeKind::Scene, layout::kSimulation, layout::NamesIn(layout::kTimeFields));
    d.Settings(ChangeKind::Learning, layout::kSimulation, layout::NamesIn(layout::kSpeedFields));
    d.Settings(ChangeKind::Learning, layout::kTrainer);
    return std::move(d.out);
}

bool SameRules(std::span<const ProjectChange> changes) {
    return std::all_of(changes.begin(), changes.end(), [](const ProjectChange& c) { return c.kind == ChangeKind::Learning; });
}

std::string NetworkMisfit(const ProjectData& all_trained, const ProjectData& all_now) {
    const ActiveScene active_trained(all_trained), active_now(all_now);
    const ProjectData &trained = *active_trained, &now = *active_now;
    std::vector<std::string> why;
    const auto engines_before = NetworkEngines(trained), engines_now = NetworkEngines(now);
    // A new engine may get the id of a deleted one.
    const auto has_engine = [](const auto& all, const EngineMount& like) { return std::any_of(all.begin(), all.end(), [&](const auto* e) { return e->id == like.id && e->kind == like.kind; }); };
    for (const auto* e : engines_now) if (!has_engine(engines_before, *e)) why.push_back(Say("brain.misfit.cannot_control", {{"engine", e->name}}));
    for (const auto* e : engines_before) if (!has_engine(engines_now, *e)) why.push_back(Say("brain.misfit.still_controls", {{"engine", e->name}}));

    const auto signals_before = ChosenSignals(trained), signals_now = ChosenSignals(now);
    const auto find = [](const std::vector<Signal>& all, const Signal& s) {
        return std::find_if(all.begin(), all.end(), [&](const Signal& o) { return o.source_id == s.source_id && o.kind == s.kind; });
    };
    for (const auto& s : signals_now) {
        const auto old = find(signals_before, s);
        if (old == signals_before.end()) why.push_back(Say("brain.misfit.cannot_read", {{"signal", SignalName(now, s)}}));
        else if (ValuesOf(*old) != ValuesOf(s)) {
            why.push_back(Say("brain.misfit.wrong_size", {{"count", ValuesOf(*old)}, {"signal", SignalName(now, s)}, {"now", ValuesOf(s)}}));
        }
    }
    for (const auto& s : signals_before) if (find(signals_now, s) == signals_now.end()) why.push_back(Say("brain.misfit.still_reads", {{"signal", SignalName(trained, s)}}));
    if (!why.empty()) return Say("brain.old_does_not_fit", {{"reasons", ListText(why, 3)}});

    std::string error;
    const std::string code = NamelessCode(now, error);
    if (code.empty()) return error + (error.ends_with('.') ? "" : ".");
    if (code != NamelessCode(trained, error)) return Say("brain.old_does_not_fit", {{"reasons", Say("brain.misfit.layers")}});
    return {};
}

}  // namespace boron::core
