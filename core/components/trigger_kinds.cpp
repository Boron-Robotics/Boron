#include "core/components/trigger_kinds.h"

#include <algorithm>

namespace boron::core {

namespace {

constexpr TriggerSpec kSpawn = {.kind = TriggerKind::SpawnPoint, .saved = "SpawnPoint", .new_name = "Spawn_Point", .name = "trigger.spawn", .half_extents = {1, 1, 1}};
constexpr TriggerSpec kGoal = {.kind = TriggerKind::GoalZone, .saved = "GoalZone", .new_name = "Goal_Zone", .name = "trigger.goal", .half_extents = {2, 2, 2}};
constexpr TriggerSpec kKill = {.kind = TriggerKind::KillZone, .saved = "KillZone", .new_name = "Kill_Zone", .name = "trigger.kill", .half_extents = {2, 2, 2}};

constexpr const TriggerSpec* kAll[] = {&kSpawn, &kGoal, &kKill};

}  // namespace

const TriggerSpec& SpecOf(TriggerKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const TriggerSpec* const> AllTriggerSpecs() { return kAll; }

bool HasTrigger(const ProjectData& p, TriggerKind kind) {
    return std::any_of(p.triggers.begin(), p.triggers.end(), [&](const auto& t) { return t.kind == kind; });
}

}  // namespace boron::core
