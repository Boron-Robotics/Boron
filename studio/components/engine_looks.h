#pragma once

#include "core/components/engine_kinds.h"
#include "studio/ui/components.h"
#include "studio/view/mounts.h"
#include "studio/view/pen.h"

#include <span>

// What the studio shows of every kind of engine, each in its own file in studio/components/engines/. What an engine does is
// in core/components/engine_kinds.h, which also says how to add one.
namespace boron::studio {

struct EngineScene {
    const core::ProjectData& p;
    std::span<const core::Rigid> parts;  // where the parts of the robot are
    const Mount& mount;
    float size;                          // MountSize()
};

struct EngineLook {
    core::EngineKind kind;
    ui::AssetIcon icon;
    const char* asset;  // its name in the Content Browser

    // The keys of its texts. How its settings are called is in its EngineSpec.
    const char* part;            // the part it is on
    const char* force;           // that it gives now
    const char* force_history;
    const char* sets_hint = nullptr;  // of one that can be told a place

    // In the Inspector, in its own units.
    double try_to = 0;           // how far `Try It` goes without limits
    int decimals = 2;            // of its place and speed

    // Its shape. It points along +X of the mount, and `size` is how large it is drawn.
    void (*draw)(const Pen& pen, const glm::mat4& at, float size, const glm::vec4& color);
    // Edit Mode: what it does, while it is selected. `tried` is where `Try It` has it.
    void (*guide)(const Pen& pen, const EngineScene& scene, float tried);
    // What there is to see while it gives `power`, -1 to 1. May be null.
    void (*running)(const Pen& pen, const EngineScene& scene, float power, double seconds) = nullptr;
};

const EngineLook& LookOf(core::EngineKind kind);
// In the order of EngineKind.
std::span<const EngineLook* const> AllEngineLooks();

}  // namespace boron::studio
