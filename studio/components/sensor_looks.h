#pragma once

#include "core/components/sensor_kinds.h"
#include "studio/components/setting_rows.h"
#include "studio/editor.h"
#include "studio/ui/components.h"
#include "studio/view/mounts.h"
#include "studio/view/pen.h"

#include <span>

// What the studio shows of every kind of sensor, each in its own file in studio/components/sensors/. What a sensor
// measures is in core/components/sensor_kinds.h, which also says how to add one.
namespace boron::studio {

struct SensorScene {
    const core::SensorMount& sensor;
    const Mount& mount;
    const core::SensorReading& seen;  // from there
};

struct SensorLook {
    core::SensorKind kind;
    ui::AssetIcon icon;
    const char* asset;    // its name in the Content Browser

    // The keys of its texts.
    const char* menu;     // in the menu that adds one
    const char* choice;   // in the list of kinds in the Inspector
    const char* nearest = "live.nearest";
    const char* history = "live.nearest_history";

    // Its own rows in the Inspector, right below its kind and after those that every sensor has. They return whether
    // the user changed something. May be null.
    bool (*first_rows)(const Editor& ed, SettingRows& rows, const core::SensorMount& s) = nullptr;
    bool (*rows)(const Editor& ed, SettingRows& rows, const core::SensorMount& s) = nullptr;
    // Preview: what it sees now, below the nearest distance. `hits` is how many of its rays do. May be null.
    void (*reading)(const core::SensorMount& s, const core::SensorReading& now, size_t hits) = nullptr;
    // Edit Mode: lines around what it can see, while it is selected. Its rays are drawn already. May be null.
    void (*guide)(const Pen& pen, const SensorScene& scene) = nullptr;
};

const SensorLook& LookOf(core::SensorKind kind);
// In the order of SensorKind.
std::span<const SensorLook* const> AllSensorLooks();

}  // namespace boron::studio
