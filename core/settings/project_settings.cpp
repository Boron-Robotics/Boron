#include "core/components/trigger_kinds.h"
#include "core/settings/lists.h"

#include "core/training_check.h"

#include <algorithm>
#include <limits>
#include <thread>

namespace boron::core {
namespace {

// Of an enum with a list of names, see core/saved_names.h.
template <typename Kind>
Choice NameChoice(Kind& value) {
    Choice out{.set = [&value](int i) { value = NamesOf(value)[static_cast<size_t>(i)].kind; }};
    for (const auto& n : NamesOf(value)) {
        if (n.kind == value) out.now = static_cast<int>(out.names.size());
        out.names.push_back(n.name);
    }
    return out;
}

}  // namespace

std::vector<Setting> EnvironmentSettings(SimulationSettings& s) {
    constexpr double kNoEnd = std::numeric_limits<double>::infinity();
    return {{.name = "field.gravity", .value = &s.gravity[2], .limits = {.min = -100, .max = 0, .slider_min = -25, .unit = "m/s2"}},
            {.name = "field.wind_ms", .value = &s.base_wind, .limits = {.min = -kNoEnd, .max = kNoEnd, .step = 0.1f, .decimals = 1}},
            {.name = "field.gusts", .value = &s.wind_gust_amplitude, .limits = {.max = 60, .slider_max = 15, .unit = "m/s"}},
            {.name = "field.wind_change", .value = &s.wind_change, .limits = {.max = 60, .slider_max = 15, .unit = "m/s"}},
            {.name = "field.calm_near_ground", .value = &s.calm_near_ground},
            {.name = "field.temperature", .value = &s.ambient_temp_celsius, .limits = {.min = -100, .max = 100, .slider_min = -15, .slider_max = 45, .unit = "C"}},
            {.name = "field.sunlight", .value = &s.sunlight, .limits = {.max = 150, .slider_max = 120, .unit = "klux"}}};
}

std::vector<Setting> ComputeSettings(SimulationSettings& s) {
    const double cores = std::max(1u, std::thread::hardware_concurrency());
    // Each of the two rates limits the other, so typing one never changes the other.
    return {{.name = "setting.instances", .value = &s.parallel_instances, .limits = {.min = 1, .max = kMaxRobots, .slider_min = 1, .slider_max = std::min<double>(kMaxRobots, cores * 4)}},
            {.name = "setting.keep_smooth", .value = &s.ui_friendly_priority},
            {.name = "setting.physics_rate", .value = &s.physics_hz, .limits = {.min = std::max(50.0, static_cast<double>(s.brain_hz)), .max = 10000, .unit = "Hz"}},
            {.name = "setting.brain_rate", .value = &s.brain_hz, .limits = {.min = 1, .max = static_cast<double>(s.physics_hz), .unit = "Hz"}},
            {.name = "setting.max_episode", .value = &s.max_episode_sec, .limits = {.min = 1, .max = 3600, .unit = "s"}}};
}

std::vector<Setting> TrainerSettingsList(TrainerSettings& t) {
    return {{.name = "setting.algorithm", .value = NameChoice(t.algo)},
            {.name = "setting.optimizer", .value = NameChoice(t.optimizer)},
            {.name = "setting.batch_size", .value = &t.batch_size, .limits = {.min = std::max(32.0, static_cast<double>(t.mini_batch)), .max = 1000000}},
            {.name = "setting.mini_batch", .value = &t.mini_batch, .limits = {.min = 16, .max = static_cast<double>(t.batch_size)}},
            {.name = "setting.epochs", .value = &t.epochs, .limits = {.min = 1, .max = 100, .slider_min = 1, .slider_max = 10}},
            {.name = "setting.learn_rate", .value = &t.learning_rate, .limits = {.min = 1e-7, .max = 1, .scientific = true}},
            {.name = "setting.gamma", .value = &t.gamma, .limits = {.max = 0.9999, .slider_min = 0.8, .slider_max = 0.999}},
            {.name = "setting.entropy", .value = &t.entropy_coef, .limits = {.max = 1, .scientific = true}}};
}

std::vector<Setting> RewardSettingsList(const ProjectData& p, RewardSettings& r) {
    std::vector<Setting> out = {
        {.name = "setting.progress", .value = &r.progress, .limits = {.max = 500, .slider_max = 5}},
        {.name = "setting.progress_around", .value = &r.progress_around},
        {.name = "setting.goal_bonus", .value = &r.goal_bonus, .limits = {.max = 20000, .slider_max = 200}}};
    const auto add = [&](Setting s) { out.push_back(std::move(s)); };
    if (HasObjectGoal(p)) {
        add({.name = "setting.reach", .value = &r.reach, .limits = {.max = 500, .slider_max = 20}});
        add({.name = "setting.lift", .value = &r.lift, .limits = {.max = 500, .slider_max = 50}});
        add({.name = "setting.object_bonus", .value = &r.object_bonus, .limits = {.max = 20000, .slider_max = 200}});
    }
    add({.name = "setting.pace", .value = &r.pace, .limits = {.max = 100, .slider_max = 1}});
    if (r.pace > 0) add({.name = "setting.pace_speed", .value = &r.pace_speed, .limits = {.min = 0.01, .max = 100, .slider_min = 0.01, .slider_max = 5, .unit = "m/s"}});
    add({.name = "setting.alive", .value = &r.alive, .limits = {.max = 100, .slider_max = 1}});
    add({.name = "setting.crash", .value = &r.crash_penalty, .limits = {.max = 10000, .slider_max = 100}});
    add({.name = "setting.clearance", .value = &r.clearance, .limits = {.max = 100, .slider_max = 1}});
    add({.name = "setting.attitude", .value = &r.attitude_penalty, .limits = {.max = 100, .slider_max = 1}});
    add({.name = "setting.effort", .value = &r.effort_penalty, .limits = {.max = 20, .slider_max = 0.2}});
    add({.name = "setting.smoothness", .value = &r.smoothness_penalty, .limits = {.max = 20, .slider_max = 0.2}});
    add({.name = "setting.time", .value = &r.time_penalty, .limits = {.max = 10, .slider_max = 0.1}});
    add({.name = "setting.touch", .value = &r.touch_penalty, .limits = {.max = 1000, .slider_max = 20}});
    add({.name = "setting.hard_landing", .value = &r.hard_landing, .limits = {.max = 100, .slider_max = 10, .unit = "m/s"}});
    return out;
}

}  // namespace boron::core
