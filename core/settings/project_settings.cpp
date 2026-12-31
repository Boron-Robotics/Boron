#include "core/components/trigger_kinds.h"
#include "core/settings/lists.h"

#include "core/settings/setting_names.h"
#include "core/training_check.h"
#include "core/units.h"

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
    return {{.name = setting::kGravity, .value = &s.gravity[2], .limits = {.min = -100, .max = 0, .slider_min = -25, .unit = unit::kAcceleration}},
            {.name = setting::kWindMs, .value = &s.base_wind, .limits = {.min = -kNoEnd, .max = kNoEnd, .step = 0.1f, .decimals = 1}},
            {.name = setting::kGusts, .value = &s.wind_gust_amplitude, .limits = {.max = 60, .slider_max = 15, .unit = unit::kMetresPerSecond}},
            {.name = setting::kWindChange, .value = &s.wind_change, .limits = {.max = 60, .slider_max = 15, .unit = unit::kMetresPerSecond}},
            {.name = setting::kCalmNearGround, .value = &s.calm_near_ground},
            {.name = setting::kTemperature, .value = &s.ambient_temp_celsius, .limits = {.min = -100, .max = 100, .slider_min = -15, .slider_max = 45, .unit = unit::kCelsius}},
            {.name = setting::kSunlight, .value = &s.sunlight, .limits = {.max = 150, .slider_max = 120, .unit = unit::kKilolux}}};
}

std::vector<Setting> ComputeSettings(SimulationSettings& s) {
    const double cores = std::max(1u, std::thread::hardware_concurrency());
    // Each of the two rates limits the other, so typing one never changes the other.
    return {{.name = setting::kInstances, .value = &s.parallel_instances, .limits = {.min = 1, .max = kMaxRobots, .slider_min = 1, .slider_max = std::min<double>(kMaxRobots, cores * 4)}},
            {.name = setting::kKeepSmooth, .value = &s.ui_friendly_priority},
            {.name = setting::kPhysicsRate, .value = &s.physics_hz, .limits = {.min = std::max(50.0, static_cast<double>(s.brain_hz)), .max = 10000, .unit = unit::kHertz}},
            {.name = setting::kBrainRate, .value = &s.brain_hz, .limits = {.min = 1, .max = static_cast<double>(s.physics_hz), .unit = unit::kHertz}},
            {.name = setting::kMaxEpisode, .value = &s.max_episode_sec, .limits = {.min = 1, .max = 3600, .unit = unit::kSeconds}}};
}

std::vector<Setting> TrainerSettingsList(TrainerSettings& t) {
    return {{.name = setting::kAlgorithm, .value = NameChoice(t.algo)},
            {.name = setting::kOptimizer, .value = NameChoice(t.optimizer)},
            {.name = setting::kBatchSize, .value = &t.batch_size, .limits = {.min = std::max(32.0, static_cast<double>(t.mini_batch)), .max = 1000000}},
            {.name = setting::kMiniBatch, .value = &t.mini_batch, .limits = {.min = 16, .max = static_cast<double>(t.batch_size)}},
            {.name = setting::kEpochs, .value = &t.epochs, .limits = {.min = 1, .max = 100, .slider_min = 1, .slider_max = 10}},
            {.name = setting::kLearnRate, .value = &t.learning_rate, .limits = {.min = 1e-7, .max = 1, .scientific = true}},
            {.name = setting::kGamma, .value = &t.gamma, .limits = {.max = 0.9999, .slider_min = 0.8, .slider_max = 0.999}},
            {.name = setting::kEntropy, .value = &t.entropy_coef, .limits = {.max = 1, .scientific = true}}};
}

std::vector<Setting> RewardSettingsList(const ProjectData& p, RewardSettings& r) {
    std::vector<Setting> out = {
        {.name = setting::kProgress, .value = &r.progress, .limits = {.max = 500, .slider_max = 5}},
        {.name = setting::kProgressAround, .value = &r.progress_around},
        {.name = setting::kGoalBonus, .value = &r.goal_bonus, .limits = {.max = 20000, .slider_max = 200}}};
    const auto add = [&](Setting s) { out.push_back(std::move(s)); };
    if (HasObjectGoal(p)) {
        add({.name = setting::kReach, .value = &r.reach, .limits = {.max = 500, .slider_max = 20}});
        add({.name = setting::kLift, .value = &r.lift, .limits = {.max = 500, .slider_max = 50}});
        add({.name = setting::kObjectBonus, .value = &r.object_bonus, .limits = {.max = 20000, .slider_max = 200}});
    }
    add({.name = setting::kPace, .value = &r.pace, .limits = {.max = 100, .slider_max = 1}});
    if (r.pace > 0) add({.name = setting::kPaceSpeed, .value = &r.pace_speed, .limits = {.min = 0.01, .max = 100, .slider_min = 0.01, .slider_max = 5, .unit = unit::kMetresPerSecond}});
    add({.name = setting::kAlive, .value = &r.alive, .limits = {.max = 100, .slider_max = 1}});
    add({.name = setting::kCrash, .value = &r.crash_penalty, .limits = {.max = 10000, .slider_max = 100}});
    add({.name = setting::kClearance, .value = &r.clearance, .limits = {.max = 100, .slider_max = 1}});
    add({.name = setting::kAttitude, .value = &r.attitude_penalty, .limits = {.max = 100, .slider_max = 1}});
    add({.name = setting::kEffort, .value = &r.effort_penalty, .limits = {.max = 20, .slider_max = 0.2}});
    add({.name = setting::kSmoothness, .value = &r.smoothness_penalty, .limits = {.max = 20, .slider_max = 0.2}});
    add({.name = setting::kTime, .value = &r.time_penalty, .limits = {.max = 10, .slider_max = 0.1}});
    add({.name = setting::kTouch, .value = &r.touch_penalty, .limits = {.max = 1000, .slider_max = 20}});
    add({.name = setting::kHardLanding, .value = &r.hard_landing, .limits = {.max = 100, .slider_max = 10, .unit = unit::kMetresPerSecond}});
    return out;
}

}  // namespace boron::core
