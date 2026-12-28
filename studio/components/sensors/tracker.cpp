#include "studio/components/sensors/looks.h"
#include "core/text.h"
#include "studio/amount.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

namespace boron::studio::sensors {

namespace {

using namespace ui;
using core::Word;

// What it follows: any object or trigger of the scene.
bool TargetRow(const Editor& ed, core::SensorMount& s) {
    const core::ProjectData& p = ed.project;
    std::vector<const char*> names = {Word("field.none")};
    std::vector<std::string> ids = {""};
    const auto add = [&](const auto& items) {
        for (const auto& e : items) {
            names.push_back(e.name.c_str());
            ids.push_back(e.id);
        }
    };
    if (std::any_of(p.obstacles.begin(), p.obstacles.end(), [](const auto& o) { return o.mass > 0; }) || core::FollowsNext(s)) {
        names.push_back(Word("sensor.next_object"));
        ids.emplace_back(core::kNextObject);
    }
    add(p.obstacles);
    add(p.triggers);
    const auto at = std::find(ids.begin(), ids.end(), s.target_id);
    int idx = at == ids.end() ? 0 : static_cast<int>(at - ids.begin());
    const bool changed = PropertySelect("target", Word("field.follows"), &idx, names, 150);
    if (changed) s.target_id = ids[static_cast<size_t>(idx)];
    if (!core::HasTarget(p, s)) Text(TextVariant::Label, TextTone::Warning, Word("inspector.no_target"));
    return changed;
}

bool Rows(const Editor&, core::SensorMount& s) {
    const bool c = ViewRow(s);
    Paragraph(TextVariant::Label, TextTone::Disabled, Word("inspector.tracker"));
    return c;
}

void Reading(const core::SensorMount&, const core::SensorReading& now, size_t hits) {
    if (!hits) return;
    const auto degrees = [](float radians) { return radians * 180 / std::numbers::pi_v<float>; };
    const float side = degrees(std::atan2(now.toward[1], now.toward[0])), up = degrees(std::asin(std::clamp(now.toward[2], -1.0f, 1.0f)));
    PropertyValue(side < 0 ? Word("mount.right") : Word("mount.left"), Amount(std::abs(side), "deg", 1));
    PropertyValue(up < 0 ? Word("mount.down") : Word("mount.up"), Amount(std::abs(up), "deg", 1));
}

}  // namespace

constinit const SensorLook kTracker = {
    .kind = core::SensorKind::ObjectTracker,
    .icon = AssetIcon::Tracker,
    .asset = "Object_Tracker",
    .menu = "kind.tracker.name",
    .choice = "sensor_kind.tracker",
    .first_rows = TargetRow,
    .rows = Rows,
    .reading = Reading,
};

}  // namespace boron::studio::sensors
