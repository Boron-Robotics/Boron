#include "studio/components/trigger_looks.h"

#include "core/settings/setting_names.h"
#include "core/text.h"

#include <algorithm>

namespace boron::studio {

namespace {

using namespace ui;
using core::Say;
using core::TriggerKind;
using core::Word;

bool SpawnRows(const core::ProjectData& p, SettingRows& rows, const core::TriggerVolume&) {
    bool c = false;
    for (const char* name : {core::setting::kYawJitter, core::setting::kStartSpeed, core::setting::kFallSpeed, core::setting::kTiltJitter}) c |= rows.Row(name);
    const auto spawns = std::count_if(p.triggers.begin(), p.triggers.end(), [](const auto& o) { return o.kind == TriggerKind::SpawnPoint; });
    if (spawns > 1) Paragraph(TextVariant::Label, TextTone::Disabled, Say("inspector.several_spawns", {{"count", spawns}}));
    return c;
}

bool GoalRows(const core::ProjectData&, SettingRows& rows, const core::TriggerVolume& t) {
    bool c = false;
    for (const char* name : {core::setting::kGoalFor, core::setting::kMaxSpeed, core::setting::kMaxTilt, core::setting::kHold}) c |= rows.Row(name);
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
