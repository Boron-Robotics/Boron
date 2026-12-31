#include "core/components/trigger_kinds.h"

#include "core/scene_ops.h"

#include "core/settings/setting_names.h"
#include "core/text.h"
#include "core/units.h"

#include <algorithm>

namespace boron::core {

namespace {

std::vector<Setting> SpawnSettings(TriggerVolume& t) {
    return {{.name = setting::kYawJitter, .value = &t.yaw_jitter_deg, .limits = {.max = 180, .slider_max = 180, .unit = unit::kDegrees}},
            {.name = setting::kStartSpeed, .value = &t.initial_speed, .limits = {.max = 500, .unit = unit::kMetresPerSecond}},
            {.name = setting::kFallSpeed, .value = &t.fall_speed, .limits = {.max = 500, .unit = unit::kMetresPerSecond}},
            {.name = setting::kTiltJitter, .value = &t.tilt_jitter_deg, .limits = {.max = 180, .slider_max = 90, .unit = unit::kDegrees}}};
}

std::vector<Setting> GoalSettings(TriggerVolume& t) {
    std::vector<Setting> out = {
        {.name = setting::kGoalFor, .value = Choice{{Word("entity.robot"), Word("goal.objects")}, t.for_objects, [&t](int who) { t.for_objects = who == 1; }}},
        {.name = setting::kMaxSpeed, .value = &t.max_speed, .limits = {.max = 500, .unit = unit::kMetresPerSecond}}};
    if (!t.for_objects) out.push_back({.name = setting::kMaxTilt, .value = &t.max_tilt_deg, .limits = {.max = 180, .slider_max = 90, .unit = unit::kDegrees}});
    out.push_back({.name = setting::kHold, .value = &t.hold_sec, .limits = {.max = 60, .unit = unit::kSeconds}});
    return out;
}

constexpr TriggerSpec kSpawn = {.kind = TriggerKind::SpawnPoint, .saved = "SpawnPoint", .new_name = "Spawn_Point", .name = "trigger.spawn", .half_extents = {1, 1, 1}, .settings = SpawnSettings};
constexpr TriggerSpec kGoal = {.kind = TriggerKind::GoalZone, .saved = "GoalZone", .new_name = "Goal_Zone", .name = "trigger.goal", .half_extents = {2, 2, 2}, .settings = GoalSettings};
constexpr TriggerSpec kKill = {.kind = TriggerKind::KillZone, .saved = "KillZone", .new_name = "Kill_Zone", .name = "trigger.kill", .half_extents = {2, 2, 2}};

constexpr const TriggerSpec* kAll[] = {&kSpawn, &kGoal, &kKill};

}  // namespace

const TriggerSpec& SpecOf(TriggerKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const TriggerSpec* const> AllTriggerSpecs() { return kAll; }

bool HasTrigger(const ProjectData& p, TriggerKind kind) {
    return std::any_of(p.triggers.begin(), p.triggers.end(), [&](const auto& t) { return t.kind == kind; });
}

bool HasVisibleTrigger(const ProjectData& p, TriggerKind kind) {
    return std::any_of(p.triggers.begin(), p.triggers.end(), [&](const auto& t) { return t.kind == kind && !IsHidden(p, t.id); });
}

bool HasObjectGoal(const ProjectData& p) {
    return std::any_of(p.triggers.begin(), p.triggers.end(), [](const auto& t) { return t.kind == TriggerKind::GoalZone && t.for_objects; });
}

}  // namespace boron::core
