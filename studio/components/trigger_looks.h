#pragma once

#include "core/components/trigger_kinds.h"
#include "studio/components/setting_rows.h"
#include "studio/ui/components.h"

#include <span>

// What the studio shows of every kind of trigger.
namespace boron::studio {

struct TriggerLook {
    core::TriggerKind kind;
    ui::AssetIcon icon;
    const char* asset;  // its name in the Content Browser
    ImVec4 color;       // everywhere
    // Its own rows in the Inspector. They return whether the user changed something. May be null.
    bool (*rows)(const core::ProjectData& p, SettingRows& rows, const core::TriggerVolume& t);
};

const TriggerLook& LookOf(core::TriggerKind kind);
// In the order of TriggerKind.
std::span<const TriggerLook* const> AllTriggerLooks();

}  // namespace boron::studio
