#pragma once

#include "core/scene_data.h"
#include "core/settings/setting.h"

#include <span>
#include <vector>

// Every kind of trigger has one description, in trigger_kinds.cpp. What it looks like and its Inspector rows are in
// studio/components/trigger_looks.cpp. What happens in one is up to what uses it: the start, the rewards, the way map.
namespace boron::core {

struct TriggerSpec {
    TriggerKind kind;
    const char* saved;     // in project files, so it never changes
    const char* new_name;  // of a new one
    const char* name;      // the key of its text, "Goal Zone"
    Vec3 half_extents;     // of a new one
    // Its own settings, besides those that every trigger has. May be null.
    std::vector<Setting> (*settings)(TriggerVolume&) = nullptr;
};

const TriggerSpec& SpecOf(TriggerKind kind);
// In the order of TriggerKind.
std::span<const TriggerSpec* const> AllTriggerSpecs();

// Whether there is one, hidden or not.
bool HasTrigger(const ProjectData& p, TriggerKind kind);
// Whether there is one that is not hidden, so that training has it too.
bool HasVisibleTrigger(const ProjectData& p, TriggerKind kind);
// Whether there is a goal that objects have to reach, hidden or not.
bool HasObjectGoal(const ProjectData& p);

}  // namespace boron::core
