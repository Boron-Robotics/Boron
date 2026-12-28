#include "studio/components/trigger_looks.h"

#include "core/text.h"

#include <algorithm>
#include <array>

namespace boron::studio {

namespace {

using namespace ui;
using core::Say;
using core::TriggerKind;
using core::Word;

bool SpawnRows(const core::ProjectData& p, core::TriggerVolume& t) {
    bool c = PropertyNumber("yaw", Word("field.yaw_jitter"), &t.yaw_jitter_deg, {.max = 180, .slider_max = 180, .unit = "deg"});
    c |= PropertyNumber("spd", Word("field.start_speed"), &t.initial_speed, {.max = 500, .unit = "m/s"});
    c |= PropertyNumber("fall", Word("field.fall_speed"), &t.fall_speed, {.max = 500, .unit = "m/s"});
    c |= PropertyNumber("lean", Word("field.tilt_jitter"), &t.tilt_jitter_deg, {.max = 180, .slider_max = 90, .unit = "deg"});
    const auto spawns = std::count_if(p.triggers.begin(), p.triggers.end(), [](const auto& o) { return o.kind == TriggerKind::SpawnPoint; });
    if (spawns > 1) Paragraph(TextVariant::Label, TextTone::Disabled, Say("inspector.several_spawns", {{"count", spawns}}));
    return c;
}

bool GoalRows(const core::ProjectData&, core::TriggerVolume& t) {
    bool c = false;
    int who = t.for_objects;
    if (PropertySelect("who", Word("field.goal_for"), &who, std::array{Word("entity.robot"), Word("goal.objects")}, 130)) t.for_objects = who == 1, c = true;
    c |= PropertyNumber("gspd", Word("field.max_speed"), &t.max_speed, {.max = 500, .unit = "m/s"});
    if (!t.for_objects) c |= PropertyNumber("gtilt", Word("field.max_tilt"), &t.max_tilt_deg, {.max = 180, .slider_max = 90, .unit = "deg"});
    c |= PropertyNumber("ghold", Word("field.hold"), &t.hold_sec, {.max = 60, .unit = "s"});
    Paragraph(TextVariant::Label, TextTone::Disabled, t.for_objects ? Word("inspector.goal_objects") : Word("inspector.goal_robot"));
    return c;
}

constexpr TriggerLook kSpawn = {.kind = TriggerKind::SpawnPoint, .icon = AssetIcon::Spawn, .asset = "Spawn_Point_A", .color = tokens::NodeInputsPin, .rows = SpawnRows};
constexpr TriggerLook kGoal = {.kind = TriggerKind::GoalZone, .icon = AssetIcon::Goal, .asset = "Goal_Zone_B", .color = tokens::Success, .rows = GoalRows};
constexpr TriggerLook kKill = {.kind = TriggerKind::KillZone, .icon = AssetIcon::Kill, .asset = "Kill_Zone", .color = tokens::Danger, .rows = nullptr};

constexpr const TriggerLook* kAll[] = {&kSpawn, &kGoal, &kKill};

}  // namespace

const TriggerLook& LookOf(TriggerKind kind) { return *kAll[static_cast<size_t>(kind)]; }
std::span<const TriggerLook* const> AllTriggerLooks() { return kAll; }

}  // namespace boron::studio
